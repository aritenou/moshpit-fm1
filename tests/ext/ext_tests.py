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
import argparse, array, hashlib, json, os, re, shutil, subprocess, sys, tempfile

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
        report("package: MOSHPIT's own identity FM-1_6xx (not Felucca's 9xx, Skiff's 722 or Matryoshka's 700)",
               re.fullmatch(r"FM-1_6\d\d", pkg.product) is not None, pkg.product)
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


# ------------------------------------------------------------ metal stress ---
# The heaviest Moshpit setup, built on the emulated FM-1 over USB with the editor protocol
# (web/EDITOR_PROTOCOL.md), kept by RESTORE LAST's autosave, then measured as the emulator tests above:
# three synth tracks of power chords (3 notes on all 16 steps: 9 notes a step for 8 voices, so voices are
# stolen all the time), a METAL KIT blast (kick + hats every 16th, snare, crash), AMP on every track,
# 240 BPM. Each scenario also runs with the INSERT OFF, so AMP's own cost shows. Then ANALOG + AMP x4 at 300 BPM, the
# top tempo (blast beats), which must be as clean.
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def c_enum(first):
    """the names of the C enum in core.h whose first member is `first`, in order"""
    import re
    src = open(os.path.join(ROOT, "firmware", "src", "core.h")).read()
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    body = re.search(r"enum\s*\{\s*(" + first + r"\b.*?)\}", src, re.S).group(1)
    return [n.strip() for n in body.split(",") if n.strip()]


P = {n: i for i, n in enumerate(c_enum("P_LEVEL"))}
G = {n: i for i, n in enumerate(c_enum("G_BPM"))}
ED = (0xF0, 0x7D, 0x46, 0x4C)
ENG_ANALOG, ENG_FM6, ENG_DRUM = 0, 12, 10
IT_OFF, IT_AMP = 0, 9
DK_METAL, METAL_KIT_PRESET = 12, 4


def v14(v):
    u = max(-8192, min(8191, v)) + 8192
    return [u & 127, u >> 7]


def sx(cmd, *args):
    return bytes([*ED, cmd, *args, 0xF7]).hex()


def track_sel(t): return sx(27, t)
def g_set(gid, v): return sx(3, 1, gid, *v14(v))
def t_param(t, pid, v): return sx(31, t, pid, *v14(v))
def t_dump(t): return sx(29, t)
def preset(eng, k): return sx(8, eng, k)


def t_step(t, i, notes=(), hit=0, acc=0, vel=100):
    n = list(notes)[:4] + [0] * (4 - len(notes))
    return sx(30, t, i, len(notes), *n, 0, 0, vel, hit & 127, acc & 127, (hit >> 7) | (acc >> 7) << 1)


def metal_script(synth_eng, insert, bpm=240):
    """(USB messages with their times, what the tracks must hold)"""
    msgs, want = [], {}
    for t in range(4):
        drum = t == 3
        msgs += [track_sel(t), g_set(G["G_ENGSEL"], ENG_DRUM if drum else synth_eng)]
        if drum:
            msgs.append(preset(ENG_DRUM, METAL_KIT_PRESET))
        ps = [(P["P_ITYPE"], insert), (P["P_IA"], 110), (P["P_IB"], 88), (P["P_IC"], 88),
              (P["P_IMIX"], 80 if drum else 127), (P["P_SLEN"], 16)]
        msgs += [t_param(t, pid, v) for pid, v in ps]
        for i in range(16):
            if drum:
                hit = 1 | 8 | (2 if i % 8 == 4 else 0) | (128 if i == 0 else 0)   # KICK HAT CL, SNARE on 5 13, BELL (crash)
                msgs.append(t_step(t, i, hit=hit, acc=1 if i % 4 == 0 else 0))
            else:
                r = 28 + 12 * t + (1 if i % 8 == 7 else 0)                      # E power chords, a b2 on 8 and 16
                msgs.append(t_step(t, i, notes=(r, r + 7, r + 12)))
        want[t] = {"engine": ENG_DRUM if drum else synth_eng, P["P_ITYPE"]: insert}
        if drum:
            want[t][P["P_E0"]] = DK_METAL
    msgs.append(g_set(G["G_BPM"], bpm))
    timed = ";".join(f"{4000 + 25 * k}:{m}" for k, m in enumerate(msgs))
    return timed, want


def sysex_in(out):
    """the complete SysEx messages the device sent in a --shot --usb log (its USB-MIDI packets may split them)"""
    stream = []
    for line in out.splitlines():
        if "usb in:" in line:
            stream += [int(x, 16) for x in line.split("usb in:")[1].split()]
    msgs, cur = [], None
    for b in stream:
        if b == 0xF0:
            cur = [b]
        elif cur is not None:
            cur.append(b)
            if b == 0xF7:
                msgs.append(cur)
                cur = None
    return msgs


def dumps(out):
    """TRACK_DUMP replies in a --shot --usb log: {track: (engine, [P_COUNT values])}"""
    got = {}
    for b in sysex_in(out):
        if b[:5] == [*ED, 29] and len(b) > 9:
            a = b[5:-1]
            vals = [(a[3 + 2 * k] | a[4 + 2 * k] << 7) - 8192 for k in range((len(a) - 3) // 2)]
            got[a[0]] = (a[1], vals)
    return got


def usb_story(out):
    """what the bus did, for a failure's detail: enumeration, how much went out and came back"""
    ev = [l.split("usb:", 1)[1].strip()[:60] for l in out.splitlines() if "] usb:" in l][:3]
    n_out = sum("usb out:" in l for l in out.splitlines())
    n_in = len(sysex_in(out))
    return f"bus: {ev or 'no events'}; {n_out} sent, {n_in} SysEx back"


def holds(got, want):
    bad = []
    for t, w in want.items():
        if t not in got:
            bad.append(f"track {t + 1}: no dump")
            continue
        eng, vals = got[t]
        for k, v in w.items():
            have = eng if k == "engine" else (vals[k] if k < len(vals) else None)
            if have != v:
                bad.append(f"track {t + 1} {'engine' if k == 'engine' else k}: {have} != {v}")
    return bad


def shot_usb(tag, ms, sends, flash, chip=None):
    d = os.path.join(A.out, tag)
    os.makedirs(d, exist_ok=True)
    script = os.path.abspath(os.path.join(d, "usb_send.txt"))   # (the run starts in d)
    open(script, "w").write(sends)
    e = dict(os.environ, FM1_USB_SEND="@" + script, FM1_NO_PLAY="1", FM1_BENCH_KEYS="100:pot:512")
    cmd = [os.path.abspath(A.live), "--fwsc", os.path.abspath(A.fwsc), "--shot", str(ms), "--usb", "--flash", flash]
    if chip:
        cmd += ["--flash-chip", chip]
    r = subprocess.run(cmd, env=e, capture_output=True, text=True, timeout=1800, cwd=d)
    open(os.path.join(d, "log.txt"), "w").write(r.stdout + r.stderr)
    return r.returncode, r.stdout + r.stderr


def to_wav(raw, wav):
    import struct
    if not os.path.exists(raw):
        return
    data = open(raw, "rb").read()
    with open(wav, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " +
                struct.pack("<IHHIIHH", 16, 1, 2, 44100, 44100 * 4, 4, 16) + b"data" + struct.pack("<I", len(data)))
        f.write(data)


# FM6 on three tracks of 9-note chords every 16th at 240 BPM plus AMP x4 is just past the chip under real timing:
# 78 starved halves in 12 s with the first AMP, 33 with the one-table AMP (8174cd7). Accepted as a known limit far
# beyond real use (the firmware's overload shedding thins a voice); the check fails if it gets worse than this.
# The count moves with where the code lands in the flash (the XIP cache), not only with the work: a change that
# adds nothing to this setup's path (KICK DUCK, 472f2a3) took it 39 -> 61 and the INSERT OFF run 0 -> 5..8. Seen
# 33 .. 70 since; the limit leaves room for that and still catches a real doubling
FM6_AMP_STRICT_MAX = 90


def metal_tests():
    play = "3000:PLAY,3100:PLAY^"
    floors = {}
    for name, eng, ins, bpm in (("riff ANALOG + METAL, AMP x4", ENG_ANALOG, IT_AMP, 240),
                                ("riff ANALOG + METAL, INSERT OFF", ENG_ANALOG, IT_OFF, 240),
                                ("heavy FM6 + METAL, AMP x4", ENG_FM6, IT_AMP, 240),
                                ("heavy FM6 + METAL, INSERT OFF", ENG_FM6, IT_OFF, 240),
                                ("blast ANALOG + METAL, AMP x4, 300 BPM", ENG_ANALOG, IT_AMP, 300)):   # MOSHPIT's top tempo
        tag = "metal_" + name.split()[0] + ("_amp" if ins else "_off")
        flash = os.path.abspath(os.path.join(A.out, tag + ".flash.bin"))
        if os.path.exists(flash):
            os.remove(flash)
        sends, want = metal_script(eng, ins, bpm)
        n = sends.count(";") + 1
        q = ";".join(f"{8000 + 50 * t}:{t_dump(t)}" for t in range(4))
        rc, out = shot_usb(tag + "_setup", 100000, sends + ";" + q, flash)   # set up, then 90 s idle: the autosave
        live = holds(dumps(out), want)
        rc2, out2 = shot_usb(tag + "_restored", 8000, ";".join(f"{5000 + 50 * t}:{t_dump(t)}" for t in range(4)), flash)
        kept = holds(dumps(out2), want)
        report(f"metal: {name}: set up over USB ({n} messages) and kept by the autosave",
               rc == 0 and rc2 == 0 and not live and not kept,
               ("; ".join((["live: " + x for x in live] + ["after reboot: " + x for x in kept])[:4]) +
                (f"; rc {rc}; " + usb_story(out) if live else "")) or "4 tracks as sent")
        if live:
            print("\n".join(l for l in out.splitlines() if "usb" in l.lower())[:3000])
        if live or kept:
            continue
        r = bench(tag + "_240", 20000, keys=play, flash=flash)
        to_wav(os.path.join(A.out, tag + "_240", "audio.raw"), os.path.join(A.out, tag + ".wav"))
        if ins:
            report(f"metal: {name}: plays at 240 MHz without dropouts", played(r), desc(r))
        floor = 240 if played(r) else None
        for mhz in (200, 160, 140, 120, 100, 80):
            if floor is None:
                break
            if not played(bench(f"{tag}_{mhz}", 20000, keys=play, flash=flash, mhz=mhz)):
                break
            floor = mhz
        floors[name] = floor
        report(f"metal: {name}: CPU headroom, the lowest clock that still plays", True,
               f"{floor} MHz" if floor else "drops out at 240 MHz", info=True)
        if not A.quick:   # (with the INSERT OFF too: whether a dropout is AMP's or the setup's without it)
            r = bench(tag + "_strict", 12000, keys=play, flash=flash, env={"FM1_STRICT": "1"}, timeout=3600)
            if eng == ENG_FM6 and ins:   # known limit (docs/PLAN.md): tracked so it cannot grow unnoticed
                ok = r["rc"] == 0 and r["starved"] is not None and r["starved"] <= FM6_AMP_STRICT_MAX and \
                    r["p2p"] > SILENT
                report(f"metal: {name}: FM1_STRICT, a known limit: starved halves <= {FM6_AMP_STRICT_MAX}", ok, desc(r))
            else:
                report(f"metal: {name}: FM1_STRICT (real cycles) plays without dropouts", played(r), desc(r),
                       info=not ins)
    for synth in ("riff", "heavy"):
        a = floors.get(next((k for k in floors if k.startswith(synth) and "AMP" in k), ""), None)
        o = floors.get(next((k for k in floors if k.startswith(synth) and "OFF" in k), ""), None)
        if a and o:
            report(f"metal: {synth}: AMP's cost on 4 tracks (lowest clock with vs without)", True,
                   f"{a} vs {o} MHz", info=True)


package_tests()
if os.path.exists(A.live):
    emulator_tests()
    metal_tests()
else:
    report("emulator: fm1-live", False, f"not found at {A.live}")
open(os.path.join(A.out, "summary.txt"), "w").write("\n".join(summary) + "\n")
print(f"community tests: {fails} failed")
sys.exit(min(fails, 100))
