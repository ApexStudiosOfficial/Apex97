#!/usr/bin/env python3
"""mksounds.py - Apex97's sounds, made from nothing but sine waves (and a little noise), so every one is
Apex97's own.

  APEX97.SND   the ten event sounds (start-up, shut-down, Critical Stop, Exclamation, Default Beep, Error,
               Notify, Asterisk, Question, Empty Garbage Bin), 8-bit 11025 Hz mono
  *.WAV        the same as .WAV files, and three longer pieces (THEME, CHIMES, DAYBREAK), for MEDIA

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


def critical_sound():
    """Critical Stop: a hard, low chord stab (a tritone) with a metallic edge, falling away"""
    buf = np.zeros(int(0.8 * RATE))
    t = t_(0.75)
    for f, amp in ((110, 1.0), (155.6, 0.8), (220, 0.5)):
        tone = sum(np.sin(2 * np.pi * f * h * t) / h for h in (1, 2, 3, 5))
        place(buf, tone * amp * np.exp(-t * 5) * env(len(t), 0.002, 0.1, 0.75), 0)
    place(buf, bell(note(57), 0.7, 0.5) * 0.6, 0.0)
    place(buf, bell(note(51), 0.6, 0.4) * 0.6, 0.12)
    return finish(lowpass(buf, 0.55), 0.9)


def exclamation_sound():
    """Exclamation: two bright chimes up a fourth, 'ta-da'"""
    buf = np.zeros(int(0.9 * RATE))
    place(buf, bell(note(81), 0.5, 0.5), 0)
    place(buf, bell(note(86), 0.8, 0.8) * 1.1, 0.11)
    place(buf, pad(note(62), 0.6, 0.01, 0.4) * 0.25, 0.1)
    return finish(echo(buf, 0.11, 0.25, 2), 0.85)


def notify_sound():
    """Notify: three soft marimba notes going up"""
    buf = np.zeros(int(0.9 * RATE))
    for k, n in enumerate((79, 83, 86)):
        t = t_(0.45)
        tone = (np.sin(2 * np.pi * note(n) * t) + 0.25 * np.sin(2 * np.pi * note(n) * 4 * t) * np.exp(-t * 30)) * np.exp(-t * 9)
        a = int(0.004 * RATE); tone[:a] *= np.linspace(0, 1, a)
        place(buf, tone * 0.8, k * 0.1)
    return finish(echo(buf, 0.13, 0.2, 2), 0.8)


def asterisk_sound():
    """Asterisk: one glassy high chime with a shimmer above it"""
    buf = np.zeros(int(1.0 * RATE))
    place(buf, bell(note(91), 1.0, 1.0), 0)
    place(buf, bell(note(98), 0.8, 0.7) * 0.35, 0.03)
    return finish(echo(buf, 0.15, 0.3, 3), 0.8)


def question_sound():
    """Question: a plucked note, then one a minor third up, left hanging"""
    buf = np.zeros(int(0.8 * RATE))
    for k, n in enumerate((72, 75)):
        t = t_(0.5)
        tone = sum(np.sin(2 * np.pi * note(n) * h * t) * (0.6 ** (h - 1)) for h in (1, 2, 3)) * np.exp(-t * (7 - k * 3))
        a = int(0.003 * RATE); tone[:a] *= np.linspace(0, 1, a)
        place(buf, tone, k * 0.16)
    return finish(lowpass(buf, 0.6), 0.8)


def emptybin_sound():
    """Empty Garbage Bin: paper crumpled and tipped out - bursts of shaped noise, then a soft thud"""
    rnd = np.random.default_rng(1997)
    buf = np.zeros(int(0.9 * RATE))
    for k in range(9):                          # crackles
        at = 0.02 + k * 0.055 + rnd.random() * 0.02
        n = int(0.035 * RATE)
        burst = rnd.standard_normal(n) * np.exp(-np.linspace(0, 6, n)) * (0.6 + rnd.random() * 0.6)
        place(buf, burst, at)
    whoosh = rnd.standard_normal(int(0.4 * RATE)) * env(int(0.4 * RATE), 0.15, 0.2, 0.4) * 0.5
    place(buf, lowpass(whoosh, 0.25), 0.3)
    t = t_(0.2)
    place(buf, np.sin(2 * np.pi * 70 * t) * np.exp(-t * 18) * 1.2, 0.62)     # the thud
    return finish(lowpass(buf, 0.7), 0.85)


# a few longer pieces for Media Player to try (C:\APEX97\MEDIA), all made here
def piece(notes, beat, total, voice='bell'):
    buf = np.zeros(int(total * RATE))
    for at, n, length in notes:
        if voice == 'bell': place(buf, bell(note(n), length * beat + 0.6, 0.9) * 0.6, at * beat)
        else: place(buf, pad(note(n), length * beat + 0.3, 0.05, 0.3) * 0.35, at * beat)
    return buf


def media_pieces():
    """Apex97 Theme (the start-up sound's chords, longer), Chimes and Daybreak: original, made from sine waves"""
    out = {}
    # Apex97 Theme: a slow chord progression with a melody of bells over it
    beat = 0.42
    chords = [(41, 48, 57, 64), (46, 53, 58, 65), (43, 50, 58, 65), (45, 52, 60, 67)]
    buf = np.zeros(int(16 * beat * 2 + 2) * RATE // 1)
    for k, ch in enumerate(chords * 2):
        for n in ch: place(buf, pad(note(n), 4 * beat + 0.4, 0.3, 0.6) * 0.18, k * 4 * beat)
    mel = [(0, 72, 2), (2, 76, 2), (4, 77, 3), (7, 76, 1), (8, 74, 2), (10, 72, 2), (12, 76, 4),
           (16, 77, 2), (18, 79, 2), (20, 81, 3), (23, 79, 1), (24, 77, 2), (26, 76, 2), (28, 72, 4)]
    for at, n, l in mel: place(buf, bell(note(n), l * beat + 0.8, 1.0) * 0.55, at * beat)
    out['THEME.WAV'] = finish(echo(lowpass(buf, 0.6), 0.21, 0.3, 3), 0.9)
    # Chimes: wind chimes, random notes of a pentatonic scale
    rnd = np.random.default_rng(5)
    scale = [72, 74, 76, 79, 81, 84, 86, 88]
    buf = np.zeros(int(9 * RATE))
    for k in range(34):
        place(buf, bell(note(int(rnd.choice(scale))), 1.6, 1.4) * (0.3 + rnd.random() * 0.4), k * 0.22 + rnd.random() * 0.12)
    out['CHIMES.WAV'] = finish(echo(buf, 0.17, 0.3, 3), 0.85)
    # Daybreak: a pad swelling up through four chords
    buf = np.zeros(int(10 * RATE))
    for k, ch in enumerate([(48, 55, 64, 71), (45, 52, 60, 67), (41, 48, 57, 64), (43, 50, 59, 67)]):
        for n in ch: place(buf, pad(note(n), 3.0, 1.0, 1.2) * 0.25, k * 2.4)
    out['DAYBREAK.WAV'] = finish(lowpass(buf, 0.5), 0.85)
    return out


def write_wav(path, data):
    import wave
    w = wave.open(path, 'wb')
    w.setnchannels(1); w.setsampwidth(1); w.setframerate(RATE); w.writeframes(data); w.close()


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else '.'
    # in the order of the events (a97.h's SND_...)
    events = [('START', start_sound()), ('EXIT', exit_sound()), ('CRITICAL', critical_sound()), ('EXCLAIM', exclamation_sound()),
              ('DEFAULT', ding_sound()), ('ERROR', error_sound()), ('NOTIFY', notify_sound()), ('ASTERISK', asterisk_sound()),
              ('QUESTION', question_sound()), ('EMPTYBIN', emptybin_sound())]
    sounds = [s for _, s in events]
    head = b'A97SND1\0' + struct.pack('<HH', RATE, len(sounds))
    off = len(head) + 8 * len(sounds)
    table = b''
    for s in sounds:
        assert len(s) <= 60000
        table += struct.pack('<II', off, len(s))
        off += len(s)
    with open(os.path.join(out, 'APEX97.SND'), 'wb') as f:
        f.write(head + table + b''.join(sounds))
    # the same sounds as .WAV files, and the longer pieces, for C:\APEX97\MEDIA
    for name, s in events: write_wav(os.path.join(out, name + '.WAV'), s)
    for name, s in media_pieces().items(): write_wav(os.path.join(out, name), s)


if __name__ == '__main__':
    main()
