"""Build and verify the standalone native PCM probe under both MCP ROMs."""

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

from run import HERE, emulator_paths, fat_media

sys.path.insert(0, str(HERE.parents[1] / "scripts"))
from pcm_link import pcm_linker_script


FRAMES = 900
RATE = 48000
ONE_SHOT_FRAMES = 2048
LOOP_START = 512
LOOP_FRAMES = ONE_SHOT_FRAMES - LOOP_START
LOOPS = 5
FRAME = struct.Struct("<hh")
DDR3_SLOT = 0x01000000
BUFFER_BYTES = ONE_SHOT_FRAMES * FRAME.size


def build_probe(sdk, gen, out):
    cc = sdk / "bin/m68k-elf-gcc"
    sdk_lib = sdk / "m68k-elf/lib"
    cache = out / "pcm-cache.o"
    extra = []
    pgz_options = []
    if gen == 2:
        # Keep the SDK's SRAM program and heap layout. Add a file-backed
        # segment at a distinct DDR3 address for the lifetime of this probe.
        (out / "mcp.ld").write_text(pcm_linker_script(sdk_lib / "mcp.ld", DDR3_SLOT, BUFFER_BYTES))
        extra = ["-B", f"{out}/"]
        pgz_options = ["--address-bits", "32"]

    elf, pgz = out / "pcm.elf", out / "pcm.pgz"
    subprocess.run([cc, "-m68040", "-c", HERE.parents[1] / "mcp/AudioCache.S", "-o", cache], check=True)
    subprocess.run([cc, *extra, "-m68000", "-msoft-float", "-std=gnu11", "-Os", "-g",
                    "-Wall", "-Wextra", "-Werror", "-ffunction-sections", "-fdata-sections",
                    f"-DMCP_GENERATION={gen}", f"--specs={sdk_lib / 'mcp.specs'}",
                    HERE / "pcm_probe.c", cache, "-o", elf], check=True)
    subprocess.run([sdk / "bin/elf2pgz", *pgz_options, elf, pgz], check=True)
    if gen == 2:
        data = pgz.read_bytes()
        if data[0:1] != b"z":
            raise RuntimeError("Gen2 PGZ requires 32-bit records")
        records = {}
        offset = 1
        while offset + 8 <= len(data):
            address, size = struct.unpack_from("<II", data, offset)
            offset += 8
            if not size:
                break
            records[address] = data[offset:offset + size]
            offset += size
        segment = records.get(DDR3_SLOT, b"")
        if len(segment) != BUFFER_BYTES or segment[:2] != b"\x71\x26":
            raise RuntimeError("Gen2 PGZ is missing the initialized DDR3 DMA segment")
    return pgz


def square(frame, period, amplitude):
    return amplitude if frame % period < period // 2 else -amplitude


def stereo(frames, start=0, left=(48, 12000), right=(32, 7000)):
    return b"".join(FRAME.pack(square(i, *left), square(i, *right))
                    for i in range(start, start + frames))


def verify_audio(filename):
    with wave.open(str(filename), "rb") as stream:
        if (stream.getnchannels(), stream.getsampwidth(), stream.getframerate()) != (2, 2, RATE):
            raise RuntimeError("Expected a 48 kHz stereo PCM16 capture")
        captured = stream.readframes(stream.getnframes())

    def frames(start, count):
        return captured[start * FRAME.size:(start + count) * FRAME.size]

    settled = 192  # Past the 128-sample gain ramp, at a whole stereo cycle.
    shot_signature = stereo(288, start=settled)
    shot = captured.find(shot_signature)
    if shot < 0 or shot % FRAME.size:
        raise RuntimeError("Could not find the one-shot's left and right PCM patterns")
    shot = shot // FRAME.size - settled
    if frames(shot + settled, ONE_SHOT_FRAMES - settled) != stereo(
            ONE_SHOT_FRAMES - settled, start=settled):
        raise RuntimeError("The one-shot samples differed from the emitted stereo buffer")
    gap = shot + ONE_SHOT_FRAMES
    if frames(gap, RATE // 8) != bytes(RATE // 8 * FRAME.size):
        raise RuntimeError("The one-shot did not end in silence")

    intro_settings = {"left": (32, 17000), "right": (24, 3000)}
    intro = stereo(LOOP_START - settled, start=settled, **intro_settings)
    loop = captured.find(intro, (gap + RATE // 8) * FRAME.size)
    if loop < 0 or loop % FRAME.size:
        raise RuntimeError("Could not find the rewritten buffer's stereo lead-in")
    loop_data = loop // FRAME.size + LOOP_START - settled
    settings = {"left": (32, 10000), "right": (24, 5000)}
    expected = stereo(LOOP_FRAMES, **settings) * LOOPS
    if frames(loop_data, LOOP_FRAMES * LOOPS) != expected:
        raise RuntimeError("Expected five exact repetitions from the nonzero loop point")

    # The guest issues STOP after the fifth wrap. Allow time for its register
    # write, then verify the gain ramp and the silence that follows it.
    tail = loop_data + LOOP_FRAMES * LOOPS
    expected = stereo(LOOP_FRAMES, **settings)
    ramp = next((i for i in range(LOOP_FRAMES)
                 if frames(tail + i, 1) != expected[i * FRAME.size:(i + 1) * FRAME.size]), None)
    if ramp is None:
        raise RuntimeError("Stopped voice continued playing at full gain")
    after = list(FRAME.iter_unpack(frames(tail + ramp, 240)))
    silent = next((i for i, sample in enumerate(after) if sample == (0, 0)), None)
    if silent is None or not 1 <= silent <= 128:
        raise RuntimeError("STOP did not ramp to silence")
    levels = [tuple(map(abs, pair)) for pair in after[:silent]]
    if any(current > previous for before, after in zip(levels, levels[1:])
           for previous, current in zip(before, after)):
        raise RuntimeError("STOP gain ramp was not monotonic")
    remaining = captured[(tail + ramp + silent) * FRAME.size:]
    if len(remaining) < RATE * FRAME.size // 4 or any(remaining):
        raise RuntimeError("STOP did not leave the audio output silent")

    return (f"Stereo PCM16: one-shot {ONE_SHOT_FRAMES} frames, five exact {LOOP_FRAMES}-frame loops "
            f"after rewriting the buffer, STOP ramp {silent} frames, "
            f"{len(remaining) / (RATE * FRAME.size):.2f} s trailing silence")


def test_port(sdk, gen, build, out):
    out.mkdir()
    pgz = build_probe(sdk, gen, out)
    card = out / "card"
    card.mkdir()
    shutil.copyfile(pgz, card / "PCM.PGZ")
    mount, _ = fat_media(gen, out, card)
    command = emulator_paths(gen, build)
    binary = out / Path(command[0]).name
    shutil.copy2(command[0], binary)
    command[0] = str(binary)
    capture = out / "audio.wav"
    command += mount + [
        "--nosound", "--console-stdout", "--headless", str(FRAMES), str(out / "screen.bmp"),
        "--wav", str(capture), "--keys-at", "300", "1", "--type-at", "650", "--type", "pcm.pgz\r",
    ]
    (out / "command.txt").write_text(shlex.join(command) + "\n")
    with (out / "console.log").open("wb") as stdout, (out / "emulator.log").open("wb") as stderr:
        subprocess.run(command, cwd=out, env={**os.environ, "TMPDIR": str(out)},
                       stdout=stdout, stderr=stderr, check=True, timeout=120)

    console = (out / "console.log").read_text(errors="replace")
    expected = (r"Foenix/MCP v[\d.]+[\s\S]*pcm\.pgz[\s\S]*"
                rf"PCM gen{gen}: [^\n]*\n[\s\S]*PCM PASS\n+Foenix/MCP - /")
    if not re.search(expected, console) or console.count("pushed 512 lines") != 2:
        raise RuntimeError("Missing MCP boot, both cache pushes, probe success, or return to the shell")
    trace = (out / "emulator.log").read_text(errors="replace")
    if not re.search(rf"^headless: {FRAMES} frames, CPU at \$[0-9A-F]+, 0 bus error\(s\)$", trace, re.M):
        raise RuntimeError("Emulator did not reach its frame limit with zero bus errors")

    result = verify_audio(capture)
    (out / "verification.txt").write_text(result + "\n")
    print(f"mcp-gen{gen} passed in MCP ({FRAMES} frames, zero bus errors). {result}.", flush=True)


def main():
    build, sdk = (Path(p).expanduser().resolve() for p in sys.argv[1:])
    build.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix="mcp-pcm-", dir=build))
    print(f"PCM probe artifacts: {run}", flush=True)
    failed = False
    for gen in (1, 2):
        out = run / f"gen{gen}"
        try:
            test_port(sdk, gen, build, out)
        except (OSError, RuntimeError, ValueError, subprocess.SubprocessError, wave.Error) as error:
            print(f"mcp-gen{gen} failed: {error}\nLogs: {out}", file=sys.stderr, flush=True)
            failed = True
    return failed


if __name__ == "__main__":
    sys.exit(main())
