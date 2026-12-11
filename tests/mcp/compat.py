"""Exercise MCP source includes and physical keyboard events on both boards."""
from contextlib import closing
import os
from pathlib import Path
import re
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

from run import Peer, emulator_paths, fat_media


PROGRAM = '''#INCLUDE "sub/first.inc" ' first include
IF marker <> 42 THEN ERROR "Nested source include failed"
PRINT "INCLUDE PASS"
OPTION KEYBOARD RAW
started = TIMER
DO
    IF KEYDOWN(0) = 1 AND KEYDOWN(1) = ASC("a") AND KEYDOWN(7) = 8 THEN EXIT DO
    IF TIMER - started > 7000 THEN ERROR "No key make with shift"
LOOP
DO
    IF KEYDOWN(0) = 0 AND KEYDOWN(7) = 0 THEN EXIT DO
    IF TIMER - started > 7200 THEN ERROR "No key break after make"
LOOP
PRINT "KEYBOARD PASS"
END
'''

TRACKER = '''
PLAY MODFILE "TUNE", 22050
IF MM.INFO$(SOUND) <> "MODFILE" THEN ERROR "No tracker playback"
PAUSE 400
PLAY MODSAMPLE 2, 1, 48, 4000
IF MM.INFO(SAMPLE PLAYING 1) <> 1 THEN ERROR "No MOD sample in slot 1"
PLAY EFFECT "EFFECT", EffectDone
PAUSE 1650
IF MM.INFO(SAMPLE PLAYING 1) <> 0 THEN ERROR "MOD sample stayed active"
IF fx_count% <> 1 THEN ERROR "Missing effect completion"
IF MM.INFO$(SOUND) <> "MODFILE" THEN ERROR "Effect displaced tracker"
PLAY STOP
IF MM.INFO$(SOUND) <> "OFF" THEN ERROR "Tracker did not stop"
PRINT "TRACKER PASS"
END

SUB EffectDone
    fx_count% = fx_count% + 1
END SUB
'''


def tracker_fixtures(card):
    def sample(name, length, volume, repeat):
        return struct.pack(">22sHBBHH", name, length // 2, 0, volume, 0, repeat // 2)

    base = bytes((30,)) * 64
    extra = bytes((20,)) * 4096
    samples = sample(b"background", len(base), 32, len(base)) + sample(b"effect", len(extra), 32, 2)
    # A single four-channel pattern, with instrument 1 at period 428 on row 0.
    (card / "TUNE.MOD").write_bytes(b"MCP tracker test".ljust(20, b"\0") + samples + bytes(29 * 30)
                                    + b"\x01\x00" + bytes(128) + b"M.K."
                                    + b"\x01\xac\x10\x00" + bytes(1020) + base + extra)
    (card / "TRACKER.BAS").write_text(TRACKER)
    with wave.open(str(card / "EFFECT.WAV"), "wb") as wav:
        wav.setparams((2, 2, 22050, 0, "NONE", ""))
        wav.writeframes(struct.pack("<hh", 5500, -5500) * 4000)


def verify_tracker_audio(path):
    with wave.open(str(path), "rb") as wav:
        data = wav.readframes(wav.getnframes())
    full_mix = sum(1 for left, right in struct.iter_unpack("<hh", data)
                   if left - right > 7000 and left + right > 750)
    if full_mix < 1500:
        raise RuntimeError(f"Captured only {full_mix} frames with both tracker and stereo effect")


def run_port(gen, build, out):
    out.mkdir()
    card = out / "card"
    src = card / "src"
    (src / "sub").mkdir(parents=True)
    (src / "main.bas").write_text(PROGRAM)
    (src / "sub/first.inc").write_text('marker = 41\n  #include "second.inc"\n')
    (src / "sub/second.inc").write_text("marker = marker + 1")
    (card / "CYCLE.BAS").write_text('#INCLUDE "CYCLE.BAS"\n')
    tracker_fixtures(card)
    shutil.copyfile(build / f"mcp-gen{gen}/basic.pgz", card / "BASIC.PGZ")
    mount, _ = fat_media(gen, out, card)
    args = emulator_paths(gen, build) + mount
    # Unmapped ASCII keeps the PS/2 script idle between boot selection and
    # the physical Shift+A chord. The emulator releases both on the next frame.
    keys = "1" + "\x01" * 249 + "A"
    frames = 1800
    args += ["--nosound", "--console-stdout", "--headless", str(frames), str(out / "screen.bmp"),
             "--wav", str(out / "audio.wav"),
             "--keys-at", "300", keys, "--type-at", "630", "--type", "basic.pgz src/main.bas\r"]
    (out / "command.txt").write_text(shlex.join(args) + "\n")
    with (out / "console.log").open("wb") as stdout, (out / "emulator.log").open("wb") as stderr:
        emulator = subprocess.Popen(args, cwd=out, env={**os.environ, "TMPDIR": str(out)},
                                    stdout=stdout, stderr=stderr)
        try:
            console = Peer(2562 if gen == 1 else 2560, emulator)
            with closing(console.socket):
                console.expect(rb"Foenix/MCP v")
                outcome = console.expect(rb"KEYBOARD PASS[\r\n]|Error : [^\r\n]+[\r\n]")
                if b"KEYBOARD PASS" not in outcome:
                    raise RuntimeError(outcome.decode(errors="replace").strip())
                console.expect(rb"[\r\n]> ")
                console.send(b'LOAD "CYCLE.BAS"\r')
                console.expect(rb"#INCLUDE nested too deeply")
                console.expect(rb"[\r\n]> ")
                console.send(b"PRINT marker\r")
                console.expect(rb"[\r\n] *42[\r\n]")
                console.expect(rb"[\r\n]> ")
                console.send(b'RUN "TRACKER.BAS"\r')
                outcome = console.expect(rb"TRACKER PASS[\r\n]|Error : [^\r\n]+[\r\n]")
                if b"TRACKER PASS" not in outcome:
                    raise RuntimeError(outcome.decode(errors="replace").strip())
                console.expect(rb"[\r\n]> ")
            if emulator.wait(timeout=120):
                raise RuntimeError("Emulator failed")
        finally:
            if emulator.poll() is None:
                emulator.terminate()
                emulator.wait(timeout=5)
    console_log = (out / "console.log").read_bytes()
    emulator_log = (out / "emulator.log").read_text(errors="replace")
    if b"INCLUDE PASS" not in console_log:
        raise RuntimeError("Nested source include did not run")
    if not re.search(rf"^headless: {frames} frames, .*0 bus error\(s\)$", emulator_log, re.M):
        raise RuntimeError("Emulator did not complete with zero bus errors")
    verify_tracker_audio(out / "audio.wav")
    print(f"mcp-gen{gen} source includes, held keys and tracker audio passed under MCP "
          f"({frames} frames, zero bus errors)", flush=True)


if __name__ == "__main__":
    build = Path(sys.argv[1]).resolve()
    out = Path(tempfile.mkdtemp(prefix="mcp-compat-", dir=build))
    print(f"Compatibility artifacts: {out}", flush=True)
    for gen in map(int, sys.argv[2:] or (1, 2)):
        run_port(gen, build, out / f"gen{gen}")
