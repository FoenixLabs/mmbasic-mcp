# Atari-Style 2-Player Networked Tetris

A two-player networked Tetris sample for MMBasic on Foenix/MCP (`mcp-gen1` / A2560K), inspired by the 1988 Atari arcade cabinet with faceted jewel blocks, Russian palace framing, looping Russian folk ProTracker music (*Bradinsky*, *Kalinka*, *Troika*) with concurrent embedded sound effects, and a NAT-friendly Python lobby & relay server.

## Files

- `TETRIS.BAS` — MMBasic 2-player client (`MODE GAME 640, 480`, hardware `TILEMAP`, `PLAY MODFILE` + `PLAY MODSAMPLE`, `ON SOCKET` networking).
- `server.py` — Standalone Python 3 `asyncio` lobby and visual relay server (standard library only).
- `BRADINSK.MOD`, `KALINKA.MOD`, `TROIKA.MOD` — 4-channel ProTracker music modules with embedded SFX (regenerable via `tools/make_music.py`).

## Running the Server

On the host machine (or any shared server reachable by both clients):

```sh
python3 samples/tetris/server.py --host 0.0.0.0 --port 9000
```

Add `--bot` to include a built-in AI opponent (`CPU_ATARI`) in the lobby for solo testing or practice:

```sh
python3 samples/tetris/server.py --host 0.0.0.0 --port 9000 --bot
```

## Running the Client on Foenix/MCP (or `run.sh k25`)

1. Copy `TETRIS.BAS`, `BRADINSK.MOD`, `KALINKA.MOD`, and `TROIKA.MOD` into a folder on your SD card or hard drive (e.g. `/sd/tetris/`).
2. In MMBasic, `CHDIR` into that folder and run:

```basic
RUN "TETRIS.BAS"
```

3. On the connect screen:
   - Enter your **Player Name**.
   - Enter **Server Host** (`10.0.2.2` reaches `127.0.0.1` on the host when running inside `a2560-gen1-emu` via `./run.sh k25`).
   - Enter **Server Port** (`9000` by default) and press **Enter**.
4. In the lobby:
   - Use **Up/Down** to choose an `IDLE` opponent and press **Enter** to challenge them.
   - Press **G** to toggle **VS GARBAGE** (2/3/4 line clears send 1/2/4 garbage rows) vs **SCORE RACE**.
   - Press **M** to cycle music tracks (*Bradinsky*, *Kalinka*, *Troika*, *Mute*).
   - When challenged, press **Y** to accept or **N** to decline.

## In-Game Controls

| Key | Action |
|---|---|
| `A` / `D` (or Left / Right) | Move piece |
| `W` / `X` (or Up) | Rotate clockwise (with wall kicks) |
| `Z` | Rotate counter-clockwise |
| `S` (or Down) | Soft drop |
| `Space` | Hard drop |
| `H` | Toggle ghost drop preview |
| `M` | Cycle / mute music |
| `Esc` | Return to lobby |
