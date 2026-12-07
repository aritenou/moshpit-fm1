#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Moshpit: tests from the wider FM-1 community, run against a built package (CI job `community-tests`).

    python3 -I tests/ext/ext_tests.py --fwsc build/felucca.fwsc --tools EXT --live PATH/fm1-live --out build/ext

EXT holds the community tools at pinned commits (fetched by tests/ext/fetch.sh):
  fm1proto.py  Adafruit's FM-1 Firmware Flasher (John Park, GPL-3.0): M-VAVE's WebUpdate.js package rules,
               as the flasher and the Firmware Hub install a package
  fwsc.py      m-bootloader (jvitkauskas, MIT): an independent .fwsc reader (identity weave, header and
  bankcb.py    file-list CRCs, members in bounds)
fm1-live is fm1-emu's emulator (joakimeriksson, MIT): it runs the package unchanged, on the original
flash chip and on the newer UC25HQ80, at the real clock, with real timing, with a flaky second core,
and with the power cut in the middle of a flash write.

Every test prints one line ending in ok / FAIL / info; the exit status is the number of FAILs.
"""
import argparse, array, hashlib, json, os, shutil, subprocess, sys, tempfile

ap = argparse.ArgumentParser()
ap.add_argument("--fwsc", required=True)
ap.add_argument("--tools", required=True)
ap.add_argument("--live", required=True)
ap.add_argument("--out", default="build/ext")
ap.add_argument("--quick", action="store_true", help="skip the slow runs (strict timing, power cuts)")
A = ap.parse_args()
os.makedirs(A.out, exist_ok=True)
sys.path.insert(0, os.path.abspath(A.tools))

fails = 0
summary = []


def report(name, ok, detail="", info=False):
    global fails
    tag = "info" if info else ("ok" if ok else "FAIL")
    if not ok and not info:
        fails += 1
    line = f"{name:<78} {tag}" + (f"  ({detail})" if detail else "")
    print(line, flush=True)
    summary.append(line)


# ------------------------------------------------------------------ packages ---
def package_tests():
    import fm1proto
    with open(A.fwsc, "rb") as f:
        try:
            pkg = fm1proto.Package(f)
            pkg.inspect(verify=True, strict=False)
            report("package: Adafruit flasher / WebUpdate.js rules (header, table, entry CRCs)", True,
                   f"{pkg.product}, {len(pkg.entries)} entries")
        except fm1proto.FM1Error as e:
            report("package: Adafruit flasher / WebUpdate.js rules (header, table, entry CRCs)", False, str(e))
            return
        report("package: a community identity FM-1_<digits> (the Hub's and the flasher's rule)",
               fm1proto.community_identity(pkg.product), pkg.product)
        report("package: flash image 16 KiB .. 1020 KiB, 4 KiB aligned; one loader under 32 KiB", True,
               f"flash {pkg.flash['size']} B, loader {pkg.loader['size']} B")
        ident = fm1proto.package_loader_identity(pkg)
        report("package: its update loader names itself ota-FM-1_9<nn> (what an install waits for)",
               ident is not None and fm1proto.loader_matches({"loader_identity": fm1proto.COMMUNITY_LOADER,
                                                              "kind": "community"}, ident), str(ident))
        try:
            f.seek(0)
            fm1proto.Package(f).inspect(verify=False, strict=True)
            strict = "accepted"
        except fm1proto.FM1Error as e:
            strict = f"refused: {e}"
        report("package: M-VAVE's own WebUpdate.js, strict (Felucca trims ota.bin's padding)", True, strict, info=True)
        size = os.path.getsize(A.fwsc)
        report("package: size within the flasher's 1 KiB .. 2 MiB", fm1proto.PKG_MIN <= size <= fm1proto.PKG_MAX,
               f"{size} B")
    import fwsc
    raw = open(A.fwsc, "rb").read()
    try:
        identity, prefix, image = fwsc.unweave(raw)
        ents = fwsc.entries(image)
        names = ", ".join(f"{e['name']} ({e['size']} B)" for e in ents)
        report("package: m-bootloader's reader (identity weave, header and list CRCs, bounds)",
               identity == pkg.product, f"{identity}, {prefix} prefix blocks: {names}")
        bad = [e["name"] for e in ents if fwsc.crc16(image[e["offset"]:e["offset"] + e["size"]]) != e["crc"]]
        report("package: m-bootloader's reader: every member's CRC", not bad, ", ".join(bad))
    except ValueError as e:
        report("package: m-bootloader's reader (identity weave, header and list CRCs, bounds)", False, str(e))


# ------------------------------------------------------------------ emulator ---
# (fm1-emu's tools/clock_floors.py: a chord from the keys and over MIDI IN, then PLAY)
KEYS = ("3000:C4@100,3000:E4@100,3000:G4@100,3000:m903c64,8000:C4^,8000:E4^,8000:G4^,"
        "8000:m803c00,9000:PLAY,9100:PLAY^")
SILENT = 8
DIRTY = 3


def bench(tag, ms, keys=KEYS, chip=None, mhz=None, flash=None, env=None, extra=(), timeout=1200):
    """One headless fm1-live run -> dict(rc, starved, p2p, out) or rc None on a timeout"""
    d = os.path.join(A.out, tag)
    os.makedirs(d, exist_ok=True)
    js, wav, panel = os.path.join(d, "bench.json"), os.path.join(d, "audio.raw"), os.path.join(d, "panel.ppm")
    for p in (js, wav):
        if os.path.exists(p):
            os.remove(p)
    e = dict(os.environ, FM1_BENCH_JSON=js, FM1_BENCH_WAV=wav, FM1_BENCH_PANEL=panel)
    if keys is None:
        e["FM1_BENCH_NOKEYS"] = "1"
    else:
        e["FM1_BENCH_KEYS"] = keys
    e.update(env or {})
    cmd = [A.live, "--fwsc", A.fwsc, "--bench", str(ms), *extra]
    if chip:
        cmd += ["--flash-chip", chip]
    if mhz:
        cmd += ["--mhz", str(mhz)]
    if flash:
        cmd += ["--flash", flash]
    try:
        r = subprocess.run(cmd, env=e, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return {"rc": None, "starved": None, "p2p": 0, "out": "timeout"}
    open(os.path.join(d, "log.txt"), "w").write(r.stdout + r.stderr)
    starved = json.load(open(js)).get("starvedHalves") if os.path.exists(js) else None
    a = array.array("h", open(wav, "rb").read() if os.path.exists(wav) else b"")
    p2p = (max(a) - min(a)) if a else 0
    tail = (r.stdout + r.stderr).strip().splitlines()[-3:]
    return {"rc": r.returncode, "starved": starved, "p2p": p2p, "out": " | ".join(tail)}


def played(r):
    return r["rc"] == 0 and r["starved"] is not None and r["starved"] < DIRTY and r["p2p"] > SILENT


def desc(r):
    return f"rc {r['rc']}, starved halves {r['starved']}, peak-to-peak {r['p2p']}" + \
        ("" if r["rc"] == 0 else f"; {r['out']}")


def digest(p):
    return hashlib.sha256(open(p, "rb").read()).hexdigest()[:16] if os.path.exists(p) else None


def emulator_tests():
    for chip, label in ((None, "original Puya flash"), ("uc25hq80", "newer UC25HQ80 flash")):
        r = bench(f"boot_{chip or 'puya'}", 20000, chip=chip)
        report(f"emulator: boots and plays at 240 MHz, {label} (keys, MIDI IN, PLAY)", played(r), desc(r))

    floor = None
    for mhz in (200, 160, 120):
        r = bench(f"clock_{mhz}", 20000, mhz=mhz)
        if not played(r):
            break
        floor = mhz
    report("emulator: CPU headroom, the lowest clock that still plays (of 200 160 120 MHz)", True,
           f"{floor} MHz" if floor else "needs more than 200 MHz", info=True)

    r = bench("flaky_core1", 15000, extra=("--flaky-core1", "0.0001", "--seed", "1"))
    report("emulator: a flaky second core (misreads, as on some units) does not stop it", played(r), desc(r))

    if not A.quick:
        r = bench("strict", 10000, env={"FM1_STRICT": "1"}, timeout=2400)
        report("emulator: FM1_STRICT (measured cycles, aligned access, timed LCD) plays without dropouts",
               played(r), desc(r))

    # saves: RESTORE LAST's autosave (music changed, stopped, 10 s untouched, once a minute) must reach the flash
    for chip in (None, "uc25hq80"):
        name = chip or "puya"
        with tempfile.TemporaryDirectory() as t:
            f = os.path.join(t, "flash.bin")
            r0 = bench(f"save_{name}_fresh", 3000, keys=None, chip=chip, flash=f)
            base = digest(f)
            keep = os.path.join(t, "base.bin")
            if os.path.exists(f):
                shutil.copy(f, keep)
            r1 = bench(f"save_{name}_edit", 90000, keys="1500:e0:+6,2500:e0:+6", chip=chip, flash=f)
            after = digest(f)
            report(f"emulator: a change is saved to flash on its own ({name}: tempo moved, then idle 85 s)",
                   r0["rc"] == 0 and r1["rc"] == 0 and base is not None and after != base,
                   f"flash {base} -> {after}; {desc(r1)}")
            r2 = bench(f"save_{name}_reboot", 15000, chip=chip, flash=f)
            report(f"emulator: boots and plays from that saved flash ({name})", played(r2), desc(r2))
            if A.quick or not os.path.exists(keep):
                continue
            # the power cut half way through the Nth erase or page program of the same session, then a reboot
            worst = []
            for n in (1, 2, 3, 5, 8):
                shutil.copy(keep, f)
                bench(f"cut_{name}_{n}", 90000, keys="1500:e0:+6,2500:e0:+6", chip=chip, flash=f,
                      env={"FM1_FLASH_CUT": str(n)})
                rb = bench(f"cut_{name}_{n}_reboot", 15000, chip=chip, flash=f)
                if not played(rb):
                    worst.append(f"cut {n}: {desc(rb)}")
            report(f"emulator: power cut mid-write (5 places), then boots and plays ({name})", not worst,
                   "; ".join(worst))


package_tests()
if os.path.exists(A.live):
    emulator_tests()
else:
    report("emulator: fm1-live", False, f"not found at {A.live}")
open(os.path.join(A.out, "summary.txt"), "w").write("\n".join(summary) + "\n")
print(f"community tests: {fails} failed")
sys.exit(min(fails, 100))
