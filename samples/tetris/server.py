#!/usr/bin/env python3
"""Atari-style 2-Player Tetris Lobby & Visual Relay Server for Foenix/MCP MMBasic.

Both Foenix/MCP clients connect outbound over TCP (NAT-friendly).
Players pick opponents from a shared lobby and exchange lightweight board,
piece, HUD, and garbage-attack updates in real time.

Usage:
    python3 server.py [--host 0.0.0.0] [--port 9000] [--bot]
"""

import argparse
import asyncio
from dataclasses import dataclass, field
import random
import re
import time
from typing import Dict, List, Optional, Tuple


# Standard 7 tetrominoes (1..7: I, O, T, S, Z, J, L), 4 rotations each.
# Coordinates match TETRIS.BAS exactly so P <type> <rot> <x> <y> renders identically!
SHAPES: Dict[int, List[List[Tuple[int, int]]]] = {
    1: [  # I (Cyan)
        [(0, 1), (1, 1), (2, 1), (3, 1)],
        [(2, 0), (2, 1), (2, 2), (2, 3)],
        [(0, 2), (1, 2), (2, 2), (3, 2)],
        [(1, 0), (1, 1), (1, 2), (1, 3)],
    ],
    2: [  # O (Yellow)
        [(1, 0), (2, 0), (1, 1), (2, 1)],
        [(1, 0), (2, 0), (1, 1), (2, 1)],
        [(1, 0), (2, 0), (1, 1), (2, 1)],
        [(1, 0), (2, 0), (1, 1), (2, 1)],
    ],
    3: [  # T (Magenta)
        [(1, 0), (0, 1), (1, 1), (2, 1)],
        [(1, 0), (1, 1), (2, 1), (1, 2)],
        [(0, 1), (1, 1), (2, 1), (1, 2)],
        [(1, 0), (0, 1), (1, 1), (1, 2)],
    ],
    4: [  # S (Green)
        [(1, 0), (2, 0), (0, 1), (1, 1)],
        [(1, 0), (1, 1), (2, 1), (2, 2)],
        [(1, 1), (2, 1), (0, 2), (1, 2)],
        [(0, 0), (0, 1), (1, 1), (1, 2)],
    ],
    5: [  # Z (Red)
        [(0, 0), (1, 0), (1, 1), (2, 1)],
        [(2, 0), (1, 1), (2, 1), (1, 2)],
        [(0, 1), (1, 1), (1, 2), (2, 2)],
        [(1, 0), (0, 1), (1, 1), (0, 2)],
    ],
    6: [  # J (Blue)
        [(0, 0), (0, 1), (1, 1), (2, 1)],
        [(1, 0), (2, 0), (1, 1), (1, 2)],
        [(0, 1), (1, 1), (2, 1), (2, 2)],
        [(1, 0), (1, 1), (0, 2), (1, 2)],
    ],
    7: [  # L (Orange)
        [(2, 0), (0, 1), (1, 1), (2, 1)],
        [(1, 0), (1, 1), (1, 2), (2, 2)],
        [(0, 1), (1, 1), (2, 1), (0, 2)],
        [(0, 0), (1, 0), (1, 1), (1, 2)],
    ],
}

GARBAGE_TABLE = {0: 0, 1: 0, 2: 1, 3: 2, 4: 4}
SCORE_TABLE = {0: 0, 1: 40, 2: 100, 3: 300, 4: 1200}


def sanitize_name(raw: str) -> str:
    clean = re.sub(r"[^A-Za-z0-9_-]", "", raw.strip())[:12]
    return clean if clean else "PLAYER"


@dataclass
class Player:
    pid: int
    name: str
    writer: Optional[asyncio.StreamWriter] = None
    peer_addr: str = "bot"
    is_bot: bool = False
    status: str = "IDLE"          # IDLE | PLAYING
    opponent_id: Optional[int] = None
    match_mode: str = "VS"        # VS | RACE
    pending_invite_from: Optional[int] = None
    pending_invite_mode: str = "VS"
    bot_task: Optional[asyncio.Task] = None
    bot_inbox: Optional[asyncio.Queue] = None

    def send(self, line: str) -> None:
        if self.is_bot:
            if self.bot_inbox is not None:
                self.bot_inbox.put_nowait(line)
            return
        if self.writer is None or self.writer.is_closing():
            return
        try:
            self.writer.write((line + "\n").encode("ascii", "replace"))
        except Exception:
            pass


class TetrisServer:
    def __init__(self, enable_bot: bool = False, bot_speed: float = 2.2):
        self.players: Dict[int, Player] = {}
        self.next_pid: int = 1
        self.enable_bot = enable_bot
        self.bot_speed = max(0.5, min(10.0, bot_speed))
        if enable_bot:
            self._add_bot()

    def _add_bot(self) -> None:
        pid = self.next_pid
        self.next_pid += 1
        bot = Player(
            pid=pid,
            name="CPU_ATARI",
            is_bot=True,
            peer_addr="local-ai",
            bot_inbox=asyncio.Queue(),
        )
        self.players[pid] = bot

    def unique_name(self, desired: str, exclude_pid: int = -1) -> str:
        base = sanitize_name(desired)
        existing = {p.name.upper() for pid, p in self.players.items() if pid != exclude_pid}
        if base.upper() not in existing:
            return base
        for n in range(2, 100):
            cand = f"{base[:10]}{n}"
            if cand.upper() not in existing:
                return cand
        return f"P{self.next_pid}"

    def print_roster(self, event: str) -> None:
        ts = time.strftime("%H:%M:%S")
        print(f"\n[{ts}] {event}")
        print(f"  {'ID':>3}  {'PLAYER':<14} {'STATUS':<10} {'OPPONENT':<14} {'ADDRESS'}")
        print("  " + "-" * 60)
        if not self.players:
            print("  (no players connected)")
        for pid, p in sorted(self.players.items()):
            opp = self.players[p.opponent_id].name if p.opponent_id in self.players else "-"
            status = f"{p.status}({p.match_mode})" if p.status == "PLAYING" else p.status
            print(f"  {pid:>3}  {p.name:<14} {status:<10} {opp:<14} {p.peer_addr}")

    def send_lobby(self, target: Player) -> None:
        roster = sorted(self.players.values(), key=lambda p: p.pid)
        target.send(f"LOBBY {len(roster)}")
        for p in roster:
            target.send(f"PLAYER {p.pid} {p.name} {p.status}")
        target.send("LOBBY_END")

    def broadcast_lobby(self) -> None:
        for p in list(self.players.values()):
            if p.status == "IDLE" and not p.is_bot:
                self.send_lobby(p)

    def start_match(self, p1: Player, p2: Player, mode: str) -> None:
        seed = random.randint(1000, 999999)
        p1.status = p2.status = "PLAYING"
        p1.opponent_id = p2.pid
        p2.opponent_id = p1.pid
        p1.match_mode = p2.match_mode = mode
        p1.pending_invite_from = p2.pending_invite_from = None

        p1.send(f"START {seed} {p2.name} {mode}")
        p2.send(f"START {seed} {p1.name} {mode}")
        self.print_roster(f"Match started: {p1.name} vs {p2.name} ({mode}, seed={seed})")
        self.broadcast_lobby()

        if p1.is_bot:
            p1.bot_task = asyncio.create_task(self.run_bot_match(p1, seed, mode))
        if p2.is_bot:
            p2.bot_task = asyncio.create_task(self.run_bot_match(p2, seed, mode))

    def end_match_for(self, player: Player, notify_opp: bool = True) -> None:
        opp_id = player.opponent_id
        player.status = "IDLE"
        player.opponent_id = None
        if opp_id is not None and opp_id in self.players:
            opp = self.players[opp_id]
            if opp.opponent_id == player.pid:
                opp.status = "IDLE"
                opp.opponent_id = None
                if notify_opp:
                    opp.send("OPP_LEFT")
                if opp.is_bot and opp.bot_task and not opp.bot_task.done():
                    opp.bot_task.cancel()
        if player.is_bot and player.bot_task and not player.bot_task.done():
            player.bot_task.cancel()

    async def handle_line(self, player: Player, line: str) -> None:
        line = line.strip()
        if not line:
            return
        parts = line.split(" ", 1)
        cmd = parts[0].upper()
        arg = parts[1].strip() if len(parts) > 1 else ""

        if cmd == "HELLO":
            player.name = self.unique_name(arg or f"PLAYER{player.pid}", exclude_pid=player.pid)
            player.send(f"WELCOME {player.pid} {player.name}")
            self.print_roster(f"{player.name} joined (#{player.pid})")
            self.send_lobby(player)
            self.broadcast_lobby()
            return

        if cmd == "LIST":
            self.send_lobby(player)
            return

        if cmd == "CHALLENGE":
            if player.status != "IDLE":
                player.send("ERR Already in a match")
                return
            toks = arg.split()
            if not toks or not toks[0].isdigit():
                player.send("ERR Invalid player ID")
                return
            tid = int(toks[0])
            mode = toks[1].upper() if len(toks) > 1 and toks[1].upper() in ("VS", "RACE") else "VS"
            target = self.players.get(tid)
            if not target or tid == player.pid:
                player.send("ERR Player not available")
                return
            if target.status != "IDLE":
                player.send("ERR Player is busy")
                return
            if target.is_bot:
                self.start_match(player, target, mode)
                return
            target.pending_invite_from = player.pid
            target.pending_invite_mode = mode
            target.send(f"INVITE {player.pid} {player.name} {mode}")
            self.print_roster(f"{player.name} challenged {target.name} ({mode})")
            return

        if cmd == "ACCEPT":
            if player.status != "IDLE":
                return
            fid = int(arg) if arg.isdigit() else player.pending_invite_from
            if fid is None or fid not in self.players:
                player.send("ERR Challenger left")
                return
            challenger = self.players[fid]
            if challenger.status != "IDLE":
                player.send("ERR Challenger is busy")
                return
            mode = player.pending_invite_mode or "VS"
            self.start_match(challenger, player, mode)
            return

        if cmd == "DECLINE":
            fid = int(arg) if arg.isdigit() else player.pending_invite_from
            player.pending_invite_from = None
            if fid is not None and fid in self.players:
                self.players[fid].send(f"DECLINED {player.name}")
            return

        if cmd == "LEAVE":
            if player.status == "PLAYING":
                self.end_match_for(player, notify_opp=True)
                self.print_roster(f"{player.name} returned to lobby")
                self.send_lobby(player)
                self.broadcast_lobby()
            return

        # In-game relayed commands
        if player.status == "PLAYING" and player.opponent_id in self.players:
            opp = self.players[player.opponent_id]
            if cmd in ("P", "B", "H"):
                opp.send(f"{cmd} {arg}")
            elif cmd == "G":
                if player.match_mode == "VS":
                    opp.send(f"G {arg}")
            elif cmd == "OVER":
                opp.send(f"OPP_OVER {arg}")
                self.print_roster(f"{player.name} topped out ({arg})")

    async def handle_client(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        peer = writer.get_extra_info("peername")
        peer_str = f"{peer[0]}:{peer[1]}" if peer else "unknown"
        pid = self.next_pid
        self.next_pid += 1
        player = Player(pid=pid, name=f"P{pid}", writer=writer, peer_addr=peer_str)
        self.players[pid] = player
        try:
            while True:
                raw = await reader.readline()
                if not raw:
                    break
                text = raw.decode("latin1", "replace").strip()
                await self.handle_line(player, text)
                await writer.drain()
        except (ConnectionResetError, BrokenPipeError, asyncio.CancelledError):
            pass
        finally:
            if player.status == "PLAYING":
                self.end_match_for(player, notify_opp=True)
            self.players.pop(pid, None)
            try:
                writer.close()
                await writer.wait_closed()
            except Exception:
                pass
            self.print_roster(f"{player.name} disconnected")
            self.broadcast_lobby()

    # ------------------------------------------------------------------
    # Built-in Atari CPU Bot (optional --bot flag for solo/testing play)
    # ------------------------------------------------------------------
    async def run_bot_match(self, bot: Player, seed: int, mode: str) -> None:
        rng = random.Random(seed ^ 0x5A3C)
        board = [[0] * 10 for _ in range(20)]
        score = 0
        lines = 0
        level = 0
        pending_garbage = 0
        bag: List[int] = []

        def next_piece() -> int:
            nonlocal bag
            if not bag:
                bag = [1, 2, 3, 4, 5, 6, 7]
                rng.shuffle(bag)
            return bag.pop()

        def collides(ptype: int, rot: int, px: int, py: int, grid=None) -> bool:
            g = board if grid is None else grid
            for dx, dy in SHAPES[ptype][rot]:
                x, y = px + dx, py + dy
                if x < 0 or x >= 10 or y >= 20:
                    return True
                if y >= 0 and g[y][x] != 0:
                    return True
            return False

        def choose_target(ptype: int) -> Tuple[int, int]:
            best_score = -1e9
            best_move = (0, 3)
            for rot in range(4):
                for x in range(-2, 10):
                    if collides(ptype, rot, x, 0):
                        continue
                    y = 0
                    while not collides(ptype, rot, x, y + 1):
                        y += 1
                    g = [row[:] for row in board]
                    for dx, dy in SHAPES[ptype][rot]:
                        if 0 <= y + dy < 20:
                            g[y + dy][x + dx] = ptype
                    # Clear full lines
                    kept = [r for r in g if any(c == 0 for c in r)]
                    cleared = 20 - len(kept)
                    g = [[0] * 10 for _ in range(cleared)] + kept
                    # Heuristic evaluation
                    heights = []
                    holes = 0
                    for c in range(10):
                        top = 20
                        for r in range(20):
                            if g[r][c] != 0:
                                top = r
                                break
                        heights.append(20 - top)
                        for r in range(top + 1, 20):
                            if g[r][c] == 0:
                                holes += 1
                    agg_h = sum(heights)
                    bump = sum(abs(heights[i] - heights[i + 1]) for i in range(9))
                    val = cleared * 4.5 - agg_h * 0.55 - holes * 3.8 - bump * 0.25
                    if val > best_score:
                        best_score = val
                        best_move = (rot, x)
            return best_move

        def relay(msg: str) -> None:
            if bot.opponent_id in self.players:
                self.players[bot.opponent_id].send(msg)

        def send_board() -> None:
            flat = "".join(str(cell) for row in board for cell in row)
            relay(f"B {flat}")

        # Drain stale bot inbox messages
        if bot.bot_inbox:
            while not bot.bot_inbox.empty():
                bot.bot_inbox.get_nowait()

        cur = next_piece()
        nxt = next_piece()
        send_board()
        relay(f"H {score} {lines} {level} {nxt}")

        step_delay = 1.0 / (self.bot_speed * 4.0)
        try:
            while bot.status == "PLAYING":
                # Process incoming messages (garbage, opponent game over)
                while bot.bot_inbox and not bot.bot_inbox.empty():
                    m = bot.bot_inbox.get_nowait()
                    if m.startswith("G "):
                        try:
                            pending_garbage += int(m.split()[1])
                        except ValueError:
                            pass
                    elif m.startswith("OPP_OVER") or m == "OPP_LEFT":
                        return

                target_rot, target_x = choose_target(cur)
                rot, px, py = 0, 3, 0
                if collides(cur, rot, px, py):
                    relay(f"OPP_OVER {score} {lines}")
                    return

                # Animate piece stepping toward target so opponent sees live motion
                while bot.status == "PLAYING":
                    relay(f"P {cur} {rot} {px} {py}")
                    await asyncio.sleep(step_delay)
                    if rot != target_rot:
                        nrot = (rot + 1) % 4
                        if not collides(cur, nrot, px, py):
                            rot = nrot
                        else:
                            rot = target_rot
                    elif px < target_x and not collides(cur, rot, px + 1, py):
                        px += 1
                    elif px > target_x and not collides(cur, rot, px - 1, py):
                        px -= 1
                    elif not collides(cur, rot, px, py + 1):
                        py += 1
                    else:
                        break

                # Lock piece
                for dx, dy in SHAPES[cur][rot]:
                    if 0 <= py + dy < 20 and 0 <= px + dx < 10:
                        board[py + dy][px + dx] = cur
                kept = [r for r in board if any(c == 0 for c in r)]
                cleared = 20 - len(kept)
                if cleared:
                    board = [[0] * 10 for _ in range(cleared)] + kept
                    lines += cleared
                    level = lines // 10
                    score += SCORE_TABLE.get(cleared, 0) * (level + 1)
                    atk = GARBAGE_TABLE.get(cleared, 0)
                    if mode == "VS" and atk > 0:
                        relay(f"G {atk}")

                # Apply pending garbage lines
                if pending_garbage > 0 and mode == "VS":
                    gap = rng.randint(0, 9)
                    for _ in range(min(pending_garbage, 10)):
                        board.pop(0)
                        row = [8] * 10
                        row[gap] = 0
                        board.append(row)
                    pending_garbage = 0

                cur = nxt
                nxt = next_piece()
                send_board()
                relay(f"H {score} {lines} {level} {nxt}")
        except asyncio.CancelledError:
            return


async def run_server(host: str, port: int, enable_bot: bool, bot_speed: float) -> None:
    ts = TetrisServer(enable_bot=enable_bot, bot_speed=bot_speed)
    srv = await asyncio.start_server(ts.handle_client, host, port)
    addrs = ", ".join(str(s.getsockname()) for s in srv.sockets)
    print(f"Atari Tetris Relay Server listening on {addrs}")
    if enable_bot:
        print(f"Built-in AI opponent CPU_ATARI active in lobby (speed={bot_speed})")
    ts.print_roster("Server ready")
    async with srv:
        await srv.serve_forever()


def main() -> None:
    ap = argparse.ArgumentParser(description="2-Player Atari Tetris Lobby & Relay Server")
    ap.add_argument("--host", default="0.0.0.0", help="Bind address (default: 0.0.0.0)")
    ap.add_argument("--port", type=int, default=9000, help="TCP listen port (default: 9000)")
    ap.add_argument("--bot", action="store_true", help="Include CPU_ATARI AI player in lobby")
    ap.add_argument("--bot-speed", type=float, default=2.2, help="CPU_ATARI speed (default: 2.2)")
    args = ap.parse_args()
    try:
        asyncio.run(run_server(args.host, args.port, args.bot, args.bot_speed))
    except KeyboardInterrupt:
        print("\nServer stopped.")


if __name__ == "__main__":
    main()
