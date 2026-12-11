/* Shared clipped software rendering and accelerated rectangular operations. */
#include "../Version.h"
#include "Graphics.h"
#include "../Fonts/X_8x13_LE.h"

static int minimum(int a, int b) { return a < b ? a : b; }
static int maximum(int a, int b) { return a > b ? a : b; }

int GfxCoordinate(char *arg) { return getint(arg, -32768, 32767); }

static unsigned char *pixel(const struct gfx_surface *s, int x, int y)
{
    return s->data + s->pitch * y + x * s->depth;
}

static bool contains(const struct gfx_surface *s, int x, int y)
{
    return x >= 0 && x < s->width && y >= 0 && y < s->height;
}

static void put(const struct gfx_surface *s, int x, int y, unsigned c)
{
    unsigned char *p = pixel(s, x, y);
    if (s->depth == 1) *p = c;
    else *(uint16_t *)p = c;
}

unsigned GfxRead(const struct gfx_surface *s, int x, int y)
{
    if (!contains(s, x, y)) return 0;
    const unsigned char *p = pixel(s, x, y);
    return s->depth == 1 ? *p : *(const uint16_t *)p;
}

void GfxPixel(struct gfx_surface *s, int x, int y, unsigned c)
{
    if (contains(s, x, y)) {
        put(s, x, y, c);
        GfxDamage(s, x, y, 1, 1);
    }
}

void GfxFill(struct gfx_surface *s, int x, int y, int w, int h, unsigned c)
{
    int right = minimum(s->width, x + w), bottom = minimum(s->height, y + h);
    x = maximum(0, x);
    y = maximum(0, y);
    w = right - x;
    h = bottom - y;
    if (w <= 0 || h <= 0) return;
    unsigned char *p = pixel(s, x, y);
    if (!GfxHardwareFill(p, s->pitch, w, h, s->depth, c)) {
        for (int row = 0; row < h; row++, p += s->pitch) {
            if (s->depth == 1) memset(p, c, w);
            else for (int col = 0; col < w; col++) ((uint16_t *)p)[col] = c;
            if ((row & 15) == 15) CheckAbort();
        }
        GfxDamage(s, x, y, w, h);
    }
}

void GfxCopy(struct gfx_surface *dst, int x, int y, const struct gfx_surface *src,
             int sx, int sy, int w, int h, int flags)
{
    if (src->depth != dst->depth) error("Graphics depth mismatch");
    bool mirror = flags & 1, flip = flags & 2, keyed = flags & 4;
    bool same = src->data == dst->data;
    int left = maximum(0, -x), right = minimum(w, dst->width - x);
    int top = maximum(0, -y), bottom = minimum(h, dst->height - y);
    if (mirror) {
        left = maximum(left, sx + w - src->width);
        right = minimum(right, sx + w);
    } else {
        left = maximum(left, -sx);
        right = minimum(right, src->width - sx);
    }
    if (flip) {
        top = maximum(top, sy + h - src->height);
        bottom = minimum(bottom, sy + h);
    } else {
        top = maximum(top, -sy);
        bottom = minimum(bottom, src->height - sy);
    }
    if (left >= right || top >= bottom) return;
    if (!same && !mirror && !flip &&
        GfxHardwareCopy(pixel(dst, x + left, y + top), dst->pitch,
                        pixel(src, sx + left, sy + top), src->pitch,
                        right - left, bottom - top, src->depth, keyed))
        return;
    bool backwards = same && y > sy;
    int row = backwards ? bottom - 1 : top, row_step = backwards ? -1 : 1;
    bool reverse_cols = same && x > sx;
    for (int rows = 0; rows < bottom - top; rows++, row += row_step) {
        int src_y = sy + (flip ? h - row - 1 : row);
        if (!mirror && !keyed) {
            memmove(pixel(dst, x + left, y + row), pixel(src, sx + left, src_y),
                    (right - left) * dst->depth);
        } else {
            for (int c = 0; c < right - left; c++) {
                int col = reverse_cols ? right - c - 1 : left + c;
                unsigned colour = GfxRead(src, sx + (mirror ? w - col - 1 : col), src_y);
                if (colour || !keyed) put(dst, x + col, y + row, colour);
            }
        }
        if ((rows & 15) == 15) CheckAbort();
    }
    GfxDamage(dst, x + left, y + top, right - left, bottom - top);
}

static void reverse_rows(struct gfx_surface *s, int a, int b, unsigned char *scratch)
{
    size_t bytes = (size_t)s->width * s->depth;
    while (a < --b) {
        unsigned char *first = pixel(s, 0, a++), *last = pixel(s, 0, b);
        memcpy(scratch, first, bytes);
        memcpy(first, last, bytes);
        memcpy(last, scratch, bytes);
        if ((a & 15) == 0) CheckAbort();
    }
}

static void scroll_wrap(struct gfx_surface *s, int dx, int dy)
{
    unsigned char scratch[1600 * 2];
    int w = s->width, h = s->height;
    dx %= w;
    dy %= h;
    if (dx < 0) dx += w;
    if (dy < 0) dy += h;
    if (dx) {
        size_t move = (size_t)(w - dx) * s->depth, wrap = (size_t)dx * s->depth;
        for (int y = 0; y < h; y++) {
            unsigned char *row = pixel(s, 0, y);
            memcpy(scratch, row + move, wrap);
            memmove(row + wrap, row, move);
            memcpy(row, scratch, wrap);
            if ((y & 15) == 15) CheckAbort();
        }
    }
    if (dy) {
        reverse_rows(s, 0, h - dy, scratch);
        reverse_rows(s, h - dy, h, scratch);
        reverse_rows(s, 0, h, scratch);
    }
    if (dx || dy) GfxDamage(s, 0, 0, w, h);
}

void GfxScroll(struct gfx_surface *s, int dx, int dy, int fill)
{
    int w = s->width, h = s->height;
    if (fill == -2) {
        scroll_wrap(s, dx, dy);
        return;
    }
    dx = maximum(-w, minimum(w, dx));
    dy = maximum(-h, minimum(h, dy));
    if (dx) {
        GfxCopy(s, dx, 0, s, 0, 0, w, h, 0);
        if (fill >= 0) GfxFill(s, dx > 0 ? 0 : w + dx, 0, abs(dx), h, fill);
    }
    if (dy) {
        GfxCopy(s, 0, dy, s, 0, 0, w, h, 0);
        if (fill >= 0) GfxFill(s, 0, dy > 0 ? 0 : h + dy, w, abs(dy), fill);
    }
}

static unsigned draw_colour(const struct gfx_surface *s, char *arg)
{
    return GfxColour(s->depth, arg && *arg ? getint(arg, 0, 0xffffff) : 0xffffff);
}

static int optional_fill(const struct gfx_surface *s, char *arg)
{
    int rgb = arg && *arg ? getint(arg, -1, 0xffffff) : -1;
    return rgb < 0 ? -1 : (int)GfxColour(s->depth, rgb);
}

void cmd_pixel(void)
{
    struct gfx_surface *s = GfxTarget();
    char *arg = checkstring(cmdline, "INDEX");
    bool indexed = arg != NULL;
    if (!indexed) arg = cmdline;
    getargs(&arg, 5, ",");
    if ((argc != 3 && argc != 5) || (indexed && (argc != 5 || s->depth != 1)))
        error("Invalid PIXEL arguments");
    unsigned c = indexed ? (unsigned)getint(argv[4], 0, 255) : draw_colour(s, argc == 5 ? argv[4] : NULL);
    GfxPixel(s, GfxCoordinate(argv[0]), GfxCoordinate(argv[2]), c);
}

static unsigned pixel_query(bool indexed)
{
    getargs(&ep, 5, ",");
    if (argc != 3 && argc != 5) error("Invalid PIXEL arguments");
    struct gfx_surface *s = argc == 5 ? GfxPage(argv[4]) : GfxTarget();
    if (indexed && s->depth != 1) error("Select an indexed mode");
    unsigned value = GfxRead(s, GfxCoordinate(argv[0]), GfxCoordinate(argv[2]));
    if (indexed) return value;
    if (s->depth == 1) return gfx_palette[value] & 0xffffff;
    unsigned r = value >> 11, g = (value >> 5) & 63, b = value & 31;
    return ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}

void fun_pixel(void) { iret = pixel_query(false); targ = T_INT; }
void fun_pixelindex(void) { iret = pixel_query(true); targ = T_INT; }

static void draw_line(struct gfx_surface *s, int x1, int y1, int x2, int y2, int width, unsigned c)
{
    if (y1 == y2) {
        GfxFill(s, minimum(x1, x2), y1 - width / 2, abs(x2 - x1) + 1, width, c);
        return;
    }
    if (x1 == x2) {
        GfxFill(s, x1 - width / 2, minimum(y1, y2), width, abs(y2 - y1) + 1, c);
        return;
    }
    int dx = abs(x2 - x1), dy = -abs(y2 - y1), err = dx + dy;
    int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1;
    unsigned steps = 0;
    for (;;) {
        if (width == 1) GfxPixel(s, x1, y1, c);
        else GfxFill(s, x1 - width / 2, y1 - width / 2, width, width, c);
        if (x1 == x2 && y1 == y2) break;
        int twice = 2 * err;
        if (twice >= dy) { err += dy; x1 += sx; }
        if (twice <= dx) { err += dx; y1 += sy; }
        if ((++steps & 63) == 0) CheckAbort();
    }
}

void cmd_line(void)
{
    struct gfx_surface *s = GfxTarget();
    getargs(&cmdline, 11, ",");
    if (argc < 7 || !(argc & 1)) error("Invalid LINE arguments");
    int x = GfxCoordinate(argv[0]), y = GfxCoordinate(argv[2]);
    int to_x = GfxCoordinate(argv[4]), to_y = GfxCoordinate(argv[6]);
    int width = argc >= 9 && *argv[8] ? getint(argv[8], 1, 32) : 1;
    draw_line(s, x, y, to_x, to_y, width, draw_colour(s, argc == 11 ? argv[10] : NULL));
}

void cmd_box(void)
{
    struct gfx_surface *s = GfxTarget();
    getargs(&cmdline, 13, ",");
    if (argc < 7 || !(argc & 1)) error("Invalid BOX arguments");
    int x = GfxCoordinate(argv[0]), y = GfxCoordinate(argv[2]);
    int w = getint(argv[4], 1, 32767), h = getint(argv[6], 1, 32767);
    int edge = argc >= 9 && *argv[8] ? getint(argv[8], 0, 32) : 1;
    unsigned outline = draw_colour(s, argc >= 11 ? argv[10] : NULL);
    int fill = optional_fill(s, argc == 13 ? argv[12] : NULL);
    if (fill >= 0) GfxFill(s, x, y, w, h, fill);
    if (!edge) return;
    int horizontal = minimum(h, edge), vertical = minimum(w, edge);
    GfxFill(s, x, y, w, horizontal, outline);
    GfxFill(s, x, y + h - horizontal, w, horizontal, outline);
    GfxFill(s, x, y + horizontal, vertical, h - 2 * horizontal, outline);
    GfxFill(s, x + w - vertical, y + horizontal, vertical, h - 2 * horizontal, outline);
}

static int ellipse_span(int rx, int ry, int dy)
{
    if (!ry) return rx;
    float q = (float)dy / ry;
    return (int)(rx * sqrtf(1.0f - q * q) + 0.5f);
}

void cmd_circle(void)
{
    struct gfx_surface *s = GfxTarget();
    getargs(&cmdline, 13, ",");
    if (argc < 5 || !(argc & 1)) error("Invalid CIRCLE arguments");
    int x = GfxCoordinate(argv[0]), y = GfxCoordinate(argv[2]), r = getint(argv[4], 0, 16383);
    int width = argc >= 7 && *argv[6] ? getint(argv[6], 0, 32) : 1;
    float aspect = argc >= 9 && *argv[8] ? getnumber(argv[8]) : 1.0f;
    if (!(aspect >= 0.125f && aspect <= 8.0f)) error("Invalid circle aspect");
    unsigned outline = draw_colour(s, argc >= 11 ? argv[10] : NULL);
    int fill = optional_fill(s, argc == 13 ? argv[12] : NULL);
    int rx = (int)(r * aspect + 0.5f);
    int inner_y = r - width, inner_x = maximum(0, rx - width);
    for (int row = maximum(0, y - r); row <= minimum(s->height - 1, y + r); row++) {
        int dy = row - y, outer = ellipse_span(rx, r, dy);
        if (fill >= 0) GfxFill(s, x - outer, row, 2 * outer + 1, 1, fill);
        if (width) {
            int inner = abs(dy) <= inner_y ? ellipse_span(inner_x, inner_y, dy) : -1;
            if (inner < 0) GfxFill(s, x - outer, row, 2 * outer + 1, 1, outline);
            else {
                GfxFill(s, x - outer, row, maximum(1, outer - inner), 1, outline);
                GfxFill(s, x + outer - maximum(1, outer - inner) + 1, row,
                        maximum(1, outer - inner), 1, outline);
            }
        }
        if ((row & 15) == 15) CheckAbort();
    }
}

void cmd_triangle(void)
{
    struct gfx_surface *s = GfxTarget();
    getargs(&cmdline, 15, ",");
    if (argc < 11 || !(argc & 1)) error("Invalid TRIANGLE arguments");
    int x[3], y[3], top = INT_MAX, bottom = INT_MIN;
    for (int i = 0; i < 3; i++) {
        x[i] = GfxCoordinate(argv[4 * i]);
        y[i] = GfxCoordinate(argv[4 * i + 2]);
        top = minimum(top, y[i]);
        bottom = maximum(bottom, y[i]);
    }
    unsigned outline = draw_colour(s, argc >= 13 ? argv[12] : NULL);
    int fill = optional_fill(s, argc == 15 ? argv[14] : NULL);
    if (fill >= 0) {
        for (int row = maximum(0, top); row <= minimum(s->height - 1, bottom); row++) {
            int left = INT_MAX, right = INT_MIN;
            for (int i = 0; i < 3; i++) {
                int j = (i + 1) % 3;
                if (y[i] == y[j] || row < minimum(y[i], y[j]) || row > maximum(y[i], y[j])) continue;
                int col = x[i] + (int)(((int64_t)x[j] - x[i]) * (row - y[i]) / (y[j] - y[i]));
                left = minimum(left, col);
                right = maximum(right, col);
            }
            if (left <= right) GfxFill(s, left, row, right - left + 1, 1, fill);
            if ((row & 15) == 15) CheckAbort();
        }
    }
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        draw_line(s, x[i], y[i], x[j], y[j], 1, outline);
    }
}

void cmd_text(void)
{
    struct gfx_surface *s = GfxTarget();
    getargs(&cmdline, 15, ",");
    if (argc < 5 || !(argc & 1)) error("Invalid TEXT arguments");
    int x = GfxCoordinate(argv[0]), y = GfxCoordinate(argv[2]);
    const unsigned char *str = (unsigned char *)getstring(argv[4]);
    unsigned length = *str++;
    int scale = argc >= 11 && *argv[10] ? getint(argv[10], 1, 8) : 1;
    if (argc >= 9 && *argv[8]) {
        char *font = argv[8];
        if (*font == '#') font++;
        getint(font, 1, 1);
    }
    int align = argc >= 7 && *argv[6] ? toupper((unsigned char)*argv[6]) : 'L';
    if (align == 'C') x -= 4 * scale * length;
    else if (align == 'R') x -= 8 * scale * length;
    else if (align != 'L') error("Use L, C or R alignment");
    unsigned fg = draw_colour(s, argc >= 13 ? argv[12] : NULL);
    int bg = optional_fill(s, argc == 15 ? argv[14] : NULL);
    if (bg >= 0) GfxFill(s, x, y, 8 * scale * length, 13 * scale, bg);
    for (unsigned i = 0; i < length; i++, x += 8 * scale) {
        unsigned c = str[i] >= 32 && str[i] < 127 ? str[i] : '?';
        const unsigned char *glyph = X_8x13_LE + 4 + (c - 32) * 13;
        for (int row = 0; row < 13; row++)
            for (int col = 0; col < 8; col++)
                if (glyph[row] & (128 >> col))
                    GfxFill(s, x + col * scale, y + row * scale, scale, scale, fg);
        if ((i & 7) == 7) CheckAbort();
    }
}
