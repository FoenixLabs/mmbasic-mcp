#!/usr/bin/env python3
"""Generate Atari Tetris-inspired Russian folk ProTracker .MOD files with embedded SFX.

Produces three 4-channel ProTracker (M.K.) modules in the parent directory:
  - BRADINSK.MOD  (Bradinsky - iconic Atari Arcade Tetris main theme)
  - KALINKA.MOD   (Kalinka   - traditional Russian folk dance)
  - TROIKA.MOD    (Troika    - traditional Russian sleigh dance)

All three modules include identical embedded one-shot SFX in instruments 10..16
for concurrent playback via MMBasic's PLAY MODSAMPLE command.
"""

import math
from pathlib import Path
import struct

OUT_DIR = Path(__file__).resolve().parent.parent

# Standard ProTracker period table (finetune 0), C-1 through B-3
PERIODS = {
    "C-1": 856, "C#1": 808, "D-1": 762, "D#1": 720, "E-1": 678, "F-1": 640,
    "F#1": 604, "G-1": 570, "G#1": 538, "A-1": 508, "A#1": 480, "B-1": 453,
    "C-2": 428, "C#2": 404, "D-2": 381, "D#2": 360, "E-2": 339, "F-2": 320,
    "F#2": 302, "G-2": 285, "G#2": 269, "A-2": 254, "A#2": 240, "B-2": 226,
    "C-3": 214, "C#3": 202, "D-3": 190, "D#3": 180, "E-3": 170, "F-3": 160,
    "F#3": 151, "G-3": 143, "G#3": 135, "A-3": 127, "A#3": 120, "B-3": 113,
}

# Note calibration: ProTracker plays period 428 (C-2) at ~8287 Hz (PAL).
# A 32-sample single cycle at 8287 Hz sounds at 259 Hz (~C4).
CYCLE = 32


def clamp8(v: float) -> int:
    i = int(round(v))
    return max(-127, min(127, i))


def make_loop_wave(fn, length=CYCLE):
    """Build a looping 8-bit signed waveform (even length >= 4)."""
    data = bytes((clamp8(fn(i / length)) & 0xFF) for i in range(length))
    return data, 0, length


def make_fm_lead():
    """Bright Atari YM2151-style FM/pulse lead (1 cycle = 32 samples)."""
    return make_loop_wave(lambda t: 92 * math.sin(2 * math.pi * t + 1.15 * math.sin(4 * math.pi * t))
                          + 24 * math.sin(6 * math.pi * t))


def make_square_harm():
    """Warm 25% duty chiptune harmony."""
    return make_loop_wave(lambda t: 88 if t < 0.25 else -58)


def make_balalaika_bass():
    """Punchy FM triangle-saw bass (2 cycles = 64 samples for deeper octave)."""
    return make_loop_wave(lambda t: 98 * math.sin(2 * math.pi * t + 0.7 * math.sin(2 * math.pi * t))
                          + 22 * (1.0 - 2.0 * t), length=64)


def make_kick():
    """One-shot arcade kick drum (1000 samples)."""
    n = 1000
    out = bytearray()
    phase = 0.0
    for i in range(n):
        t = i / n
        freq = 160.0 * ((1.0 - t) ** 2.2) + 42.0
        phase += 2 * math.pi * freq / 8287.0
        env = math.exp(-5.0 * t)
        v = 118 * env * math.sin(phase)
        out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def make_snare():
    """One-shot crisp arcade snare/hat (900 samples)."""
    n = 900
    out = bytearray()
    lfsr = 0xACE1
    for i in range(n):
        t = i / n
        bit = ((lfsr >> 0) ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1
        lfsr = (lfsr >> 1) | (bit << 15)
        noise = 1.0 if (lfsr & 1) else -1.0
        tone = math.sin(2 * math.pi * 220.0 * i / 8287.0)
        env = math.exp(-7.5 * t)
        out.append(clamp8(env * (82 * noise + 38 * tone)) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def make_hihat():
    """Short metallic hi-hat tick (320 samples)."""
    n = 320
    out = bytearray()
    lfsr = 0xBEEF
    for i in range(n):
        t = i / n
        bit = ((lfsr >> 0) ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1
        lfsr = (lfsr >> 1) | (bit << 15)
        noise = 1.0 if (lfsr & 1) else -1.0
        env = math.exp(-10.0 * t)
        out.append(clamp8(65 * env * noise) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


# ---- Embedded SFX samples (played at 16000 Hz via PLAY MODSAMPLE) ----

def sfx_move():
    sr = 16000
    n = 360  # ~22 ms
    out = bytearray()
    for i in range(n):
        t = i / n
        env = math.exp(-9.0 * t)
        v = 95 * env * (1.0 if math.sin(2 * math.pi * 680 * i / sr) >= 0 else -1.0)
        out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def sfx_rotate():
    sr = 16000
    n = 720  # ~45 ms
    out = bytearray()
    phase = 0.0
    for i in range(n):
        t = i / n
        freq = 520.0 + 620.0 * t
        phase += 2 * math.pi * freq / sr
        env = math.exp(-4.5 * t)
        v = 100 * env * (0.7 * (1.0 if math.sin(phase) >= 0 else -1.0) + 0.3 * math.sin(phase * 2))
        out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def sfx_lock():
    sr = 16000
    n = 1100  # ~69 ms
    out = bytearray()
    phase = 0.0
    for i in range(n):
        t = i / n
        freq = 240.0 * ((1.0 - t) ** 1.8) + 65.0
        phase += 2 * math.pi * freq / sr
        env = math.exp(-5.0 * t)
        v = 115 * env * math.sin(phase)
        out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def sfx_line_clear():
    sr = 16000
    notes = [523.25, 659.25, 783.99, 1046.50]
    seg = 800
    out = bytearray()
    for idx, f in enumerate(notes):
        for i in range(seg):
            t = i / seg
            env = math.exp(-2.8 * t)
            v = 105 * env * math.sin(2 * math.pi * f * i / sr + 0.6 * math.sin(4 * math.pi * f * i / sr))
            out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def sfx_tetris():
    sr = 16000
    notes = [523.25, 659.25, 783.99, 1046.50, 1318.51, 1567.98]
    seg = 1100
    out = bytearray()
    for f in notes:
        for i in range(seg):
            t = i / seg
            env = math.exp(-2.0 * t)
            v = 110 * env * (0.65 * math.sin(2 * math.pi * f * i / sr)
                             + 0.35 * (1.0 if math.sin(2 * math.pi * f * 0.5 * i / sr) >= 0 else -1.0))
            out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def sfx_garbage():
    sr = 16000
    n = 2800  # ~175 ms
    out = bytearray()
    phase = 0.0
    for i in range(n):
        t = i / n
        freq = 320.0 - 210.0 * t
        phase += 2 * math.pi * freq / sr
        env = math.exp(-2.5 * t)
        v = 112 * env * (1.0 if math.sin(phase) >= 0 else -1.0)
        out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def sfx_gameover():
    sr = 16000
    notes = [440.0, 415.3, 392.0, 349.23, 329.63]
    seg = 1800
    out = bytearray()
    for f in notes:
        for i in range(seg):
            t = i / seg
            env = math.exp(-2.2 * t)
            v = 105 * env * math.sin(2 * math.pi * f * i / sr + 0.8 * math.sin(2 * math.pi * f * i / sr))
            out.append(clamp8(v) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out), 0, 2


def build_instruments():
    # 31 ProTracker instrument slots (1-based indexing in patterns)
    # 1: FM Lead, 2: Square Harmony, 3: Balalaika Bass, 4: Kick, 5: Snare, 6: Hi-hat
    # 10..16: Embedded SFX for PLAY MODSAMPLE
    insts = {}
    insts[1] = ("FM Lead",          60, *make_fm_lead())
    insts[2] = ("Square Harmony",   42, *make_square_harm())
    insts[3] = ("Balalaika Bass",   56, *make_balalaika_bass())
    insts[4] = ("Arcade Kick",      58, *make_kick())
    insts[5] = ("Arcade Snare",     48, *make_snare())
    insts[6] = ("Arcade HiHat",     34, *make_hihat())
    insts[10] = ("SFX Move",        60, *sfx_move())
    insts[11] = ("SFX Rotate",      60, *sfx_rotate())
    insts[12] = ("SFX Lock",        64, *sfx_lock())
    insts[13] = ("SFX Clear",       64, *sfx_line_clear())
    insts[14] = ("SFX Tetris",      64, *sfx_tetris())
    insts[15] = ("SFX Garbage",     64, *sfx_garbage())
    insts[16] = ("SFX GameOver",    64, *sfx_gameover())
    return insts


def encode_cell(note, inst, eff=0, param=0):
    period = PERIODS[note] if note else 0
    b0 = (inst & 0xF0) | ((period >> 8) & 0x0F)
    b1 = period & 0xFF
    b2 = ((inst & 0x0F) << 4) | (eff & 0x0F)
    b3 = param & 0xFF
    return bytes((b0, b1, b2, b3))


def make_pattern(ch0, ch1, ch2, ch3, speed=None, bpm=None):
    """Build a 64-row, 4-channel pattern from lists of (row, note, inst[, eff, param])."""
    grid = [[(None, 0, 0, 0) for _ in range(4)] for _ in range(64)]
    for ch_idx, events in enumerate((ch0, ch1, ch2, ch3)):
        for ev in events:
            row = ev[0]
            if 0 <= row < 64:
                note = ev[1]
                inst = ev[2]
                eff = ev[3] if len(ev) > 3 else 0
                param = ev[4] if len(ev) > 4 else 0
                grid[row][ch_idx] = (note, inst, eff, param)
    if speed is not None:
        n, i, _, _ = grid[0][3]
        grid[0][3] = (n, i, 0xF, speed)
    if bpm is not None:
        n, i, _, _ = grid[0][2]
        grid[0][2] = (n, i, 0xF, bpm)
    buf = bytearray()
    for row in range(64):
        for ch_idx in range(4):
            buf.extend(encode_cell(*grid[row][ch_idx]))
    return bytes(buf)


def seq_to_events(steps, inst, start_row=0, step_len=2, vol_cut=True):
    """Convert compact (note, len_steps) tuples to pattern events. None = rest."""
    evs = []
    r = start_row
    for item in steps:
        if isinstance(item, tuple):
            note, dur = item
        else:
            note, dur = item, 1
        if note == "-":
            # cut / rest
            evs.append((r, None, 0, 0xC, 0))
        elif note is not None:
            evs.append((r, note, inst))
            if vol_cut and dur * step_len > 1:
                cut_r = r + dur * step_len - 1
                if cut_r < 64:
                    evs.append((cut_r, None, 0, 0xC, 22))
        r += dur * step_len
    return evs


def drums_oompah(style="dance"):
    evs = []
    for r in range(0, 64, 2):
        beat = r % 8
        if style == "dance":
            if beat == 0:
                evs.append((r, "C-2", 4))
            elif beat == 4:
                evs.append((r, "C-2", 5))
            elif beat in (2, 6):
                evs.append((r, "E-2", 6))
        elif style == "gallop":
            if beat == 0:
                evs.append((r, "C-2", 4))
            elif beat == 2:
                evs.append((r, "E-2", 6))
            elif beat == 4:
                evs.append((r, "C-2", 5))
            elif beat == 6:
                evs.append((r, "C-2", 4))
    return evs


def write_mod(path: Path, title: str, patterns: list[bytes], order: list[int], insts: dict):
    out = bytearray()
    out.extend(title.encode("ascii")[:20].ljust(20, b"\x00"))
    sample_blobs = bytearray()
    for idx in range(1, 32):
        if idx in insts:
            name, vol, data, loop_start, loop_len = insts[idx]
            if len(data) & 1:
                data += b"\x00"
            words = len(data) // 2
            lstart = loop_start // 2
            llen = max(1, loop_len // 2)
            if lstart + llen > words:
                lstart, llen = 0, 1
            out.extend(name.encode("ascii")[:22].ljust(22, b"\x00"))
            out.extend(struct.pack(">HBBHH", words, 0, vol, lstart, llen))
            sample_blobs.extend(data)
        else:
            out.extend(b"\x00" * 22)
            out.extend(struct.pack(">HBBHH", 0, 0, 0, 0, 1))
    out.append(len(order))
    out.append(127)
    out.extend(bytes(order).ljust(128, b"\x00"))
    out.extend(b"M.K.")
    for p in patterns:
        out.extend(p)
    out.extend(sample_blobs)
    path.write_bytes(out)
    print(f"Wrote {path.name} ({len(out)} bytes, {len(patterns)} patterns, order len {len(order)})")


def build_bradinsky(insts):
    """Atari Arcade Tetris theme: Bradinsky (energetic Russian folk dance in A minor)."""
    # Pattern 0: Main A melody (iconic upbeat minor/major Russian dance)
    lead_a = seq_to_events([
        ("E-3", 2), ("A-2", 1), ("B-2", 1), ("C-3", 2), ("B-2", 1), ("A-2", 1),
        ("G#2", 2), ("E-2", 1), ("G#2", 1), ("B-2", 2), ("E-3", 2),
        ("D-3", 2), ("C-3", 1), ("B-2", 1), ("C-3", 2), ("A-2", 2),
        ("B-2", 1), ("C-3", 1), ("D-3", 1), ("B-2", 1), ("A-2", 2), ("-", 2),
    ], 1, step_len=2)
    harm_a = seq_to_events([
        ("C-3", 2), ("E-2", 2), ("A-2", 2), ("E-2", 2),
        ("E-2", 2), ("B-2", 2), ("G#2", 2), ("B-2", 2),
        ("B-2", 2), ("G#2", 2), ("A-2", 2), ("E-2", 2),
        ("G#2", 2), ("B-2", 2), ("E-2", 2), ("-", 2),
    ], 2, step_len=2)
    bass_a = seq_to_events([
        ("A-1", 2), ("E-2", 2), ("A-1", 2), ("E-2", 2),
        ("E-1", 2), ("B-1", 2), ("E-1", 2), ("B-1", 2),
        ("E-1", 2), ("G#1", 2), ("A-1", 2), ("E-2", 2),
        ("E-1", 2), ("G#1", 2), ("A-1", 2), ("E-1", 2),
    ], 3, step_len=2, vol_cut=False)

    # Pattern 1: B section (bright relative C major modulation)
    lead_b = seq_to_events([
        ("G-3", 2), ("E-3", 1), ("F-3", 1), ("G-3", 2), ("E-3", 2),
        ("F-3", 2), ("D-3", 1), ("E-3", 1), ("F-3", 2), ("D-3", 2),
        ("E-3", 2), ("C-3", 1), ("D-3", 1), ("E-3", 2), ("C-3", 2),
        ("D-3", 1), ("C-3", 1), ("B-2", 1), ("G#2", 1), ("A-2", 2), ("-", 2),
    ], 1, step_len=2)
    harm_b = seq_to_events([
        ("E-3", 2), ("C-3", 2), ("E-3", 2), ("C-3", 2),
        ("D-3", 2), ("B-2", 2), ("D-3", 2), ("B-2", 2),
        ("C-3", 2), ("A-2", 2), ("C-3", 2), ("A-2", 2),
        ("B-2", 2), ("E-2", 2), ("E-2", 2), ("-", 2),
    ], 2, step_len=2)
    bass_b = seq_to_events([
        ("C-2", 2), ("G-2", 2), ("C-2", 2), ("G-2", 2),
        ("G-1", 2), ("D-2", 2), ("G-1", 2), ("D-2", 2),
        ("A-1", 2), ("E-2", 2), ("A-1", 2), ("E-2", 2),
        ("E-1", 2), ("B-1", 2), ("A-1", 2), ("E-1", 2),
    ], 3, step_len=2, vol_cut=False)

    # Pattern 2: C section (spirited double-time Russian folk flourish)
    lead_c = seq_to_events([
        ("A-2", 1), ("C-3", 1), ("E-3", 1), ("A-3", 1), ("G-3", 1), ("F-3", 1), ("E-3", 2),
        ("D-3", 1), ("F-3", 1), ("A-3", 1), ("F-3", 1), ("E-3", 1), ("D-3", 1), ("C-3", 2),
        ("B-2", 1), ("D-3", 1), ("F-3", 1), ("D-3", 1), ("C-3", 1), ("B-2", 1), ("A-2", 2),
        ("G#2", 1), ("A-2", 1), ("B-2", 1), ("E-3", 1), ("A-2", 2), ("-", 2),
    ], 1, step_len=2)
    harm_c = seq_to_events([
        ("E-2", 2), ("A-2", 2), ("C-3", 2), ("A-2", 2),
        ("F-2", 2), ("A-2", 2), ("E-2", 2), ("A-2", 2),
        ("G#2", 2), ("B-2", 2), ("A-2", 2), ("E-2", 2),
        ("E-2", 2), ("G#2", 2), ("E-2", 2), ("-", 2),
    ], 2, step_len=2)
    bass_c = seq_to_events([
        ("A-1", 2), ("E-2", 2), ("A-1", 2), ("E-2", 2),
        ("D-2", 2), ("A-1", 2), ("A-1", 2), ("E-2", 2),
        ("E-1", 2), ("B-1", 2), ("A-1", 2), ("E-2", 2),
        ("E-1", 2), ("G#1", 2), ("A-1", 2), ("E-1", 2),
    ], 3, step_len=2, vol_cut=False)

    p0 = make_pattern(lead_a, harm_a, bass_a, drums_oompah("dance"), speed=5, bpm=138)
    p1 = make_pattern(lead_b, harm_b, bass_b, drums_oompah("dance"))
    p2 = make_pattern(lead_c, harm_c, bass_c, drums_oompah("gallop"))
    write_mod(OUT_DIR / "BRADINSK.MOD", "Atari Bradinsky", [p0, p1, p2], [0, 0, 1, 2], insts)


def build_kalinka(insts):
    """Traditional Russian folk dance: Kalinka."""
    lead_a = seq_to_events([
        ("F#3", 2), ("E-3", 1), ("D-3", 1), ("E-3", 2), ("C#3", 2),
        ("D-3", 2), ("B-2", 2), ("F#2", 2), ("-", 2),
        ("F#3", 2), ("E-3", 1), ("D-3", 1), ("E-3", 1), ("D-3", 1), ("C#3", 2),
        ("D-3", 2), ("B-2", 2), ("B-2", 2), ("-", 2),
    ], 1, step_len=2)
    harm_a = seq_to_events([
        ("D-3", 2), ("B-2", 2), ("C#3", 2), ("A#2", 2),
        ("B-2", 2), ("F#2", 2), ("D-2", 2), ("-", 2),
        ("D-3", 2), ("B-2", 2), ("C#3", 2), ("A#2", 2),
        ("B-2", 2), ("F#2", 2), ("F#2", 2), ("-", 2),
    ], 2, step_len=2)
    bass_a = seq_to_events([
        ("B-1", 2), ("F#2", 2), ("F#1", 2), ("C#2", 2),
        ("B-1", 2), ("F#2", 2), ("B-1", 2), ("F#1", 2),
        ("B-1", 2), ("F#2", 2), ("F#1", 2), ("C#2", 2),
        ("B-1", 2), ("F#2", 2), ("B-1", 2), ("F#1", 2),
    ], 3, step_len=2, vol_cut=False)

    lead_b = seq_to_events([
        ("A-3", 1), ("F#3", 1), ("D-3", 1), ("F#3", 1), ("G-3", 1), ("E-3", 1), ("C#3", 1), ("E-3", 1),
        ("F#3", 1), ("D-3", 1), ("B-2", 1), ("D-3", 1), ("C#3", 2), ("F#2", 2),
        ("B-2", 1), ("C#3", 1), ("D-3", 1), ("E-3", 1), ("F#3", 1), ("E-3", 1), ("D-3", 1), ("C#3", 1),
        ("D-3", 2), ("B-2", 2), ("B-2", 2), ("-", 2),
    ], 1, step_len=2)
    harm_b = seq_to_events([
        ("D-3", 2), ("A-2", 2), ("E-3", 2), ("A-2", 2),
        ("D-3", 2), ("B-2", 2), ("A#2", 2), ("F#2", 2),
        ("D-3", 2), ("B-2", 2), ("C#3", 2), ("A#2", 2),
        ("B-2", 2), ("F#2", 2), ("F#2", 2), ("-", 2),
    ], 2, step_len=2)
    bass_b = seq_to_events([
        ("D-2", 2), ("A-1", 2), ("A-1", 2), ("E-2", 2),
        ("B-1", 2), ("F#2", 2), ("F#1", 2), ("C#2", 2),
        ("B-1", 2), ("F#2", 2), ("F#1", 2), ("C#2", 2),
        ("B-1", 2), ("F#2", 2), ("B-1", 2), ("F#1", 2),
    ], 3, step_len=2, vol_cut=False)

    p0 = make_pattern(lead_a, harm_a, bass_a, drums_oompah("dance"), speed=5, bpm=144)
    p1 = make_pattern(lead_b, harm_b, bass_b, drums_oompah("gallop"))
    write_mod(OUT_DIR / "KALINKA.MOD", "Atari Kalinka", [p0, p1], [0, 0, 1, 1], insts)


def build_troika(insts):
    """Traditional Russian sleigh dance: Troika."""
    lead_a = seq_to_events([
        ("D-3", 2), ("F-3", 1), ("A-3", 1), ("G-3", 2), ("F-3", 1), ("E-3", 1),
        ("F-3", 2), ("D-3", 2), ("A-2", 2), ("-", 2),
        ("E-3", 2), ("G-3", 1), ("A#3", 1), ("A-3", 2), ("G-3", 1), ("F-3", 1),
        ("E-3", 2), ("C#3", 2), ("A-2", 2), ("-", 2),
    ], 1, step_len=2)
    harm_a = seq_to_events([
        ("A-2", 2), ("D-3", 2), ("E-3", 2), ("C#3", 2),
        ("D-3", 2), ("A-2", 2), ("F-2", 2), ("-", 2),
        ("C#3", 2), ("E-3", 2), ("F-3", 2), ("D-3", 2),
        ("C#3", 2), ("A-2", 2), ("E-2", 2), ("-", 2),
    ], 2, step_len=2)
    bass_a = seq_to_events([
        ("D-2", 2), ("A-1", 2), ("A-1", 2), ("E-2", 2),
        ("D-2", 2), ("A-1", 2), ("D-2", 2), ("A-1", 2),
        ("A-1", 2), ("E-2", 2), ("D-2", 2), ("A-1", 2),
        ("A-1", 2), ("E-2", 2), ("A-1", 2), ("E-1", 2),
    ], 3, step_len=2, vol_cut=False)

    lead_b = seq_to_events([
        ("A-3", 1), ("G-3", 1), ("F-3", 1), ("E-3", 1), ("F-3", 2), ("D-3", 2),
        ("G-3", 1), ("F-3", 1), ("E-3", 1), ("D-3", 1), ("E-3", 2), ("C#3", 2),
        ("D-3", 1), ("E-3", 1), ("F-3", 1), ("G-3", 1), ("A-3", 1), ("G-3", 1), ("F-3", 1), ("E-3", 1),
        ("D-3", 2), ("A-2", 2), ("D-3", 2), ("-", 2),
    ], 1, step_len=2)
    harm_b = seq_to_events([
        ("F-3", 2), ("D-3", 2), ("D-3", 2), ("A-2", 2),
        ("E-3", 2), ("C#3", 2), ("C#3", 2), ("A-2", 2),
        ("A-2", 2), ("D-3", 2), ("F-3", 2), ("C#3", 2),
        ("A-2", 2), ("F-2", 2), ("A-2", 2), ("-", 2),
    ], 2, step_len=2)
    bass_b = seq_to_events([
        ("D-2", 2), ("A-1", 2), ("D-2", 2), ("A-1", 2),
        ("A-1", 2), ("E-2", 2), ("A-1", 2), ("E-2", 2),
        ("D-2", 2), ("A-1", 2), ("A-1", 2), ("E-2", 2),
        ("D-2", 2), ("A-1", 2), ("D-2", 2), ("A-1", 2),
    ], 3, step_len=2, vol_cut=False)

    p0 = make_pattern(lead_a, harm_a, bass_a, drums_oompah("gallop"), speed=5, bpm=140)
    p1 = make_pattern(lead_b, harm_b, bass_b, drums_oompah("gallop"))
    write_mod(OUT_DIR / "TROIKA.MOD", "Atari Troika", [p0, p1], [0, 1, 0, 1], insts)


if __name__ == "__main__":
    insts = build_instruments()
    build_bradinsky(insts)
    build_kalinka(insts)
    build_troika(insts)
