#!/usr/bin/env python3
"""mksounds.py - Apex97's sounds, made from nothing but sine waves, so every one is Apex97's own.

  APEX97.SND   the start-up sound, the shut-down sound, the ding and the error, 8-bit 11025 Hz mono

The format: "A97SND1", 0, the rate (WORD), the count (WORD), then each sound's offset and length (two
DWORDs), then the sounds, unsigned 8-bit. sound.c plays them on a Sound Blaster.
"""
import os
import struct
import sys

import numpy as np

RATE = 11025


def t_(sec):
    return np.arange(int(sec * RATE)) / RATE


def note(n):
    """a MIDI note number to Hz"""
    return 440.0 * 2 ** ((n - 69) / 12)


def env(n, attack, release, total):
    """attack and release in seconds, over n samples"""
    e = np.ones(n)
    a, r = int(attack * RATE), int(release * RATE)
    if a: e[:a] = np.linspace(0, 1, a) ** 2
    if r: e[n - r:] *= np.linspace(1, 0, r) ** 1.5
    return e


def pad(freq, sec, attack, release, detune=0.004):
    """a warm, slowly breathing pad voice: three detuned sines and a soft octave"""
    t = t_(sec)
    v = sum(np.sin(2 * np.pi * freq * (1 + d) * t + p) for d, p in ((-detune, 0), (0, 1.3), (detune, 2.1)))
    v = v + 0.25 * np.sin(2 * np.pi * freq * 2 * t) + 0.12 * np.sin(2 * np.pi * freq * 3 * t + 0.5)
    v *= 1 + 0.08 * np.sin(2 * np.pi * 0.7 * t)          # a gentle swell
    return v * env(len(t), attack, release, sec)


def bell(freq, sec, decay=1.2):
    """a glassy bell: inharmonic partials dying away"""
    t = t_(sec)
    v = np.zeros_like(t)
    for ratio, amp, dk in ((1, 1, 1), (2.76, 0.45, 1.8), (5.4, 0.25, 3), (8.93, 0.12, 4.5)):
        if freq * ratio < RATE / 2.2:
            v += amp * np.sin(2 * np.pi * freq * ratio * t) * np.exp(-t * dk / decay)
    a = int(0.004 * RATE)
    v[:a] *= np.linspace(0, 1, a)
    return v


def place(buf, snd, at):
    i = int(at * RATE)
    n = min(len(snd), len(buf) - i)
    buf[i:i + n] += snd[:n]


def echo(x, delay=0.19, fb=0.35, times=4):
    y = x.copy()
    d = int(delay * RATE)
    for k in range(1, times + 1):
        y[d * k:] += x[:len(x) - d * k] * (fb ** k)
    return y


def lowpass(x, a=0.45):
    y = np.empty_like(x)
    s = 0.0
    for i, v in enumerate(x):
        s += a * (v - s)
        y[i] = s
    return y


def finish(x, peak=0.9):
    x = x / np.max(np.abs(x)) * peak
    rnd = np.random.default_rng(97)
    x = x * 127 + 128 + (rnd.random(len(x)) - rnd.random(len(x)))       # a little dither for 8 bits
    return np.clip(np.round(x), 0, 255).astype(np.uint8).tobytes()


def start_sound():
    """about 4.5 seconds: a pad opening up (F major with a ninth), a rising run of bells, a last high chime"""
    total = 4.6
    buf = np.zeros(int(total * RATE))
    for n, at, amp in ((41, 0.0, 0.55), (48, 0.05, 0.4), (57, 0.25, 0.32), (64, 0.45, 0.25), (67, 0.6, 0.2)):
        place(buf, pad(note(n), total - at, 0.9, 1.8) * amp, at)
    run = [(72, 0.35), (76, 0.55), (79, 0.75), (84, 0.95), (88, 1.3)]
    for n, at in run:
        place(buf, bell(note(n), 2.4) * 0.5, at)
    place(buf, bell(note(91), 3.0, 1.8) * 0.45, 1.75)
    place(buf, bell(note(84), 2.8, 1.6) * 0.3, 1.78)
    buf = echo(buf)
    buf = lowpass(buf, 0.6)
    buf *= env(len(buf), 0.0, 1.2, total)
    return finish(buf)


def exit_sound():
    """about 2.6 seconds: a chord sinking away, bells falling"""
    total = 2.7
    buf = np.zeros(int(total * RATE))
    for n, amp in ((45, 0.5), (52, 0.35), (60, 0.3), (64, 0.22)):
        place(buf, pad(note(n), total, 0.2, 1.6) * amp, 0)
    for n, at in ((84, 0.05), (79, 0.3), (76, 0.55), (72, 0.8)):
        place(buf, bell(note(n), 1.8) * 0.45, at)
    buf = echo(buf, 0.17, 0.3, 3)
    buf = lowpass(buf, 0.6)
    buf *= env(len(buf), 0.0, 1.0, total)
    return finish(buf)


def ding_sound():
    buf = np.zeros(int(0.7 * RATE))
    place(buf, bell(note(88), 0.7, 0.6), 0)
    place(buf, bell(note(81), 0.6, 0.5) * 0.7, 0.09)
    return finish(buf, 0.75)


def error_sound():
    buf = np.zeros(int(0.55 * RATE))
    t = t_(0.18)
    for at, f in ((0, 196), (0.2, 147)):
        tone = (np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * f * 2 * t) + 0.3 * np.sin(2 * np.pi * f * 3 * t))
        place(buf, tone * np.exp(-t * 9) * env(len(t), 0.003, 0.03, 0.18), at)
    return finish(lowpass(buf, 0.5), 0.8)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else '.'
    sounds = [start_sound(), exit_sound(), ding_sound(), error_sound()]      # SND_START, SND_EXIT, SND_DING, SND_ERROR
    head = b'A97SND1\0' + struct.pack('<HH', RATE, len(sounds))
    off = len(head) + 8 * len(sounds)
    table = b''
    for s in sounds:
        assert len(s) <= 60000
        table += struct.pack('<II', off, len(s))
        off += len(s)
    with open(os.path.join(out, 'APEX97.SND'), 'wb') as f:
        f.write(head + table + b''.join(sounds))
    if '--wav' in sys.argv:            # to listen to them on the build machine
        import wave
        for name, s in zip(('start', 'exit', 'ding', 'error'), sounds):
            w = wave.open(os.path.join(out, name + '.wav'), 'wb')
            w.setnchannels(1); w.setsampwidth(1); w.setframerate(RATE); w.writeframes(s); w.close()


if __name__ == '__main__':
    main()
