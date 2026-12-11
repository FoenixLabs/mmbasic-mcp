# Gauntlet on Foenix/MCP

Apply the renderer update to a local copy of the MCP-adapted Gauntlet source. Keep the existing game maps, art and sound files alongside that copy. This sample directory supplies the renderer include and the changes to the MCP adaptation.

```sh
patch -d /path/to/gauntlet-mcp -p1 < samples/gauntlet/native-video.patch
cp samples/gauntlet/NATIVE.INC /path/to/gauntlet-mcp/
make BUILD_DIR=build/gauntlet-fast MCP_BYTECODE=1 CFLAGS='-O2 -g'
```

Copy the build's matching `basic.pgz` to the game directory. Boot Foenix/MCP, change to the game directory, then run `basic.pgz GAUNTLET.BAS`. On Gen2, the Room 1 soundtrack uses `MOD/Mazes of Gauntlet.mp3` if present. Gen1 uses the MOD soundtrack. The Gen2 MP3 path bypasses the tracker sound effects. Use `--SILENT` to test the game without sound or `--BLIT` to compare with the bitmap renderer.

The room uses a 64×64 hardware tilemap with a 240×240 visible playfield. Tile edits restore the floor or reveal an exit. The camera scrolls the layer directly. Actors, shots and effects use queued sprites with shared atlas frames. The bitmap holds the HUD and menu artwork. Collision and enemy occupancy stay in the existing BASIC arrays. At most 16 magic flashes are queued per update so actors and shots have room in the sprite batch.

The patch is based on the MCP adaptation used in the previous 68060 MP3 benchmark. Apply it to the matching MCP copy. The original Colour Maximite 2 source uses different graphics and input interfaces.
