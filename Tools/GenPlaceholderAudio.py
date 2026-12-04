"""Generate Tidebound's placeholder ship sounds (Phase 1, T10 + T12 cannon) with the Python standard library only.

    python Tools/GenPlaceholderAudio.py [output_dir]

Default output: Content/Tidebound/Audio. The editor auto-imports .wav files dropped there
(Editor Preferences > Loading & Saving > Auto Reimport); replace a .wav with a real recording
of the same name and the asset reimports. Mark the loops as Looping on their Sound Wave assets.
"""
import math
import os
import random
import struct
import sys
import wave

RATE = 44100


def write_wav(path, samples):
    peak = max(1e-9, max(abs(s) for s in samples))
    scale = 0.89 / peak  # about -1 dBFS
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * scale)) * 32767)) for s in samples))
    print("wrote", path, "%.2f s" % (len(samples) / RATE))


def lowpass(samples, cutoff_hz):
    a = 1.0 - math.exp(-2.0 * math.pi * cutoff_hz / RATE)
    out, y = [], 0.0
    for x in samples:
        y += a * (x - y)
        out.append(y)
    return out


def highpass(samples, cutoff_hz):
    low = lowpass(samples, cutoff_hz)
    return [x - l for x, l in zip(samples, low)]


def resonator(samples, freq_hz, q):
    """Two-pole band-pass (RBJ cookbook, constant 0 dB peak gain)."""
    w0 = 2.0 * math.pi * freq_hz / RATE
    alpha = math.sin(w0) / (2.0 * q)
    b0, b2 = alpha, -alpha
    a0, a1, a2 = 1.0 + alpha, -2.0 * math.cos(w0), 1.0 - alpha
    x1 = x2 = y1 = y2 = 0.0
    out = []
    for x in samples:
        y = (b0 * x + b2 * x2 - a1 * y1 - a2 * y2) / a0
        x2, x1, y2, y1 = x1, x, y1, y
        out.append(y)
    return out


def make_loop(samples, fade_s):
    """Crossfade the tail into the head so the sound loops without a click."""
    n = int(fade_s * RATE)
    body = samples[: len(samples) - n]
    tail = samples[len(samples) - n:]
    for i in range(n):
        t = i / n
        body[i] = body[i] * math.sqrt(t) + tail[i] * math.sqrt(1.0 - t)
    return body


def wind_loop(seconds=8.0):
    rng = random.Random(7)
    n = int((seconds + 1.0) * RATE)
    noise = [rng.uniform(-1, 1) for _ in range(n)]
    rush = lowpass(highpass(noise, 120), 900)    # broad rush
    whistle = resonator(noise, 520, 6.0)          # faint tonal edge
    out = []
    for i in range(n):
        t = i / RATE
        gust = 0.65 + 0.25 * math.sin(2 * math.pi * t / 4.5) + 0.1 * math.sin(2 * math.pi * t / 1.7 + 1.3)
        out.append(gust * (rush[i] + 0.25 * whistle[i]))
    return make_loop(out, 1.0)


def hull_creak(seconds=1.1):
    rng = random.Random(11)
    n = int(seconds * RATE)
    excite = [0.0] * n
    # Stick-slip: a train of small impulses whose rate glides up and back down.
    t = 0.05
    while t < seconds - 0.1:
        phase = (t - 0.05) / (seconds - 0.15)
        rate = 35 + 140 * math.sin(math.pi * phase) ** 1.5
        i = int(t * RATE)
        excite[i] += rng.uniform(0.6, 1.0)
        t += 1.0 / rate * rng.uniform(0.85, 1.15)
    body = [a + b + c for a, b, c in zip(resonator(excite, 340, 9), resonator(excite, 610, 12), resonator(excite, 1150, 14))]
    out = []
    for i, s in enumerate(body):
        x = i / n
        env = min(1.0, x / 0.05) * (1.0 - x) ** 0.6
        out.append(s * env)
    return lowpass(out, 3000)


def sail_flap_loop(seconds=3.0):
    rng = random.Random(3)
    n = int((seconds + 0.5) * RATE)
    noise = [rng.uniform(-1, 1) for _ in range(n)]
    canvas = lowpass(highpass(noise, 80), 1800)
    env = [0.0] * n
    t = 0.0
    while t < seconds + 0.5:
        start = int(t * RATE)
        length = int(rng.uniform(0.06, 0.12) * RATE)
        amp = rng.uniform(0.5, 1.0)
        for k in range(length):
            if start + k < n:
                env[start + k] = max(env[start + k], amp * math.exp(-k / (0.025 * RATE)))
        t += 1.0 / rng.uniform(5.0, 8.0)
    return make_loop([c * e for c, e in zip(canvas, env)], 0.4)


def cannon_boom(seconds=2.6):
    rng = random.Random(23)
    n = int(seconds * RATE)
    noise = [rng.uniform(-1, 1) for _ in range(n)]
    crack = highpass(noise, 900)                 # sharp report
    body = lowpass(noise, 260)                   # muffled roar
    out = []
    for i in range(n):
        t = i / RATE
        thump = math.sin(2 * math.pi * (55 - 20 * min(1.0, t / 0.4)) * t) * math.exp(-t / 0.18)
        out.append(1.4 * thump
                   + 0.9 * crack[i] * math.exp(-t / 0.025)
                   + 2.5 * body[i] * math.exp(-t / 0.6) * min(1.0, t / 0.01))
    return lowpass(out, 5000)


def hit_crunch(seconds=0.9):
    """Splintering wood: a hard thud, then a burst of cracks ringing in plank-like resonances."""
    rng = random.Random(31)
    n = int(seconds * RATE)
    excite = [0.0] * n
    t = 0.0
    while t < 0.35:
        i = int(t * RATE)
        excite[i] += rng.uniform(0.4, 1.0) * math.exp(-t / 0.12)
        t += rng.uniform(0.002, 0.018)
    cracks = [a + b + c for a, b, c in zip(resonator(excite, 420, 7), resonator(excite, 900, 9), resonator(excite, 2100, 6))]
    noise = [rng.uniform(-1, 1) for _ in range(n)]
    grit = highpass(noise, 1500)
    out = []
    for i in range(n):
        t = i / RATE
        thud = math.sin(2 * math.pi * (90 - 40 * min(1.0, t / 0.15)) * t) * math.exp(-t / 0.07)
        out.append(1.2 * thud + 2.0 * cracks[i] + 0.35 * grit[i] * math.exp(-t / 0.05))
    return lowpass(out, 6000)


def splash(seconds=1.6):
    """Round shot into the sea: a short plop, then a falling hiss of spray."""
    rng = random.Random(41)
    n = int(seconds * RATE)
    noise = [rng.uniform(-1, 1) for _ in range(n)]
    hiss = lowpass(highpass(noise, 700), 5000)
    body = lowpass(noise, 400)
    out = []
    for i in range(n):
        t = i / RATE
        plop = math.sin(2 * math.pi * (180 + 300 * t) * t) * math.exp(-t / 0.05)
        rain = hiss[i] * min(1.0, t / 0.08) * math.exp(-t / 0.45)
        out.append(0.9 * plop + 1.6 * body[i] * math.exp(-t / 0.12) + 0.8 * rain)
    return out


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "Content", "Tidebound", "Audio")
    os.makedirs(out_dir, exist_ok=True)
    write_wav(os.path.join(out_dir, "S_WindLoop.wav"), wind_loop())
    write_wav(os.path.join(out_dir, "S_HullCreak.wav"), hull_creak())
    write_wav(os.path.join(out_dir, "S_SailFlapLoop.wav"), sail_flap_loop())
    write_wav(os.path.join(out_dir, "S_CannonBoom.wav"), cannon_boom())
    write_wav(os.path.join(out_dir, "S_HitCrunch.wav"), hit_crunch())
    write_wav(os.path.join(out_dir, "S_Splash.wav"), splash())


if __name__ == "__main__":
    main()
