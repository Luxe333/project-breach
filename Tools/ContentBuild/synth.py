"""Tiny offline synthesiser. No dependencies, deterministic for a given seed.

Signals are plain lists of floats at RATE samples per second.
"""
import math
import os
import random
import struct
import wave

RATE = 44100
TAU = 2.0 * math.pi


def noise(seconds, rng):
    r = rng.random
    return [r() * 2.0 - 1.0 for _ in range(int(seconds * RATE))]


def tone(seconds, start, end=None, curve=1.0, shape='sine', phase=0.0):
    """Oscillator with an exponential pitch glide. curve > 1 moves most of the glide to the start."""
    count = int(seconds * RATE)
    end = end or start
    ratio = end / start
    out, angle = [0.0] * count, phase
    for i in range(count):
        t = i / count
        angle += TAU * start * ratio ** (1.0 - (1.0 - t) ** curve) / RATE
        if shape == 'sine':
            out[i] = math.sin(angle)
        elif shape == 'triangle':
            out[i] = 2.0 / math.pi * math.asin(math.sin(angle))
        elif shape == 'saw':
            out[i] = ((angle / TAU) % 1.0) * 2.0 - 1.0
        else:
            out[i] = 1.0 if math.sin(angle) >= 0 else -1.0
    return out


def decay(signal, time, attack=0.0005):
    """Percussive envelope. `time` is the -60 dB point."""
    rate = -6.9078 / (time * RATE)
    ramp = max(1, int(attack * RATE))
    return [v * math.exp(rate * i) * (i / ramp if i < ramp else 1.0) for i, v in enumerate(signal)]


def adsr(signal, attack, release):
    count, a, r = len(signal), max(1, int(attack * RATE)), max(1, int(release * RATE))
    return [v * min(1.0, i / a, (count - i) / r) for i, v in enumerate(signal)]


def biquad(signal, kind, freq, q=0.707, gain=1.0):
    """RBJ low-pass, high-pass or band-pass."""
    w = TAU * min(freq, RATE * 0.45) / RATE
    alpha, cosine = math.sin(w) / (2.0 * q), math.cos(w)
    if kind == 'low':
        b0 = b2 = (1.0 - cosine) / 2.0
        b1 = 1.0 - cosine
    elif kind == 'high':
        b0 = b2 = (1.0 + cosine) / 2.0
        b1 = -(1.0 + cosine)
    else:
        b0, b1, b2 = alpha, 0.0, -alpha
    a0 = 1.0 + alpha
    b0, b1, b2, a1, a2 = b0 / a0 * gain, b1 / a0 * gain, b2 / a0 * gain, -2.0 * cosine / a0, (1.0 - alpha) / a0
    out, x1, x2, y1, y2 = [0.0] * len(signal), 0.0, 0.0, 0.0, 0.0
    for i, x in enumerate(signal):
        y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, x, y1, y
        out[i] = y
    return out


def sweep_low(signal, start, end, time):
    """One-pole low-pass whose cutoff falls from start to end: the 'crack to boom' of a shot."""
    out, state = [0.0] * len(signal), 0.0
    for i, x in enumerate(signal):
        cutoff = end + (start - end) * math.exp(-4.0 * i / (time * RATE))
        state += (x - state) * (1.0 - math.exp(-TAU * cutoff / RATE))
        out[i] = state
    return out


def mix(*layers):
    """Each layer: signal, (signal, gain) or (signal, gain, delay in seconds)."""
    parsed = []
    for layer in layers:
        signal, gain, delay = (layer + (1.0, 0.0)[len(layer) - 1:]) if isinstance(layer, tuple) else (layer, 1.0, 0.0)
        parsed.append((signal, gain, int(delay * RATE)))
    out = [0.0] * max(len(signal) + offset for signal, _, offset in parsed)
    for signal, gain, offset in parsed:
        for i, v in enumerate(signal, offset):
            out[i] += v * gain
    return out


def drive(signal, amount):
    norm = math.tanh(amount)
    return [math.tanh(v * amount) / norm for v in signal]


def echoes(signal, taps, damping=2600.0):
    """Discrete early reflections; every tap is duller than the last."""
    layers, current = [(signal, 1.0, 0.0)], signal
    for delay, gain in taps:
        current = biquad(current, 'low', damping)
        layers.append((current, gain, delay))
    return mix(*layers)


def ring(partials, seconds, rng, spread=0.004):
    """Struck metal: inharmonic partials (freq, gain, decay)."""
    return mix(*[(decay(tone(seconds, f * (1 + rng.uniform(-spread, spread)), phase=rng.random() * TAU), d, 0.0003), g) for f, g, d in partials])


def normalize(signal, peak=0.9):
    top = max(max(signal), -min(signal), 1e-9)
    return [v * peak / top for v in signal]


def fade_out(signal, seconds=0.02):
    count = min(len(signal), int(seconds * RATE))
    for i in range(count):
        signal[-1 - i] *= i / count
    return signal


def loopable(signal, overlap):
    """Cross-fades the end into the start. The result is `overlap` seconds shorter."""
    n = int(overlap * RATE)
    body, tail = signal[:-n], signal[-n:]
    for i in range(n):
        a = i / n
        body[i] = body[i] * math.sqrt(a) + tail[i] * math.sqrt(1.0 - a)
    return body


def save_wav(path, signal, peak=0.9, loop=False):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = normalize(signal, peak)
    if not loop:
        fade_out(data)
    with wave.open(path, 'wb') as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(struct.pack('<%dh' % len(data), *[int(max(-1.0, min(1.0, v)) * 32767) for v in data]))


def seeded(name):
    return random.Random('tac:' + name)
