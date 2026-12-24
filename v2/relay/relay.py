#!/usr/bin/env python3
"""Passes messages between the two clocks, keeping them while one is away.

It can't read them: everything is encrypted before it gets here. It needs only
Python. The lines it understands are listed in firmware/main/src/core/link.h.

    python3 relay.py                      for clocks and simulators on this Mac
    python3 relay.py --host 0.0.0.0       also for a real clock on the same Wi-Fi
    python3 relay.py --trouble            lose, repeat and shuffle things on purpose
"""
import argparse
import asyncio
import random
import re
import sqlite3
import sys
import time

MAX_LINE = 16 * 1024
MAX_SLOTS = 100          # in one mailbox
MAX_BOXES = 1000
SILENCE = 90             # seconds before giving up on a quiet clock
KEEP_DAYS = 60
NAME = re.compile(r"[A-Za-z0-9_-]{16,64}")
SLOT = re.compile(r"[a-z][0-9]{0,10}")


class Store:
    """The mailboxes. On disk, so a restart loses nothing."""

    def __init__(self, path):
        self.db = sqlite3.connect(path, isolation_level=None)
        self.db.execute("PRAGMA journal_mode=WAL")
        self.db.execute("""CREATE TABLE IF NOT EXISTS mail (
            id INTEGER PRIMARY KEY AUTOINCREMENT, box TEXT, slot TEXT, data TEXT, at INTEGER,
            UNIQUE (box, slot))""")
        self.db.execute("DELETE FROM mail WHERE at < ?", (time.time() - KEEP_DAYS * 86400,))

    def put(self, box, slot, data):
        """Returns the new item's id, or None if there is no room."""
        used = self.db.execute("SELECT COUNT(*) FROM mail WHERE box = ? AND slot != ?", (box, slot)).fetchone()[0]
        if used >= MAX_SLOTS:
            return None
        if not used and self.db.execute("SELECT COUNT(DISTINCT box) FROM mail").fetchone()[0] >= MAX_BOXES:
            return None
        # A new id each time, so DONE for an old one can't remove its replacement.
        return self.db.execute("INSERT OR REPLACE INTO mail (box, slot, data, at) VALUES (?, ?, ?, ?)",
                               (box, slot, data, int(time.time()))).lastrowid

    def waiting(self, box):
        return self.db.execute("SELECT id, slot, data FROM mail WHERE box = ? ORDER BY id", (box,)).fetchall()

    def done(self, box, item):
        self.db.execute("DELETE FROM mail WHERE box = ? AND id = ?", (box, item))


class Relay:
    def __init__(self, store, trouble=False):
        self.store = store
        self.trouble = trouble
        self.here = {}      # box: connections listening to it
        self.tasks = set()

    def say(self, writer, line):
        if not self.trouble or not line.startswith("MSG"):
            self.write(writer, line)
            return
        for _ in range(random.choice([0, 1, 1, 2, 3])):  # lost, sent, or repeated
            asyncio.get_running_loop().call_later(random.uniform(0, 2), self.write, writer, line)

    @staticmethod
    def write(writer, line):
        if not writer.is_closing():
            writer.write(line.encode() + b"\n")

    def handle(self, writer, box, line):
        """Deals with one line. Returns the box this connection listens to."""
        word, *rest = line.split(" ")
        if word == "PING":
            self.say(writer, "PONG")
        elif word == "JOIN" and len(rest) == 1 and NAME.fullmatch(rest[0]):
            if box:
                self.here[box].discard(writer)
            box = rest[0]
            self.here.setdefault(box, set()).add(writer)
            for item, slot, data in self.store.waiting(box):
                self.say(writer, f"MSG {item} {slot} {data}")
        elif word == "SEND" and len(rest) == 3 and NAME.fullmatch(rest[0]) and SLOT.fullmatch(rest[1]):
            to, slot, data = rest
            item = self.store.put(to, slot, data)
            if item is None:
                self.say(writer, f"FULL {slot}")
                return box
            self.say(writer, f"KEPT {slot}")
            for other in list(self.here.get(to, ())):
                self.say(other, f"MSG {item} {slot} {data}")
        elif word == "DONE" and len(rest) == 1 and rest[0].isdigit() and len(rest[0]) < 19 and box:
            self.store.done(box, int(rest[0]))
        return box

    async def serve(self, reader, writer):
        self.tasks.add(asyncio.current_task())
        box = None
        try:
            while True:
                line = await asyncio.wait_for(reader.readline(), SILENCE)
                if not line.endswith(b"\n"):
                    break
                box = self.handle(writer, box, line.decode("ascii").strip())
                await asyncio.wait_for(writer.drain(), SILENCE)
        except (asyncio.TimeoutError, ConnectionError, ValueError, asyncio.CancelledError):
            pass  # gone quiet, dropped, or talking nonsense
        finally:
            if box:
                self.here[box].discard(writer)
                if not self.here[box]:
                    del self.here[box]
            writer.close()
            self.tasks.discard(asyncio.current_task())


async def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument("--host", default="127.0.0.1")
    args.add_argument("--port", type=int, default=7707)
    args.add_argument("--mail", default="relay-mail.db", help="where to keep waiting messages")
    args.add_argument("--trouble", action="store_true", help="lose, repeat and shuffle things on purpose")
    args = args.parse_args()
    relay = Relay(Store(args.mail), args.trouble)
    try:
        server = await asyncio.start_server(relay.serve, args.host, args.port, limit=MAX_LINE)
    except OSError as e:
        sys.exit(f"The relay could not start on port {args.port}: {e.strerror}")
    print(f"Relay ready on {args.host}:{args.port}{' (making trouble)' if args.trouble else ''}", flush=True)
    await server.serve_forever()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
