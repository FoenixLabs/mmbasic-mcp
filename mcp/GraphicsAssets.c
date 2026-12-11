/* File-backed blit buffers, native tilemaps and sprite batches. */
#include <sys/stat.h>
#include <unistd.h>

#include "../Version.h"
#include "Graphics.h"
#include "PngDecode.h"

enum { BLIT_BUFFERS = 64, HIT_LIMIT = 7, HIT_WORDS = GFX_SPRITES / 32 };
static struct gfx_surface blit[BLIT_BUFFERS], bmp_pending, png_pending;
static FILE *bmp_file;
static FILE *png_file;
static upng_t *png_decoder;

static struct {
    unsigned cols, rows;
} maps[4];
static struct {
    int map, x, y;  /* Public map number, zero for no map. */
} layers[GFX_LAYERS];

static struct gfx_sprite sprites[GFX_SPRITES], queued[GFX_SPRITES];
static unsigned queue_count;
static uint32_t touches[GFX_SPRITES][HIT_WORDS];
static unsigned char new_hits[GFX_SPRITES][HIT_LIMIT], hits[GFX_SPRITES], edges[GFX_SPRITES];

static unsigned char *tiles(int id)
{
    return gfx_game + 2 * GFX_INDEX_BYTES + id * GFX_TILE_SLOT;
}

static uint16_t *map_cells(int id) { return (uint16_t *)(tiles(id) + GFX_TILES * GFX_TILE_BYTES); }
static unsigned char *sprite_images(void) { return tiles(4); }

static void close_png(void)
{
    upng_free(png_decoder);
    png_decoder = NULL;
    if (png_file) fclose(png_file);
    png_file = NULL;
}

void GfxAssetsReset(void)
{
    if (bmp_file) fclose(bmp_file);
    bmp_file = NULL;
    GfxFree(&bmp_pending);
    close_png();
    GfxFree(&png_pending);
    for (unsigned i = 0; i < BLIT_BUFFERS; i++) GfxFree(&blit[i]);
    memset(maps, 0, sizeof maps);
    memset(layers, 0, sizeof layers);
    memset(sprites, 0, sizeof sprites);
    queue_count = 0;
    memset(touches, 0, sizeof touches);
    memset(hits, 0, sizeof hits);
    memset(edges, 0, sizeof edges);
}

static unsigned le16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t le32(const unsigned char *p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }

static void bmp_error(const char *message)
{
    fclose(bmp_file);
    bmp_file = NULL;
    GfxFree(&bmp_pending);
    error("$", (char *)message);
}

void GfxLoadBmp(struct gfx_surface *result, const char *path, int x, int y, int w, int h, int depth)
{
    unsigned char head[54], row[1600 * 4];
    unsigned colours[256] = {0};
    bmp_file = McpOpenTextFile(path);
    if (!bmp_file) error("Cannot open bitmap file");
    if (fread(head, 1, sizeof head, bmp_file) != sizeof head || memcmp(head, "BM", 2) ||
        le32(head + 14) < 40 || le16(head + 26) != 1 || le32(head + 30))
        bmp_error("Expected uncompressed BMP");
    int32_t wide = le32(head + 18), signed_height = le32(head + 22);
    unsigned stride, wide_bytes = le16(head + 28) / 8, offset = le32(head + 10);
    if (wide < 1 || wide > 1600 || signed_height == 0 || signed_height < -1200 ||
        signed_height > 1200 || (le16(head + 28) != 8 && le16(head + 28) != 24 && le16(head + 28) != 32))
        bmp_error("Unsupported BMP size or depth");
    unsigned dib = le32(head + 14);
    if (offset < 54 || dib > offset - 14) bmp_error("Invalid BMP offset");
    int high = abs(signed_height);
    stride = (wide * wide_bytes + 3) & ~3u;
    struct stat info;
    if (fstat(fileno(bmp_file), &info) || info.st_size < 0 ||
        (unsigned long)info.st_size < offset ||
        (unsigned long)info.st_size - offset < stride * (unsigned)high)
        bmp_error("Truncated BMP pixel data");
    if (!w) w = wide - x;
    if (!h) h = high - y;
    if (x < 0 || y < 0 || w < 1 || h < 1 || x > wide - w || y > high - h)
        bmp_error("BMP region out of bounds");
    if (wide_bytes == 1) {
        unsigned count = le32(head + 46);
        if (!count) count = 256;
        if (count > 256 || offset - 14 - dib < count * 4 ||
            fseek(bmp_file, 14 + dib, SEEK_SET)) bmp_error("Invalid BMP palette");
        for (unsigned n = 0; n < count; n++) {
            unsigned char colour[4];
            if (fread(colour, 1, 4, bmp_file) != 4) bmp_error("Truncated BMP palette");
            colours[n] = GfxColour(depth, le32(colour) & 0xffffff);
        }
    }
    if (!GfxAllocate(&bmp_pending, w, h, depth)) bmp_error("Graphics memory full");
    /* Small direct-mapped cache for repeated source colours. */
    uint32_t cached[64] = {0};
    unsigned converted[64] = {0};
    for (int i = 0; i < h; i++) {
        unsigned line = signed_height < 0 ? y + i : high - 1 - y - i;
        if (fseek(bmp_file, offset + line * stride + x * wide_bytes, SEEK_SET) ||
            fread(row, wide_bytes, w, bmp_file) != (size_t)w)
            bmp_error("Cannot read BMP pixels");
        unsigned char *out = bmp_pending.data + i * bmp_pending.pitch;
        for (int j = 0; j < w; j++) {
            const unsigned char *in = row + j * wide_bytes;
            unsigned c;
            if (wide_bytes == 1) c = colours[*in];
            else {
                unsigned rgb = in[0] | (unsigned)in[1] << 8 | (unsigned)in[2] << 16;
                unsigned slot = ((rgb >> 16) ^ (rgb >> 8) ^ rgb) & 63;
                if (cached[slot] != rgb + 1) {
                    cached[slot] = rgb + 1;
                    converted[slot] = GfxColour(depth, rgb);
                }
                c = converted[slot];
            }
            if (depth == 1) out[j] = c;
            else ((uint16_t *)out)[j] = c;
        }
        if ((i & 7) == 7) CheckAbort();
    }
    fclose(bmp_file);
    bmp_file = NULL;
    *result = bmp_pending;
    bmp_pending = (struct gfx_surface){0};
}

static int number(char *arg, int max)
{
    skipspace(arg);
    if (*arg == '#') arg++;
    return getint(arg, 1, max) - 1;
}

struct gfx_surface *GfxBlitBuffer(char *arg)
{
    struct gfx_surface *image = &blit[number(arg, BLIT_BUFFERS)];
    if (!image->data) error("BLIT buffer is empty");
    return image;
}

static int offset_arg(int argc, char **argv, int pos)
{
    return argc > pos && *argv[pos] ? getint(argv[pos], 0, 1599) : 0;
}

struct png_region {
    int x, y, cutoff;
    uint32_t cached_rgb[64];
    unsigned cached_value[64];
};

static int png_row(void *context, unsigned y, const unsigned char *rgba)
{
    struct png_region *r = context;
    if (y < (unsigned)r->y || y >= (unsigned)(r->y + png_pending.height)) return 1;
    unsigned char *out = png_pending.data + (y - r->y) * png_pending.pitch;
    const unsigned char *in = rgba + r->x * 4;
    for (int x = 0; x < png_pending.width; x++, in += 4) {
        unsigned value = 0;
        if (in[3] >= r->cutoff) {
            uint32_t rgb = (unsigned)in[0] << 16 | (unsigned)in[1] << 8 | in[2];
            unsigned slot = (in[0] ^ in[1] ^ in[2]) & 63;
            if (r->cached_rgb[slot] != rgb + 1) {
                r->cached_rgb[slot] = rgb + 1;
                r->cached_value[slot] = r->cutoff ? GfxOpaqueColour(png_pending.depth, rgb)
                                                 : GfxColour(png_pending.depth, rgb);
            }
            value = r->cached_value[slot];
        }
        if (png_pending.depth == 1) out[x] = value;
        else ((uint16_t *)out)[x] = value;
    }
    return 1;
}

static void png_failure(const char *message)
{
    close_png();
    GfxFree(&png_pending);
    error("$", (char *)message);
}

static void png_check(upng_error result)
{
    if (result == UPNG_EOK) return;
    if (result == UPNG_ENOMEM) png_failure("PNG decoder out of memory");
    if (result == UPNG_EUNINTERLACED) png_failure("Interlaced PNG not supported");
    png_failure("Invalid or unsupported PNG");
}

static void load_png(char *path, int x, int y, int w, int h, int depth, int cutoff)
{
    const char *name = strrchr(path, '/');
    if (!strchr(name ? name + 1 : path, '.')) {
        if (strlen(path) + sizeof ".png" > STRINGSIZE) error("PNG path is too long");
        strcat(path, ".png");
    }
    png_file = McpOpenTextFile(path);
    if (!png_file) png_failure("Cannot open PNG file");
    png_decoder = upng_new_from_stream(png_file);
    if (!png_decoder) png_failure("PNG decoder out of memory");
    png_check(upng_header(png_decoder));
    int width = upng_get_width(png_decoder), height = upng_get_height(png_decoder);
    if (!w) w = width - x;
    if (!h) h = height - y;
    if (w < 1 || h < 1 || x > width - w || y > height - h) png_failure("PNG region out of bounds");
    if (!GfxAllocate(&png_pending, w, h, depth)) png_failure("Graphics memory full");
    struct png_region region = {.x = x, .y = y, .cutoff = cutoff};
    png_check(upng_decode_rows(png_decoder, png_row, &region));
    close_png();
}

void McpLoadPng(char *args)
{
    struct gfx_surface *dst = GfxTarget();
    getargs(&args, 7, ",");
    if (argc != 1 && argc != 3 && argc != 5 && argc != 7) error("Invalid LOAD PNG");
    int x = argc >= 3 && *argv[2] ? GfxCoordinate(argv[2]) : 0;
    int y = argc >= 5 && *argv[4] ? GfxCoordinate(argv[4]) : 0;
    int cutoff = argc == 7 && *argv[6] ? getint(argv[6], 0, 15) * 16 : 128;
    char path[STRINGSIZE];
    strcpy(path, getCstring(argv[0]));
    load_png(path, 0, 0, 0, 0, dst->depth, cutoff);
    GfxCopy(dst, x, y, &png_pending, 0, 0, png_pending.width, png_pending.height, cutoff ? 4 : 0);
    GfxFree(&png_pending);
}

void cmd_blit(void)
{
    struct gfx_surface *s = GfxTarget();
    char *arg;
    char *png;
    if ((arg = checkstring(cmdline, "CREATE"))) {
        getargs(&arg, 5, ",");
        if (argc != 5) error("Invalid BLIT CREATE");
        struct gfx_surface *image = &blit[number(argv[0], BLIT_BUFFERS)];
        if (image->data) error("BLIT buffer already exists");
        int w = getint(argv[2], 1, 1600), h = getint(argv[4], 1, 1200);
        if (!GfxAllocate(image, w, h, s->depth)) error("Graphics memory full");
    } else if ((arg = checkstring(cmdline, "READ"))) {
        getargs(&arg, 11, ",");
        if (argc != 9 && argc != 11) error("Invalid BLIT READ");
        int id = number(argv[0], BLIT_BUFFERS), x = GfxCoordinate(argv[2]), y = GfxCoordinate(argv[4]);
        int w = getint(argv[6], 1, 1600), h = getint(argv[8], 1, 1200);
        if (argc == 11) s = GfxPage(argv[10]);
        if (x < 0 || y < 0 || x + w > s->width || y + h > s->height) error("BLIT source out of bounds");
        if (!blit[id].data && !GfxAllocate(&blit[id], w, h, s->depth)) error("Graphics memory full");
        if (blit[id].width != w || blit[id].height != h) error("BLIT buffer size mismatch");
        GfxCopy(&blit[id], 0, 0, s, x, y, w, h, 0);
    } else if ((arg = checkstring(cmdline, "WRITE"))) {
        getargs(&arg, 7, ",");
        if (argc != 5 && argc != 7) error("Invalid BLIT WRITE");
        const struct gfx_surface *image = GfxBlitBuffer(argv[0]);
        int x = GfxCoordinate(argv[2]), y = GfxCoordinate(argv[4]);
        int flags = argc == 7 ? getint(argv[6], 0, 7) : 0;
        GfxCopy(s, x, y, image, 0, 0, image->width, image->height, flags);
    } else if ((arg = checkstring(cmdline, "COPY"))) {
        getargs(&arg, 15, ",");
        if (argc != 11 && argc != 13 && argc != 15) error("Invalid BLIT COPY");
        int sx = GfxCoordinate(argv[0]), sy = GfxCoordinate(argv[2]);
        int x = GfxCoordinate(argv[4]), y = GfxCoordinate(argv[6]);
        int w = getint(argv[8], 1, 1600), h = getint(argv[10], 1, 1200);
        const struct gfx_surface *src = s;
        if (argc >= 13 && *argv[12]) src = GfxPage(argv[12]);
        int flags = argc == 15 ? getint(argv[14], 0, 7) : 0;
        if (src == s && (flags & 3)) error("Mirroring requires a separate BLIT source");
        GfxCopy(s, x, y, src, sx, sy, w, h, flags);
    } else if ((png = checkstring(cmdline, "LOADPNG")) || (arg = checkstring(cmdline, "LOADBMP")) ||
               (arg = checkstring(cmdline, "LOAD"))) {
        if (png) arg = png;
        getargs(&arg, 11, ",");
        if (argc < 3 || !(argc & 1)) error("Invalid BLIT LOAD");
        int id = number(argv[0], BLIT_BUFFERS);
        int x = offset_arg(argc, argv, 4), y = offset_arg(argc, argv, 6), w = offset_arg(argc, argv, 8), h = offset_arg(argc, argv, 10);
        char path[STRINGSIZE];
        strcpy(path, getCstring(argv[2]));
        struct gfx_surface next;
        if (png) {
            load_png(path, x, y, w, h, s->depth, 128);
            next = png_pending;
            png_pending = (struct gfx_surface){0};
        } else GfxLoadBmp(&next, path, x, y, w, h, s->depth);
        struct gfx_surface previous = blit[id];
        blit[id] = next;
        GfxFree(&previous);
    } else if ((arg = checkstring(cmdline, "CLOSE"))) {
        GfxFree(&blit[number(arg, BLIT_BUFFERS)]);
    } else error("Unknown BLIT operation");
}

static void require_game(void)
{
    if (!gfx_game_mode) error("Select MODE GAME first");
}

static void update_layer(int layer)
{
    int id = layers[layer].map - 1;
    if (id < 0) GfxHardwareTile(layer, NULL, NULL, 0, 0, 0, 0);
    else GfxHardwareTile(layer, map_cells(id), tiles(id), maps[id].cols, maps[id].rows,
                         layers[layer].x, layers[layer].y);
}

static int map_dimension(char *arg)
{
    int n = getint(arg, 32, 256);
    if (n & (n - 1)) error("Map size must be 32,64,128,256");
    return n;
}

static void load_atlas(char *arg)
{
    getargs(&arg, 13, ",");
    if (argc < 9 || !(argc & 1)) error("Expected map,first,page,columns,rows[,step[,background]]");
    int map = number(argv[0], 4);
    if (!maps[map].cols) error("Create a tilemap first");
    int first = getint(argv[2], 1, GFX_TILES - 1);
    const struct gfx_surface *src = GfxPage(argv[4]);
    int cols = getint(argv[6], 1, 100), rows = getint(argv[8], 1, 75);
    int step = argc >= 11 ? getint(argv[10], 16, 1600) : 16;
    if (src->depth != 1 || (cols - 1) * step + 16 > src->width ||
        (rows - 1) * step + 16 > src->height || cols * rows > GFX_TILES - first)
        error("Tile atlas is out of bounds");
    int background = argc == 13 ? getint(argv[12], 0, GFX_TILES - 1) : 0;
    unsigned char floor[GFX_TILE_BYTES];
    if (background) memcpy(floor, tiles(map) + background * GFX_TILE_BYTES, sizeof floor);
    unsigned char *out = tiles(map) + first * GFX_TILE_BYTES;
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            unsigned char *tile = out + (y * cols + x) * GFX_TILE_BYTES;
            const unsigned char *pixels = src->data + y * step * src->pitch + x * step;
            for (int row = 0; row < 16; row++, pixels += src->pitch) {
                if (background) {
                    for (int col = 0; col < 16; col++) {
                        int index = row * 16 + col;
                        tile[index] = pixels[col] ? pixels[col] : floor[index];
                    }
                } else memcpy(tile + row * 16, pixels, 16);
            }
        }
        CheckAbort();
    }
    GfxHardwarePublish(out, cols * rows * GFX_TILE_BYTES);
}

void cmd_tilemap(void)
{
    require_game();
    char *arg;
    if ((arg = checkstring(cmdline, "CREATE"))) {
        getargs(&arg, 5, ",");
        if (argc != 5) error("Expected map,columns,rows");
        int id = number(argv[0], 4), cols = map_dimension(argv[2]), rows = map_dimension(argv[4]);
        for (int i = 0; i < GFX_LAYERS; i++)
            if (layers[i].map == id + 1) {
                layers[i].map = 0;
                update_layer(i);
            }
        GfxHardwareWait(true);
        maps[id].cols = cols;
        maps[id].rows = rows;
        memset(tiles(id), 0, GFX_TILE_SLOT);
        GfxHardwarePublish(tiles(id), GFX_TILE_SLOT);
    } else if ((arg = checkstring(cmdline, "SHOW"))) {
        getargs(&arg, 3, ",");
        if (argc != 3) error("Expected map,layer");
        int layer = getint(argv[2], 0, GFX_LAYERS - 1), id = getint(argv[0], 0, 4);
        if (id && !maps[id - 1].cols) error("Create a tilemap first");
        layers[layer].map = id;
        layers[layer].x = layers[layer].y = 0;
        update_layer(layer);
    } else if ((arg = checkstring(cmdline, "ATLAS"))) {
        load_atlas(arg);
    } else if ((arg = checkstring(cmdline, "SET"))) {
        getargs(&arg, 9, ",");
        if (argc != 7 && argc != 9) error("Expected map,x,y,tile[,flip]");
        int id = number(argv[0], 4);
        if (!maps[id].cols) error("Create a tilemap first");
        unsigned x = getint(argv[2], 0, maps[id].cols - 1), y = getint(argv[4], 0, maps[id].rows - 1);
        unsigned tile = getint(argv[6], 0, 1023), flip = argc == 9 ? getint(argv[8], 0, 3) : 0;
        uint16_t *entry = map_cells(id) + y * maps[id].cols + x;
        *entry = tile | (flip << 10);
        GfxHardwarePublish(entry, sizeof *entry);
    } else if ((arg = checkstring(cmdline, "FILL"))) {
        getargs(&arg, 3, ",");
        if (argc != 3) error("Expected map,tile");
        int id = number(argv[0], 4);
        if (!maps[id].cols) error("Create a tilemap first");
        unsigned tile = getint(argv[2], 0, 1023), count = maps[id].cols * maps[id].rows;
        uint16_t *cells = map_cells(id);
        for (unsigned n = 0; n < count; n++) cells[n] = tile;
        GfxHardwarePublish(cells, count * sizeof *cells);
    } else if ((arg = checkstring(cmdline, "TILE")) || (arg = checkstring(cmdline, "LOAD"))) {
        bool solid = checkstring(cmdline, "TILE") != NULL;
        getargs(&arg, 9, ",");
        if ((solid && argc != 5) || (!solid && (argc < 5 || !(argc & 1))))
            error("Invalid tile image arguments");
        int id = number(argv[0], 4);
        if (!maps[id].cols) error("Create a tilemap first");
        unsigned tile = getint(argv[2], 1, 1023);
        unsigned char *out = tiles(id) + tile * GFX_TILE_BYTES;
        if (solid) memset(out, getint(argv[4], 0, 255), GFX_TILE_BYTES);
        else {
            int x = offset_arg(argc, argv, 6), y = offset_arg(argc, argv, 8);
            struct gfx_surface image, dst = {out, 16, 16, 16, 1};
            GfxLoadBmp(&image, getCstring(argv[4]), x, y, 16, 16, 1);
            GfxCopy(&dst, 0, 0, &image, 0, 0, 16, 16, 0);
            GfxFree(&image);
        }
        GfxHardwarePublish(out, GFX_TILE_BYTES);
    } else error("Unknown TILEMAP operation");
}

void cmd_layer(void)
{
    require_game();
    char *arg = checkstring(cmdline, "SCROLL");
    if (!arg) error("Expected LAYER SCROLL");
    getargs(&arg, 5, ",");
    if (argc != 5) error("Expected layer,x,y");
    int layer = getint(argv[0], 0, GFX_LAYERS - 1), id = layers[layer].map - 1;
    if (id < 0) error("Layer has no tilemap");
    int width = maps[id].cols * 16, height = maps[id].rows * 16;
    int x = GfxCoordinate(argv[2]) % width, y = GfxCoordinate(argv[4]) % height;
    layers[layer].x = x < 0 ? x + width : x;
    layers[layer].y = y < 0 ? y + height : y;
    update_layer(layer);
}

static void record_hit(unsigned sprite, unsigned code)
{
    if (hits[sprite] < HIT_LIMIT) new_hits[sprite][hits[sprite]++] = code;
}

static void sprite_collisions(void)
{
    int w, h;
    /* Screen edges refer to the visible page. */
    GfxScreenSize(&w, &h);
    memset(hits, 0, sizeof hits);
    for (unsigned i = 0; i < GFX_SPRITES; i++) {
        struct gfx_sprite *a = &sprites[i];
        unsigned now = a->shown ? ((a->x < 0) | ((a->x + 16 > w) << 1) |
                       ((a->y < 0) << 2) | ((a->y + 16 > h) << 3)) : 0;
        for (unsigned k = 0; k < 4; k++)
            if ((now & ~edges[i]) & (1u << k)) record_hit(i, 0xf1 + k);
        edges[i] = now;
        for (unsigned j = i + 1; j < GFX_SPRITES; j++) {
            struct gfx_sprite *b = &sprites[j];
            uint32_t bit_b = 1u << (j % 32), bit_a = 1u << (i % 32);
            if (a->shown && b->shown && (!a->layer || !b->layer || a->layer == b->layer) &&
                abs(a->x - b->x) <= 16 && abs(a->y - b->y) <= 16) {
                if (!(touches[i][j / 32] & bit_b)) {
                    record_hit(i, j + 1);
                    record_hit(j, i + 1);
                }
                touches[i][j / 32] |= bit_b;
                touches[j][i / 32] |= bit_a;
            } else {
                touches[i][j / 32] &= ~bit_b;
                touches[j][i / 32] &= ~bit_a;
            }
        }
        if ((i & 15) == 15) CheckAbort();
    }
}

void cmd_sprite(void)
{
    require_game();
    char *arg;
    if ((arg = checkstring(cmdline, "LOADBMP")) || (arg = checkstring(cmdline, "LOAD")) ||
        (arg = checkstring(cmdline, "FILL"))) {
        bool solid = checkstring(cmdline, "FILL") != NULL;
        getargs(&arg, 7, ",");
        if ((solid && argc != 3) || (!solid && (argc < 3 || !(argc & 1))))
            error("Invalid sprite image arguments");
        int id = number(argv[0], GFX_SPRITES);
        unsigned char *out = sprite_images() + id * GFX_TILE_BYTES;
        if (solid) memset(out, getint(argv[2], 0, 255), GFX_TILE_BYTES);
        else {
            int x = offset_arg(argc, argv, 4), y = offset_arg(argc, argv, 6);
            struct gfx_surface image, dst = {out, 16, 16, 16, 1};
            GfxLoadBmp(&image, getCstring(argv[2]), x, y, 16, 16, 1);
            GfxCopy(&dst, 0, 0, &image, 0, 0, 16, 16, 0);
            GfxFree(&image);
        }
        GfxHardwarePublish(out, GFX_TILE_BYTES);
        sprites[id].loaded = true;
    } else if ((arg = checkstring(cmdline, "SHOW"))) {
        getargs(&arg, 9, ",");
        if (argc < 5 || !(argc & 1)) error("Expected sprite,x,y[,layer[,flip]]");
        int id = number(argv[0], GFX_SPRITES);
        if (!sprites[id].loaded) error("Sprite image is empty");
        int x = getint(argv[2], -1024, 1023), y = getint(argv[4], -1024, 1023);
        int layer = argc >= 7 ? getint(argv[6], 0, GFX_LAYERS - 1) : 0;
        int flip = argc == 9 ? getint(argv[8], 0, 3) : 0;
        sprites[id] = (struct gfx_sprite){.x = x, .y = y, .layer = layer, .flip = flip,
                                          .loaded = true, .shown = true, .image = id};
    } else if ((arg = checkstring(cmdline, "HIDE"))) {
        sprites[number(arg, GFX_SPRITES)].shown = false;
    } else if ((arg = checkstring(cmdline, "CLOSE"))) {
        sprites[number(arg, GFX_SPRITES)] = (struct gfx_sprite){0};
    } else if ((arg = checkstring(cmdline, "QUEUE"))) {
        getargs(&arg, 7, ",");
        if (argc != 5 && argc != 7) error("Expected image,x,y[,flip]");
        int image = getint(argv[0], 1, GFX_TILES - 1);
        int x = getint(argv[2], -1024, 1023), y = getint(argv[4], -1024, 1023);
        int flip = argc == 7 ? getint(argv[6], 0, 3) : 0;
        int w, h;
        GfxScreenSize(&w, &h);
        if (x <= -16 || y <= -16 || x >= w || y >= h) return;
        if (queue_count == GFX_SPRITES) error("Sprite queue is full");
        /* Hardware draws lower slots on top, so put the newest sprite first. */
        queued[GFX_SPRITES - 1 - queue_count++] = (struct gfx_sprite){
            .x = x, .y = y, .flip = flip, .shown = true, .image = image
        };
    } else if ((arg = checkstring(cmdline, "PRESENT"))) {
        int map = number(arg, 4);
        if (!maps[map].cols) error("Create a tilemap first");
        struct gfx_sprite *batch = queued + GFX_SPRITES - queue_count;
        for (unsigned i = 0; i < queue_count; i++) batch[i].layer = i / 32;
        GfxHardwareSprites(batch, queue_count, tiles(map), false);
        queue_count = 0;
    } else if ((arg = checkstring(cmdline, "COMMIT"))) {
        checkend(arg);
        unsigned count[GFX_LAYERS] = {0};
        for (unsigned i = 0; i < GFX_SPRITES; i++)
            if (sprites[i].shown && ++count[sprites[i].layer] > (McpGeneration == 1 ? 64u : 32u))
                error("Sprite layer is full");
        GfxHardwareSprites(sprites, GFX_SPRITES, sprite_images(), true);
        sprite_collisions();
    } else error("Unknown SPRITE operation");
}

void fun_sprite(void)
{
    require_game();
    getargs(&ep, 5, ",");
    if (argc != 3 && argc != 5) error("Invalid SPRITE query");
    int id = number(argv[2], GFX_SPRITES);
    int selector = toupper((unsigned char)*argv[0]);
    if (argv[0][1] || (selector != 'C' && argc == 5)) error("Invalid SPRITE selector");
    const struct gfx_sprite *s = &sprites[id];
    switch (selector) {
    case 'X': iret = s->shown ? s->x : -1000; break;
    case 'Y': iret = s->shown ? s->y : -1000; break;
    case 'W': case 'H': iret = s->loaded ? 16 : 0; break;
    case 'E': iret = edges[id]; break;
    case 'C':
        iret = argc == 5 ? new_hits[id][getint(argv[4], 1, hits[id]) - 1] : hits[id] ? hits[id] : -1;
        break;
    default: error("Invalid SPRITE selector");
    }
    targ = T_INT;
}
