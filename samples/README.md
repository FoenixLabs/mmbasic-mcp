# MMBasic Samples

## Atari-Style 2-Player Networked Tetris

Files live in [samples/tetris/](tetris/) — keep them together when copying to your Foenix volume. See [tetris/README.md](tetris/README.md) for full details.

### Included Files

- `tetris/TETRIS.BAS` — MMBasic 2-player client (`MODE GAME 640, 480`, hardware `TILEMAP`, `PLAY MODFILE` + `PLAY MODSAMPLE`, `ON SOCKET` networking).
- `tetris/server.py` — Standalone Python 3 `asyncio` NAT-friendly lobby and visual relay server (standard library only).
- `tetris/BRADINSK.MOD`, `tetris/KALINKA.MOD`, `tetris/TROIKA.MOD` — 4-channel ProTracker music tracks (*Bradinsky*, *Kalinka*, *Troika*) with embedded SFX (regenerable via `tetris/tools/make_music.py`).

### Quick Start

1. **Start the lobby & relay server** on the host or a shared machine reachable by both players (add `--bot` for a built-in `CPU_ATARI` AI opponent):
   ```sh
   python3 samples/tetris/server.py --host 0.0.0.0 --port 9000 --bot
   ```
2. **Copy the client files** (`TETRIS.BAS`, `BRADINSK.MOD`, `KALINKA.MOD`, `TROIKA.MOD`) to a folder on your Foenix SD card or hard drive (for example `/sd/tetris/`).
3. **Run in MMBasic:**
   ```basic
   CHDIR "/sd/tetris"
   RUN "TETRIS.BAS"
   ```
4. **Connect & Play:**
   - Enter your **Player Name**, **Server Host** (`10.0.2.2` reaches `127.0.0.1` on the host in the K25 emulator), and **Server Port** (`9000`), then press **Enter**.
   - In the lobby, use **Up/Down** + **Enter** to challenge an `IDLE` player, **G** to toggle **VS GARBAGE** vs **SCORE RACE**, **M** to pick music, and **Y**/**N** to answer incoming challenges.
   - In-game: **`A`/`D`** (or Left/Right) move, **`W`/`X`** (or Up) rotate CW, **`Z`** rotate CCW, **`S`** (or Down) soft drop, **`Space`** hard drop, **`H`** toggle ghost piece, **`M`** cycle music, **`Esc`** return to lobby.
