#ifndef MCP_GRAPHICS_H
#define MCP_GRAPHICS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { GFX_PAGE_BYTES = 640 * 480 * 2, GFX_INDEX_BYTES = 640 * 480,
       GFX_SPRITES = 128, GFX_LAYERS = 4, GFX_TILE_BYTES = 256, GFX_TILES = 1024,
       GFX_MAP_BYTES = 256 * 256 * 2, GFX_TILE_SLOT = GFX_TILES * GFX_TILE_BYTES + GFX_MAP_BYTES,
       GFX_HEAP_BYTES = 6 * 1024 * 1024,
       GFX_GAME_BYTES = 2 * GFX_INDEX_BYTES + GFX_LAYERS * GFX_TILE_SLOT +
                        GFX_SPRITES * GFX_TILE_BYTES };

struct gfx_surface {
    unsigned char *data;
    int width, height, pitch, depth;
};

struct gfx_sprite {
    int x, y, layer, flip;
    bool loaded, shown;
    uint16_t image;
};

extern unsigned char gfx_heap[GFX_HEAP_BYTES], gfx_game[GFX_GAME_BYTES];
extern bool gfx_game_mode;
extern uint32_t gfx_palette[256];

struct gfx_surface *GfxTarget(void);
void GfxScreenSize(int *width, int *height);
void GfxDamage(const struct gfx_surface *surface, int x, int y, int w, int h);
void McpGraphicsFlush(void);
struct gfx_surface *GfxPage(char *arg);
struct gfx_surface *GfxBlitBuffer(char *arg);
unsigned GfxColour(int depth, uint32_t rgb);
unsigned GfxOpaqueColour(int depth, uint32_t rgb);
int GfxCoordinate(char *arg);
void GfxFill(struct gfx_surface *s, int x, int y, int w, int h, unsigned colour);
void GfxPixel(struct gfx_surface *s, int x, int y, unsigned colour);
unsigned GfxRead(const struct gfx_surface *s, int x, int y);
void GfxCopy(struct gfx_surface *dst, int x, int y, const struct gfx_surface *src,
             int sx, int sy, int width, int height, int flags);
void GfxScroll(struct gfx_surface *surface, int dx, int dy, int fill);
void GfxAssetsReset(void);
void GfxLoadBmp(struct gfx_surface *result, const char *path, int x, int y, int w, int h, int depth);
void McpLoadPng(char *args);
void GfxFree(struct gfx_surface *surface);
bool GfxAllocate(struct gfx_surface *surface, int w, int h, int depth);

bool GfxHardwareAvailable(bool game);
void GfxHardwareOpen(bool game, const struct gfx_surface *front);
void GfxHardwareClose(void);
void GfxHardwareSuspend(void);
void GfxHardwareResume(void);
void GfxHardwareWait(bool game);
void GfxHardwarePresent(bool game, const struct gfx_surface *front);
void GfxHardwarePublish(const void *address, size_t bytes);
void GfxHardwarePalette(bool game, int index, uint32_t colour);
bool GfxHardwareFill(unsigned char *dst, int pitch, int width, int height, int depth, unsigned value);
bool GfxHardwareCopy(unsigned char *dst, int dp, const unsigned char *src, int sp,
                     int width, int height, int depth, bool keyed);
bool GfxHardwareAccelerated(void);
void GfxHardwareTile(int layer, const uint16_t *map, const unsigned char *tiles,
                     int cols, int rows, int x, int y);
void GfxHardwareSprites(const struct gfx_sprite *sprites, unsigned length,
                        const unsigned char *images, bool wait_vblank);
unsigned GfxHardwareOverflow(void);

bool McpGraphicsSize(int *width, int *height);
bool McpGraphicsClear(char *args);
void McpGraphicsStop(void);
void McpGraphicsEndProgram(void);
void McpGraphicsSuspend(void);
void McpGraphicsResume(void);
void fun_gfxoverflow(void);
void fun_gfxaccel(void);
void fun_gfxmaxpages(void);
#endif
