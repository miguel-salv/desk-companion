#!/usr/bin/env python3
"""Tests for the relay. Run: python3 relay/test_relay.py"""
import asyncio
import os
import tempfile
import unittest

import relay

A, B = "a" * 24, "b" * 24


class Client:
    async def open(self, port, box=None):
        self.r, self.w = await asyncio.open_connection("127.0.0.1", port, limit=1 << 20)
        if box:
            await self.say(f"JOIN {box}")
        return self

    async def say(self, line):
        self.w.write(line.encode() + b"\n")
        await self.w.drain()

    async def hear(self, wait=2):
        try:
            return (await asyncio.wait_for(self.r.readline(), wait)).decode().strip()
        except asyncio.TimeoutError:
            return None


class RelayTest(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.dir = tempfile.TemporaryDirectory()
        await self.start()

    async def start(self):
        self.relay = relay.Relay(relay.Store(os.path.join(self.dir.name, "mail.db")))
        self.server = await asyncio.start_server(self.relay.serve, "127.0.0.1", 0, limit=relay.MAX_LINE)
        self.port = self.server.sockets[0].getsockname()[1]

    async def stop(self):
        self.server.close()
        for t in list(self.relay.tasks):
            t.cancel()
        await asyncio.sleep(0.05)
        self.relay.store.db.close()

    async def asyncTearDown(self):
        await self.stop()
        self.dir.cleanup()

    async def test_passes_messages_on(self):
        a, b = await Client().open(self.port, A), await Client().open(self.port, B)
        await b.say("PING")
        self.assertEqual(await b.hear(), "PONG")
        await a.say(f"SEND {B} m1 hello")
        self.assertEqual(await a.hear(), "KEPT m1")
        self.assertEqual((await b.hear()).split()[2:], ["m1", "hello"])

    async def test_keeps_messages_through_a_restart_until_done(self):
        a = await Client().open(self.port, A)
        await a.say(f"SEND {B} m1 one")
        await a.say(f"SEND {B} m2 two")
        await a.hear(), await a.hear()
        await self.stop()
        await self.start()
        for _ in range(2):  # told again each time, until DONE
            b = await Client().open(self.port, B)
            first, second = await b.hear(), await b.hear()
            self.assertEqual([first.split()[3], second.split()[3]], ["one", "two"])
        await b.say(f"DONE {first.split()[1]}")
        await b.say(f"JOIN {B}")
        self.assertEqual((await b.hear()).split()[3], "two")
        self.assertIsNone(await b.hear(0.2))

    async def test_done_for_an_old_item_spares_its_replacement(self):
        a = await Client().open(self.port, A)
        await a.say(f"SEND {B} s old")
        await a.hear()
        b = await Client().open(self.port, B)
        old = (await b.hear()).split()[1]
        await a.say(f"SEND {B} s new")
        await b.hear()
        await b.say(f"DONE {old}")
        await b.say(f"JOIN {B}")
        self.assertEqual((await b.hear()).split()[3], "new")

    async def test_one_box_cannot_empty_another(self):
        a = await Client().open(self.port, A)
        await a.say(f"SEND {B} m1 x")
        await a.hear()
        for i in range(5):
            await a.say(f"DONE {i}")
        b = await Client().open(self.port, B)
        self.assertEqual((await b.hear()).split()[3], "x")

    async def test_survives_nonsense(self):
        for junk in (b"\n", b"SEND\n", b"JOIN ../../etc\n", b"DONE x\n", b"DONE 99999999999999999999999\n",
                     b"\xff\xfe\n", b"x" * 40000 + b"\n"):
            c = await Client().open(self.port)
            try:
                c.w.write(junk)
                await c.w.drain()
            except ConnectionError:
                pass
        good = await Client().open(self.port, A)
        await good.say("PING")
        self.assertEqual(await good.hear(), "PONG")

    async def test_a_box_can_fill_up(self):
        a = await Client().open(self.port, A)
        for i in range(relay.MAX_SLOTS):
            await a.say(f"SEND {B} m{i} x")
            self.assertEqual(await a.hear(), f"KEPT m{i}")
        await a.say(f"SEND {B} m999 x")
        self.assertEqual(await a.hear(), "FULL m999")
        await a.say(f"SEND {B} m5 y")  # replacing one is still fine
        self.assertEqual(await a.hear(), "KEPT m5")


if __name__ == "__main__":
    unittest.main()
