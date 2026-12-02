"""The mortar car's shot (wav\\mortar_gun.wav), made from nothing but numbers.

    python make_shot_sound.py <the mod's folder>\\wav\\mortar_gun.wav

The sound is the mod's own, as its picture is: a deep thump of the charge, a short crack, and a wet squelch
of the living barrel pushing the shell out, then a ring of the armour. 22050 Hz, 16 bit, mono - the format
of the game's own sounds. Needs numpy.
"""
import sys
import wave

import numpy as np

RATE = 22050


def envelope(t, attack, decay):
    return np.clip(t / attack, 0, 1) * np.exp(-t / decay)


def lowpass(x, cutoff):
    a = np.exp(-2 * np.pi * cutoff / RATE)
    y = np.empty_like(x)
    acc = 0.0
    for i, v in enumerate(x):
        acc = (1 - a) * v + a * acc
        y[i] = acc
    return y


def bandpass(x, low, high):
    return lowpass(x, high) - lowpass(x, low)


def main(path):
    rng = np.random.default_rng(1301)
    t = np.arange(int(RATE * 1.1)) / RATE
    # the thump: a sine falling from 95 to 38 Hz
    freq = 38 + 57 * np.exp(-t / 0.08)
    thump = np.sin(2 * np.pi * np.cumsum(freq) / RATE) * envelope(t, 0.004, 0.22)
    # the crack: noise, bright and short
    crack = bandpass(rng.standard_normal(t.size), 600, 4000) * envelope(t, 0.001, 0.025)
    # the squelch: noise through a band that wobbles up and down, a little later
    s = np.clip(t - 0.05, 0, None)
    squelch = np.zeros_like(t)
    noise = rng.standard_normal(t.size)
    for low, high, gain in ((180, 420, 1.0), (420, 900, 0.6)):
        band = bandpass(noise, low, high)
        squelch += gain * band * (1 + 0.6 * np.sin(2 * np.pi * 9 * s))
    squelch *= envelope(s, 0.03, 0.16) * (t > 0.05)
    # the ring of the armour: two plates
    ring = (np.sin(2 * np.pi * 310 * t) + 0.6 * np.sin(2 * np.pi * 517 * t)) * envelope(t, 0.002, 0.18)
    sound = 1.0 * thump + 0.55 * crack + 0.9 * squelch + 0.12 * ring
    sound *= 0.85 / np.max(np.abs(sound))
    fade = np.minimum(1, (t[-1] - t) / 0.05)
    data = (sound * fade * 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


if __name__ == "__main__":
    main(sys.argv[1])
