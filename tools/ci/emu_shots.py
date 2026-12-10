#!/usr/bin/env python3
"""MOSHPIT in the browser emulator (web/emu, build/emu): switch it on, then screenshots of the screen as it boots
(the splash), at HOME, with a chord held, and the whole panel. CI prints them into the log.
  tools/ci/emu_shots.py URL OUT_DIR"""
import os
import sys
from playwright.sync_api import sync_playwright

url, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
with sync_playwright() as p:
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"])
    pg = b.new_page(viewport={"width": 1280, "height": 860}, device_scale_factor=2)
    logs = []
    pg.on("console", lambda m: logs.append(f"{m.type}: {m.text}"))
    pg.goto(url)
    pg.click("#go")
    pg.wait_for_timeout(700)
    pg.locator("#screen").screenshot(path=f"{out}/1_splash.png")
    pg.wait_for_timeout(4000)
    pg.locator("#screen").screenshot(path=f"{out}/2_home.png")
    pg.keyboard.down("KeyZ"); pg.keyboard.down("KeyB"); pg.keyboard.down("Comma")   # a chord on track 1
    pg.wait_for_timeout(600)
    pg.locator("#screen").screenshot(path=f"{out}/3_chord.png")
    pg.screenshot(path=f"{out}/4_panel.png")
    pg.keyboard.up("KeyZ"); pg.keyboard.up("KeyB"); pg.keyboard.up("Comma")
    b.close()
    print("emu shots:", ", ".join(sorted(os.listdir(out))))
    for line in logs[-15:]:
        print("  console", line)
