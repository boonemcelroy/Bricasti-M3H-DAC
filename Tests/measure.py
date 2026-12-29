"""Bench measurements of the engine. Needs numpy.

    python3 Tests/measure.py build/render

Prints the figures quoted in the README and exits with an error if one leaves its limits.
"""
import os
import subprocess
import sys
import tempfile

import numpy as np

RENDER = os.path.abspath(sys.argv[1])
TMP = tempfile.mkdtemp()
failures = 0


def run(x, rate, **keys):
    if x.ndim == 1:
        x = np.column_stack([x, x])
    fd, a = tempfile.mkstemp(dir=TMP)
    os.close(fd)
    x.astype("<f8").tofile(a)
    out = subprocess.run([RENDER, str(rate), a, a + ".o"] + [f"{k}={v}" for k, v in keys.items()],
                         check=True, capture_output=True, text=True).stdout.split()
    y = np.fromfile(a + ".o").reshape(-1, 2)
    os.remove(a), os.remove(a + ".o")
    return y, int(out[1]), float(out[3])


def tone(rate, f, db, seconds=2.0):
    """A sine on an exact FFT bin of the analysed last second."""
    return 10 ** (db / 20) * np.sin(2 * np.pi * f * np.arange(int(rate * seconds)) / rate)


def spectrum(y, rate):
    y = y[-int(rate):]
    w = np.blackman(len(y))
    return np.abs(np.fft.rfft(y * w)) / w.sum() * 2


def level(sp, f):
    return 20 * np.log10(sp[int(f) - 2:int(f) + 3].max() + 1e-30)


def band_rms(sp, lo, hi, skip=(), weight=None):
    p = sp ** 2 / 2 / 1.7268                       # equivalent noise bandwidth of the Blackman window
    if weight is not None:
        p = p * weight
    keep = np.zeros(len(sp), bool)
    keep[lo:hi + 1] = True
    for f in skip:
        keep[f - 4:f + 5] = False
    return np.sqrt(p[keep].sum())


def a_weight(n):
    f = np.maximum(np.arange(n, dtype=float), 1e-3)
    r = 12194**2 * f**4 / ((f**2 + 20.6**2) * np.sqrt((f**2 + 107.7**2) * (f**2 + 737.9**2)) * (f**2 + 12194**2))
    return (r * 1.2589) ** 2


def check(name, value, lo, hi, unit="dB"):
    global failures
    ok = lo <= value <= hi
    failures += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {name}: {value:.3f} {unit}")


def distortion(load, body, f=1000, db=0):
    y, _, _ = run(tone(48000, f, db), 48000, load=load, body=body)
    sp = spectrum(y[:, 0], 48000)
    h = [level(sp, f * k) - level(sp, f) for k in (2, 3, 4, 5)]
    return h, 20 * np.log10(band_rms(sp, 20, 20000, [f]) * np.sqrt(2)) - level(sp, f)


def published():
    for load in (0, 1, 2):
        h, thdn = distortion(load, 0)
        thd = 10 * np.log10(sum(10 ** (v / 10) for v in h))
        if load < 2:                               # the LCD-5's own response also filters the harmonics
            check(f"THD, load={load}, Body 0, 0 dBFS (published -112.0)", thd, -113, -111)
        print(f"     THD+N, 20 Hz - 20 kHz {thdn:.1f} (published below -101.9), harmonics 2-5: " + " ".join(f"{v:.1f}" for v in h))
    for load, want in ((0, -114.5), (1, -116.3), (2, -116.3)):
        y, _, _ = run(tone(48000, 1000, -60), 48000, load=load, body=0)
        sp = spectrum(y[:, 0], 48000)
        n = 20 * np.log10(band_rms(sp, 20, 20000, [1000], a_weight(len(sp))) * np.sqrt(2))
        check(f"noise, A-weighted, load={load} (measured hardware {want})", n, want - 0.6, want + 0.6)


def body():
    for b in (0.1, 0.35, 0.6, 1.0):
        text = []
        for db in (0, -12):
            h, _ = distortion(1, b, db=db)
            text.append(f"{db} dBFS: " + " ".join(f"{v:.1f}" for v in h[:2]))
        lo, _ = distortion(1, b, f=80)
        print(f"     Body {b:.2f}: 2nd and 3rd at 1 kHz, " + "; ".join(text) + f"; 80 Hz at 0 dBFS: {lo[0]:.1f} {lo[1]:.1f}")
    x = (tone(96000, 19000, -6) + tone(96000, 20000, -6))
    y, _, _ = run(x, 96000, body=0.35)
    sp = spectrum(y[:, 0], 96000)
    check("19+20 kHz difference tone at default Body", level(sp, 1000), -200, -75)


def response():
    ac = np.array([[float(v) for v in l.split()] for l in subprocess.run([RENDER, "ac"], capture_output=True, text=True).stdout.splitlines()[1:]])
    lab = {48000: ((20000, -0.15),), 96000: ((36000, -3), (40000, -16)), 192000: ((20000, -0.14), (60000, -3), (80000, -24))}
    for rate in (44100, 48000, 96000, 192000, 352800):
        for load in (0, 1, 2):
            x = np.zeros(2 * rate)
            x[1000] = 1.0
            a, late, _ = run(x, rate, load=load, body=0)
            b, _, _ = run(0 * x + 1e-300, rate, load=load, body=0)          # the same noise without the click
            h = np.fft.rfft((a - b)[:rate, 0])
            db = 20 * np.log10(np.abs(h) + 1e-30)
            db -= db[1000]
            top = 20000 if rate > 44100 else 19990
            column = ac[:, (1, 2, 4)[load]]
            want = np.interp(np.log10(np.arange(20, top)), np.log10(ac[:, 0]), column) - np.interp(3.0, np.log10(ac[:, 0]), column)
            check(f"{rate} Hz load={load}: worst deviation from the circuit, 20 Hz - 20 kHz", np.abs(db[20:top] - want).max(), 0, 0.03)
            if load == 0:
                for f, y in lab.get(rate, ()):
                    check(f"{rate} Hz, response at {f} Hz (Hi-Fi News {y})", db[f], y - 0.02 - 0.05 * abs(y), y + 0.02 + 0.05 * abs(y))
            if rate in (44100, 352800):
                print("     " + "  ".join(f"{f} Hz {db[f]:+.2f}" for f in (20, 50, 100, 200, 500, 5000, 10000, 15000, top)))


def lcd5():
    lines = subprocess.run([RENDER, "ac"], capture_output=True, text=True).stdout.splitlines()
    pin = [float(v) for v in lines[0][1:].split()]
    ac = np.array([[float(v) for v in l.split()] for l in lines[1:]])
    audible = (ac[:, 0] >= 20) & (ac[:, 0] <= 20000)
    check("headphone amplifier into the LCD-5, level lost at 1 kHz", pin[2] - pin[0], -0.3, -0.1)
    check("LCD-5 load, change of response against a line input, 20 Hz - 20 kHz", np.abs(ac[audible, 3] - ac[audible, 1]).max(), 0, 0.05)
    check("300 ohm load, change of response against a line input, 20 Hz - 20 kHz", np.abs(ac[audible, 2] - ac[audible, 1]).max(), 0, 0.05)
    print("     load and sound: " + "  ".join(f"{f} Hz {np.interp(np.log(f), np.log(ac[:, 0]), ac[:, 4]):+.1f}"
                                              for f in (20, 50, 100, 200, 500, 1000, 1300, 2000, 3000, 5000, 7500, 10000, 20000)))
    rng = np.random.default_rng(1)
    n = 48000 * 12
    p = np.fft.rfft(rng.standard_normal(n))
    p[1:] /= np.sqrt(np.arange(1, len(p)))
    p[:240] = 0
    x = np.fft.irfft(p, n)
    x *= 0.1 / x.std()
    f = np.maximum(np.fft.rfftfreq(n // 2, 1 / 48000), 1e-3)
    a, b = 1j * f / 1681.97, 1j * f / 38.135
    k = (1.58486 * a**2 + 1.25872 / 0.70718 * a + 1) / (a**2 + a / 0.70718 + 1) * b**2 / (b**2 + b / 0.50033 + 1)
    loud = [10 * np.log10((np.abs(np.fft.rfft(run(x, 48000, load=l, body=0)[0][-(n // 2):, 0]) * k) ** 2).sum()) for l in (0, 2)]
    check("LCD-5, K-weighted loudness of pink noise against Line", loud[1] - loud[0], -0.2, 0.2)


def ringing():
    for rate in (44100, 48000, 96000, 352800):
        runs = {}
        for m in (0, 1):
            x = np.zeros(rate // 2)
            x[4000] = 0.5
            y, late, _ = run(x, rate, min=m, load=0, body=0)
            z, _, _ = run(0 * x + 1e-300, rate, min=m, load=0, body=0)
            e = (y - z)[:, 0] ** 2
            peak = int(np.argmax(e))
            runs[m] = 10 * np.log10(e[:peak - 3].sum() / e.sum())
        check(f"{rate} Hz: ringing before the peak, linear {runs[0]:.1f}, minimum", runs[1], -200, runs[0] - 10)


def timing():
    for rate in (44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000):
        t = np.arange(rate * 2) / rate
        x = 0.5 * np.sin(2 * np.pi * 1000 * t)
        text = []
        for m in (0, 1):
            y, late, cpu = run(x, rate, min=m, load=0, body=0)
            n = np.arange(rate, 2 * rate)
            p = np.angle(np.sum(y[n, 0] * np.exp(-2j * np.pi * 1000 * t[n - late])) / np.sum(x[n - late] * np.exp(-2j * np.pi * 1000 * t[n - late])))
            text.append(f"{-p / 2 / np.pi / 1000 * 1e6:+.2f} us")
        check(f"{rate} Hz: latency {late}, 1 kHz arrives {text[0]} (linear) {text[1]} (minimum), CPU of one core", cpu * 100, 0, 60, "%")


def precision():
    x = tone(48000, 1000, -180)
    a, late, _ = run(x, 48000, load=0, body=0)
    b, _, _ = run(0 * x + 1e-300, 48000, load=0, body=0)
    sp = spectrum((a - b)[:, 0], 48000)
    check("a tone at -180 dBFS comes out at", level(sp, 1000), -180.01, -179.99)
    y, _, _ = run(np.zeros(48000 * 3), 48000)
    check("digital black after the mute", float(np.abs(y[-20000:]).max()), 0, 0, "")
    x = tone(48000, 1000, 0)
    p, _, _ = run(x, 48000, body=0.35)
    q, _, _ = run(np.column_stack([x, 0 * x]), 48000, body=0.35)
    check("left and right are identical for mono (level of the difference)", 20 * np.log10(np.abs(spectrum(p[:, 0] - p[:, 1], 48000)[900:1100]).max()), -300, -140)


def alias():
    for f in (9000, 15000, 19000):
        y, _, _ = run(tone(44100, f, 0), 44100, body=1.0)
        sp = spectrum(y[:, 0], 44100)
        harmonics = [f * k for k in range(1, 12) if f * k < 22040]
        folded = max(level(sp, v) for v in {abs((f * k + 22050) % 44100 - 22050) for k in range(2, 12)} if v not in harmonics and v > 20)
        check(f"44.1 kHz, {f} Hz at Body 100 %: strongest alias", folded, -300, -120)


JOBS = {j.__name__: j for j in (published, body, response, lcd5, ringing, precision, alias, timing)}

if __name__ == "__main__":
    if len(sys.argv) > 2:                          # one named job
        JOBS[sys.argv[2]]()
        sys.exit(failures != 0)
    # Independent jobs side by side; timing runs alone afterwards, because it measures speed
    names = list(JOBS)[:-1]
    running = [(n, subprocess.Popen([sys.executable, __file__, RENDER, n], stdout=subprocess.PIPE, text=True)) for n in names]
    results = [(n, p.communicate()[0], p.returncode) for n, p in running]
    p = subprocess.run([sys.executable, __file__, RENDER, "timing"], capture_output=True, text=True)
    results.append(("timing", p.stdout, p.returncode))
    for name, text, code in results:
        print(f"-- {name}\n{text}", end="")
    bad = [n for n, _, code in results if code]
    print("all within limits" if not bad else "FAILED: " + ", ".join(bad))
    sys.exit(bool(bad))
