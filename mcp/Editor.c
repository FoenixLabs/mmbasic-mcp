#include <stdbool.h>
#include <errno.h>
#include <stdint.h>
#include <strings.h>

#include "../Version.h"
#include "EditorScreen.h"
#include "ScreenInput.h"

enum {
    KEY_SAVE = KEY_F1, KEY_RUN = KEY_F2, KEY_FIND = KEY_F3,
    KEY_MARK = KEY_F4, KEY_PASTE = KEY_F5, KEY_FIND_NEXT = KEY_F6,
    KEY_REPLACE = KEY_F7, KEY_REPLACE_AGAIN = KEY_F8,
    KEY_IMPORT = KEY_F9, KEY_EXPORT = KEY_F10, KEY_HELP = KEY_F11,
    KEY_INDENT = KEY_F12,
    DEFAULT_COLOUR = 0xf0,
    KEYWORD_COLOUR = 0xe0,
    STRING_COLOUR = 0xb0,
    COMMENT_COLOUR = 0xa0,
    NUMBER_COLOUR = 0xd0,
    STATUS_COLOUR = 0x0f
};

enum redraw { REDRAW_NONE, REDRAW_LINE, REDRAW_ALL };

struct editor {
    /* Text lives on either side of the gap; left is also the cursor offset. */
    char *text;
    size_t capacity, left, right;
    size_t line_start, line_number, preferred_column;
    size_t top_start, top_number, first_column;
    size_t error_line, error_offset, mark, match;
    char *clipboard;
    size_t clip_length;
    struct editor_screen_size screen;
    bool changed, marking, overtype, missing_file, basic;
    enum redraw redraw;
    struct mcp_key_reader keys;
    int previous_key;
    char search[STRINGSIZE], path[STRINGSIZE], message[STRINGSIZE];
};

static size_t text_size(const struct editor *ed)
{
    return ed->left + ed->capacity - ed->right;
}

static char text_at(const struct editor *ed, size_t offset)
{
    if (offset >= text_size(ed)) return 0;
    return ed->text[offset < ed->left ? offset : offset + ed->right - ed->left];
}

static void move_gap(struct editor *ed, size_t offset)
{
    if (offset < ed->left) {
        size_t count = ed->left - offset;
        ed->right -= count;
        memmove(ed->text + ed->right, ed->text + offset, count);
    } else if (offset > ed->left) {
        size_t count = offset - ed->left;
        memmove(ed->text + ed->left, ed->text + ed->right, count);
        ed->right += count;
    }
    ed->left = offset;
}

static size_t line_end(const struct editor *ed, size_t offset)
{
    while (text_at(ed, offset) && text_at(ed, offset) != '\n') offset++;
    return offset;
}

static size_t line_before(const struct editor *ed, size_t start)
{
    size_t offset = start ? start - 1 : 0;
    while (offset && text_at(ed, offset - 1) != '\n') offset--;
    return offset;
}

static size_t copy_line(const struct editor *ed, size_t offset, char *line)
{
    size_t length = 0;
    char c;
    while ((c = text_at(ed, offset + length)) && c != '\n') {
        line[length++] = c;
    }
    line[length] = 0;
    return length;
}

static bool reserve_gap(struct editor *ed, size_t needed)
{
    if (ed->right - ed->left >= needed) return true;
    if (needed > SIZE_MAX - text_size(ed)) {
        strcpy(ed->message, "Editor memory is full");
        return false;
    }
    size_t capacity = text_size(ed) + needed;
    if (capacity <= SIZE_MAX - ed->capacity / 2) capacity += ed->capacity / 2;
    char *text = realloc(ed->text, capacity);
    if (!text) {
        strcpy(ed->message, "Editor memory is full");
        return false;
    }
    size_t suffix = ed->capacity - ed->right;
    memmove(text + capacity - suffix, text + ed->right, suffix);
    ed->text = text;
    ed->right = capacity - suffix;
    ed->capacity = capacity;
    return true;
}

static void insert_text(struct editor *ed, int key)
{
    if (key == '\r' || key == '\n') {
        if (!reserve_gap(ed, 1)) return;
        ed->text[ed->left++] = '\n';
        ed->line_number++;
        ed->line_start = ed->left;
        ed->redraw = REDRAW_ALL;
    } else {
        size_t count = key == '\t' ? Option.Tab - (ed->left - ed->line_start) % Option.Tab : 1;
        bool replace = ed->overtype && key != '\t' && ed->left < line_end(ed, ed->left);
        if (!replace && line_end(ed, ed->left) - ed->line_start + count > MAXSTRLEN) {
            strcpy(ed->message, "Line is too long");
            return;
        }
        if (replace) ed->right++;
        else if (!reserve_gap(ed, count)) return;
        memset(ed->text + ed->left, key == '\t' ? ' ' : key, count);
        ed->left += count;
        ed->redraw = REDRAW_LINE;
    }
    ed->changed = true;
    ed->match = SIZE_MAX;
    ed->preferred_column = ed->left - ed->line_start;
}

static void delete_text(struct editor *ed, bool backspace)
{
    size_t offset = ed->left;
    if (backspace) {
        if (!offset) return;
        offset--;
    }
    char c = text_at(ed, offset);
    if (!c) return;

    size_t start = backspace && c == '\n' ? line_before(ed, ed->line_start) : ed->line_start;
    if (c == '\n' && line_end(ed, offset + 1) - start - 1 > MAXSTRLEN) {
        strcpy(ed->message, "Joined line would be too long");
        return;
    }

    move_gap(ed, offset);
    ed->right++;
    if (backspace && c == '\n') {
        ed->line_start = start;
        ed->line_number--;
        if (ed->line_number < ed->top_number) {
            ed->top_number = ed->line_number;
            ed->top_start = start;
        }
    }
    ed->changed = true;
    ed->redraw = c == '\n' ? REDRAW_ALL : REDRAW_LINE;
    ed->preferred_column = ed->left - ed->line_start;
}

static void jump_to(struct editor *ed, size_t offset);

static void move_cursor(struct editor *ed, int key)
{
    if (key == KEY_FIRST || (key == KEY_HOME && ed->previous_key == KEY_HOME)) {
        jump_to(ed, 0);
        return;
    }
    if (key == KEY_LAST || (key == KEY_END && ed->previous_key == KEY_END)) {
        jump_to(ed, text_size(ed));
        return;
    }
    size_t end = line_end(ed, ed->left);
    size_t target = ed->left;

    if (key == KEY_UP || key == KEY_DOWN || key == KEY_PAGE_UP || key == KEY_PAGE_DOWN) {
        bool up = key == KEY_UP || key == KEY_PAGE_UP;
        int rows = 1;
        if (key == KEY_PAGE_UP || key == KEY_PAGE_DOWN) {
            int body = ed->screen.rows - 2;
            int row = ed->line_number - ed->top_number;
            rows = up ? row : body - 1 - row;
            if (!rows) rows = body;
        }
        while (rows--) {
            if (up && ed->line_start) {
                ed->line_start = line_before(ed, ed->line_start);
                ed->line_number--;
            } else if (!up && text_at(ed, end)) {
                ed->line_start = end + 1;
                ed->line_number++;
            } else break;
            end = line_end(ed, ed->line_start);
        }
        target = ed->line_start + ed->preferred_column;
        move_gap(ed, target < end ? target : end);
        return;
    }

    if (key == KEY_HOME) target = ed->line_start;
    if (key == KEY_END) target = end;
    if (key == KEY_LEFT && target) {
        if (target == ed->line_start) {
            ed->line_start = line_before(ed, target);
            ed->line_number--;
        }
        target--;
    }
    if (key == KEY_RIGHT && text_at(ed, target)) {
        if (target == end) {
            ed->line_start = target + 1;
            ed->line_number++;
        }
        target++;
    }
    move_gap(ed, target);
    ed->preferred_column = ed->left - ed->line_start;
}

static bool keyword(const struct s_tokentbl *table, int count, const char *word, size_t length)
{
    for (int i = 0; i < count - 1; i++) {
        const char *name = table[i].name;
        if (!strncasecmp(name, word, length) &&
            (name[length] == 0 || name[length] == '(' || name[length] == ' '))
            return true;
    }
    return false;
}

static void colour_line(const char *line, uint8_t *colours)
{
    size_t i = 0;
    while (line[i]) {
        size_t start = i++;
        int colour = DEFAULT_COLOUR;
        if (line[start] == '\'') {
            i = start + strlen(line + start);
            colour = COMMENT_COLOUR;
        } else if (line[start] == '"') {
            while (line[i] && line[i] != '"') i++;
            if (line[i]) i++;
            colour = STRING_COLOUR;
        } else if (isdigit((unsigned char)line[start]) || line[start] == '&') {
            while (isalnum((unsigned char)line[i]) || line[i] == '.') i++;
            colour = NUMBER_COLOUR;
        } else if (isnamestart((unsigned char)line[start])) {
            while (line[i] && (isnamechar((unsigned char)line[i]) || strchr("$%!#", line[i]))) i++;
            size_t length = i - start;
            if (length == 3 && !strncasecmp(line + start, "REM", 3)) {
                i = start + strlen(line + start);
                colour = COMMENT_COLOUR;
            } else if (keyword(commandtbl, CommandTableSize, line + start, length) ||
                       keyword(tokentbl, TokenTableSize, line + start, length)) {
                colour = KEYWORD_COLOUR;
            }
        }
        memset(colours + start, colour, i - start);
    }
}

static void draw_row(const struct editor *ed, int y, const char *line,
                     size_t length, const uint8_t *syntax, uint8_t base)
{
    char cells[EDITOR_SCREEN_COLUMNS];
    uint8_t colours[EDITOR_SCREEN_COLUMNS];
    size_t width = ed->screen.columns;
    size_t visible = length < width ? length : width;
    memset(cells, ' ', width);
    memset(colours, base, width);
    memcpy(cells, line, visible);
    if (syntax) memcpy(colours, syntax, visible);
    McpEditorScreenRow(y, cells, colours);
}

static void draw_source_line(const struct editor *ed, int row, size_t start)
{
    char line[STRINGSIZE];
    uint8_t colours[STRINGSIZE];
    size_t length = copy_line(ed, start, line);
    if (ed->basic) colour_line(line, colours);
    else memset(colours, DEFAULT_COLOUR, length);
    if (ed->marking) {
        size_t low = ed->mark < ed->left ? ed->mark : ed->left;
        size_t high = ed->mark > ed->left ? ed->mark : ed->left;
        if (start + length >= low && start + length < high &&
            text_at(ed, start + length) == '\n') {
            line[length] = ' ';
            colours[length++] = STATUS_COLOUR;
        }
        for (size_t i = 0; i < length; i++) {
            if (start + i >= low && start + i < high) colours[i] = STATUS_COLOUR;
        }
    }
    size_t skip = length < ed->first_column ? length : ed->first_column;
    draw_row(ed, row, line + skip, length - skip, colours + skip, DEFAULT_COLOUR);
}

static void draw_status(const struct editor *ed, const char *message)
{
    draw_row(ed, ed->screen.rows - 2, message, strlen(message), NULL, STATUS_COLOUR);
}

static void paint(struct editor *ed)
{
    int body = ed->screen.rows - 2;
    size_t column = ed->left - ed->line_start;
    size_t first = ed->first_column;

    if (column < first) ed->first_column = column;
    if (column >= first + ed->screen.columns) ed->first_column = column - ed->screen.columns + 1;
    if (first != ed->first_column) ed->redraw = REDRAW_ALL;

    while (ed->line_number < ed->top_number) {
        ed->top_start = line_before(ed, ed->top_start);
        ed->top_number--;
        ed->redraw = REDRAW_ALL;
    }
    while (ed->line_number >= ed->top_number + body) {
        ed->top_start = line_end(ed, ed->top_start) + 1;
        ed->top_number++;
        ed->redraw = REDRAW_ALL;
    }

    if (ed->redraw == REDRAW_ALL) {
        size_t start = ed->top_start;
        for (int row = 0; row < body; row++) {
            draw_source_line(ed, row, start);
            start = line_end(ed, start);
            if (text_at(ed, start)) start++;
        }
    } else if (ed->redraw == REDRAW_LINE) {
        draw_source_line(ed, ed->line_number - ed->top_number, ed->line_start);
    }
    ed->redraw = REDRAW_NONE;

    const char *help = ed->marking ? "F4 Cut  F5 Copy  Del Remove  F10 Export  Esc Cancel mark"
                                  : "F1 Save  F2 Run  F3 Find  F4 Mark  F5 Paste  F6 Next  F7/8 Replace  F9 Import  F10 Export  F11 Help  F12 Indent  Esc Exit";
    draw_row(ed, ed->screen.rows - 1, help, strlen(help), NULL, STATUS_COLOUR);

    char status[STRINGSIZE];
    if (*ed->message) {
        draw_status(ed, ed->message);
    } else {
        snprintf(status, sizeof(status), "Line %lu  Col %lu%s%s  Clipboard %lu bytes  %s",
                 (unsigned long)ed->line_number + 1, (unsigned long)column + 1,
                 ed->changed ? "  Modified" : "", ed->overtype ? "  Overtype" : "",
                 (unsigned long)ed->clip_length, *ed->path ? ed->path : "Program memory");
        draw_status(ed, status);
    }
    McpEditorScreenCursor(column - ed->first_column, ed->line_number - ed->top_number);
}

static int editor_binding(int key)
{
    switch (key) {
    case 'A' & 31: return KEY_INDENT;
    case 'B' & 31: return KEY_EXPORT;
    case 'D' & 31: return KEY_RIGHT;
    case 'E' & 31: return KEY_UP;
    case 'F' & 31: return KEY_REPLACE;
    case 'G' & 31: return KEY_FIND_NEXT;
    case 'K' & 31: return KEY_END;
    case 'L' & 31: return KEY_PAGE_DOWN;
    case 'N' & 31: return KEY_INSERT;
    case 'O' & 31: return KEY_IMPORT;
    case 'P' & 31: return KEY_PAGE_UP;
    case 'Q' & 31: return KEY_SAVE;
    case 'R' & 31: return KEY_FIND;
    case 'S' & 31: return KEY_LEFT;
    case 'T' & 31: return KEY_MARK;
    case 'U' & 31: return KEY_HOME;
    case 'V' & 31: case 'Y' & 31: return KEY_PASTE;
    case 'W' & 31: return KEY_RUN;
    case 'X' & 31: return KEY_DOWN;
    case 'Z' & 31: return KEY_BACKTAB;
    case ']' & 31: return KEY_DELETE;
    default: return key;
    }
}

/* Jumps for find and mark can span multiple rows. Regular cursor motion
   maintains the same coordinates incrementally. */
static void jump_to(struct editor *ed, size_t offset)
{
    ed->line_start = 0;
    ed->line_number = 0;
    for (size_t n = 0; n < offset; n++) {
        if (text_at(ed, n) == '\n') {
            ed->line_start = n + 1;
            ed->line_number++;
        }
    }
    move_gap(ed, offset);
    ed->preferred_column = offset - ed->line_start;
}

/* Replace bytes at the gap only after the entire resulting block fits.
   Clipboard and terminal pastes use one insertion and one screen update. */
static bool replace_text(struct editor *ed, size_t removed, const char *text, size_t length)
{
    size_t column = ed->left - ed->line_start;
    size_t suffix = line_end(ed, ed->left + removed) - ed->left - removed;
    size_t rows = 0, last_start = 0;
    for (size_t i = 0; i < length; i++) {
        if (text[i] == '\n') {
            column = 0;
            last_start = i + 1;
            rows++;
        } else if (++column > MAXSTRLEN) break;
    }
    if (column + suffix > MAXSTRLEN) {
        strcpy(ed->message, "Resulting line would be too long");
        return false;
    }
    if (length > removed && !reserve_gap(ed, length - removed)) return false;

    ed->right += removed;
    if (length) memcpy(ed->text + ed->left, text, length);
    if (rows) ed->line_start = ed->left + last_start;
    ed->left += length;
    ed->line_number += rows;
    ed->preferred_column = column;
    ed->changed = true;
    ed->match = SIZE_MAX;
    ed->redraw = rows ? REDRAW_ALL : REDRAW_LINE;
    return true;
}

static void copy_span(const struct editor *ed, size_t first, char *dest, size_t length)
{
    size_t left = first < ed->left ? ed->left - first : 0;
    if (left > length) left = length;
    if (left) memcpy(dest, ed->text + first, left);
    if (left < length)
        memcpy(dest + left, ed->text + first + left + ed->right - ed->left, length - left);
}

static bool set_clipboard(struct editor *ed, size_t first, size_t length)
{
    if (!length) return true;
    char *text = realloc(ed->clipboard, length);
    if (!text) {
        strcpy(ed->message, "Clipboard memory is full");
        return false;
    }
    copy_span(ed, first, text, length);
    ed->clipboard = text;
    ed->clip_length = length;
    return true;
}

static void export_text(struct editor *ed, size_t first, size_t length);

static void mark_key(struct editor *ed, int key)
{
    size_t first = ed->mark < ed->left ? ed->mark : ed->left;
    size_t last = ed->mark > ed->left ? ed->mark : ed->left;
    size_t length = last - first;

    switch (key) {
    case KEY_ESCAPE: case BREAK_KEY:
        jump_to(ed, ed->mark);
        break;
    case KEY_EXPORT:
        export_text(ed, first, length);
        return;
    case KEY_MARK: case KEY_PASTE: case KEY_DELETE:
        if (key != KEY_PASTE && length) {
            size_t start = first;
            while (start && text_at(ed, start - 1) != '\n') start--;
            if (first - start + line_end(ed, last) - last > MAXSTRLEN) {
                strcpy(ed->message, "Joined line would be too long");
                return;
            }
        }
        if (key != KEY_DELETE && !set_clipboard(ed, first, length)) return;
        if (key == KEY_PASTE) jump_to(ed, ed->mark);
        else if (length) {
            jump_to(ed, first);
            ed->right += length;
            if (first < ed->top_start) {
                ed->top_start = ed->line_start;
                ed->top_number = ed->line_number;
            }
            ed->changed = true;
            ed->match = SIZE_MAX;
        }
        break;
    case KEY_LEFT: case KEY_RIGHT: case KEY_UP: case KEY_DOWN:
    case KEY_HOME: case KEY_END: case KEY_PAGE_UP: case KEY_PAGE_DOWN:
    case KEY_FIRST: case KEY_LAST:
        move_cursor(ed, key);
        ed->redraw = REDRAW_ALL;
        return;
    default:
        return;
    }
    ed->marking = false;
    ed->redraw = REDRAW_ALL;
}

static bool read_prompt(struct editor *ed, const char *label, char *value)
{
    size_t length = strlen(value);
    bool default_value = length != 0;
    for (;;) {
        char line[STRINGSIZE * 2];
        size_t prefix = strlen(label);
        size_t width = ed->screen.columns - prefix - 1;
        size_t skip = length > width ? length - width : 0;
        snprintf(line, sizeof(line), "%s%s", label, value + skip);
        draw_status(ed, line);
        McpEditorScreenCursor(prefix + length - skip, ed->screen.rows - 2);
        int key = McpReadScreenKey(&ed->keys);
        if (key == KEY_ESCAPE || key == BREAK_KEY) return false;
        if (key == '\r' || key == '\n') return true;
        if (key == '\b' || key == 127) {
            if (length) value[--length] = 0;
            default_value = false;
        } else if (key >= ' ' && key < 127) {
            if (default_value) length = 0;
            if (length < MAXSTRLEN) {
                value[length++] = key;
                value[length] = 0;
            }
            default_value = false;
        }
    }
}

static bool find_text(struct editor *ed, bool prompt)
{
    if (prompt) {
        char input[STRINGSIZE];
        strcpy(input, ed->search);
        if (!read_prompt(ed, "Find: ", input)) return false;
        strcpy(ed->search, input);
    }

    size_t length = strlen(ed->search), size = text_size(ed);
    ed->match = SIZE_MAX;
    if (!length) return false;
    size_t pos = ed->left + !prompt;
    if (pos >= size) pos = 0;
    for (size_t scanned = 0; scanned < size; scanned++) {
        if (pos + length <= size) {
            size_t i = 0;
            while (i < length && toupper((unsigned char)text_at(ed, pos + i)) ==
                                 toupper((unsigned char)ed->search[i])) i++;
            if (i == length) {
                jump_to(ed, pos);
                ed->match = pos;
                return true;
            }
        }
        if (++pos == size) pos = 0;
    }
    strcpy(ed->message, "Text not found");
    return false;
}

static void replace_match(struct editor *ed, bool prompt)
{
    if (ed->match != ed->left) {
        strcpy(ed->message, "Find text to replace first");
        return;
    }
    char input[STRINGSIZE] = "";
    if (prompt && !read_prompt(ed, "Replace with: ", input)) return;
    const char *text = prompt ? input : ed->clipboard;
    size_t length = prompt ? strlen(input) : ed->clip_length;
    if (!prompt && !length) {
        strcpy(ed->message, "Clipboard is empty");
        return;
    }
    char *replacement = NULL;
    if (prompt && length) {
        replacement = malloc(length);
        if (!replacement) {
            strcpy(ed->message, "Clipboard memory is full");
            return;
        }
        memcpy(replacement, input, length);
    }
    if (replace_text(ed, strlen(ed->search), text, length) && prompt) {
        free(ed->clipboard);
        ed->clipboard = replacement;
        ed->clip_length = length;
    } else free(replacement);
}

/* Use the same normalization for files and terminal pastes. All accepted
   input fits the editor's fixed line buffers even before it is inserted. */
struct text_input {
    char *data;
    size_t length, capacity, column;
    bool previous_cr;
    const char *error;
};

static bool collect_text(struct text_input *input, int key)
{
    if (input->error) return false;
    bool previous_cr = input->previous_cr;
    input->previous_cr = key == '\r';
    if (key == '\n' && previous_cr) return true;
    if (key == '\r') key = '\n';
    if (key != '\n' && key != '\t' && (key < ' ' || key == 127)) {
        input->error = "File or paste contains control bytes";
        return false;
    }

    size_t count = key == '\t' ? Option.Tab - input->column % Option.Tab : 1;
    if (key == '\n') input->column = 0;
    else if ((input->column += count) > MAXSTRLEN) {
        input->error = "Source line exceeds 255 bytes";
        return false;
    }
    if (input->length > SIZE_MAX - count) {
        input->error = "Editor memory is full";
        return false;
    }
    size_t need = input->length + count;
    if (need > input->capacity) {
        size_t grow = input->capacity / 2 + 1024;
        size_t capacity = need <= SIZE_MAX - grow ? need + grow : need;
        char *data = realloc(input->data, capacity);
        if (!data) {
            input->error = "Editor memory is full";
            return false;
        }
        input->data = data;
        input->capacity = capacity;
    }
    memset(input->data + input->length, key == '\t' ? ' ' : key, count);
    input->length = need;
    return true;
}

static bool read_text_file(const char *path, struct text_input *input, bool allow_new)
{
    FILE *file = McpOpenTextFile(path);
    if (!file) {
        if (allow_new && errno == ENOENT) return false;
        input->error = errno == EISDIR ? "Path is a directory" : "Cannot open file";
        return false;
    }

    unsigned char buffer[1024];
    size_t count;
    while (!input->error && (count = fread(buffer, 1, sizeof(buffer), file)) != 0) {
        for (size_t i = 0; i < count; i++)
            if (!collect_text(input, buffer[i])) break;
    }
    if (ferror(file)) input->error = "File read failed";
    if (fclose(file) == EOF && !input->error) input->error = "File close failed";
    return true;
}

static void import_text(struct editor *ed)
{
    char path[STRINGSIZE] = "";
    if (!read_prompt(ed, "Insert file: ", path) || !*path) return;
    struct text_input input = { .column = ed->left - ed->line_start };
    read_text_file(path, &input, false);
    if (input.error) strcpy(ed->message, input.error);
    else if (input.length) replace_text(ed, 0, input.data, input.length);
    free(input.data);
}

/* Consume the complete bracketed paste, even after rejecting an invalid
   line. Its contents cannot be interpreted as editing shortcuts. */
static void serial_paste(struct editor *ed)
{
    static const char end[] = "\033[201~";
    struct text_input input = { .column = ed->left - ed->line_start };
    size_t matched = 0;
    uint32_t last = McpClockTicks();
    for (;;) {
        int key = McpPollEditorKey();
        if (key < 0) {
            if (McpClockTicks() - last < 3 * MCP_TICKS_PER_SECOND) continue;
            if (!input.error) input.error = "Paste timed out";
            break;
        }
        last = McpClockTicks();
        if (key == BREAK_KEY) {
            if (!input.error) input.error = "Paste cancelled";
            continue;
        }
        if (key == end[matched]) {
            if (++matched == sizeof(end) - 1) break;
            continue;
        }
        if (matched && !input.error) input.error = "Paste contains an escape sequence";
        matched = key == KEY_ESCAPE;
        if (!matched) collect_text(&input, key);
    }
    if (input.error) strcpy(ed->message, input.error);
    else if (input.length) replace_text(ed, 0, input.data, input.length);
    free(input.data);
    ed->keys.previous = 0;
}

static void remove_indent(struct editor *ed, bool all)
{
    if (all && ed->left != ed->line_start) {
        delete_text(ed, false);
        return;
    }
    size_t count = 0;
    size_t limit = all ? MAXSTRLEN : (size_t)Option.Tab;
    while (count < limit && text_at(ed, ed->left + count) == ' ') count++;
    if (count) replace_text(ed, count, NULL, 0);
}

static bool topic_char(unsigned char c)
{
    return c && (isnamechar(c) || strchr(".$%!", c));
}

static void editor_help(struct editor *ed)
{
    static const char *const keys[] = {
        "F1 / Ctrl+Q  Save and exit       F2 / Ctrl+W  Save and run",
        "F3 / Ctrl+R  Find                F6 / Ctrl+G / Shift+F3  Find again",
        "F4 / Ctrl+T  Mark                Shift+Arrows  Start or extend selection",
        "F4 cuts, F5 copies, Delete removes, Esc cancels in mark mode",
        "F5 / Ctrl+V or Ctrl+Y  Paste     F7 / Ctrl+F / Shift+F4  Replace",
        "F8 / Shift+F5  Replace with clipboard after Find",
        "F9 / Ctrl+O  Insert a file       F10 / Ctrl+B  Export clipboard or selection",
        "F11  Help                       F12 / Ctrl+A  Re-indent BASIC source",
        "Arrows / Ctrl+S/D/E/X  Left/right/up/down",
        "Home/End / Ctrl+U/K  Line ends; twice for file ends (or Ctrl+Home/End)",
        "Page Up/Down / Ctrl+P/L  Move to screen edge, then page",
        "Insert / Ctrl+N  Toggle overtype   Delete / Ctrl+]  Delete at cursor",
        "Tab  Indent    Shift+Tab / Ctrl+Z  Remove spaces    Shift+Delete  Clear leading spaces",
        "Esc / Ctrl+C  Exit, with confirmation for changes"
    };
    char line[STRINGSIZE], topic[STRINGSIZE];
    size_t length = copy_line(ed, ed->line_start, line);
    size_t first = ed->left - ed->line_start, last = first;
    while (first && topic_char((unsigned char)line[first - 1])) first--;
    while (last < length && topic_char((unsigned char)line[last])) last++;
    size_t word = last - first;
    memcpy(topic, line + first, word);
    topic[word] = 0;

    struct text_input help = {0};
    FILE *file = word ? McpOpenTextFile("HELP.TXT") : NULL;
    if (file) {
        bool found = false;
        while (fgets(line, sizeof(line), file)) {
            line[strcspn(line, "\r\n")] = 0;
            if (*line == '~') {
                if (found) break;
                found = !strcasecmp(line + 1, topic);
            } else if (found) {
                const unsigned char *p = (const unsigned char *)line;
                while (*p && collect_text(&help, *p)) p++;
                if (!collect_text(&help, '\n')) break;
            }
        }
        fclose(file);
    }

    bool topic_help = help.length && !help.error;
    size_t start = 0;
    int body = ed->screen.rows - 2;
    for (;;) {
        size_t offset = start;
        for (int row = 0; row < body; row++) {
            const char *text = "";
            size_t count = 0;
            if (topic_help && offset < help.length) {
                text = help.data + offset;
                const char *end = memchr(text, '\n', help.length - offset);
                count = end ? (size_t)(end - text) : help.length - offset;
                offset += count + (end != NULL);
            } else if (!topic_help && row < (int)(sizeof(keys) / sizeof(*keys))) {
                text = keys[row];
                count = strlen(text);
            }
            draw_row(ed, row, text, count, NULL, DEFAULT_COLOUR);
        }
        if (topic_help) snprintf(line, sizeof(line), "Help on %s", topic);
        else strcpy(line, "Editor key bindings");
        draw_status(ed, line);
        McpEditorScreenCursor(0, body + 1);
        int key = editor_binding(McpReadScreenKey(&ed->keys));
        if (key == KEY_ESCAPE || key == BREAK_KEY || key == KEY_HELP) break;
        if (!topic_help) continue;
        int rows = key == KEY_PAGE_UP || key == KEY_PAGE_DOWN ? body : 1;
        while (rows--) {
            if ((key == KEY_UP || key == KEY_PAGE_UP) && start) {
                start--;
                while (start && help.data[start - 1] != '\n') start--;
            } else if (key == KEY_DOWN || key == KEY_PAGE_DOWN) {
                const char *end = memchr(help.data + start, '\n', help.length - start);
                if (!end || end + 1 == help.data + help.length) break;
                start = end + 1 - help.data;
            } else break;
        }
    }

    free(help.data);
    ed->redraw = REDRAW_ALL;
}

static bool starts_word(const char *line, const char *word)
{
    for (; *word; word++) {
        if (*word == ' ' && *line == ' ') {
            skipspace(line);
        } else if (toupper((unsigned char)*line++) != *word) {
            return false;
        }
    }
    unsigned char following = *line;
    return !following || (!isnamechar(following) && !strchr("$%!#", following));
}

static bool block_if(const char *text)
{
    bool quote = false;
    for (const char *p = text; *p; p++) {
        if (*p == '"') quote = !quote;
        if (quote) continue;
        if (*p == '\'') break;
        if ((p == text || !isnamechar((unsigned char)p[-1])) && starts_word(p, "THEN")) {
            p += 4;
            skipspace(p);
            return !*p || *p == '\'';
        }
    }
    return false;
}

static void indent_rules(const char *line, int *before, int *after)
{
    *before = *after = 0;
    if (!*line || *line == '\'') return;
    const char *label = line;
    while (isnamechar((unsigned char)*label)) label++;
    if (label != line && *label == ':') {
        line = label + 1;
        skipspace(line);
    }
    if (starts_word(line, "ELSE") || starts_word(line, "ELSEIF") || starts_word(line, "CASE")) {
        *before = -1;
        *after = 1;
    } else if (starts_word(line, "END SELECT")) {
        *before = -2;
    } else if (starts_word(line, "END IF") || starts_word(line, "ENDIF") ||
               starts_word(line, "END SUB") || starts_word(line, "END FUNCTION") ||
               starts_word(line, "END TYPE") ||
               starts_word(line, "NEXT") || starts_word(line, "LOOP") ||
               starts_word(line, "WEND")) {
        *before = -1;
    } else if (starts_word(line, "SELECT CASE")) {
        *after = 2;
    } else if (starts_word(line, "FOR") || starts_word(line, "DO") ||
               starts_word(line, "SUB") || starts_word(line, "FUNCTION") ||
               starts_word(line, "TYPE") ||
               starts_word(line, "WHILE") || (starts_word(line, "IF") && block_if(line + 2))) {
        *after = 1;
    }
}

static void format_source(struct editor *ed)
{
    bool keep_blank = true;
    char line[STRINGSIZE];
    for (size_t start = 0, total = text_size(ed); start < total;) {
        size_t length = copy_line(ed, start, line);
        if (line[strspn(line, " ")] == 0) {
            char answer[STRINGSIZE] = "Y";
            if (!read_prompt(ed, "Keep blank lines? (Y/N): ", answer)) return;
            if (!strcasecmp(answer, "N")) keep_blank = false;
            else if (strcasecmp(answer, "Y")) return;
            break;
        }
        start += length + 1;
    }

    struct text_input formatted = {0};
    int depth = 0;
    for (size_t start = 0, total = text_size(ed); start < total && !formatted.error;) {
        size_t length = copy_line(ed, start, line);
        bool newline = start + length < total;
        start += length + 1;

        char *content = line;
        skipspace(content);
        if (!*content && !keep_blank) continue;
        char *number = content;
        while (isdigit((unsigned char)*content)) content++;
        if (content != number && (*content == ' ' || !*content)) {
            while (number < content && collect_text(&formatted, *number)) number++;
            if (*content) collect_text(&formatted, ' ');
            skipspace(content);
        } else content = number;

        int before, after;
        indent_rules(content, &before, &after);
        depth += before;
        if (depth < 0) depth = 0;
        if (*content) {
            for (int i = 0; i < depth * 2 && collect_text(&formatted, ' '); i++) {}
            for (; *content && collect_text(&formatted, (unsigned char)*content); content++) {}
        }
        depth += after;
        if (newline) collect_text(&formatted, '\n');
    }

    if (formatted.error) {
        strcpy(ed->message, formatted.error);
        free(formatted.data);
        return;
    }
    move_gap(ed, text_size(ed));
    bool changed = ed->left != formatted.length ||
                   (ed->left && memcmp(ed->text, formatted.data, ed->left) != 0);
    if (changed) {
        free(ed->text);
        ed->text = formatted.data;
        ed->capacity = formatted.capacity;
        ed->left = formatted.length;
        ed->right = ed->capacity;
        ed->changed = true;
        ed->match = SIZE_MAX;
    } else free(formatted.data);
    jump_to(ed, 0);
    ed->top_number = ed->top_start = ed->first_column = 0;
    ed->redraw = REDRAW_ALL;
}

static void open_named(struct editor *ed)
{
    struct text_input input = {0};
    ed->missing_file = !read_text_file(ed->path, &input, true);
    if (input.error) {
        free(input.data);
        error("$: $", input.error, ed->path);
    }
    ed->text = input.data;
    ed->capacity = input.capacity;
    ed->right = ed->capacity - input.length;
    if (input.length && ed->right)
        memmove(ed->text + ed->right, ed->text, input.length);
}

static void open_program(struct editor *ed)
{
    char line[STRINGSIZE];
    size_t bytes = 0;
    char *p = (char *)ProgMemory;
    while (*p == T_NEWLINE) {
        p = llist(line, p);
        bytes += strlen(line) + (*p == T_NEWLINE);
    }

    ed->capacity = bytes + 1024;
    ed->text = malloc(ed->capacity);
    if (!ed->text) error("Not enough memory for EDIT");

    p = (char *)ProgMemory;
    size_t used = 0, row = 0, cursor = 0;
    while (*p == T_NEWLINE) {
        bool anchor = p == StartEditPoint;
        p = llist(line, p);
        size_t length = strlen(line);
        if (anchor) {
            ed->line_number = row;
            ed->line_start = used;
            size_t column = StartEditChar < 0 ? 0 : (size_t)StartEditChar;
            cursor = used + (column < length ? column : length);
        }
        memcpy(ed->text + used, line, length);
        used += length;
        if (*p == T_NEWLINE) ed->text[used++] = '\n';
        row++;
    }
    ed->left = used;
    ed->right = ed->capacity;
    move_gap(ed, cursor);
    ed->preferred_column = cursor - ed->line_start;
}

static jmp_buf stage_error;
static bool staging;

void McpEditorStageError(void)
{
    if (staging) longjmp(stage_error, 1);
}

/* Keep validation failures inside the editor, with program memory intact. */
static bool stage_program(struct editor *ed, size_t *length, size_t *anchor)
{
    int old_errno = MMerrno;
    char old_message[MAXERRMSG];
    memcpy(old_message, MMErrMsg, sizeof(old_message));
    bool ok;
    if (setjmp(stage_error) == 0) {
        staging = true;
        size_t used = 0, start = 0, row = 0;
        size_t total = text_size(ed);
        while (total) {
            ed->error_line = row;
            ed->error_offset = start;
            if (row == ed->line_number) *anchor = used;
            size_t chars = copy_line(ed, start, inpbuf);
            used = McpStageProgramLine(used);
            start += chars;
            if (start == total) break;
            start++;
            row++;
        }
        *length = used;
        ok = true;
    } else {
        ok = false;
        snprintf(ed->message, sizeof(ed->message), "Line %lu: %s",
                 (unsigned long)ed->error_line + 1, MMErrMsg);
        ed->line_start = ed->error_offset;
        ed->line_number = ed->error_line;
        move_gap(ed, ed->line_start);
        ed->preferred_column = 0;
    }
    staging = false;
    MMerrno = old_errno;
    memcpy(MMErrMsg, old_message, sizeof(old_message));
    return ok;
}

struct output_span {
    const struct editor *ed;
    size_t first, length;
    const char *clipboard;
};

static void write_text(FILE *file, void *data)
{
    const struct output_span *span = data;
    char input[512], output[1024];
    size_t offset = 0;
    while (offset < span->length) {
        size_t count = span->length - offset;
        if (count > sizeof(input)) count = sizeof(input);
        const char *bytes;
        if (span->clipboard) bytes = span->clipboard + offset;
        else {
            copy_span(span->ed, span->first + offset, input, count);
            bytes = input;
        }
        size_t used = 0;
        for (size_t i = 0; i < count; i++) {
            if (bytes[i] == '\n') output[used++] = '\r';
            output[used++] = bytes[i];
        }
        if (fwrite(output, 1, used, file) != used) error("File write failed");
        offset += count;
    }
}

static bool try_write(struct editor *ed, const char *path, const struct output_span *span)
{
    int old_errno = MMerrno;
    char old_message[MAXERRMSG];
    memcpy(old_message, MMErrMsg, sizeof(old_message));
    bool ok;
    if (setjmp(stage_error) == 0) {
        staging = true;
        McpWriteFile(path, write_text, (void *)span);
        ok = true;
    } else {
        ok = false;
        McpCancelCopy();
        snprintf(ed->message, sizeof(ed->message), "Save failed: %s", MMErrMsg);
    }
    staging = false;
    MMerrno = old_errno;
    memcpy(MMErrMsg, old_message, sizeof(old_message));
    return ok;
}

static void export_text(struct editor *ed, size_t first, size_t length)
{
    if (!length) {
        strcpy(ed->message, ed->marking ? "Selection is empty" : "Clipboard is empty");
        return;
    }
    char path[STRINGSIZE] = "";
    if (!read_prompt(ed, "Export to file: ", path) || !*path) return;
    const struct output_span span = {
        ed, first, length, ed->marking ? NULL : ed->clipboard
    };
    if (try_write(ed, path, &span))
        snprintf(ed->message, sizeof(ed->message), "Exported %lu bytes",
                 (unsigned long)length);
}

bool McpEditFile(const char *path)
{
    McpGraphicsSuspend();
    struct editor ed = {
        .screen = McpEditorScreenSize(),
        .redraw = REDRAW_ALL,
        .keys = { .pending = -1 },
        .match = SIZE_MAX,
        .basic = !path || McpIsBasicFile(path)
    };
    if (path) {
        strcpy(ed.path, path);
        open_named(&ed);
    } else {
        open_program(&ed);
    }
    McpEditorScreenOpen(ed.screen);

    bool run = false, load = false;
    size_t length = 0, anchor = 0;
    for (;;) {
        paint(&ed);
        int key = editor_binding(McpReadScreenKey(&ed.keys));
        *ed.message = 0;
        if (key & KEY_SHIFT) {
            if (!ed.marking) {
                ed.mark = ed.left;
                ed.marking = true;
            }
            key &= ~KEY_SHIFT;
        }
        if (ed.marking) {
            if (key == KEY_SERIAL_PASTE) {
                ed.marking = false;
                ed.redraw = REDRAW_ALL;
                serial_paste(&ed);
                ed.redraw = REDRAW_ALL;
            } else mark_key(&ed, key);
            ed.previous_key = key;
            continue;
        }
        switch (key) {
        case KEY_ESCAPE: case BREAK_KEY:
            if (ed.changed) {
                draw_status(&ed, "Discard unsaved changes? (Y/N)");
                int confirm = McpReadScreenKey(&ed.keys);
                if (confirm != 'y' && confirm != 'Y') break;
            }
            goto done;
        case KEY_SAVE: case KEY_RUN: {
            bool stage = ed.basic && (path || ed.changed);
            if (stage && !stage_program(&ed, &length, &anchor)) break;
            if (path && (ed.missing_file || ed.changed)) {
                const struct output_span span = { &ed, 0, text_size(&ed), NULL };
                if (!try_write(&ed, ed.path, &span)) break;
            }
            load = stage;
            run = ed.basic && key == KEY_RUN;
            goto done;
        }
        case KEY_MARK:
            ed.mark = ed.left;
            ed.marking = true;
            break;
        case KEY_PASTE:
            if (ed.clip_length) replace_text(&ed, 0, ed.clipboard, ed.clip_length);
            else strcpy(ed.message, "Clipboard is empty");
            break;
        case KEY_SERIAL_PASTE:
            serial_paste(&ed);
            break;
        case KEY_FIND: case KEY_FIND_NEXT:
            find_text(&ed, key == KEY_FIND);
            break;
        case KEY_REPLACE: case KEY_REPLACE_AGAIN:
            replace_match(&ed, key == KEY_REPLACE);
            break;
        case KEY_IMPORT:
            import_text(&ed);
            break;
        case KEY_EXPORT:
            export_text(&ed, 0, ed.clip_length);
            break;
        case KEY_HELP:
            editor_help(&ed);
            break;
        case KEY_INDENT:
            if (ed.basic) format_source(&ed);
            else strcpy(ed.message, "Indent requires BASIC source");
            break;
        case KEY_INSERT:
            ed.overtype = !ed.overtype;
            break;
        case KEY_BACKTAB: case KEY_UNINDENT:
            remove_indent(&ed, key == KEY_UNINDENT);
            break;
        case KEY_LEFT: case KEY_RIGHT: case KEY_UP: case KEY_DOWN:
        case KEY_HOME: case KEY_END: case KEY_PAGE_UP: case KEY_PAGE_DOWN:
        case KEY_FIRST: case KEY_LAST:
            move_cursor(&ed, key);
            ed.match = SIZE_MAX;
            break;
        case '\b': case 127: case KEY_DELETE:
            delete_text(&ed, key != KEY_DELETE);
            break;
        default:
            if ((key >= ' ' && key < 127) || key == '\t' || key == '\r' || key == '\n')
                insert_text(&ed, key);
            break;
        }
        ed.previous_key = key;
    }

done:
    McpEditorScreenClose();
    McpGraphicsResume();
    if (ed.keys.pending >= 0) McpUnreadConsoleKey(ed.keys.pending);
    free(ed.clipboard);
    free(ed.text);
    if (load) {
        McpCommitStagedProgram(length);
        StartEditPoint = length ? (char *)ProgMemory + anchor : NULL;
        StartEditChar = ed.left - ed.line_start;
    }
    if (run && !load) ClearRuntime();
    return run;
}

void cmd_edit(void)
{
    if (CurrentLinePtr) error("Invalid in a program");
    char path[STRINGSIZE];
    const char *file = NULL;
    if (*cmdline && *cmdline != '\'') {
        char *name = getstring(cmdline);
        size_t bytes = (unsigned char)*name++;
        if (memchr(name, 0, bytes)) error("Invalid file name");
        char filename[STRINGSIZE];
        memcpy(filename, name, bytes);
        filename[bytes] = 0;
        McpBasicPath(path, filename);
        file = path;
    } else {
        checkend(cmdline);
    }
    if (McpEditFile(file)) {
        PrepareProgram(true);
        nextstmt = (char *)ProgMemory;
    }
}
