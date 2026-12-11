"""Exercise MMBasic under both MCP ROMs using disposable FAT media."""

import os
from pathlib import Path
import re
import shlex
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
from contextlib import ExitStack


HERE = Path(__file__).resolve().parent
FRAMES = 2500
TIMEOUT = 60
BOOT_CONFIG = """TIMEOUT = 6
DEFAULT = 1
1 = $FFC80000 512K "Foenix/MCP"
2 = $FFD00000 512K "EmuTOS"
"""
ROM_NAMES = {
    1: ("block0_lvboot_1.2_k25.bin", "block1_foenixmcp_2.0.26_k25.bin",
        "block2_emutos_k25.bin"),
    2: ("lvboot.bin", "foenixmcp_gen2_b1.bin", "emutos.rom"),
}
INVALID_TYPES = {
    "DUPTYPE.BAS": ("TYPE T\nx AS INTEGER\nX AS FLOAT\nEND TYPE\n",
                    b"Member already defined in TYPE"),
    "OPENDEFS.BAS": ("TYPE Valid\nx AS INTEGER\nEND TYPE\nTYPE Unfinished\nx AS INTEGER\n",
                     b"No matching END TYPE"),
    "CYCLE.BAS": ("TYPE Circular\nchild AS Circular\nEND TYPE\n",
                  b"Unknown member type"),
}


EDITOR_BLOCK = b"".join(
    f"    line {line:04d} abcdefghijklmnopqrstuvwxyz 0123456789\r\n".encode()
    for line in range(900)
)
EDITOR_FILES = {
    "EDITOR.BAS": b"PRINT 35\r\nPRINT 35\r\n",
    "EXPORT.TXT": EDITOR_BLOCK,
    "NOTE.TXT": EDITOR_BLOCK,
    "SEL.TXT": EDITOR_BLOCK.splitlines(keepends=True)[0],
    "RECOVER.TXT": b'PRINT "retained"',
    "FORMAT.BAS": b"FOR i = 1 TO 1\r\n  IF i THEN\r\n    PRINT 42\r\n  ENDIF\r\nNEXT i\r\n",
    "KEYS.TXT": b"First\r\n  zwo",
}


FM_BYTES = bytes(range(256)) * 5 + b"file manager\x00\xff"
FM_FIXTURE = {
    "FMSRC/DATA.BIN": FM_BYTES,
    "FMSRC/BLOCKED.BIN": b"source remains",
    "FMSRC/NEST/INNER.BAS": b'PRINT "FM NEST"\nEND\n',
    "FMSRC/BROKEN.BAS": b'ERROR "FM deliberate"\n',
    "FMSRC/BADLINE.BAS": b"PRINT " + b"a" * 260 + b"\n",
    "FMSRC/HEALTHY.BAS": b'PRINT "FM HEALTHY"\n',
    "FMSRC/LOCKED/FILE.TXT": b"keep",
    "FMDST/DATA.BIN": b"old",
    "FMDST/CANCEL.TXT": b"keep",
    "FMSORT/A.TXT": b"filter and sort",
    "FMSORT/B.BAS": b'PRINT "FM SORT B"\n',
    "FMSORT/C.BAS": b'PRINT "FM SORT C"\n',
}
FM_RESULTS = {
    "FMDST/RENAMED.BIN": FM_BYTES,
    "FMDST/A.TXT": b"filter and sort",
    "FMDST/CANCEL.TXT": b"keep",
    "FMSRC/DATA.BIN": FM_BYTES,
    "FMSRC/BLOCKED.BIN": b"source remains",
    "FMSRC/LOCKED/FILE.TXT": b"keep",
    "FMSRC/NEST/INNER.BAS": b'PRINT "FM EDITED"\r\nPRINT "FM NEST"\r\nEND\r\n',
    "FMDST/ARCHIVE/INNER.BAS": b'PRINT "FM EDITED"\r\nPRINT "FM NEST"\r\nEND\r\n',
}


def emulator_paths(gen, build):
    if gen == 1:
        root = Path(os.environ.get("A2560_GEN1_ROOT", Path.home() / "Projects/a2560-gen1-emu"))
        name = "a2560-gen1-emu"
        roms = root / "roms/k25"
    else:
        root = Path(os.environ.get("A2560_EMU_ROOT", Path.home() / "Projects/A2560Me_Emulator"))
        name = "a2560-gen2-emu"
        roms = root / "roms"
    root = root.expanduser().resolve()
    roms = roms.expanduser().resolve()
    flash = []
    for block, filename in enumerate(ROM_NAMES[gen]):
        path = roms / filename
        if not path.is_file():
            raise RuntimeError(f"Missing emulator ROM {path}")
        flash += ["--block", str(block), str(path)]

    override = os.environ.get(f"A2560_GEN{gen}_BIN")
    if override:
        binary = Path(override).expanduser().resolve(strict=True)
    else:
        binary = root / "build" / name
        if not binary.is_file() and gen == 2:
            binary = root / "build/a2560me_emu"
        if not binary.is_file():
            compiled = build / "emulators" / f"gen{gen}"
            subprocess.run(["cmake", "-S", root, "-B", compiled], check=True)
            subprocess.run(["cmake", "--build", compiled, "--parallel", "4"], check=True)
            binary = compiled / name
            if not binary.is_file() and gen == 2:
                binary = compiled / "a2560me_emu"
    if not os.access(binary, os.X_OK):
        raise RuntimeError(f"Emulator is not executable: {binary}")
    return [str(binary), *flash]


def media(gen, out, pgz):
    card = out / "sd0"
    card.mkdir()
    shutil.copyfile(pgz, card / "BASIC.PGZ")
    for fixture in ("BASELINE.BAS", "STEP2.BAS", "TYPES.BAS", "BUFFERS.BAS", "LONGUART.BAS",
                    "ARRAYS.BAS", "CHAINA.BAS", "CHAINB.BAS", "MATH.BAS", "HEAP.BAS", "BYTECODE.BAS", "VM.BAS"):
        shutil.copyfile(HERE / fixture, card / fixture)
    # Keep a repeated PRINT and an IF at the same offsets across CHAIN.
    # The new program replaces the cached PRINT arguments and IF destination.
    prefix = 'FOR flowIndex%=1 TO 2\n  PRINT "ARG,@";\nNEXT flowIndex%\nPRINT\n'
    branch = "IF 0 THEN\n  INC flowValue%,999\n"
    (card / "FLOWA.BAS").write_text(prefix.replace("@", "A") + branch + 'ENDIF\nCHAIN "FLOWB.BAS"\n')
    (card / "FLOWB.BAS").write_text(
        prefix.replace("@", "B") + branch + '  INC flowValue%,999\nELSE\n  PRINT "FLOW REPLACEMENT PASS"\nENDIF\n'
    )
    for name, (source, _) in INVALID_TYPES.items():
        (card / name).write_text(source)
    chain_target = (HERE / "CHAINB.BAS").read_text()
    (card / "CHAINBAD.BAS").write_text(chain_target.replace("LENGTH 8", "LENGTH 9"))
    (card / "CHAINDUP.BAS").write_text(chain_target + "\nSUB NextStatic\nEND SUB\n")
    (card / "CHAINLONG.BAS").write_text('PRINT "' + "x" * 256 + '"\n')
    (card / "CHAINMEM.BAS").write_text("".join(
        f"TYPE MemTest{i}\n count AS INTEGER\nEND TYPE\n" for i in range(32)
    ))
    (card / "CHAINEND.BAS").write_text('PRINT "["; MM.CMDLINE$; "]"; marker%\n')
    (card / "EDITBLK.TXT").write_bytes(EDITOR_BLOCK.replace(b"    ", b"\t"))
    (card / "HELP.TXT").write_bytes(b"~PRINT\r\nPRINT writes text.\r\n~RUN\r\nRUN starts BASIC.\r\n")
    for name, data in FM_FIXTURE.items():
        file = card / name
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(data)
    for name, timestamp in (("A.TXT", 1640995200), ("B.BAS", 1672531200), ("C.BAS", 1704067200)):
        os.utime(card / "FMSORT" / name, (timestamp, timestamp))
    (card / "FMDST/BLOCKED.BIN").mkdir()
    (card / "FMDST/ARCHIVE").mkdir()
    (card / "FMSRC/EMPTY").mkdir()
    (card / "FIXTURE").mkdir()
    return fat_media(gen, out, card)


def fat_media(gen, out, card):
    # Use raw media so file removal and FAT timestamps can be checked on both.
    sectors = 262144
    if gen == 2:
        boot = out / "sd2"
        boot.mkdir()
        (boot / "boot.cfg").write_text(BOOT_CONFIG)
        image = out / "sd0.img"
        with image.open("wb") as disk:
            disk.truncate(sectors * 512)
        mount = ["--sd0", str(image), "--sd2", str(boot)]
        fat = str(image)
    else:
        # An MBR with one 128 MiB FAT32 partition at the usual LBA 63.
        image = out / "hd0.img"
        start = 63
        mbr = bytearray(512)
        mbr[446], mbr[450] = 0x80, 0x0C
        struct.pack_into("<II", mbr, 454, start, sectors)
        mbr[510:] = b"\x55\xaa"
        with image.open("wb") as disk:
            disk.write(mbr)
            disk.truncate((start + sectors) * 512)
        (card / "BOOT.CFG").write_text(BOOT_CONFIG)
        mount = ["--machine", "k25", "--hd0", str(image)]
        fat = f"{image}@@{start * 512}"
    subprocess.run(["mformat", "-i", fat, "-T", str(sectors), "-F", "::"], check=True)
    subprocess.run(["mcopy", "-s", "-m", "-i", fat, *sorted(card.iterdir()), "::"], check=True)
    return mount, fat


class Peer:
    def __init__(self, port, emulator):
        deadline = time.monotonic() + TIMEOUT
        while emulator.poll() is None and time.monotonic() < deadline:
            try:
                self.socket = socket.create_connection(("127.0.0.1", port), timeout=1)
                break
            except ConnectionRefusedError:
                time.sleep(0.02)
        else:
            raise RuntimeError(f"Emulator did not open TCP {port}")
        self.pending = b""

    def send(self, data):
        self.socket.sendall(data)

    def expect(self, pattern):
        deadline = time.monotonic() + TIMEOUT
        while True:
            match = re.search(pattern, self.pending)
            if match:
                self.pending = self.pending[match.end():]
                return match.group(0)
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                break
            self.socket.settimeout(remaining)
            try:
                data = self.socket.recv(4096)
            except TimeoutError:
                break
            if not data:
                break
            self.pending += data
        raise RuntimeError(f"Expected {pattern!r}; received {self.pending[-500:]!r}")


def editor_checks(console, command):
    prompt = rb"[\r\n]> "
    printed = rb"[\r\n] *34[\r\n]+ *34[\r\n]"
    start = b"\x1b[1;5H"
    end = b"\x1b[4;4~"  # Gen2 MCP Ctrl+End
    paste_start, paste_end = b"\x1b[200~", b"\x1b[201~"
    f1, f2, f4, f5 = b"\x1b[11~", b"\x1b[12~", b"\x1b[14~", b"\x1b[15~"
    f8, f10, f11 = b"\x1b[19~", b"\x1b[21~", b"\x1b[23~"

    console.send(b'EDIT ("EDITOR" + ".BAS")\r' + paste_start +
                 b"PRINT 12\r\nPRINT 12\r\n" + paste_end +
                 b"\x12" + b"12\r" + b"\x06" + b"34\r" +
                 b"\x1b[2;13~" + f8 + start + f11 + f11 + f2)
    console.expect(printed)
    console.expect(prompt)

    # Import, cut, paste and export over 48 KiB without per-character paints.
    console.send(b'EDIT "NOTE.TXT"\r\x0fEDITBLK.TXT\r' + f4 + start + f4 +
                 b"\x16" + f10 + b"EXPORT.TXT\r" + start +
                 b"\x1b[1;2B\x03\x1b[2B\x03\x1b[2;B" + f10 + b"SEL.TXT\r" + f5 + f1)
    console.expect(prompt)
    command(b"RUN", printed)

    # A failed disk write keeps the draft open. Export its selection and discard.
    console.send(b'EDIT "NOSUB/FAIL"\rPRINT "retained"' + f1 + b"\x14" +
                 start + b"\x02RECOVER.TXT\r\x03\x03y")
    console.expect(prompt)
    command(b"RUN", printed)

    # An overlong paste is discarded as one operation. Re-indent the valid draft.
    console.send(b'EDIT "FORMAT"\r' + paste_start +
                 b"FOR i = 1 TO 1\nIF i THEN\nPRINT 42\nENDIF\nNEXT i\n" + paste_end +
                 paste_start + b"x" * 256 + paste_end + b"\x01" + f2)
    console.expect(rb"[\r\n] *42[\r\n]")
    console.expect(prompt)

    # Overtype, unindent, Ctrl navigation aliases, and repeated Home/End.
    console.send(b'EDIT "KEYS.TXT"\r' + paste_start + b"First\n    Two" + paste_end +
                 b"\x0b\x0b\x18\x15" + b"\x1b[2;3~\t\x15\x1a  " +
                 b"\x0e" + b"z" + b"\x04\x13" + b"\x11")
    console.expect(prompt)

    # Cancelling a named edit leaves both the file and program in memory alone.
    console.send(b'EDIT "EDITOR.BAS"\r' + end + b"PRINT 9\r\x03y")
    console.expect(prompt)
    command(b'RUN "EDITOR.BAS"', printed)

    # Save over the existing BASIC file and load the new text at the prompt.
    console.send(b'EDIT "EDITOR.BAS"\r\x1234\r\x0635\r\x07' + f8 + f1)
    console.expect(prompt)
    command(b"RUN", rb"[\r\n] *35[\r\n]+ *35[\r\n]")


def file_manager_checks(console, command):
    prompt = rb"[\r\n]> "
    f1, f2, f4, f5 = b"\x1b[11~", b"\x1b[12~", b"\x1b[14~", b"\x1b[15~"
    refresh, delete = b"\x1b[17~", b"\x1b[3~"
    left, right, home = b"\x13", b"\x04", b"\x15"
    exit_fm = b"\x1b"

    command(b'fm% = 19 : fmDir$ = CWD$')
    # Different panes, an independent right-hand filter, and a cancelled overwrite.
    console.send(b'FM "FMSRC", "FMDST"\r' + f1 + exit_fm +
                 right + b'f*.TXT\r' + left + b'/DATA\r' + f5 + b'n' + exit_fm)
    console.expect(prompt)
    command(b'PRINT fm%; CWD$ = fmDir$', rb"[\r\n] *19 *1[\r\n]")
    command(b'OPEN "FMDST/DATA.BIN" FOR INPUT AS #1')
    command(b'PRINT INPUT$(3,#1)', rb"[\r\n]old[\r\n]")
    command(b'CLOSE #1')

    # Reopen with its prior state, approve overwrite, then rename in the other pane.
    console.send(b'FM\r' + left + b'/DATA\r' + f5 + b'y' +
                 right + b'w/DATA\rrRENAMED.BIN\r' +
                 b'/CANCEL\r' + delete + b'n' + b'/CANCEL\rrRENAMED.BIN\r' + exit_fm)
    console.expect(prompt)
    command(b'PRINT "["; DIR$("FMDST/DATA.BIN", FILE); "]"', rb"[\r\n]\[\][\r\n]")
    command(b'PRINT DIR$("FMDST/RENAMED.BIN", FILE)', rb"[\r\n]RENAMED\.BIN[\r\n]")

    # A failed Go keeps the active directory. Reject a directory destination and
    # a nonempty deletion. Confirm removal of a disposable empty directory.
    console.send(b'FM\r' + left + b'gDOES-NOT-EXIST\r/BLOCKED\r' + f5 +
                 b'/LOCKED\r' + delete + b'/EMPTY\r' + delete + b'y' +
                 b'kFMPROBE\r' + refresh + exit_fm)
    console.expect(prompt)
    command(b'PRINT "["; DIR$("FMSRC/EMPTY", DIR); "]"', rb"[\r\n]\[\][\r\n]")
    command(b'PRINT DIR$("FMDST/BLOCKED.BIN", DIR)', rb"[\r\n]BLOCKED\.BIN[\r\n]")
    # Future MCP builds may support MKDIR. The known ROM failure is also valid.
    command(b'PRINT "["; DIR$("FMSRC/FMPROBE", DIR); "]"', rb"[\r\n]\[(FMPROBE)?\][\r\n]")

    # Enter a directory with the keyboard, run and return after END, then open
    # the same file in EDIT. F1 returns to FM and F2 inside EDIT saves and runs.
    console.send(b'FM\r' + left + b'f*.BAS\r/NEST\r' + f2 + b'/INNER\r' + f2)
    console.expect(rb"[\r\n]FM NEST[\r\n]")
    console.send(b'/INNER\r' + f4 + b'PRINT "FM EDITED"\r' + f1 +
                 b'/INNER\r' + f4 + f2)
    console.expect(rb"[\r\n]FM EDITED[\r\n]+FM NEST[\r\n]")

    # Copy and overwrite between two nested directories, including the
    # staged file and backup paths used by the Gen2 file-open workaround.
    console.send(right + b'gARCHIVE\r' + left + b'/INNER\r' + f5 + f5 + b'y' +
                 right + b'\x08' + left)
    # Return to the parent, recover from a bad load and a BASIC error, and
    # select another .BAS while a .TXT filter hides files in the other pane.
    console.send(b'\x08/BADLINE\r' + f2 + b'/BROKEN\r' + f2)
    console.expect(rb"[\r\n]Error : FM deliberate[\r\n]")
    console.send(b'/HEALTHY\r' + f2)
    console.expect(rb"[\r\n]FM HEALTHY[\r\n]")
    console.send(exit_fm)
    console.expect(prompt)
    command(b'PRINT CWD$', rb"[\r\n]/(hd|sd0)/?[\r\n]")

    # Test real FAT timestamps and extension order by opening the first file
    # after the synthetic parent entry. A filter hides the BASIC files.
    console.send(b'FM "FMSORT", "FMDST"\r' + left + b'ws' + home + b"\x18" + f2)
    console.expect(rb"[\r\n]FM SORT C[\r\n]")
    console.send(b's' + home + b"\x18" + f2)
    console.expect(rb"[\r\n]FM SORT B[\r\n]")
    console.send(b'f*.TXT\r/B\r' + home + b"\x18" + f5 + exit_fm)
    console.expect(prompt)
    command(b'PRINT DIR$("FMDST/A.TXT", FILE)', rb"[\r\n]A\.TXT[\r\n]")
    print("FM directory panes, file operations, sorting, EDIT and RUN passed", flush=True)


def console_checks(console):
    prompt = rb"[\r\n]> "
    result = rb"[\r\n] *42 *[\r\n]"

    def command(data, output=None):
        console.send(data + b"\r")
        if output:
            console.expect(output)
        console.expect(prompt)

    command(b'RUN "STEP2.BAS"', rb"[\r\n]STEP 2 PASS[\r\n]")
    command(b'RUN "FLOWA.BAS"', rb"[\r\n]ARG,AARG,A[\r\n]+ARG,BARG,B[\r\n]+FLOW REPLACEMENT PASS[\r\n]")
    command(b'RUN "MATH.BAS"', rb"[\r\n]INTEGER HELPERS PASS[\r\n]+FPGA INTEGER MATH PASS[\r\n]")
    command(b'RUN "BYTECODE.BAS"', rb"[\r\n]BYTECODE PASS[\r\n]")
    command(b'RUN "VM.BAS"', rb"[\r\n]VM COMPAT PASS[\r\n]")
    command(b'RUN "HEAP.BAS"', rb"[\r\n]HEAP PASS[\r\n]")
    command(b'RUN "BUFFERS.BAS"', rb"[\r\n]SORT AND LONGSTRING PASS[\r\n]")
    command(b'SAVE "BUFFRT.BAS"')
    command(b'RUN "BUFFRT.BAS"', rb"[\r\n]SORT AND LONGSTRING PASS[\r\n]")
    command(b'RUN "ARRAYS.BAS"', rb"[\r\n]ARRAYS PASS[\r\n]")
    command(b'SAVE "ARRAYRT.BAS"')
    command(b'RUN "ARRAYRT.BAS"', rb"[\r\n]ARRAYS PASS[\r\n]")
    command(b'RUN "CHAINA.BAS"', rb"[\r\n]CHAIN PASS[\r\n]")
    command(b"ERASE state")
    command(b"DIM marker% = 22")
    command(b'CHAIN "CHAINEND", "prompt arg"', rb"[\r\n]\[prompt arg\] *22[\r\n]")
    command(b'RUN "CHAINEND"', rb"[\r\n]\[prompt arg\] *0[\r\n]")
    command(b"marker% = 22")
    command(b'CHAIN "CHAINEND"', rb"[\r\n]\[\] *22[\r\n]")
    command(b'RUN "TYPES.BAS"', rb"[\r\n]TYPE PASS[\r\n]")
    command(b'LIST TYPE Point', rb"TYPE POINT[\r\n]+ +X AS INTEGER[\s\S]*?END TYPE  ' size=20 bytes[\r\n]")
    command(b'SAVE "TYPESRT.BAS"')
    command(b'RUN "TYPESRT.BAS"', rb"[\r\n]TYPE PASS[\r\n]")
    for name, (_, message) in INVALID_TYPES.items():
        command(b'RUN "' + name.encode() + b'"', rb"Error : " + message + rb"[\r\n]")
    command(b'RUN "TYPESRT.BAS"', rb"[\r\n]TYPE PASS[\r\n]")
    command(b"NEW")
    command(b"LIST TYPE", rb"[\r\n]No structure types defined[\r\n]")
    console.send(b'EDIT\rPRINT 6*7\r\x17')  # Ctrl+W applies the edit and runs it.
    console.expect(result)
    console.expect(prompt)
    command(b'SAVE "ROUND.BAS"')

    # Cancel a dirty editing session with the editor's own Ctrl+C key path.
    console.send(b"EDIT\rPRINT 0\r\x03y")
    console.expect(prompt)
    command(b'SAVE "KEPT.BAS"')
    command(b"NEW")
    command(b'LOAD "ROUND.BAS"')
    command(b"RUN", result)
    command(b'LOAD "ROUND.BAS", R', result)
    command(b'LOAD "MISSING.BAS"', rb"[\r\n]Error : Cannot open MISSING\.BAS[\r\n]")
    command(b"RUN", result)
    command(b'ERROR "BASELINE PROMPT ERROR"', rb"[\r\n]Error : BASELINE PROMPT ERROR[\r\n]")
    command(b"PRINT 6*7", result)
    editor_checks(console, command)
    file_manager_checks(console, command)
    console.send(b"QUIT\r")
    console.expect(rb"Foenix/MCP - /")


def verify_port(gen, build, out):
    out.mkdir()
    pgz = build / f"mcp-gen{gen}/basic.pgz"
    command = emulator_paths(gen, build)
    # The emulator searches next to its executable for fallback disk images.
    binary = out / Path(command[0]).name
    shutil.copy2(command[0], binary)
    command[0] = str(binary)
    storage, fat = media(gen, out, pgz)
    command += storage + [
        "--nosound", "--console-stdout", "--headless", str(FRAMES), str(out / "screen.bmp"),
        "--keys-at", "300", "1", "--type-at", "650", "--type", "basic.pgz BASELINE.BAS\r",
    ]
    (out / "command.txt").write_text(shlex.join(command) + "\n")
    temp = out / "tmp"
    temp.mkdir()
    console_log, emulator_log = out / "console.log", out / "emulator.log"
    with console_log.open("wb") as stdout, emulator_log.open("wb") as stderr, ExitStack() as peers:
        emulator = subprocess.Popen(command, stdout=stdout, stderr=stderr, cwd=out,
                                    env={**os.environ, "TMPDIR": str(temp)})
        try:
            console = Peer(2562 if gen == 1 else 2560, emulator)
            peers.enter_context(console.socket)
            uarts = (("COM2", 2563),) if gen == 1 else (
                ("COM1", 2562), ("COM2", 2563), ("COM3", 2561),
            )
            serial_peers = []
            for name, port in uarts:
                peer = Peer(port, emulator)
                peers.enter_context(peer.socket)
                serial_peers.append((name, peer))

            console.expect(rb"Foenix/MCP v")
            console.expect(f"mcp-gen{gen}".encode() + rb"[\r\n]")
            for stage in (b"LANGUAGE", b"TIMERS", b"FILES", b"RECOVERY"):
                console.expect(rb"[\r\n]BASELINE " + stage + rb" PASS[\r\n]")

            for name, peer in serial_peers:
                peer.expect(b"MCP-UART-READY")
                packet = b"\x00\xff\x03x"
                peer.send(packet)
                peer.expect(re.escape(packet))
                peer.send(b"first\r\nsecond\n")
                peer.expect(b"MCP-UART-DONE")
                print(f"mcp-gen{gen} {name} binary and text passed", flush=True)

            console.expect(rb"[\r\n]BASELINE UART PASS[\r\n]")
            console.expect(rb"[\r\n]> ")
            console.send(b'RUN "LONGUART.BAS"\r')
            long_packet = bytes(i % 256 for i in range(600))
            for name, peer in serial_peers:
                peer.expect(b"MCP-LONG-READY")
                peer.send(long_packet)
                peer.expect(rb"\A" + re.escape(long_packet + b"END\r\n"))
                print(f"mcp-gen{gen} {name} 600-byte LONGSTRING round trip passed", flush=True)
            console.expect(rb"[\r\n]LONGSTRING UART PASS[\r\n]")
            console.expect(rb"[\r\n]> ")
            console_checks(console)
            if emulator.wait(timeout=2 * TIMEOUT) != 0:
                raise RuntimeError(f"Emulator exited with status {emulator.returncode}")
        finally:
            if emulator.poll() is None:
                emulator.terminate()
                try:
                    emulator.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    emulator.kill()
                    emulator.wait()

    trace = emulator_log.read_text(errors="replace")
    if not re.search(rf"^headless: {FRAMES} frames, .* 0 bus error\(s\)$", trace, re.M):
        raise RuntimeError("Emulator did not complete with zero bus errors and a running CPU")
    saved = out / "results"
    saved.mkdir()
    subprocess.run(["mcopy", "-i", fat, "::ROUND.BAS", "::KEPT.BAS", "::LONGDATA.BIN",
                    *("::" + name for name in EDITOR_FILES), saved], check=True)
    saved_files = {p.name.upper(): p for p in saved.iterdir()}
    original = saved_files["ROUND.BAS"].read_bytes()
    if original.upper().strip() != b"PRINT 6*7" or saved_files["KEPT.BAS"].read_bytes() != original:
        raise RuntimeError("SAVE, LOAD or editor discard did not preserve the expected BASIC source")
    expected_data = bytes(range(256)) * 19 + b"END\r\n"
    if saved_files["LONGDATA.BIN"].read_bytes() != expected_data:
        raise RuntimeError("LONGSTRING PRINT did not preserve the expected disk bytes")
    for name, expected in EDITOR_FILES.items():
        actual = saved_files[name].read_bytes()
        if actual != expected:
            raise RuntimeError(f"{name}: expected {len(expected)} bytes, got {len(actual)} "
                               f"({actual[:100]!r})")
    for name, expected in FM_RESULTS.items():
        entry = saved / name
        entry.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["mcopy", "-i", fat, "::" + name, entry], check=True)
        if entry.read_bytes() != expected:
            raise RuntimeError(f"FM did not preserve the expected bytes of {name}")
    for folder in ("", "FMSRC", "FMDST"):
        listing = subprocess.check_output(["mdir", "-b", "-i", fat, "::/" + folder], text=True)
        names = {Path(entry).name.upper() for entry in listing.splitlines()}
        if any(re.fullmatch(r"MB[A-Z0-9]{6}", name) for name in names):
            raise RuntimeError("Unexpected temporary or backup file")
        if (folder == "FMDST" and "DATA.BIN" in names) or (folder == "FMSRC" and "EMPTY" in names):
            raise RuntimeError("FM did not remove the expected directory entry")
    print(f"mcp-gen{gen} baseline passed under MCP ({FRAMES} frames, zero bus errors)", flush=True)


def main():
    build = Path(sys.argv[1]).resolve()
    run = Path(tempfile.mkdtemp(prefix="mcp-baseline-", dir=build))
    print(f"Baseline artifacts: {run}", flush=True)
    failures = 0
    for gen in ROM_NAMES:
        out = run / f"gen{gen}"
        try:
            verify_port(gen, build, out)
        except (OSError, RuntimeError, subprocess.SubprocessError, KeyError) as err:
            failures += 1
            print(f"mcp-gen{gen} failed: {err}\nLogs: {out}", file=sys.stderr, flush=True)
    return bool(failures)


if __name__ == "__main__":
    sys.exit(main())
