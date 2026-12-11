/* K25 VICKY III / VGE and A2560Me VICKY II / GGE. */
#include "../Version.h"
#include "Graphics.h"

enum {
    MASTER = 0xfec80000u, BORDER = 0xfec80004u, GAME = 0xfd000000u,
    GAME_BM = 0xfd001000u, GAME_TL = 0xfd002000u, GAME_SP = 0xfd020000u,
    GAME_PAL = 0xfd040000u, GUI = MCP_GENERATION == 1 ? 0xfec80100u : 0xfc000000u,
    GUI_PAL = MCP_GENERATION == 1 ? 0xfec82000u : 0xfc000400u,
    DRAW_DMA = MCP_GENERATION == 1 ? 0xfec06000u : 0xfec0c200u,
    GAME_STATUS = MCP_GENERATION == 1 ? 4 : 0x14,
    GAME_VBLANK = MCP_GENERATION == 1 ? 2 : 0x10000,
    CACHE_LINE = 16, DMA_BUSY = 1, DMA_DONE = 2, DMA_ERROR = 4,
    TILE_SOURCE = MCP_GENERATION == 1 ? 2 : 4,
    SPRITE_SOURCE = MCP_GENERATION == 1 ? 6 : 8
};

static const volatile unsigned char gfx_marker __attribute__((used, section(".gfx_marker"))) = 0x76;
static const volatile unsigned char game_marker __attribute__((used, section(".game_marker"))) = 0x8b;
unsigned char gfx_heap[GFX_HEAP_BYTES] __attribute__((aligned(32), section(".gfx_memory")));
unsigned char gfx_game[GFX_GAME_BYTES] __attribute__((aligned(32), section(".game_memory")));

uint32_t pcm_publish(const void *address, unsigned lines);

static struct {
    uint32_t master, border, gui[3], palette[256], game_ctrl, enables;
    bool active, game, doubled, indexed, suspended;
    unsigned sprite_counts[GFX_LAYERS];
} video;

static bool dma_checked, dma_enabled;

static volatile uint32_t *reg(uintptr_t address)
{
    return (volatile uint32_t *)address;
}

static uint32_t pointer(const void *address) { return (uintptr_t)address; }

bool GfxHardwareAvailable(bool game)
{
    if (gfx_marker != 0x76 || (game && game_marker != 0x8b)) return false;
    if (game && MCP_GENERATION == 2) {
        uint32_t build = *reg(0xfec0003cu);
        return build >= 60 && build != UINT32_MAX;
    }
    return true;
}

static bool cache_push(const void *address, size_t bytes)
{
    uintptr_t start = (uintptr_t)address;
    uintptr_t line = start & ~(uintptr_t)(CACHE_LINE - 1);
    if (!bytes) return true;
    unsigned lines = (start - line + bytes + CACHE_LINE - 1) / CACHE_LINE;
    return pcm_publish((void *)line, lines) != UINT32_MAX;
}

void GfxHardwarePublish(const void *address, size_t bytes)
{
    if (!cache_push(address, bytes)) error("Graphics cache unavailable");
}

void GfxHardwareWait(bool game)
{
    uint32_t tick = McpClockTicks();
    if (!game) {
        /* The GUI latches the base at a frame boundary. Two MCP ticks give
           it a full refresh even when the current tick is nearly over. */
        while (McpClockTicks() - tick < 2) CheckAbort();
        return;
    }
    bool blank = (*reg(GAME + GAME_STATUS) & GAME_VBLANK) != 0;
    while (McpClockTicks() - tick < 5) {
        bool now = (*reg(GAME + GAME_STATUS) & GAME_VBLANK) != 0;
        if (now && !blank) return;
        blank = now;
        CheckAbort();
    }
    error("Video frame sync timed out");
}

static void game_enable(void)
{
    if (MCP_GENERATION == 2) *reg(GAME + 4) = video.enables;
}

static uintptr_t palette_address(int source, int index)
{
    return GAME_PAL + source * (MCP_GENERATION == 1 ? 0x800u : 0x1000u) + 4 * index;
}

void GfxHardwarePalette(bool game, int index, uint32_t colour)
{
    if (!game) {
        *reg(GUI_PAL + 4 * index) = colour & 0xffffff;
        return;
    }
    *reg(palette_address(0, index)) = colour;
    for (int n = 0; n < GFX_LAYERS; n++) {
        *reg(palette_address(TILE_SOURCE + n, index)) = colour;
        *reg(palette_address(SPRITE_SOURCE + n, index)) = colour;
    }
}

static void game_order(void)
{
    if (MCP_GENERATION == 1) {
        /* Bottom to top, tiles then sprites then the bitmap HUD. */
        *reg(GAME + 0x18) = 0x67895432u;
        *reg(GAME + 0x1c) = 0x01u;
        for (unsigned n = 0; n < 10; n++) *reg(GAME + 0x100 + 4 * n) = 255;
    } else {
        /* Top to bottom. The unused sources are disabled. */
        *reg(GAME + 8) = 0x654ba980u;
        *reg(GAME + 12) = 0xfedc3217u;
        for (unsigned n = 0; n < 4; n++) *reg(GAME + 0x40 + 4 * n) = UINT32_MAX;
    }
}

static void set_base(bool game, const struct gfx_surface *front)
{
    if (!game) {
        *reg(GUI + 4) = pointer(front->data);
    } else if (MCP_GENERATION == 1) {
        *reg(GAME_BM + 4) = pointer(front->data);
        *reg(GAME_BM + 8) = front->pitch;
        *reg(GAME_BM + 12) = (front->height << 16) | front->width;
        *reg(GAME_BM + 16) = 0;
    } else {
        *reg(GAME_BM) = video.doubled ? 4 : 0;
        *reg(GAME_BM + 4) = pointer(front->data);
        *reg(GAME_BM + 8) = front->pitch;
        *reg(GAME_BM + 12) = 0;
    }
}

void GfxHardwarePresent(bool game, const struct gfx_surface *front)
{
    GfxHardwarePublish(front->data, (size_t)front->pitch * front->height);
    set_base(game, front);
    GfxHardwareWait(game);
    /* VGE latches near the end of blanking. Wait until the new frame
       actually starts before the old buffer becomes writable. */
    if (game) {
        uint32_t tick = McpClockTicks();
        while (*reg(GAME + GAME_STATUS) & GAME_VBLANK) {
            if (McpClockTicks() - tick > 5) error("Video frame sync timed out");
            CheckAbort();
        }
    }
}

static void game_setup(const struct gfx_surface *front)
{
    *reg(GAME) = 0;
    video.game_ctrl = 1 | (front->height == 200 || front->height == 400 ? 2 : 0);
    if (video.doubled && MCP_GENERATION == 1) video.game_ctrl |= 4;
    video.enables = 1;
    memset(video.sprite_counts, 0, sizeof video.sprite_counts);
    game_order();
    if (MCP_GENERATION == 1) {
        *reg(GAME + 8) = 0;
        *reg(GAME + 12) = 0;
        *reg(GAME + 0x14) = 0;
        *reg(GAME_BM) = 1;
        *reg(GAME_BM + 0x40) = 0;
        for (int n = 0; n < 4; n++) *reg(GAME_TL + n * 0x40) = 0;
        for (int n = 0; n < 256; n++) *reg(GAME_SP + n * 16 + 8) = 0;
        *reg(GAME + 0x20) = 15;
        *reg(GAME + 0x24) = 15;
    } else {
        *reg(GAME + 0x10) = 0;
        *reg(GAME + 0x1c) = 0;
        for (int n = 0; n < 8; n++) {
            for (int s = 0; s < 32; s++) *reg(GAME_SP + n * 0x200 + 0x104 + 8 * s) = 0;
            *reg(GAME_SP + n * 0x200) = 2 | video.doubled;
        }
    }
    *reg(GAME + 0x3000) = 0;
    game_enable();
}

static void show_gui(void)
{
    *reg(BORDER) = video.border & ~1u;
    *reg(MASTER) = (video.master | 7u) & ~((1u << 8) | (1u << 10) | (1u << 12) |
                                          (1u << 13) | (1u << 14) | (1u << 20));
}

void GfxHardwareOpen(bool game, const struct gfx_surface *front)
{
    GfxHardwarePublish(front->data, (size_t)front->pitch * front->height);
    video.master = *reg(MASTER);
    video.border = *reg(BORDER);
    for (int i = 0; i < 3; i++) video.gui[i] = *reg(GUI + 4 * i);
    video.active = true;
    video.game = game;
    video.doubled = front->width == 320;
    video.indexed = front->depth == 1;
    video.suspended = false;
    if (game) game_setup(front);
    if (video.indexed) {
        for (int i = 0; i < 256; i++) {
            if (!game) video.palette[i] = *reg(GUI_PAL + 4 * i);
            GfxHardwarePalette(game, i, gfx_palette[i]);
        }
    }
    set_base(game, front);
    if (game) {
        *reg(GAME) = video.game_ctrl;
    } else {
        *reg(GUI + 8) = front->pitch;
        *reg(GUI) = MCP_GENERATION == 1 ? (front->depth == 1 ? 9 : 11) : (front->depth == 1 ? 3 : 5);
        show_gui();
    }
}

void GfxHardwareSuspend(void)
{
    if (!video.active || video.suspended) return;
    video.suspended = true;
    if (video.game) *reg(GAME) = 0;
    *reg(MASTER) = video.master;
    *reg(BORDER) = video.border;
}

void GfxHardwareResume(void)
{
    if (!video.active || !video.suspended) return;
    video.suspended = false;
    if (video.game) *reg(GAME) = video.game_ctrl;
    else show_gui();
}

void GfxHardwareClose(void)
{
    if (!video.active) return;
    GfxHardwareSuspend();
    if (!video.game) {
        for (int i = 0; i < 3; i++) *reg(GUI + 4 * i) = video.gui[i];
        if (video.indexed)
            for (int i = 0; i < 256; i++) *reg(GUI_PAL + 4 * i) = video.palette[i];
    }
    video.active = false;
}

static unsigned map_code(int size)
{
    unsigned code = 0;
    while ((32 << code) < size) code++;
    return code;
}

void GfxHardwareTile(int layer, const uint16_t *map, const unsigned char *tiles,
                     int cols, int rows, int x, int y)
{
    volatile uint32_t *base = reg(GAME_TL + layer * (MCP_GENERATION == 1 ? 0x40 : 0x20));
    if (!map) {
        base[0] = 0;
        video.enables &= ~(1u << (TILE_SOURCE + layer));
    } else {
        base[1] = pointer(map);
        base[2] = (map_code(rows) << 4) | map_code(cols);
        base[3] = pointer(tiles);
        if (MCP_GENERATION == 1) {
            base[4] = (uint32_t)(y & 4095) << 16 | (x & 4095);
            base[0] = 3;
        } else {
            base[4] = x;
            base[5] = y;
            base[0] = video.doubled ? 2 : 0;
        }
        video.enables |= 1u << (TILE_SOURCE + layer);
    }
    game_enable();
}

void GfxHardwareSprites(const struct gfx_sprite *sprites, unsigned length,
                        const unsigned char *images, bool wait_vblank)
{
    unsigned counts[GFX_LAYERS] = {0};
    for (unsigned group = 0; group < GFX_LAYERS; group++) {
        uint32_t tick = McpClockTicks();
        uintptr_t ctrl = MCP_GENERATION == 1 ? GAME + 0x20 : GAME_SP + group * 0x200;
        unsigned mask = MCP_GENERATION == 1 ? 1u << group : 2u;
        while (*reg(ctrl) & mask) {
            if (McpClockTicks() - tick > 5) error("Sprite commit timed out");
            CheckAbort();
        }
    }
    if (wait_vblank) GfxHardwareWait(true);
    for (unsigned i = 0; i < length; i++) {
        const struct gfx_sprite *s = &sprites[i];
        if (!s->shown) continue;
        unsigned group = s->layer, slot = counts[group]++;
        if (MCP_GENERATION == 1) {
            volatile uint32_t *attr = reg(GAME_SP + group * 0x400 + slot * 16);
            attr[0] = ((unsigned)s->y & 2047u) << 16 | ((unsigned)s->x & 2047u);
            attr[1] = pointer(images + s->image * GFX_TILE_BYTES);
            attr[2] = 3u | (s->flip << 3);
        } else {
            volatile uint32_t *attr = reg(GAME_SP + group * 0x200 + 0x100 + slot * 8);
            attr[0] = ((unsigned)s->x & 65535u) << 16 | ((unsigned)s->y & 65535u);
            attr[1] = 0x80000000u | ((s->flip & 1u) << 30) | ((s->flip & 2u) << 28) | s->image;
        }
    }
    unsigned changed = 0;
    for (unsigned group = 0; group < GFX_LAYERS; group++) {
        unsigned count = counts[group], previous = video.sprite_counts[group];
        if (!count && !previous) continue;
        video.sprite_counts[group] = count;
        changed |= 1u << group;
        if (MCP_GENERATION == 1) {
            for (unsigned s = count; s < previous; s++)
                *reg(GAME_SP + group * 0x400 + s * 16 + 8) = 0;
        } else {
            uintptr_t layer = GAME_SP + group * 0x200;
            *reg(layer + 4) = pointer(images);
            for (unsigned s = count; s < previous; s++) *reg(layer + 0x104 + s * 8) = 0;
            *reg(layer) = 2 | video.doubled;
        }
        unsigned bit = 1u << (SPRITE_SOURCE + group);
        if (count) video.enables |= bit;
        else video.enables &= ~bit;
    }
    if (MCP_GENERATION == 1 && changed) *reg(GAME + 0x20) = changed;
    game_enable();
}

unsigned GfxHardwareOverflow(void)
{
    return *reg(GAME + 0x24) & (MCP_GENERATION == 1 ? 15u : 65535u);
}

/* Wait for writes and cache invalidations before exposing the result. */
static bool dma_job(unsigned char *dst, int dp, const unsigned char *src, int sp,
                    int w, int h, int depth, bool keyed, unsigned fill, bool probe)
{
    volatile uint32_t *d = reg(DRAW_DMA);
    volatile uint32_t *status = d + (MCP_GENERATION == 1 ? 9 : 1);
    if (*status & DMA_BUSY) return false;
    if (src && !cache_push(src, (size_t)(h - 1) * sp + w * depth)) return false;
    if (!cache_push(dst, (size_t)(h - 1) * dp + w * depth)) return false;
    *status = DMA_DONE | DMA_ERROR;
    if (MCP_GENERATION == 1) {
        d[1] = pointer(src);
        d[2] = pointer(dst);
        d[3] = (h << 16) | w;
        d[4] = (dp << 16) | sp;
        d[5] = fill;
        d[7] = 0;
        d[8] = UINT32_MAX;
        d[0] = 0xc1 | (depth == 2 ? 4 : 0) | (src ? 0 : 0x100) | (keyed ? 0x800 : 0);
    } else {
        volatile uint32_t *a = d + 16;
        a[0] = (keyed ? 0x3cca : src ? 0x08f0 : 0x00f0) | (depth == 2 ? 0x100 : 0);
        a[1] = (h << 16) | w;
        a[2] = pointer(src);
        a[3] = sp;
        a[4] = pointer(src);
        a[5] = sp;
        a[6] = pointer(dst);
        a[7] = dp;
        a[8] = pointer(dst);
        a[9] = dp;
        a[10] = fill;
        a[13] = 0;
        d[0] = 2;
    }
    uint32_t tick = McpClockTicks();
    while (*status & DMA_BUSY) {
        McpAudioPoll();
        if (McpClockTicks() - tick < 6) continue;
        d[0] = MCP_GENERATION == 1 ? 0x80000000u : 4u;
        if (!probe) error("Graphics DMA timed out");
        return false;
    }
    uint32_t state = *status;
    if (!cache_push(dst, (size_t)(h - 1) * dp + w * depth)) return false;
    return (state & (DMA_DONE | DMA_ERROR)) == DMA_DONE;
}

bool GfxHardwareAccelerated(void)
{
    if (!dma_checked) {
        dma_checked = true;
        if (!GfxHardwareAvailable(false)) return false;
        unsigned char *scratch = gfx_heap + GFX_HEAP_BYTES - 32;
        memset(scratch, 0x55, 32);
        dma_enabled = dma_job(scratch, 32, NULL, 0, 32, 1, 1, false, 0xa6, true);
        for (unsigned i = 0; i < 32; i++)
            if (scratch[i] != 0xa6) dma_enabled = false;
    }
    return dma_enabled;
}

bool GfxHardwareFill(unsigned char *dst, int p, int w, int h, int depth, unsigned value)
{
    return w * h >= 256 && GfxHardwareAccelerated() &&
           dma_job(dst, p, NULL, 0, w, h, depth, false, value, false);
}

bool GfxHardwareCopy(unsigned char *dst, int dp, const unsigned char *src, int sp,
                     int w, int h, int depth, bool keyed)
{
    return w * h >= 256 && GfxHardwareAccelerated() &&
           dma_job(dst, dp, src, sp, w, h, depth, keyed, 0, false);
}
