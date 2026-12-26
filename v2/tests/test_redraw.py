#!/usr/bin/env python3
"""Checks what is sent to the screen: enough to be right, and not much more when it rains."""
import os
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

LEFT, RIGHT, UP, DOWN = "drag 300 200 100 200", "drag 100 200 300 200", "drag 240 250 240 100", "drag 240 100 240 250"
SIM = Path(os.environ.get("SIM", Path(__file__).resolve().parents[1] / "sim" / "build" / "clock_sim"))


class Redraw(unittest.TestCase):
    def run_sim(self, script):
        with tempfile.TemporaryDirectory() as folder:
            done = subprocess.run([SIM, "--saved", Path(folder) / "clock.txt", "--script", script],
                                  capture_output=True, text=True, timeout=60)
        self.assertEqual(done.returncode, 0, f"{script}\n{done.stdout}{done.stderr}")
        return done.stdout

    def cost(self, mood):
        out = self.run_sim(f"wait 6000; mood {mood}; wait 1000; cost")
        return int(re.search(r"sending (\d+)%", out)[1])

    def test_falling_weather_leaves_nothing_behind(self):
        for mood in ("wet", "cold"):
            self.run_sim(f"wait 6000; mood {mood}; check 20000; pet; check 3000")

    def test_starting_stopping_and_leaving_the_page(self):
        self.run_sim("wait 6000; mood wet; check 1000; mood cold; check 1000; mood calm; check 1000; "
                     f"mood wet; {LEFT}; check 1000; {RIGHT}; check 1000; {UP}; check 1000; {DOWN}; check 1000")

    def test_every_other_screen_is_right_too(self):
        for room in range(5):
            self.run_sim(f"wait 6000; go {room}; check 3000; {UP}; check 2000")
        self.run_sim("wait 6000; go 3; tap 240 240; check 5000")

    def test_rain_and_snow_cost_little_more_than_a_dry_day(self):
        dry = self.cost("calm")
        for mood in ("wet", "cold"):  # both were over 1.5 times as much
            self.assertLess(self.cost(mood), dry * 1.15)


if __name__ == "__main__":
    os.environ.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    unittest.main()
