"""Exercise graphics commands and capture a tiled scene under Foenix/MCP."""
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
import zlib

from audio import FRAME, RATE, square, stereo_wav
from run import HERE, Peer, emulator_paths, fat_media


FRAMES = 1600
PROMPT = rb"[\r\n]> "


def fixtures(card):
    # Red upper left, blue lower half and a transparent upper right.
    rows = b"".join(
        b"".join(bytes(colour) for colour in
                 ([(255, 0, 0)] * 16 if y < 8 else [(0, 0, 255)] * 4 + [(0, 0, 0)] * 12))
        for y in range(16)
    )
    (card / "FOUR.BMP").write_bytes(
        struct.pack("<2sIHHI", b"BM", 54 + len(rows), 0, 0, 54)
        + struct.pack("<IiiHHIIiiII", 40, 16, 16, 1, 24, 0, len(rows), 0, 0, 0, 0)
        + rows
    )
    samples = b"".join(FRAME.pack(square(i, 64, 9000), square(i, 48, 4000)) for i in range(48000))
    stereo_wav(card / "SCENE.WAV", samples)
    (card / "NOTE.TXT").write_text("Graphics view test\n")
    # A tiny RGBA image with an opaque black pixel next to a transparent red one.
    def png_chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    rgba = bytes((0, 255, 0, 0, 255, 255, 0, 0, 0, 0, 0, 0, 255))
    compressed = zlib.compress(rgba)
    png = (b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", struct.pack(">IIBBBBB", 3, 1, 8, 6, 0, 0, 0))
           + png_chunk(b"IDAT", compressed[:7]) + png_chunk(b"IDAT", compressed[7:]) + png_chunk(b"IEND", b""))
    (card / "RGBA.PNG").write_bytes(png)
    (card / "BADPNG.PNG").write_bytes(png[:39])


def verify_capture(out):
    screen = (out / "screen.bmp").read_bytes()
    start = struct.unpack_from("<I", screen, 10)[0]
    width, height, _, depth = struct.unpack_from("<iiHH", screen, 18)
    if depth not in (24, 32):
        raise RuntimeError(f"Unexpected screenshot depth {depth}")
    stride = ((width * depth + 31) // 32) * 4

    def colour(x, y):
        x, y = x * width // 320, y * abs(height) // 240
        row = height - 1 - y if height > 0 else y
        pos = start + row * stride + x * (depth // 8)
        return tuple(reversed(screen[pos:pos + 3]))

    for (x, y), expected in (((100, 100), (0, 255, 0)), ((25, 24), (255, 0, 0)),
                             ((60, 45), (0, 0, 255)), ((68, 45), (0, 255, 0)),
                             ((49, 45), (0, 255, 0)), ((79, 45), (0, 0, 255)),
                             ((100, 45), (0, 255, 0)), ((3, 3), (255, 255, 0))):
        observed = colour(x, y)
        if any(abs(a - b) > 8 for a, b in zip(observed, expected)):
            raise RuntimeError(f"Pixel ({x},{y}) expected {expected}, got {observed}")
    with wave.open(str(out / "audio.wav"), "rb") as capture:
        data = capture.readframes(capture.getnframes())
    signature = b"".join(FRAME.pack(square(i, 64, 9000), square(i, 48, 4000)) for i in range(1024))
    if data.find(signature) < 0:
        raise RuntimeError("Expected stereo playback while composing the game scene")


def test_port(gen, build, out):
    out.mkdir()
    card = out / "card"
    card.mkdir()
    shutil.copyfile(build / f"mcp-gen{gen}/basic.pgz", card / "BASIC.PGZ")
    shutil.copyfile(HERE / "GRAPHICS.BAS", card / "GRAPHICS.BAS")
    fixtures(card)
    mount, _ = fat_media(gen, out, card)
    args = emulator_paths(gen, build)
    binary = out / Path(args[0]).name
    shutil.copy2(args[0], binary)
    args[0] = str(binary)
    args += mount + ["--nosound", "--console-stdout", "--headless", str(FRAMES), str(out / "screen.bmp"),
                     "--wav", str(out / "audio.wav"), "--keys-at", "300", "1", "--type-at", "650",
                     "--type", "basic.pgz GRAPHICS.BAS\r"]
    (out / "command.txt").write_text(shlex.join(args) + "\n")
    with (out / "console.log").open("wb") as stdout, (out / "emulator.log").open("wb") as stderr:
        emulator = subprocess.Popen(args, cwd=out, env={**os.environ, "TMPDIR": str(out)}, stdout=stdout, stderr=stderr)
        try:
            console = Peer(2562 if gen == 1 else 2560, emulator)
            with closing(console.socket):
                console.expect(rb"Foenix/MCP v")
                outcome = console.expect(rb"GRAPHICS CORE PASS[\r\n]|Error : [^\r\n]+[\r\n]")
                if b"GRAPHICS CORE PASS" not in outcome:
                    raise RuntimeError(outcome.decode(errors="replace").strip())
                console.expect(PROMPT)

                def command(line, expect=None):
                    console.send(line + b"\r")
                    if expect:
                        console.expect(expect)
                    console.expect(PROMPT)

                command(b"PRINT MM.HRES", rb"[\r\n] *1280[\r\n]")
                command(b"MODE 8,16")
                console.send(b'EDIT "NOTE.TXT"\r\x1b')
                console.expect(PROMPT)
                command(b"PRINT MM.HRES", rb"[\r\n] *640[\r\n]")
                console.send(b"FM\r\x1b")
                console.expect(PROMPT)
                command(b"PRINT MM.HRES", rb"[\r\n] *640[\r\n]")
                command(b'ERROR "VIDEO ERROR TEST"', rb"Error : VIDEO ERROR TEST")
                command(b"PRINT MM.HRES", rb"[\r\n] *1280[\r\n]")
                command(b"MODE GAME 640,480")
                console.send(b"\x03")
                console.expect(PROMPT)
                command(b"PRINT PEEK(WORD &HFD000000) AND 1", rb"[\r\n] *0[\r\n]")
                command(b"MODE GAME 640,400")
                console.send(b"QUIT\r")
                console.expect(rb"Foenix/MCP - /[^\r\n]*")
                console.send(b"basic.pgz\r")
                console.expect(rb"Foenix MCP MMBasic Ver ")
                console.expect(PROMPT)
                command(b"PRINT PEEK(WORD &HFD000000) AND 1", rb"[\r\n] *0[\r\n]")
                command(b"MODE GAME 320,240")
                command(b"PALETTE SET 1,RGB(RED): PALETTE SET 2,RGB(GREEN)")
                command(b"PALETTE SET 3,RGB(BLUE): PALETTE SET 4,RGB(YELLOW)")
                command(b'PLAY WAV "SCENE"')
                command(b"TILEMAP CREATE 1,32,32: TILEMAP TILE 1,1,2: TILEMAP TILE 1,2,1")
                command(b"TILEMAP FILL 1,1: TILEMAP SET 1,2,1,2: TILEMAP SHOW 1,0: LAYER SCROLL 0,16,0")
                command(b"SPRITE FILL 1,3: SPRITE SHOW 1,48,40: SPRITE COMMIT")
                command(b"BLIT CREATE #5,33,16: PAGE WRITE #5")
                command(b"BOX 0,0,16,16,0,,RGB(GREEN): BOX 17,0,8,16,0,,RGB(BLUE)")
                command(b"TILEMAP CREATE 2,32,32")
                command(b"TILEMAP ATLAS 2,1,#5,2,1,17")
                command(b"TILEMAP ATLAS 2,3,#5,2,1,17,1")
                command(b"SPRITE QUEUE 2,96,40: SPRITE PRESENT 2")
                command(b"SPRITE PRESENT 2")
                command(b"SPRITE QUEUE 2,56,40: SPRITE QUEUE 1,76,40: SPRITE QUEUE 4,76,40")
                command(b"SPRITE PRESENT 2")
                command(b"PAGE WRITE 1: BOX 0,0,12,12,0,,RGB(YELLOW): PAGE DISPLAY 1")
                if emulator.wait(timeout=120):
                    raise RuntimeError("Emulator failed")
        finally:
            if emulator.poll() is None:
                emulator.terminate()
                try:
                    emulator.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    emulator.kill()
                    emulator.wait()
    if not re.search(rf"^headless: {FRAMES} frames, .*0 bus error\(s\)$",
                     (out / "emulator.log").read_text(errors="replace"), re.M):
        raise RuntimeError("Emulator did not complete with zero bus errors")
    verify_capture(out)
    print(f"mcp-gen{gen} graphics passed under MCP ({FRAMES} frames, zero bus errors)", flush=True)


def main():
    build = Path(sys.argv[1]).resolve()
    out = Path(tempfile.mkdtemp(prefix="mcp-graphics-", dir=build))
    print(f"Graphics artifacts: {out}", flush=True)
    failed = False
    for gen in (1, 2):
        try:
            test_port(gen, build, out / f"gen{gen}")
        except (OSError, RuntimeError, subprocess.SubprocessError, wave.Error) as error:
            print(f"mcp-gen{gen} failed: {error}\nLogs: {out / f'gen{gen}'}", file=sys.stderr, flush=True)
            failed = True
    return failed


if __name__ == "__main__":
    sys.exit(main())
