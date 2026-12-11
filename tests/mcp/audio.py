"""Boot each MCP port and check its BASIC audio commands and WAV capture."""

from contextlib import closing
import math
import os
from pathlib import Path
import re
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import wave

from run import HERE, TIMEOUT, Peer, emulator_paths, fat_media


FRAMES = 2000
RATE = 48000
FRAME = struct.Struct("<hh")
PROMPT = rb"[\r\n]> "
LONG_FRAMES = 65536 * 2 + 15360
MP3_TONES = ((500, 850), (700, 1150), (950, 1250), (1050, 1450))


def riff(chunk_data):
    return b"RIFF" + struct.pack("<I", 4 + len(chunk_data)) + b"WAVE" + chunk_data


def chunk(kind, data):
    return kind + struct.pack("<I", len(data)) + data + (b"\0" if len(data) % 2 else b"")


def pcm_format(channels, width):
    align = channels * width
    return chunk(b"fmt ", struct.pack("<HHIIHH", 1, channels, RATE, RATE * align, align, width * 8))


def square(frame, period, amplitude):
    return amplitude if frame % period < period // 2 else -amplitude


def long_samples():
    # Period exceeds the full WAV length so stale ring data is distinguishable.
    return b"".join(FRAME.pack((i * 4093 % 19001) - 9500, (i * 2789 % 15013) - 7506)
                    for i in range(LONG_FRAMES))


def stereo_wav(path, data):
    path.write_bytes(riff(pcm_format(2, 2) + chunk(b"data", data)))


def fixture_audio(card):
    nested = card / "MEDIA/NESTED"
    nested.mkdir(parents=True)
    stereo = b"".join(FRAME.pack(square(i, 64, 9000), square(i, 48, 4000)) for i in range(14400))
    (nested / "STEREO.WAV").write_bytes(riff(chunk(b"JUNK", b"x") + pcm_format(2, 2) + chunk(b"data", stereo)))
    mono = bytes(128 + square(i, 64, 22) for i in range(6400))
    (card / "MONO8.WAV").write_bytes(riff(pcm_format(1, 1) + chunk(b"data", mono)))
    (card / "TRUNCATE.WAV").write_bytes(riff(pcm_format(2, 2) + chunk(b"data", stereo))[:-3])
    (card / "BADFMT.WAV").write_bytes(riff(pcm_format(1, 3) + chunk(b"data", bytes(12))))
    stereo_wav(card / "LONG.WAV", long_samples())
    album = card / "ALBUM"
    album.mkdir()
    stereo_wav(album / "ZETA.WAV", FRAME.pack(2300, -4000) * 12000)
    stereo_wav(album / "ALPHA.WAV", FRAME.pack(5100, -1800) * 36000)
    stereo_wav(album / "BETA.WAV", FRAME.pack(-6500, 3300) * 24000)
    (album / "IGNORE.WAV").mkdir()
    (album / "README.TXT").touch()
    broken = card / "BROKEN"
    broken.mkdir()
    stereo_wav(broken / "01.WAV", FRAME.pack(640, 720) * 9600)
    (broken / "02.WAV").write_bytes(b"invalid WAV")


def mp3_tones(path, sections):
    samples = bytearray()
    for seconds, (left, right) in sections:
        for i in range(round(seconds * RATE)):
            samples.extend(FRAME.pack(round(12000 * math.sin(math.tau * left * i / RATE)),
                                      round(9000 * math.sin(math.tau * right * i / RATE))))
    subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-f", "s16le",
                    "-ar", str(RATE), "-ac", "2", "-i", "pipe:0", "-c:a", "libmp3lame",
                    "-b:a", "192k", "-metadata", "title=MMBasic audio test", str(path)],
                   input=samples, check=True)


def fixture_mp3(card):
    shutil.copyfile(HERE / "MP3.BAS", card / "MP3.BAS")
    mp3_tones(card / "THEME.MP3", [(2.4, MP3_TONES[0]), (0.35, MP3_TONES[1])])
    album = card / "MP3MUSIC"
    album.mkdir()
    mp3_tones(album / "NEXT.MP3", [(1.05, MP3_TONES[3])])
    mp3_tones(album / "FIRST.MP3", [(0.48, MP3_TONES[2])])
    shutil.copyfile(card / "MONO8.WAV", album / "AA.WAV")
    shutil.copyfile(card / "MONO8.WAV", card / "NOTMP3.MP3")
    (card / "BADFRAME.MP3").write_bytes(bytes.fromhex("fffb9464") + b"\0" * 12)


def verify_tone(data):
    window = RATE // 50  # 20 ms contains 20 left and 30 right cycles.
    stride = window * FRAME.size
    heard = False
    quiet = 0
    for offset in range(0, len(data) - stride + 1, stride):
        frames = list(FRAME.iter_unpack(data[offset:offset + stride]))
        left, right = zip(*frames)
        peaks = max(map(abs, left)), max(map(abs, right))
        if heard and max(peaks) < 2:
            quiet += 1
            continue
        if not 5800 <= peaks[0] <= 6100:
            continue
        cycles = [sum(a < 0 <= b for a, b in zip(channel, channel[1:])) for channel in (left, right)]
        if abs(cycles[0] - 20) > 1 or abs(cycles[1] - 30) > 1:
            continue
        if 11800 <= peaks[1] <= 12100:
            heard = True
            quiet = 0
        elif heard and quiet >= 5 and 5800 <= peaks[1] <= 6100:
            return
    raise RuntimeError("Missing the stereo TONE, quiet pause, or independent right volume change")


def verify_mp3(data):
    window = RATE // 20  # 50 ms
    stride = window * FRAME.size
    state = 0
    quiet = 0
    resumed = 0
    ending = 0
    last_track = 0
    for offset in range(0, len(data) - stride + 1, stride):
        channels = tuple(zip(*FRAME.iter_unpack(data[offset:offset + stride])))
        peaks = tuple(max(map(abs, channel)) for channel in channels)
        cycles = tuple(sum(a < 0 <= b for a, b in zip(ch, ch[1:])) for ch in channels)

        def tone(expected):
            return peaks[0] >= 6000 and all(abs(hz / 20 - n) <= 1.5 for hz, n in zip(expected, cycles))

        if state == 0 and tone(MP3_TONES[0]) and peaks[1] > 6500:
            state = 1
        elif state == 1 and max(peaks) < 2:
            quiet += 1
        elif state == 1 and quiet >= 2 and tone(MP3_TONES[0]) and 2300 < peaks[1] < 4000:
            state = 2
            resumed += 1
        elif state == 2 and tone(MP3_TONES[0]) and 2300 < peaks[1] < 4000:
            resumed += 1
        elif state == 2 and tone(MP3_TONES[1]) and 2300 < peaks[1] < 4000:
            state = 3
            ending += 1
        elif state == 3 and tone(MP3_TONES[1]) and 2300 < peaks[1] < 4000:
            ending += 1
        elif state == 3 and tone(MP3_TONES[2]):
            state = 4
        elif state == 4 and tone(MP3_TONES[3]):
            last_track += 1
    if state < 4 or resumed < 25 or ending < 5 or last_track < 4:
        raise RuntimeError(f"MP3 capture differs from expected audio "
                           f"(stage {state}, {resumed} resumed, {ending} tail, {last_track} playlist windows)")


def verify_audio(path, mp3):
    with wave.open(str(path), "rb") as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (2, 2, RATE):
            raise RuntimeError("Expected 48 kHz stereo PCM16 capture")
        data = wav.readframes(wav.getnframes())
    signatures = (
        ("stereo WAV", (FRAME.pack(square(i, 64, 9000), square(i, 48, 4000)) for i in range(1536))),
        ("mono WAV", (FRAME.pack(square(i, 64, 5632), square(i, 64, 5632)) for i in range(1024))),
        ("packed ARRAY", (FRAME.pack((-10000, 10000)[i % 2], (5000, 5000, -5000, -5000)[i % 4])
                          for i in range(1024))),
    )
    offset = 0
    for name, samples in signatures:
        match = data.find(b"".join(samples), offset)
        if match < 0 or match % FRAME.size:
            raise RuntimeError(f"Missing expected PCM from {name}")
        if name == "stereo WAV":
            verify_tone(data[:match])
        offset = match + FRAME.size
    # Ignore only the DAC's initial gain ramp. The remaining capture must
    # match every frame, including the last sample after the second wrap.
    stream_pcm = long_samples()[256 * FRAME.size:]
    match = data.find(stream_pcm, offset)
    if match < 0 or match % FRAME.size:
        raise RuntimeError("Missing continuous PCM through two streaming ring wraps")
    end = match + (LONG_FRAMES - 256) * FRAME.size
    if any(data[end:end + 1000 * FRAME.size]):
        raise RuntimeError("WAV stream played extra samples after EOF")
    for name, frame in (("BETA", FRAME.pack(-6500, 3300)), ("ZETA", FRAME.pack(2300, -4000))):
        match = data.find(frame * 1024, end)
        if match < 0 or match % FRAME.size:
            raise RuntimeError(f"Missing playlist audio from {name}")
        end = match + 1024 * FRAME.size
    match = data.find(stream_pcm, end)
    if match < 0 or match % FRAME.size:
        raise RuntimeError("PCM discontinuity during INPUT, EDIT or FM")
    if mp3:
        verify_mp3(data[match + len(stream_pcm):])
    if any(data[-RATE * FRAME.size // 2:]):
        raise RuntimeError("Audio remained after QUIT")
    result = ("Verified stereo tone and gain, stereo WAV, mono PCM conversion, packed ARRAY, "
              "continuous long-WAV PCM during BASIC, INPUT, EDIT and FM, playlist PCM and silence after QUIT")
    if mp3:
        result += ". Verified MP3 stereo, pause and resume, gain, clean EOF and playlist audio"
    return result


def wait_capture(wav, emulator, frames):
    # The emulators append PCM as the guest runs. Use its sample count
    # rather than host timing to keep each screen open across a refill.
    target = wav.stat().st_size + frames * FRAME.size
    deadline = time.monotonic() + TIMEOUT
    while wav.stat().st_size < target:
        if emulator.poll() is not None or time.monotonic() >= deadline:
            raise RuntimeError("Emulator capture stopped during interactive streaming")
        time.sleep(0.02)


def test_port(gen, build, out, mp3):
    out.mkdir()
    card = out / "card"
    card.mkdir()
    shutil.copyfile(build / f"mcp-gen{gen}/basic.pgz", card / "BASIC.PGZ")
    shutil.copyfile(HERE / "AUDIO.BAS", card / "AUDIO.BAS")
    (card / "AUDCHAIN.BAS").write_text('PLAY TONE 540, 720\nCHAIN "AUDNEXT"\n')
    (card / "AUDNEXT.BAS").write_text('IF MM.INFO$(SOUND) <> "OFF" THEN ERROR "Audio survived CHAIN"\n'
                                      'PRINT "AUDIO RESET PASS"\n')
    (card / "AUDERROR.BAS").write_text('PLAY TONE 540, 720\nERROR "Audio deliberate error"\n')
    (card / "AUDFALL.BAS").write_text('PLAY TONE 540, 720\nPRINT "AUDIO FELL THROUGH"\n')
    (card / "AUDNOTE.TXT").write_text("WAV playback in the editor\n")
    fixture_audio(card)
    if mp3:
        fixture_mp3(card)
    frames = 2500 if mp3 else FRAMES
    mount, _ = fat_media(gen, out, card)
    args = emulator_paths(gen, build)
    binary = out / Path(args[0]).name
    shutil.copy2(args[0], binary)
    args[0] = str(binary)
    args += mount + [
        "--nosound", "--console-stdout", "--headless", str(frames), str(out / "screen.bmp"),
        "--wav", str(out / "audio.wav"), "--keys-at", "300", "1", "--type-at", "650",
        "--type", "basic.pgz AUDIO.BAS\r",
    ]
    (out / "command.txt").write_text(shlex.join(args) + "\n")
    with (out / "console.log").open("wb") as stdout, (out / "emulator.log").open("wb") as stderr:
        emulator = subprocess.Popen(args, cwd=out, env={**os.environ, "TMPDIR": str(out)}, stdout=stdout, stderr=stderr)
        try:
            console = Peer(2562 if gen == 1 else 2560, emulator)
            with closing(console.socket):
                console.expect(rb"Foenix/MCP v")
                outcome = console.expect(rb"[\r\n]AUDIO CORE PASS[\r\n]|Error : [^\r\n]+[\r\n]")
                if b"AUDIO CORE PASS" not in outcome:
                    raise RuntimeError(outcome.decode("ascii", errors="replace").strip())
                console.expect(PROMPT)

                def command(statement, expect=None):
                    console.send(statement + b"\r")
                    if expect:
                        console.expect(expect)
                    console.expect(PROMPT)

                off = rb"[\r\n]OFF[\r\n]"
                command(b"PRINT MM.INFO$(SOUND)", off)  # END
                command(b'PLAY WAV "LONG"')
                console.send(b'INPUT "Continue"; reply$\r')
                console.expect(rb"Continue\? ")
                wait_capture(out / "audio.wav", emulator, 36000)
                command(b"yes")
                command(b"PRINT reply$", rb"[\r\n]yes[\r\n]")
                console.send(b'EDIT "AUDNOTE.TXT"\r')
                wait_capture(out / "audio.wav", emulator, 36000)
                console.send(b"\x1b")
                console.expect(PROMPT)
                console.send(b"FM\r")
                # FM uses the same screen input path as EDIT.
                wait_capture(out / "audio.wav", emulator, 36000)
                console.send(b"\x1b")
                console.expect(PROMPT)
                command(b"PAUSE 900")
                command(b"PRINT MM.INFO$(SOUND)", off)
                command(b"PRINT MM.ERRNO", rb"[\r\n] *0[\r\n]")
                if mp3:
                    console.send(b'RUN "MP3"\r')
                    outcome = console.expect(rb"[\r\n]AUDIO MP3 PASS[\r\n]|Error : [^\r\n]+[\r\n]")
                    if b"AUDIO MP3 PASS" not in outcome:
                        raise RuntimeError(outcome.decode("ascii", errors="replace").strip())
                    console.expect(PROMPT)
                    command(b'PLAY MP3 "THEME"')
                    command(b"PRINT MM.INFO$(SOUND)", rb"[\r\n]MP3[\r\n]")
                    command(b'RUN "AUDNEXT"', rb"[\r\n]AUDIO RESET PASS[\r\n]")
                    command(b"PRINT PEEK(WORD &HFEC22200)", rb"[\r\n] *0[\r\n]")
                elif gen == 1:
                    command(b'PLAY MP3 "THEME"', rb"Error : PLAY MP3 requires mcp-gen2")
                command(b'RUN "AUDFALL"', rb"[\r\n]AUDIO FELL THROUGH[\r\n]")
                command(b"PRINT MM.INFO$(SOUND)", off)
                command(b'RUN "AUDCHAIN"', rb"[\r\n]AUDIO RESET PASS[\r\n]")
                command(b'RUN "AUDERROR"', rb"Error : Audio deliberate error")
                command(b"PRINT MM.INFO$(SOUND)", off)
                command(b"PLAY TONE 540, 720")
                command(b'RUN "AUDNEXT"', rb"[\r\n]AUDIO RESET PASS[\r\n]")
                command(b"PLAY TONE 540, 720")
                console.send(b"\x03")
                console.expect(PROMPT)
                command(b"PRINT MM.INFO$(SOUND)", off)
                command(b'PLAY MP3 "THEME"' if mp3 else b"PLAY TONE 540, 720")
                console.send(b"QUIT\r")
                console.expect(rb"Foenix/MCP - /")
                if emulator.wait(timeout=120):
                    raise RuntimeError(f"Emulator exited with {emulator.returncode}")
        finally:
            if emulator.poll() is None:
                emulator.terminate()
                try:
                    emulator.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    emulator.kill()
                    emulator.wait()

    trace = (out / "emulator.log").read_text(errors="replace")
    if not re.search(rf"^headless: {frames} frames, CPU at \$[0-9A-F]+, 0 bus error\(s\)$", trace, re.M):
        raise RuntimeError("Emulator did not finish with zero bus errors")
    result = verify_audio(out / "audio.wav", mp3)
    if gen == 1:
        result += ". Verified PLAY MP3 reports Gen2-only support"
    print(f"mcp-gen{gen} PLAY passed under MCP ({frames} frames, zero bus errors). {result}.", flush=True)


def main():
    build = Path(sys.argv[1]).resolve()
    run = Path(tempfile.mkdtemp(prefix="mcp-audio-", dir=build))
    print(f"Audio regression artifacts: {run}", flush=True)
    failed = False
    for gen in (1, 2):
        try:
            test_port(gen, build, run / f"gen{gen}", gen == 2 and "--mp3" in sys.argv[2:])
        except (OSError, RuntimeError, subprocess.SubprocessError, wave.Error) as error:
            print(f"mcp-gen{gen} failed: {error}\nLogs: {run / f'gen{gen}'}", file=sys.stderr, flush=True)
            failed = True
    return failed


if __name__ == "__main__":
    sys.exit(main())
