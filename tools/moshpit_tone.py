#!/usr/bin/env python3
"""Measure MOSHPIT tone renders (build/host/moshpit_tone OUT_DIR): loudness, distortion, darkness, sustain.
usage: tools/moshpit_tone.py DIR [--png]"""
import sys, glob, os, wave
import numpy as np

OCT = [63, 125, 250, 500, 1000, 2000, 4000, 8000]
BANDS = [(0, 250), (250, 800), (800, 2500), (2500, 6000), (6000, 24000)]

def load(fn):
    with wave.open(fn) as w:
        sr = w.getframerate()
        x = np.frombuffer(w.readframes(w.getnframes()), dtype='<i2').reshape(-1, 2).astype(float) / 32768
    return sr, x.mean(axis=1)

def db(v):
    return 20 * np.log10(max(v, 1e-9))

def spec(seg, sr):
    win = np.hanning(len(seg))
    S = np.abs(np.fft.rfft(seg * win)) ** 2
    f = np.fft.rfftfreq(len(seg), 1 / sr)
    return f, S

def measure(fn):
    sr, x = load(fn)
    held = x[int(0.3 * sr):int(1.9 * sr)]
    chug = x[int(2.0 * sr):int(2.0 * sr) + int(sr * 60 / 160 * 8)]
    f, S = spec(held, sr)
    tot = S.sum() + 1e-20
    bands = [S[(f >= a) & (f < b)].sum() / tot * 100 for a, b in BANDS]
    cen = (f * S).sum() / tot
    # harmonic richness: spectral flatness of 80..5k (log-mean / mean), higher = denser/noisier
    m = (f > 80) & (f < 5000)
    flat = np.exp(np.mean(np.log(S[m] + 1e-20))) / (np.mean(S[m]) + 1e-20)
    rms = np.sqrt(np.mean(held ** 2)); pk = np.max(np.abs(held))
    early = np.sqrt(np.mean(x[int(0.2 * sr):int(0.5 * sr)] ** 2)); late = np.sqrt(np.mean(x[int(1.6 * sr):int(1.95 * sr)] ** 2))
    crms = np.sqrt(np.mean(chug ** 2)); cpk = np.max(np.abs(chug))
    fc, Sc = spec(chug, sr); cc = (fc * Sc).sum() / (Sc.sum() + 1e-20)
    octs = []
    f, S = spec(x[int(0.05 * sr):len(x) - int(0.5 * sr)], sr)
    for fc in OCT:
        e = S[(f >= fc / 2 ** .5) & (f < fc * 2 ** .5)].sum()
        octs.append(10 * np.log10(e + 1e-20))
    top = max(octs); octs = [o - top for o in octs]
    return dict(rms=db(rms), crest=db(pk) - db(rms), cen=cen, flat=flat, sus=db(late) - db(early), octs=octs,
                crms=db(crms), ccrest=db(cpk) - db(crms), ccen=cc, bands=bands, clip=np.mean(np.abs(x) > 0.999) * 100)

def main():
    d = sys.argv[1]
    print(f"{'render':22s} {'RMS':>6s} {'crest':>5s} {'cent':>6s} {'flat':>5s} {'sus':>6s} | {'cRMS':>6s} {'ccrst':>5s} {'ccent':>6s} | oct 63 125 250 500 1k 2k 4k 8k (dB re max)  clip%")
    for fn in sorted(glob.glob(os.path.join(d, '*.wav'))):
        r = measure(fn)
        b = ' '.join(f"{v:4.0f}" for v in r['octs'])
        print(f"{os.path.basename(fn)[:-4]:22s} {r['rms']:6.1f} {r['crest']:5.1f} {r['cen']:6.0f} {r['flat']:5.3f} {r['sus']:6.1f} | {r['crms']:6.1f} {r['ccrest']:5.1f} {r['ccen']:6.0f} | {b} {r['clip']:5.2f}")
        if '--png' in sys.argv:
            import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
            sr, x = load(fn)
            plt.figure(figsize=(10, 4)); plt.specgram(x, NFFT=2048, Fs=sr, noverlap=1536, cmap='magma', vmin=-140)
            plt.ylim(0, 10000); plt.title(os.path.basename(fn)); plt.tight_layout(); plt.savefig(fn[:-4] + '.png', dpi=70); plt.close()

if __name__ == '__main__':
    main()
