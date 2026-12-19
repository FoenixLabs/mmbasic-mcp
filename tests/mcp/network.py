"""End-to-end acceptance tests for MMBasic TCP/UDP networking on the K25 emulator."""

import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

HERE = Path(__file__).resolve().parent
BUILD_DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("build")
EMU_ROOT = Path(os.environ.get("A2560_GEN1_ROOT", Path.home() / "Projects/a2560-gen1-emu")).resolve()
EMU_BIN = EMU_ROOT / "build/a2560-gen1-emu"
ROMS_DIR = EMU_ROOT / "roms/k25"

BOOT_CONFIG = """TIMEOUT = 1
DEFAULT = 1
1 = $FFC80000 512K "Foenix/MCP"
2 = $FFD00000 512K "EmuTOS"
"""

# Forwarded host ports -> guest ports
HOST_TCP_PORT = 19000
GUEST_TCP_PORT = 9000
HOST_UDP_PORT = 19001
GUEST_UDP_PORT = 9001


class ConsolePeer:
    def __init__(self, port, emu, timeout=30.0):
        deadline = time.monotonic() + timeout
        while emu.poll() is None and time.monotonic() < deadline:
            try:
                self.sock = socket.create_connection(("127.0.0.1", port), timeout=1.0)
                self.sock.settimeout(0.2)
                self.buf = bytearray()
                return
            except ConnectionRefusedError:
                time.sleep(0.05)
        raise RuntimeError(f"Emulator did not open console TCP port {port}")

    def close(self):
        self.sock.close()

    def send(self, data: bytes):
        self.sock.sendall(data)

    def read_until(self, needle: bytes, timeout=25.0) -> bytes:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            idx = self.buf.find(needle)
            if idx != -1:
                end = idx + len(needle)
                out = bytes(self.buf[:end])
                del self.buf[:end]
                return out
            try:
                chunk = self.sock.recv(4096)
                if not chunk:
                    break
                self.buf.extend(chunk)
            except socket.timeout:
                continue
        raise TimeoutError(f"Timed out waiting for {needle!r}; buffered:\n{self.buf.decode('latin1', 'replace')}")


def make_sd_dir(out_dir: Path, pgz: Path, bas_files: dict[str, str]) -> Path:
    card = out_dir / "sd0"
    card.mkdir()
    shutil.copyfile(pgz, card / "BASIC.PGZ")
    (card / "BOOT.CFG").write_text(BOOT_CONFIG)
    for name, content in bas_files.items():
        (card / name).write_text(content.replace("\n", "\r\n"))
    return card


def start_http_server():
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", 0))
    srv.listen(4)
    port = srv.getsockname()[1]
    stop = threading.Event()

    def serve():
        srv.settimeout(0.2)
        while not stop.is_set():
            try:
                conn, _ = srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            with conn:
                conn.settimeout(2.0)
                try:
                    req = conn.recv(4096)
                except OSError:
                    req = b""
                if b"BIG" in req:
                    body = b"A" * 300 + b"\r\nENDLINE\r\n"
                    conn.sendall(body)
                elif b"LINES" in req:
                    conn.sendall(b"FIRST LINE\r\nSECOND,42\r\nTHIRD\n")
                else:
                    conn.sendall(b"HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\nHELLO FROM HTTP")

    t = threading.Thread(target=serve, daemon=True)
    t.start()
    return srv, port, stop


def start_udp_echo_server():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]
    stop = threading.Event()

    def serve():
        sock.settimeout(0.2)
        while not stop.is_set():
            try:
                data, addr = sock.recvfrom(2048)
            except socket.timeout:
                continue
            except OSError:
                break
            sock.sendto(b"SRV:" + data, addr)

    t = threading.Thread(target=serve, daemon=True)
    t.start()
    return sock, port, stop


def main():
    pgz = BUILD_DIR / "mcp-gen1/basic.pgz"
    if not pgz.is_file():
        raise RuntimeError(f"Missing {pgz}; run make mcp-gen1 first")

    http_srv, http_port, http_stop = start_http_server()
    udp_srv, udp_port, udp_stop = start_udp_echo_server()

    # Check if external example.com:80 is reachable from host so we know whether to test DNS+internet too
    can_reach_example = False
    try:
        with socket.create_connection(("example.com", 80), timeout=2.0):
            can_reach_example = True
    except OSError:
        can_reach_example = False
    print(f"Host servers: HTTP 127.0.0.1:{http_port}, UDP 127.0.0.1:{udp_port}, example.com reachable={can_reach_example}")

    t1_bas = f"""
' Test 1: TCP Client, Timeout, NONBLOCK, HTTP fetch, LINE INPUT, INPUT, String safety, Broken write
PRINT "=== TEST 1 START ==="

' 1a. Blocking timeout to blackhole IP (10.255.255.1:81)
TIMER = 0
ON ERROR SKIP 1
OPEN "tcp:10.255.255.1:81,TIMEOUT=500" FOR RANDOM AS #1
IF MM.ERRNO = 0 THEN ERROR "expected timeout error"
t1% = TIMER
PRINT "TIMEOUT_MS="; t1%; " ERR="; MM.ERRNO; " MSG="; MM.ERRMSG$
IF t1% < 200 OR t1% > 4000 THEN ERROR "timeout duration out of range"
ON ERROR CLEAR

' Verify channel #1 was NOT leaked by opening it for local HTTP
OPEN "tcp:10.0.2.2:{http_port},TIMEOUT=3000" FOR RANDOM AS #1
IF PEER$(#1) <> "10.0.2.2:{http_port}" THEN ERROR "wrong peer: " + PEER$(#1)
PRINT #1, "GET / HTTP/1.0"
PRINT #1, ""
resp$ = ""
DO WHILE EOF(#1) = 0
  IF LOC(#1) > 0 THEN
    resp$ = resp$ + INPUT$(255, #1)
  ELSE
    PAUSE 10
  ENDIF
LOOP
IF EOF(#1) <> 1 THEN ERROR "expected EOF=1"
IF INSTR(resp$, "HELLO FROM HTTP") = 0 THEN ERROR "bad HTTP response: " + resp$
' Writing to disconnected TCP socket must set MM.ERRNO
ON ERROR SKIP 1
PRINT #1, "SHOULD FAIL"
IF MM.ERRNO = 0 THEN ERROR "expected error writing to closed TCP socket"
ON ERROR CLEAR
CLOSE #1
PRINT "T1_HTTP_LOCAL=PASS"

' 1b. NONBLOCK connect with timeout to blackhole IP
TIMER = 0
OPEN "tcp:10.255.255.1:81,TIMEOUT=400,NONBLOCK" FOR RANDOM AS #2
t_open% = TIMER
IF t_open% > 250 THEN ERROR "NONBLOCK open blocked too long"
IF EOF(#2) <> 0 THEN ERROR "NONBLOCK initial EOF should be 0"
DO WHILE EOF(#2) = 0
  PAUSE 16
  IF TIMER > 3000 THEN ERROR "NONBLOCK timeout did not transition EOF to 1"
LOOP
IF EOF(#2) <> 1 THEN ERROR "NONBLOCK final EOF should be 1"
CLOSE #2
PRINT "T1_NONBLOCK_TIMEOUT=PASS"

' 1c. LINE INPUT # and INPUT # over TCP stream
OPEN "tcp:10.0.2.2:{http_port},TIMEOUT=3000" FOR RANDOM AS #1
PRINT #1, "LINES";
LINE INPUT #1, l1$
INPUT #1, w$, n%
LINE INPUT #1, l3$
CLOSE #1
IF l1$ <> "FIRST LINE" OR w$ <> "SECOND" OR n% <> 42 OR l3$ <> "THIRD" THEN
  ERROR "LINE/INPUT mismatch: [" + l1$ + "][" + w$ + "][" + STR$(n%) + "][" + l3$ + "]"
ENDIF
PRINT "T1_LINE_INPUT=PASS"

' 1d. String safety: LOC() > 255, INPUT$(255, #1) never overflows
OPEN "tcp:10.0.2.2:{http_port},TIMEOUT=3000" FOR RANDOM AS #1
PRINT #1, "BIG";
PAUSE 100
chunk$ = INPUT$(255, #1)
IF LEN(chunk$) > 255 THEN ERROR "chunk > 255"
rest$ = ""
DO WHILE EOF(#1) = 0
  IF LOC(#1) > 0 THEN rest$ = rest$ + INPUT$(255, #1) ELSE PAUSE 10
LOOP
CLOSE #1
IF LEN(chunk$) + LEN(rest$) <> 311 THEN ERROR "bad total len: " + STR$(LEN(chunk$) + LEN(rest$))
PRINT "T1_STR_SAFETY=PASS"

' 1e. Connected UDP with LOCAL=
OPEN "udp:10.0.2.2:{udp_port},LOCAL=9005" FOR RANDOM AS #3
PRINT #3, "HELLOUDP";
t0% = TIMER
DO WHILE LOC(#3) = 0
  PAUSE 10
  IF TIMER - t0% > 3000 THEN ERROR "connected UDP timeout"
LOOP
u$ = INPUT$(255, #3)
IF u$ <> "SRV:HELLOUDP" THEN ERROR "connected UDP bad reply: " + u$
IF PEER$(#3) <> "10.0.2.2:{udp_port}" THEN ERROR "connected UDP bad peer: " + PEER$(#3)
CLOSE #3
PRINT "T1_UDP_CONN=PASS"

' 1f. IPv6 rejection cleanly reports MM.ERRNO
ON ERROR SKIP 1
OPEN "tcp:[::1]:80" FOR RANDOM AS #4
IF MM.ERRNO = 0 THEN ERROR "expected IPv6 error"
ON ERROR CLEAR
PRINT "T1_IPV6_ERR=PASS"

' 1g. Broadcast test (Test 4)
ON ERROR SKIP 1
OPEN "udp:255.255.255.255:9002" FOR OUTPUT AS #5
IF MM.ERRNO = 0 THEN ERROR "expected broadcast permission error"
ON ERROR CLEAR
OPEN "udp:255.255.255.255:9002,BROADCAST" FOR OUTPUT AS #5
PRINT #5, "BCAST_PAYLOAD";
CLOSE #5
PRINT "T4_BROADCAST=PASS"
"""

    if can_reach_example:
        t1_bas += """
' 1h. Real DNS + HTTP to example.com:80
OPEN "tcp:example.com:80,TIMEOUT=5000" FOR RANDOM AS #1
PRINT #1, "GET / HTTP/1.0"
PRINT #1, "Host: example.com"
PRINT #1, ""
ex$ = ""
DO WHILE EOF(#1) = 0
  IF LOC(#1) > 0 THEN
    c$ = INPUT$(255, #1)
    IF LEN(ex$) < 200 THEN ex$ = ex$ + LEFT$(c$, 200 - LEN(ex$))
  ELSE
    PAUSE 16
  ENDIF
LOOP
CLOSE #1
IF INSTR(ex$, "HTTP/1.") = 0 THEN ERROR "example.com bad HTTP: " + ex$
PRINT "T1_EXAMPLE_COM=PASS"
"""

    t1_bas += """
PRINT "=== TEST 1 DONE ==="
END
"""

    t2_bas = f"""
' Test 2: TCP Multi-Client Server
PRINT "=== TEST 2 START ==="
OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
IF PEER$(#1) <> "0.0.0.0:{GUEST_TCP_PORT}" THEN ERROR "listener peer: " + PEER$(#1)
IF LOC(#1) <> 0 OR EOF(#1) <> 0 OR ACCEPT(#1) <> 0 THEN ERROR "listener initial state"

' Invalid ops on TCP listener
ON ERROR SKIP 1
PRINT #1, "NOPE"
IF MM.ERRNO = 0 THEN ERROR "PRINT on listener should fail"
ON ERROR SKIP 1
x$ = INPUT$(1, #1)
IF MM.ERRNO = 0 THEN ERROR "INPUT$ on listener should fail"
ON ERROR CLEAR

PRINT "T2_READY"

c1% = 0 : c2% = 0
DO WHILE c1% = 0 OR c2% = 0
  IF LOC(#1) > 0 THEN
    nc% = ACCEPT(#1)
    IF nc% > 0 THEN
      IF c1% = 0 THEN c1% = nc% ELSE c2% = nc%
    ENDIF
  ENDIF
  PAUSE 10
LOOP

IF c1% <> 2 OR c2% <> 3 THEN ERROR "unexpected channels: " + STR$(c1%) + "," + STR$(c2%)
p1$ = PEER$(#c1%)
p2$ = PEER$(#c2%)
PRINT "T2_PEERS="; p1$; "|"; p2$
IF p1$ = "" OR p2$ = "" OR p1$ = p2$ THEN ERROR "peers not distinct"

' PEER$ target-set on TCP must error
ON ERROR SKIP 1
PEER$(#c1%, "10.0.2.2:9999")
IF MM.ERRNO = 0 THEN ERROR "PEER$ set on TCP should fail"
ON ERROR CLEAR

' Echo loop until both disconnect
d1% = 0 : d2% = 0
DO WHILE d1% = 0 OR d2% = 0
  IF d1% = 0 THEN
    IF LOC(#c1%) > 0 THEN
      s$ = INPUT$(255, #c1%)
      PRINT #c1%, "C1:" + s$;
    ELSEIF EOF(#c1%) = 1 THEN
      d1% = 1
      PRINT "T2_C1_EOF"
    ENDIF
  ENDIF
  IF d2% = 0 THEN
    IF LOC(#c2%) > 0 THEN
      s$ = INPUT$(255, #c2%)
      PRINT #c2%, "C2:" + s$;
    ELSEIF EOF(#c2%) = 1 THEN
      d2% = 1
      PRINT "T2_C2_EOF"
    ENDIF
  ENDIF
  PAUSE 10
LOOP

CLOSE #c1%, #c2%, #1
PRINT "=== TEST 2 DONE ==="
END
"""

    t3_bas = f"""
' Test 3: UDP Echo & Multi-Peer Reply
PRINT "=== TEST 3 START ==="
OPEN "udp::{GUEST_UDP_PORT}" FOR RANDOM AS #1
IF PEER$(#1) <> "" OR EOF(#1) <> 0 OR LOC(#1) <> 0 THEN ERROR "udp initial state"
PRINT "T3_READY"

count% = 0
p1$ = "" : p2$ = ""
DO WHILE count% < 3
  n% = LOC(#1)
  IF n% > 0 THEN
    IF count% < 2 THEN
      msg$ = INPUT$(255, #1)
      sender$ = PEER$(#1)
      IF count% = 0 THEN p1$ = sender$ ELSE p2$ = sender$
      PEER$(#1, sender$)
      PRINT #1, "ECHO:" + msg$;
    ELSE
      ' Third datagram: test truncation of remainder in INPUT$(4, #1)
      msg$ = INPUT$(4, #1)
      sender$ = PEER$(#1)
      IF LOC(#1) <> 0 THEN ERROR "remainder should be discarded"
      PEER$(#1, sender$)
      PRINT #1, "TRUNC:" + msg$;
    ENDIF
    INC count%
  ELSE
    PAUSE 10
  ENDIF
LOOP

IF p1$ = "" OR p2$ = "" OR p1$ = p2$ THEN ERROR "UDP senders not distinct: " + p1$ + " vs " + p2$
PRINT "T3_PEERS="; p1$; "|"; p2$
CLOSE #1
PRINT "=== TEST 3 DONE ==="
END
"""

    t5_bas = f"""
' Test 5: Event-Driven ON SOCKET Server & MM.SOCKET%
PRINT "=== TEST 5 START ==="
DIM INTEGER accepted%, closed%, loop_ticks%, seen_c%(10)
IF MM.SOCKET% <> 0 THEN ERROR "MM.SOCKET% outside callback must be 0"

OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
ON SOCKET #1, OnAccept
PRINT "T5_READY"

DO WHILE closed% < 2
  IF MM.SOCKET% <> 0 THEN ERROR "MM.SOCKET% leaked into main loop"
  INC loop_ticks%
  PAUSE 16
LOOP

ON SOCKET #1, 0
CLOSE #1
IF accepted% <> 2 OR closed% <> 2 OR loop_ticks% < 1 THEN
  ERROR "T5 counts bad: acc=" + STR$(accepted%) + " cls=" + STR$(closed%) + " ticks=" + STR$(loop_ticks%)
ENDIF
PRINT "T5_TICKS="; loop_ticks%
PRINT "=== TEST 5 DONE ==="
END

SUB OnAccept
  LOCAL l% = MM.SOCKET%
  IF l% <> 1 THEN ERROR "OnAccept wrong MM.SOCKET%: " + STR$(l%)
  LOCAL c% = ACCEPT(#l%)
  IF c% > 0 THEN
    INC accepted%
    ON SOCKET #c%, OnData
  ENDIF
END SUB

SUB OnData
  LOCAL c% = MM.SOCKET%
  IF c% < 2 OR c% > 10 THEN ERROR "OnData wrong MM.SOCKET%: " + STR$(c%)
  IF LOC(#c%) > 0 THEN
    LOCAL s$ = INPUT$(255, #c%)
    PRINT #c%, "IRQ" + STR$(c%) + ":" + s$;
  ENDIF
  IF EOF(#c%) = 1 THEN
    CLOSE #c%
    INC closed%
  ENDIF
END SUB
"""

    t6_bas = f"""
' Test 6: Immediate Port Reuse after Ctrl+C / END / CLEAR
OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
OPEN "udp::{GUEST_UDP_PORT}" FOR RANDOM AS #2
ON SOCKET #1, DummyHandler
ON SOCKET #2, DummyHandler
PRINT "T6_BOUND"
DO
  PAUSE 16
LOOP

SUB DummyHandler
END SUB
"""

    t6b_bas = f"""
' Test 6b: CLEAR and END release ports immediately
OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
OPEN "udp::{GUEST_UDP_PORT}" FOR RANDOM AS #2
CLEAR
OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
OPEN "udp::{GUEST_UDP_PORT}" FOR RANDOM AS #2
PRINT "T6_CLEAR_REBIND=PASS"
END
"""

    t7_bas = f"""
' Test 7: Edge cases — ACCEPT() = -1 when channels full, level-triggered ON SOCKET,
'         UDP ON SOCKET + LINE INPUT # + INPUT #, NONBLOCK ON SOCKET, unhandled ERROR cleanup
PRINT "=== TEST 7 START ==="

' 7a. NONBLOCK connect success + ON SOCKET callback
DIM INTEGER nb_fired%, nb_eof%
OPEN "tcp:10.0.2.2:{http_port},TIMEOUT=3000,NONBLOCK" FOR RANDOM AS #1
ON SOCKET #1, OnNb
DO WHILE nb_fired% = 0
  PAUSE 16
LOOP
ON SOCKET #1, 0
PRINT #1, "GET / HTTP/1.0"
PRINT #1, ""
nb_resp$ = ""
DO WHILE EOF(#1) = 0
  IF LOC(#1) > 0 THEN nb_resp$ = nb_resp$ + INPUT$(255, #1) ELSE PAUSE 10
LOOP
CLOSE #1
IF INSTR(nb_resp$, "HELLO FROM HTTP") = 0 THEN ERROR "7a bad resp"
PRINT "T7_NB_IRQ=PASS"

' 7b. Level-triggered ON SOCKET (partial drain re-fires until drained)
DIM INTEGER lvl_calls%
DIM STRING lvl_acc$
OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
PRINT "T7B_READY"
DO WHILE LOC(#1) = 0
  PAUSE 10
LOOP
c% = ACCEPT(#1)
IF c% <> 2 THEN ERROR "7b accept failed"
ON SOCKET #c%, OnPartial
DO WHILE LEN(lvl_acc$) < 6
  PAUSE 10
LOOP
ON SOCKET #c%, 0
CLOSE #c%, #1
IF lvl_acc$ <> "ABCDEF" OR lvl_calls% < 3 THEN
  ERROR "7b level trigger failed: acc=" + lvl_acc$ + " calls=" + STR$(lvl_calls%)
ENDIF
PRINT "T7_LEVEL_TRIG=PASS"

' 7c. ACCEPT() returns -1 when all 10 file channels are full
OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
FOR i% = 2 TO 8
  OPEN "BOOT.CFG" FOR INPUT AS #i%
NEXT i%
OPEN "COM2:baud=9600" AS #9
OPEN "udp::9099" FOR RANDOM AS #10
PRINT "T7C_READY"
DO WHILE LOC(#1) = 0
  PAUSE 10
LOOP
full_rc% = ACCEPT(#1)
FOR i% = 2 TO 10
  CLOSE #i%
NEXT i%
CLOSE #1
IF full_rc% <> -1 THEN ERROR "7c expected ACCEPT=-1, got " + STR$(full_rc%)
PRINT "T7_ACCEPT_FULL=PASS"

' 7d. UDP ON SOCKET + LINE INPUT # + INPUT #
DIM INTEGER udp_irq%
OPEN "udp::{GUEST_UDP_PORT}" FOR RANDOM AS #1
ON SOCKET #1, OnUdp
PRINT "T7D_READY"
DO WHILE udp_irq% = 0
  PAUSE 10
LOOP
ON SOCKET #1, 0
LINE INPUT #1, uline$
INPUT #1, ua$, ub%
CLOSE #1
IF uline$ <> "UDP LINE ONE" OR ua$ <> "ITEM" OR ub% <> 99 THEN
  ERROR "7d udp line/input bad: [" + uline$ + "][" + ua$ + "][" + STR$(ub%) + "]"
ENDIF
PRINT "T7_UDP_IRQ_LINE=PASS"

PRINT "=== TEST 7 DONE ==="
END

SUB OnNb
  IF MM.SOCKET% = 1 THEN nb_fired% = 1
END SUB

SUB OnPartial
  LOCAL ch% = MM.SOCKET%
  IF LOC(#ch%) > 0 THEN
    lvl_acc$ = lvl_acc$ + INPUT$(2, #ch%)
    INC lvl_calls%
  ENDIF
END SUB

SUB OnUdp
  LOCAL ch% = MM.SOCKET%
  IF ch% = 1 AND LOC(#ch%) > 0 THEN
    LOCAL msg$ = INPUT$(255, #ch%)
    LOCAL who$ = PEER$(#ch%)
    PEER$(#ch%, who$)
    PRINT #ch%, "UIRQ:" + msg$;
    udp_irq% = 1
  ENDIF
END SUB
"""

    t7err_bas = f"""
OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1
OPEN "udp::{GUEST_UDP_PORT}" FOR RANDOM AS #2
ON SOCKET #1, ErrSub
ERROR "DELIBERATE BOOM"
SUB ErrSub
END SUB
"""

    bas_files = {
        "T1.BAS": t1_bas,
        "T2.BAS": t2_bas,
        "T3.BAS": t3_bas,
        "T5.BAS": t5_bas,
        "T6.BAS": t6_bas,
        "T6B.BAS": t6b_bas,
        "T7.BAS": t7_bas,
        "T7ERR.BAS": t7err_bas,
    }

    with tempfile.TemporaryDirectory() as tmp:
        out_dir = Path(tmp)
        sd_dir = make_sd_dir(out_dir, pgz, bas_files)
        cmd = [
            str(EMU_BIN),
            "--machine", "k25",
            "--block", "0", str(ROMS_DIR / "block0_lvboot_1.2_k25.bin"),
            "--block", "1", str(ROMS_DIR / "block1_foenixmcp_2.0.26_k25.bin"),
            "--block", "2", str(ROMS_DIR / "block2_emutos_k25.bin"),
            "--sd0", str(sd_dir),
            "--net-fwd", f"tcp:{HOST_TCP_PORT}:{GUEST_TCP_PORT}",
            "--net-fwd", f"udp:{HOST_UDP_PORT}:{GUEST_UDP_PORT}",
            "--headless", "120000", str(out_dir / "screen.bmp"),
            "--nosound",
            "--keys-at", "250", "SET CONSOLE COM1\n/sd/basic.pgz\n",
        ]
        emu = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        console = None
        try:
            console = ConsolePeer(2562, emu)
            console.read_until(b"> ", timeout=25.0)
            print("MMBasic started.")
            console.send(b'CHDIR "/sd"\r')
            console.read_until(b"> ", timeout=10.0)

            # --- Run Test 1 (+ Test 4) ---
            console.send(b'RUN "T1.BAS"\r')
            out1 = console.read_until(b"> ", timeout=30.0).decode("latin1", "replace")
            print(out1)
            assert "=== TEST 1 DONE ===" in out1, f"Test 1 failed:\n{out1}"
            assert "T4_BROADCAST=PASS" in out1, f"Test 4 failed:\n{out1}"
            if can_reach_example:
                assert "T1_EXAMPLE_COM=PASS" in out1, f"example.com failed:\n{out1}"

            # --- Run Test 2: Multi-client TCP server ---
            console.send(b'RUN "T2.BAS"\r')
            out2a = console.read_until(b"T2_READY", timeout=15.0).decode("latin1", "replace")
            print(out2a)
            s1 = socket.create_connection(("127.0.0.1", HOST_TCP_PORT), timeout=5.0)
            s2 = socket.create_connection(("127.0.0.1", HOST_TCP_PORT), timeout=5.0)
            s1.settimeout(5.0)
            s2.settimeout(5.0)
            s1.sendall(b"alpha")
            s2.sendall(b"beta")
            r1 = s1.recv(64)
            r2 = s2.recv(64)
            print(f"TCP client replies: r1={r1!r}, r2={r2!r}")
            assert {r1, r2} == {b"C1:alpha", b"C2:beta"} or {r1, r2} == {b"C2:alpha", b"C1:beta"}, f"Unexpected echoes: {r1!r}, {r2!r}"
            s1.close()
            time.sleep(0.2)
            s2.close()
            out2b = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            print(out2b)
            assert "=== TEST 2 DONE ===" in out2b, f"Test 2 failed:\n{out2b}"

            # --- Run Test 3: UDP Echo & Multi-Peer Reply ---
            console.send(b'RUN "T3.BAS"\r')
            out3a = console.read_until(b"T3_READY", timeout=15.0).decode("latin1", "replace")
            print(out3a)
            u1 = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            u2 = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            u1.settimeout(5.0)
            u2.settimeout(5.0)
            u1.bind(("127.0.0.1", 0))
            u2.bind(("127.0.0.1", 0))
            u1.sendto(b"PING1", ("127.0.0.1", HOST_UDP_PORT))
            ur1, _ = u1.recvfrom(1024)
            u2.sendto(b"PING2", ("127.0.0.1", HOST_UDP_PORT))
            ur2, _ = u2.recvfrom(1024)
            u1.sendto(b"1234567890", ("127.0.0.1", HOST_UDP_PORT))
            ur3, _ = u1.recvfrom(1024)
            u1.close()
            u2.close()
            print(f"UDP replies: ur1={ur1!r}, ur2={ur2!r}, ur3={ur3!r}")
            assert ur1 == b"ECHO:PING1", f"Bad ur1: {ur1!r}"
            assert ur2 == b"ECHO:PING2", f"Bad ur2: {ur2!r}"
            assert ur3 == b"TRUNC:1234", f"Bad ur3: {ur3!r}"
            out3b = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            print(out3b)
            assert "=== TEST 3 DONE ===" in out3b, f"Test 3 failed:\n{out3b}"

            # --- Run Test 5: Event-Driven ON SOCKET Server ---
            console.send(b'RUN "T5.BAS"\r')
            out5a = console.read_until(b"T5_READY", timeout=15.0).decode("latin1", "replace")
            print(out5a)
            s1 = socket.create_connection(("127.0.0.1", HOST_TCP_PORT), timeout=5.0)
            s2 = socket.create_connection(("127.0.0.1", HOST_TCP_PORT), timeout=5.0)
            s1.settimeout(5.0)
            s2.settimeout(5.0)
            s1.sendall(b"one")
            s2.sendall(b"two")
            ir1 = s1.recv(64)
            ir2 = s2.recv(64)
            print(f"ON SOCKET replies: ir1={ir1!r}, ir2={ir2!r}")
            assert ir1.startswith(b"IRQ") and ir1.endswith(b":one"), f"Bad ir1: {ir1!r}"
            assert ir2.startswith(b"IRQ") and ir2.endswith(b":two"), f"Bad ir2: {ir2!r}"
            assert ir1[:4] != ir2[:4], f"Expected distinct MM.SOCKET% IDs: {ir1!r} vs {ir2!r}"
            s1.close()
            s2.close()
            out5b = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            print(out5b)
            assert "=== TEST 5 DONE ===" in out5b, f"Test 5 failed:\n{out5b}"

            # --- Run Test 6: Immediate Port Reuse after Ctrl+C ---
            console.send(b'RUN "T6.BAS"\r')
            console.read_until(b"T6_BOUND", timeout=15.0)
            time.sleep(0.1)
            console.send(b"\x03")  # Ctrl+C
            console.read_until(b"> ", timeout=10.0)
            # Re-run immediately!
            console.send(b'RUN\r')
            console.read_until(b"T6_BOUND", timeout=15.0)
            time.sleep(0.1)
            console.send(b"\x03")
            console.read_until(b"> ", timeout=10.0)
            # Test CLEAR and END release too
            console.send(b'RUN "T6B.BAS"\r')
            out6b = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            print(out6b)
            assert "T6_CLEAR_REBIND=PASS" in out6b, f"Test 6b failed:\n{out6b}"
            # Re-run T6B immediately after END
            console.send(b'RUN\r')
            out6c = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            assert "T6_CLEAR_REBIND=PASS" in out6c, f"Test 6c (post-END rebind) failed:\n{out6c}"
            print("=== TEST 6 DONE ===")

            # --- Run Test 7: Edge cases ---
            console.send(b'RUN "T7.BAS"\r')
            out7a = console.read_until(b"T7B_READY", timeout=20.0).decode("latin1", "replace")
            print(out7a)
            assert "T7_NB_IRQ=PASS" in out7a, f"7a failed:\n{out7a}"
            sb = socket.create_connection(("127.0.0.1", HOST_TCP_PORT), timeout=5.0)
            sb.sendall(b"ABCDEF")
            out7b = console.read_until(b"T7C_READY", timeout=15.0).decode("latin1", "replace")
            sb.close()
            print(out7b)
            assert "T7_LEVEL_TRIG=PASS" in out7b, f"7b failed:\n{out7b}"
            sc = socket.create_connection(("127.0.0.1", HOST_TCP_PORT), timeout=5.0)
            out7c = console.read_until(b"T7D_READY", timeout=15.0).decode("latin1", "replace")
            sc.close()
            print(out7c)
            assert "T7_ACCEPT_FULL=PASS" in out7c, f"7c failed:\n{out7c}"
            ud = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            ud.settimeout(5.0)
            ud.bind(("127.0.0.1", 0))
            ud.sendto(b"HI", ("127.0.0.1", HOST_UDP_PORT))
            ur, _ = ud.recvfrom(1024)
            assert ur == b"UIRQ:HI", f"7d UDP IRQ bad reply: {ur!r}"
            time.sleep(0.1)
            ud.sendto(b"UDP LINE ONE\r\nEXTRA", ("127.0.0.1", HOST_UDP_PORT))
            time.sleep(0.1)
            ud.sendto(b"ITEM,99\r\n", ("127.0.0.1", HOST_UDP_PORT))
            ud.close()
            out7d = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            print(out7d)
            assert "=== TEST 7 DONE ===" in out7d, f"Test 7 failed:\n{out7d}"

            # Test unhandled ERROR releases ports & handlers immediately, and NEW releases interactive sockets
            console.send(b'RUN "T7ERR.BAS"\r')
            out_err = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            assert "DELIBERATE BOOM" in out_err
            console.send(b'RUN "T6B.BAS"\r')
            out_rebind = console.read_until(b"> ", timeout=15.0).decode("latin1", "replace")
            assert "T6_CLEAR_REBIND=PASS" in out_rebind, f"Post-ERROR rebind failed:\n{out_rebind}"
            # Interactive OPEN + NEW releases port
            console.send(f'OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1\r'.encode())
            console.read_until(b"> ", timeout=10.0)
            console.send(b"NEW\r")
            console.read_until(b"> ", timeout=10.0)
            console.send(f'OPEN "tcp::{GUEST_TCP_PORT}" FOR RANDOM AS #1 : CLOSE #1 : PRINT "NEW_REBIND=PASS"\r'.encode())
            out_new = console.read_until(b"> ", timeout=10.0).decode("latin1", "replace")
            assert "NEW_REBIND=PASS" in out_new, f"Post-NEW rebind failed:\n{out_new}"
            print("=== TEST 7 & ERROR/NEW REBIND DONE ===")

            console.send(b"QUIT\r")
            print("ALL NETWORK ACCEPTANCE TESTS PASSED!")
        finally:
            if console:
                console.close()
            emu.terminate()
            try:
                emu.wait(timeout=3)
            except subprocess.TimeoutExpired:
                emu.kill()
            http_stop.set()
            udp_stop.set()
            http_srv.close()
            udp_srv.close()


if __name__ == "__main__":
    main()
