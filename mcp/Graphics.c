/* BASIC drawing pages, video modes and shared surface memory. */
#include "../Version.h"
#include "Graphics.h"

bool gfx_game_mode;
uint32_t gfx_palette[256];
static struct gfx_surface screen[2], framebuffer;
static struct gfx_surface *write_surface;
static int front_page;
static bool active, program_mode;
static unsigned char *damage_first, *damage_end;

static struct {
    unsigned char *base;
    size_t bytes;
} allocations[66];

bool GfxAllocate(struct gfx_surface *s, int w, int h, int depth)
{
    int pitch = (w * depth + 31) & ~31;
    size_t bytes = (size_t)pitch * h;
    unsigned char *end = gfx_heap + sizeof(gfx_heap) - 32; /* DMA probe */
    unsigned char *start = gfx_heap + 2 * GFX_PAGE_BYTES;
    int slot = -1;
    for (unsigned n = 0; n < sizeof allocations / sizeof *allocations; n++)
        if (!allocations[n].base) { slot = n; break; }
    if (slot < 0) return false;
    while (bytes <= (size_t)(end - start)) {
        unsigned char *next = start;
        for (unsigned n = 0; n < sizeof allocations / sizeof *allocations; n++) {
            if (!allocations[n].base) continue;
            unsigned char *limit = allocations[n].base + allocations[n].bytes;
            if (start < limit && allocations[n].base < start + bytes && limit > next)
                next = limit;
        }
        if (next == start) {
            memset(start, 0, bytes);
            allocations[slot].base = start;
            allocations[slot].bytes = bytes;
            *s = (struct gfx_surface){start, w, h, pitch, depth};
            return true;
        }
        start = next;
    }
    return false;
}

void GfxFree(struct gfx_surface *surface)
{
    if (!surface->data) return;
    if (surface == write_surface) write_surface = &screen[0];
    for (unsigned n = 0; n < sizeof allocations / sizeof *allocations; n++)
        if (allocations[n].base == surface->data) allocations[n].base = NULL;
    *surface = (struct gfx_surface){0};
}

struct gfx_surface *GfxTarget(void)
{
    if (!active) error("Select a graphics mode first");
    return write_surface;
}

struct gfx_surface *GfxPage(char *arg)
{
    GfxTarget();
    skipspace(arg);
    if (*arg == '#') return GfxBlitBuffer(arg);
    char *tail = checkstring(arg, "FRAMEBUFFER");
    if (tail) {
        checkend(tail);
        if (!framebuffer.data) error("No framebuffer");
        return &framebuffer;
    }
    return &screen[getint(arg, 0, 1)];
}

void GfxDamage(const struct gfx_surface *s, int x, int y, int w, int h)
{
    if (!active || s != &screen[front_page]) return;
    unsigned char *first = s->data + y * s->pitch + x * s->depth;
    unsigned char *end = first + (h - 1) * s->pitch + w * s->depth;
    if (!damage_first || first < damage_first) damage_first = first;
    if (!damage_end || end > damage_end) damage_end = end;
}

void McpGraphicsFlush(void)
{
    if (!damage_first) return;
    size_t length = damage_end - damage_first;
    unsigned char *first = damage_first;
    damage_first = damage_end = NULL;
    GfxHardwarePublish(first, length);
}

void McpGraphicsStop(void)
{
    if (!active) return;
    GfxHardwareClose();
    active = false;
    damage_first = damage_end = NULL;
    gfx_game_mode = false;
    GfxAssetsReset();
    GfxFree(&framebuffer);
    memset(allocations, 0, sizeof allocations);
}

void McpGraphicsEndProgram(void)
{
    if (active && program_mode) McpGraphicsStop();
}

void McpGraphicsSuspend(void) { GfxHardwareSuspend(); }
void McpGraphicsResume(void) { GfxHardwareResume(); }

bool McpGraphicsSize(int *w, int *h)
{
    if (!active) return false;
    struct gfx_surface *s = GfxTarget();
    *w = s->width;
    *h = s->height;
    return true;
}

void GfxScreenSize(int *w, int *h)
{
    *w = screen[0].width;
    *h = screen[0].height;
}

static void palette_defaults(void)
{
    for (unsigned i = 0; i < 256; i++) {
        unsigned r = ((i >> 5) * 255 + 3) / 7;
        unsigned g = (((i >> 2) & 7) * 255 + 3) / 7;
        unsigned b = (i & 3) * 85;
        gfx_palette[i] = UINT32_C(0xff000000) | (r << 16) | (g << 8) | b;
    }
}

static unsigned surface_colour(int depth, uint32_t rgb, bool reserve_zero)
{
    if (depth == 2) {
        unsigned value = ((rgb & 0xf80000) >> 8) | ((rgb & 0xfc00) >> 5) | ((rgb & 0xf8) >> 3);
        return reserve_zero && !value ? 1 : value;
    }
    if (!reserve_zero && gfx_game_mode && rgb == 0) return 0;
    int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
    unsigned best = reserve_zero || gfx_game_mode ? 1 : 0, distance = UINT32_MAX;
    for (unsigned n = best; n < 256; n++) {
        uint32_t entry = gfx_palette[n];
        int dr = r - (int)((entry >> 16) & 255), dg = g - (int)((entry >> 8) & 255);
        int db = b - (int)(entry & 255);
        unsigned d = dr * dr + dg * dg + db * db;
        if (d >= distance) continue;
        best = n;
        distance = d;
        if (distance == 0) break;
    }
    return best;
}

unsigned GfxColour(int depth, uint32_t rgb) { return surface_colour(depth, rgb, false); }
unsigned GfxOpaqueColour(int depth, uint32_t rgb) { return surface_colour(depth, rgb, true); }

static void open_mode(bool game, int w, int h, int depth)
{
    if (!GfxHardwareAvailable(game)) error("Graphics hardware unavailable");
    McpGraphicsStop();
    gfx_game_mode = game;
    active = true;
    program_mode = CurrentLinePtr != NULL;
    front_page = 0;
    write_surface = &screen[0];
    unsigned char *arena = game ? gfx_game : gfx_heap;
    size_t spacing = game ? GFX_INDEX_BYTES : GFX_PAGE_BYTES;
    for (int i = 0; i < 2; i++) {
        screen[i] = (struct gfx_surface){arena + i * spacing, w, h, w * depth, depth};
        memset(screen[i].data, 0, (size_t)w * h * depth);
    }
    palette_defaults();
    GfxHardwareOpen(game, &screen[0]);
}

void cmd_mode(void)
{
    char *arg = checkstring(cmdline, "TEXT");
    if (arg) {
        checkend(arg);
        McpGraphicsStop();
        return;
    }
    if ((arg = checkstring(cmdline, "GAME"))) {
        getargs(&arg, 3, ",");
        if (argc != 3) error("Expected GAME width,height");
        int w = getint(argv[0], 320, 640), h = getint(argv[2], 200, 480);
        if ((w != 320 && w != 640) ||
            (w == 320 && h != 200 && h != 240) || (w == 640 && h != 400 && h != 480))
            error("Unsupported game mode");
        open_mode(true, w, h, 1);
        return;
    }
    getargs(&cmdline, 3, ",");
    if (argc != 1 && argc != 3) error("Expected MODE 8, depth");
    long long mode = getinteger(argv[0]), depth = argc == 3 ? getinteger(argv[2]) : 16;
    if (mode != 8 || (depth != 8 && depth != 16)) error("Use MODE 8,8 or MODE 8,16");
    open_mode(false, 640, 480, depth / 8);
}

static void show(int page)
{
    McpGraphicsFlush();
    front_page = page;
    GfxHardwarePresent(gfx_game_mode, &screen[page]);
}

void cmd_page(void)
{
    GfxTarget();
    char *arg;
    if ((arg = checkstring(cmdline, "WRITE"))) {
        write_surface = GfxPage(arg);
    } else if ((arg = checkstring(cmdline, "DISPLAY"))) {
        show(getint(arg, 0, 1));
    } else if ((arg = checkstring(cmdline, "FLIP"))) {
        checkend(arg);
        int old_front = front_page;
        show(1 - old_front);
        write_surface = &screen[old_front];
    } else if ((arg = checkstring(cmdline, "SCROLL"))) {
        getargs(&arg, 7, ",");
        if (argc != 5 && argc != 7) error("Invalid PAGE SCROLL");
        struct gfx_surface *page = GfxPage(argv[0]);
        int dx = GfxCoordinate(argv[2]), dy = GfxCoordinate(argv[4]);
        int colour = argc == 7 ? getint(argv[6], -1, 0xffffff) : -2;
        int fill = colour < 0 ? colour : (int)GfxColour(page->depth, colour);
        GfxScroll(page, dx, -dy, fill);
    } else if ((arg = checkstring(cmdline, "COPY"))) {
        char delim[] = {',', tokenTO, 0};
        getargs(&arg, 7, delim);
        if (argc != 3 && argc != 5 && argc != 7) error("Invalid PAGE COPY");
        struct gfx_surface *src = GfxPage(argv[0]), *dst = GfxPage(argv[2]);
        if (src->width != dst->width || src->height != dst->height) error("Page size mismatch");
        bool keyed = false;
        if (argc >= 5) {
            if (checkstring(argv[4], "B")) GfxHardwareWait(gfx_game_mode);
            else if (checkstring(argv[4], "T")) keyed = true;
            else if (*argv[4] && !checkstring(argv[4], "I")) error("Expected I, B or T");
        }
        if (argc == 7) {
            if (!checkstring(argv[6], "T")) error("Expected T");
            keyed = true;
        }
        GfxCopy(dst, 0, 0, src, 0, 0, src->width, src->height, keyed ? 4 : 0);
    } else error("Unknown PAGE operation");
}

void cmd_framebuffer(void)
{
    GfxTarget();
    char *arg;
    if ((arg = checkstring(cmdline, "CREATE"))) {
        if (write_surface == &framebuffer) error("Framebuffer is write page");
        getargs(&arg, 3, ",");
        if (argc != 0 && argc != 1 && argc != 3) error("Invalid framebuffer size");
        int w = argc && *argv[0] ? getint(argv[0], 1, 1600) : screen[0].width;
        int h = argc == 3 ? getint(argv[2], 1, 1200) : screen[0].height;
        struct gfx_surface next;
        if (!GfxAllocate(&next, w, h, screen[0].depth)) error("Graphics memory full");
        GfxFree(&framebuffer);
        framebuffer = next;
    } else if ((arg = checkstring(cmdline, "WRITE"))) {
        checkend(arg);
        if (!framebuffer.data) error("No framebuffer");
        write_surface = &framebuffer;
    } else if ((arg = checkstring(cmdline, "WINDOW"))) {
        if (!framebuffer.data) error("No framebuffer");
        getargs(&arg, 7, ",");
        if (argc != 5 && argc != 7) error("Invalid framebuffer window");
        int x = getint(argv[0], 0, 1599), y = getint(argv[2], 0, 1199);
        struct gfx_surface *dst = &screen[getint(argv[4], 0, 1)];
        if (x + dst->width > framebuffer.width || y + dst->height > framebuffer.height)
            error("Framebuffer window outside");
        if (argc == 7) {
            if (checkstring(argv[6], "B")) GfxHardwareWait(gfx_game_mode);
            else if (!checkstring(argv[6], "I")) error("Expected I or B");
        }
        GfxCopy(dst, 0, 0, &framebuffer, x, y, dst->width, dst->height, 0);
    } else if ((arg = checkstring(cmdline, "CLOSE"))) {
        checkend(arg);
        GfxFree(&framebuffer);
    } else error("Unknown FRAMEBUFFER operation");
}

void cmd_palette(void)
{
    if (GfxTarget()->depth != 1) error("Select an indexed mode");
    char *arg = checkstring(cmdline, "SET");
    if (!arg) error("Expected PALETTE SET");
    getargs(&arg, 5, ",");
    if (argc != 3 && argc != 5) error("Invalid palette entry");
    int n = getint(argv[0], 0, 255);
    uint32_t rgb = getint(argv[2], 0, 0xffffff);
    unsigned alpha = argc == 5 ? getint(argv[4], 0, 255) : 255;
    gfx_palette[n] = rgb | (alpha << 24);
    GfxHardwarePalette(gfx_game_mode, n, gfx_palette[n]);
}

void cmd_wait_vblank(void)
{
    checkend(cmdline);
    GfxTarget();
    GfxHardwareWait(gfx_game_mode);
}

bool McpGraphicsClear(char *args)
{
    if (!active) return false;
    struct gfx_surface *s = GfxTarget();
    uint32_t rgb = *args && *args != '\'' ? getint(args, 0, 0xffffff) : 0;
    GfxFill(s, 0, 0, s->width, s->height, GfxColour(s->depth, rgb));
    return true;
}

void fun_gfxoverflow(void)
{
    iret = gfx_game_mode ? GfxHardwareOverflow() : 0;
    targ = T_INT;
}

void fun_gfxaccel(void)
{
    iret = GfxHardwareAccelerated();
    targ = T_INT;
}

void fun_gfxmaxpages(void)
{
    iret = active ? 1 : 0;
    targ = T_INT;
}
