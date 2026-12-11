#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../Version.h"
#include "EditorScreen.h"
#include "ScreenInput.h"

enum sort_order { BY_NAME, BY_DATE, BY_TYPE, SORT_COUNT };
enum { HEADER_ROWS = 2, FOOTER_ROWS = 2 };

struct pane {
    char path[STRINGSIZE], filter[STRINGSIZE], remembered[STRINGSIZE];
    struct mcp_folder_entry *entries;
    size_t count, selected, top;
    enum sort_order sort;
    bool parent;
};

static struct pane panes[2];
static int active;
static struct editor_screen_size screen;
static struct mcp_key_reader keys;
static char message[STRINGSIZE];
static bool screen_open, running, catching, requested;
static char initial_paths[2][STRINGSIZE], launch_path[STRINGSIZE];
static int path_args;
static jmp_buf action_error;

enum file_action { NO_ACTION, FILE_COPY, FILE_EDIT, FILE_RUN };
static enum file_action launch_action;

static const char *const sort_names[] = { "name", "newest first", "type" };

static const struct mcp_folder_entry *selected_entry(const struct pane *pane)
{
    return pane->count ? &pane->entries[pane->selected] : NULL;
}

static bool is_directory(const struct mcp_folder_entry *entry)
{
    return (entry->attributes & FAT_DIRECTORY) != 0;
}

static bool real_entry(const struct mcp_folder_entry *entry)
{
    return !(entry->attributes & FAT_VOLUME_LABEL) &&
           strcmp(entry->name, ".") && strcmp(entry->name, "..");
}

static bool parent_path(const char *path, char *parent)
{
    const char *slash = strrchr(path, '/');
    if (!slash || slash == path) return false;
    size_t length = slash - path;
    memcpy(parent, path, length);
    parent[length] = 0;
    return true;
}

static void status_errno(const char *action, int code)
{
    snprintf(message, sizeof(message), "%s: %s", action, strerror(code));
}

static int name_order(const void *a, const void *b)
{
    const struct mcp_folder_entry *left = a, *right = b;
    if (is_directory(left) != is_directory(right)) return is_directory(left) ? -1 : 1;
    return strcasecmp(left->name, right->name);
}

static int date_order(const void *a, const void *b)
{
    const struct mcp_folder_entry *left = a, *right = b;
    if (!is_directory(left) && !is_directory(right)) {
        uint32_t l = (uint32_t)left->date << 16 | left->time;
        uint32_t r = (uint32_t)right->date << 16 | right->time;
        if (l != r) return l > r ? -1 : 1;
    }
    return name_order(a, b);
}

static int type_order(const void *a, const void *b)
{
    const struct mcp_folder_entry *left = a, *right = b;
    if (!is_directory(left) && !is_directory(right)) {
        const char *l = strrchr(left->name, '.'), *r = strrchr(right->name, '.');
        int order = strcasecmp(l ? l : "", r ? r : "");
        if (order) return order;
    }
    return name_order(a, b);
}

static void sort_pane(struct pane *pane)
{
    int (*const comparators[])(const void *, const void *) = { name_order, date_order, type_order };
    if (pane->count > pane->parent + 1u)
        qsort(pane->entries + pane->parent, pane->count - pane->parent,
              sizeof(*pane->entries), comparators[pane->sort]);
}

static void select_name(struct pane *pane, const char *name)
{
    for (size_t i = 0; i < pane->count; i++) {
        if (!strcasecmp(pane->entries[i].name, name)) {
            pane->selected = i;
            break;
        }
    }
}

static bool append_entry(struct mcp_folder_entry **entries, size_t *count,
                         size_t *capacity, const struct mcp_folder_entry *entry)
{
    if (*count == *capacity) {
        if (*capacity > SIZE_MAX / sizeof(**entries) / 2) return false;
        size_t size = *capacity ? *capacity * 2 : 32;
        struct mcp_folder_entry *list = realloc(*entries, size * sizeof(**entries));
        if (!list) return false;
        *entries = list;
        *capacity = size;
    }
    (*entries)[(*count)++] = *entry;
    return true;
}

/* Keep the previous view intact if the directory cannot be read completely. */
static bool read_pane(struct pane *pane, const char *path, const char *filter, const char *name)
{
    int handle = McpOpenFolder(path);
    if (handle < 0) {
        status_errno("Cannot open directory", errno);
        return false;
    }

    struct mcp_folder_entry *entries = NULL;
    size_t count = 0, capacity = 0;
    struct mcp_folder_entry entry = { .attributes = FAT_DIRECTORY, .name = ".." };
    bool parent = strrchr(path, '/') != path;
    int status = 0, failure = 0;
    if (parent && !append_entry(&entries, &count, &capacity, &entry)) failure = ENOMEM;
    while (!failure && (status = McpReadFolder(handle, &entry)) > 0) {
        if (real_entry(&entry) && (is_directory(&entry) || McpMatchName(filter, entry.name)) &&
            !append_entry(&entries, &count, &capacity, &entry)) failure = ENOMEM;
    }
    if (status < 0) failure = errno;
    if (McpCloseFolder(handle) < 0 && !failure) failure = errno;
    if (failure) {
        free(entries);
        status_errno("Cannot read directory", failure);
        return false;
    }

    bool same = !strcasecmp(pane->path, path);
    free(pane->entries);
    pane->entries = entries;
    pane->count = count;
    pane->parent = parent;
    if (path != pane->path) strcpy(pane->path, path);
    if (filter != pane->filter) strcpy(pane->filter, filter);
    if (!same) pane->selected = pane->top = 0;
    if (!count) pane->selected = pane->top = 0;
    else if (pane->selected >= count) pane->selected = count - 1;
    sort_pane(pane);
    select_name(pane, name);
    return true;
}

static void refresh_pane(struct pane *pane, const char *prefer)
{
    const struct mcp_folder_entry *entry = selected_entry(pane);
    char name[STRINGSIZE];
    strcpy(name, prefer ? prefer : entry ? entry->name : "");
    read_pane(pane, pane->path, pane->filter, name);
}

static void change_path(struct pane *pane, const char *name)
{
    char path[STRINGSIZE];
    if (!McpResolvePath(path, pane->path, name)) {
        strcpy(message, "Path is too long");
        return;
    }
    if (strcmp(path, pane->path)) {
        char parent[STRINGSIZE];
        const char *prefer = parent_path(pane->path, parent) && !strcasecmp(path, parent)
                           ? strrchr(pane->path, '/') + 1 : "";
        char entry[STRINGSIZE];
        strcpy(entry, prefer);
        read_pane(pane, path, pane->filter, entry);
    }
}

static void screen_text(int row, const char *text, uint8_t colour)
{
    char cells[EDITOR_SCREEN_COLUMNS];
    uint8_t colours[EDITOR_SCREEN_COLUMNS];
    size_t length = strlen(text);
    if (length > (size_t)screen.columns) length = screen.columns;
    memset(cells, ' ', screen.columns);
    memset(colours, colour, screen.columns);
    memcpy(cells, text, length);
    McpEditorScreenRow(row, cells, colours);
}

static void draw_panes(void)
{
    const int body = screen.rows - HEADER_ROWS - FOOTER_ROWS;
    const int left = screen.columns / 2;
    for (int i = 0; i < 2; i++) {
        struct pane *pane = &panes[i];
        if (pane->selected < pane->top) pane->top = pane->selected;
        if (pane->selected - pane->top >= (size_t)body) pane->top = pane->selected - body + 1;
    }

    for (int row = 0; row < HEADER_ROWS + body; row++) {
        char cells[EDITOR_SCREEN_COLUMNS];
        uint8_t colours[EDITOR_SCREEN_COLUMNS];
        memset(cells, ' ', screen.columns);
        memset(colours, 0xf0, screen.columns);
        cells[left] = '|';
        colours[left] = 0x80;
        for (int i = 0; i < 2; i++) {
            const struct pane *pane = &panes[i];
            int x = i ? left + 1 : 0;
            int width = (i ? screen.columns - left - 1 : left);
            char text[STRINGSIZE * 2];
            uint8_t colour;
            if (row == 0) {
                snprintf(text, sizeof(text), " %c %s", i == active ? '>' : ' ', pane->path);
                colour = i == active ? 0x0b : 0xf8;
            } else if (row == 1) {
                snprintf(text, sizeof(text), " %-15s %5lu   %s",
                         sort_names[pane->sort], (unsigned long)pane->count - pane->parent, pane->filter);
                colour = 0xe0;
            } else {
                size_t index = pane->top + row - HEADER_ROWS;
                if (index >= pane->count) {
                    if (index == 0) {
                        memcpy(cells + x, " (empty)", 8);
                        memset(colours + x, 0x80, width);
                    }
                    continue;
                }
                const struct mcp_folder_entry *entry = &pane->entries[index];
                char info[16] = "<DIR>";
                if (!is_directory(entry)) snprintf(info, sizeof(info), "%lu", (unsigned long)entry->size);
                int name_width = width - 14;
                snprintf(text, sizeof(text), " %c %-*.*s %10s",
                         index == pane->selected ? '>' : ' ', name_width, name_width,
                         entry->name, info);
                colour = index == pane->selected ? (i == active ? 0x0b : 0xf8)
                                                 : (is_directory(entry) ? 0xb0 : 0xf0);
            }
            size_t length = strlen(text);
            if (length > (size_t)width) length = width;
            memcpy(cells + x, text, length);
            memset(colours + x, colour, width);
        }
        McpEditorScreenRow(row, cells, colours);
    }
    const struct mcp_folder_entry *entry = selected_entry(&panes[active]);
    char status[STRINGSIZE * 2] = "";
    if (*message) {
        strcpy(status, message);
    } else if (entry && entry->date) {
        snprintf(status, sizeof(status), "%s   %04u-%02u-%02u %02u:%02u",
                 entry->name, 1980u + (entry->date >> 9), (entry->date >> 5) & 15u,
                 entry->date & 31u, entry->time >> 11, (entry->time >> 5) & 63u);
    } else if (entry) {
        strcpy(status, entry->name);
    }
    screen_text(screen.rows - 2, status, 0x0f);
    screen_text(screen.rows - 1,
                "F1 Help  F2 Open/Run  F4 Edit  F5 Copy  F6 Refresh  F9 Filter  F10 Clear  F11 Mkdir  Tab Pane  Esc Exit",
                0x0b);
    McpEditorScreenHideCursor();
}

static int fm_key(void)
{
    int key = McpReadScreenKey(&keys);
    switch (key) {
    case 'S' & 31: return KEY_LEFT;
    case 'D' & 31: return KEY_RIGHT;
    case 'E' & 31: return KEY_UP;
    case 'X' & 31: return KEY_DOWN;
    case 'U' & 31: return KEY_HOME;
    case 'K' & 31: return KEY_END;
    case 'P' & 31: return KEY_PAGE_UP;
    case 'L' & 31: return KEY_PAGE_DOWN;
    default: return key & ~KEY_SHIFT;
    }
}

static bool prompt(const char *label, char *text)
{
    size_t length = 0, prefix = strlen(label);
    size_t visible = screen.columns - prefix - 1;
    *text = 0;
    for (;;) {
        char row[STRINGSIZE * 2];
        size_t offset = length > visible ? length - visible : 0;
        snprintf(row, sizeof(row), "%s%s", label, text + offset);
        screen_text(screen.rows - 2, row, 0x0f);
        McpEditorScreenCursor(prefix + length - offset, screen.rows - 2);
        int key = McpReadScreenKey(&keys);
        if (key == KEY_ESCAPE || key == BREAK_KEY) return false;
        if (key == '\r' || key == '\n') return true;
        if ((key == '\b' || key == 127) && length) text[--length] = 0;
        else if (key >= ' ' && key <= UCHAR_MAX && key != 127 && length < MAXSTRLEN) {
            text[length++] = key;
            text[length] = 0;
        }
    }
}

static bool confirm(const char *action, const char *name)
{
    char row[STRINGSIZE * 2];
    int width = screen.columns - strlen(action) - sizeof(" (Y/N) ");
    snprintf(row, sizeof(row), "%s %.*s? (Y/N)", action, width, name);
    screen_text(screen.rows - 2, row, 0x0f);
    McpEditorScreenHideCursor();
    int key = McpReadScreenKey(&keys);
    if (key == 'Y' || key == 'y') return true;
    strcpy(message, "Cancelled");
    return false;
}

static void show_help(void)
{
    static const char *const lines[] = {
        "FM key bindings",
        "",
        "Tab / Left / Right   Select pane             Ctrl+S/D        Left/right pane",
        "Up / Down            Move selection          Ctrl+E/X        Up/down",
        "Page Up / Page Down  Move one page           Ctrl+P/L        Page up/down",
        "Home / End           First/last entry        Ctrl+U/K        First/last entry",
        "Backspace            Parent directory        Enter / F2      Open directory or run BASIC",
        "G                    Go to directory         /               Select by name prefix",
        "S                    Cycle name/date/type    F6              Refresh both panes",
        "F9 / F               Set filter              F10 / W         Clear filter",
        "F4 / E               Edit selected file      F5 / Y          Copy file to the other pane",
        "R                    Rename selection        Delete          Delete file or empty directory",
        "F11 / K              Make directory          Esc / Ctrl+C    Close",
        "",
        "Esc, Ctrl+C, F1, H or ? returns to FM."
    };
    for (int row = 0; row < screen.rows; row++)
        screen_text(row, row < (int)(sizeof(lines) / sizeof(*lines)) ? lines[row] : "",
                    row == 0 ? 0x0b : 0xf0);
    McpEditorScreenHideCursor();
    for (;;) {
        int key = fm_key();
        if (key == KEY_ESCAPE || key == BREAK_KEY || key == KEY_F1 ||
            key == 'h' || key == 'H' || key == '?') return;
    }
}

static void move_selection(struct pane *pane, int key)
{
    if (!pane->count) return;
    size_t rows = screen.rows - HEADER_ROWS - FOOTER_ROWS;
    switch (key) {
    case KEY_HOME: case KEY_FIRST: pane->selected = 0; break;
    case KEY_END: case KEY_LAST: pane->selected = pane->count - 1; break;
    case KEY_UP: if (pane->selected) pane->selected--; break;
    case KEY_DOWN: if (pane->selected + 1 < pane->count) pane->selected++; break;
    case KEY_PAGE_UP: pane->selected = pane->selected >= rows ? pane->selected - rows : 0; break;
    case KEY_PAGE_DOWN:
        pane->selected += rows;
        if (pane->selected >= pane->count) pane->selected = pane->count - 1;
        break;
    }
}

static void cycle_sort(struct pane *pane)
{
    char name[STRINGSIZE];
    const struct mcp_folder_entry *entry = selected_entry(pane);
    strcpy(name, entry ? entry->name : "");
    pane->sort = (pane->sort + 1) % SORT_COUNT;
    sort_pane(pane);
    select_name(pane, name);
}

static void filter_pane(struct pane *pane, bool clear)
{
    char pattern[STRINGSIZE] = "", name[STRINGSIZE];
    if (!clear && !prompt("File filter (* and ?): ", pattern)) return;
    if (strpbrk(pattern, "/\\:")) {
        strcpy(message, "Enter a filename filter");
        return;
    }
    const struct mcp_folder_entry *entry = selected_entry(pane);
    strcpy(name, entry ? entry->name : "");
    read_pane(pane, pane->path, *pattern && strcmp(pattern, "*.*") ? pattern : "*", name);
}

static void select_prefix(struct pane *pane)
{
    char prefix[STRINGSIZE];
    if (!prompt("Name starts with: ", prefix) || !*prefix) return;
    size_t length = strlen(prefix);
    for (size_t i = pane->parent; i < pane->count; i++) {
        if (!strncasecmp(pane->entries[i].name, prefix, length)) {
            pane->selected = i;
            return;
        }
    }
    strcpy(message, "No matching name");
}

static bool child_path(const struct pane *pane, const char *name, char *path)
{
    if (!*name || !strcmp(name, ".") || !strcmp(name, "..") ||
        strpbrk(name, "\"*/:<>?\\|") || name[strlen(name) - 1] == '.' ||
        name[strlen(name) - 1] == ' ') {
        strcpy(message, "Enter a single valid FAT name");
        return false;
    }
    if (!McpResolvePath(path, pane->path, name)) {
        strcpy(message, "Path is too long");
        return false;
    }
    return true;
}

static bool path_is_open(const char *path)
{
    size_t length = strlen(path);
    for (int i = 0; i < 2; i++) {
        const char *open = panes[i].path;
        if (!strncasecmp(open, path, length) && (!open[length] || open[length] == '/')) {
            strcpy(message, "Directory is open in a pane");
            return true;
        }
    }
    return false;
}

static bool empty_directory(const char *path)
{
    int handle = McpOpenFolder(path);
    if (handle < 0) {
        status_errno("Cannot open directory", errno);
        return false;
    }
    struct mcp_folder_entry entry;
    int status;
    do status = McpReadFolder(handle, &entry); while (status > 0 && !real_entry(&entry));
    int code = errno;
    if (McpCloseFolder(handle) < 0 && status == 0) {
        status = -1;
        code = errno;
    }
    if (status < 0) status_errno("Cannot read directory", code);
    if (status > 0) strcpy(message, "Directory is not empty");
    return status == 0;
}

/* Use the interpreter's native file operations, with a local return point for
   their errors. Runs use the regular interpreter loop at the top level. */
void McpFileManagerError(void)
{
    if (catching) longjmp(action_error, 1);
}

void McpFileManagerRunError(void)
{
    if (running) snprintf(message, sizeof(message), "Program error: %s", MMErrMsg);
}

void McpFileManagerInterrupt(void)
{
    if (catching) error("Operation cancelled");
    if (running) strcpy(message, "Program interrupted");
}

static bool perform_action(enum file_action action, const char *source, const char *destination)
{
    int old_errno = MMerrno;
    char old_message[MAXERRMSG];
    memcpy(old_message, MMErrMsg, sizeof(old_message));
    char *statement = nextstmt, *line = CurrentLinePtr;
    if (setjmp(action_error)) {
        catching = false;
        McpCancelCopy();
        snprintf(message, sizeof(message), "%s", MMErrMsg);
        CurrentLinePtr = line;
        nextstmt = statement;
        MMerrno = old_errno;
        memcpy(MMErrMsg, old_message, sizeof(old_message));
        return false;
    }

    catching = true;
    if (action == FILE_COPY) {
        McpCopyFile(source, destination);
        strcpy(message, "File copied");
    } else {
        bool run = action == FILE_RUN;
        if (run) McpLoadProgram(source);
        else run = McpEditFile(source);
        if (run) {
            PrepareProgram(true);
            nextstmt = (char *)ProgMemory;
            running = true;
            strcpy(message, "Program finished");
        }
    }
    catching = false;
    CurrentLinePtr = line;
    if (!running) nextstmt = statement;
    return true;
}

static void refresh_views(const char *prefer_active, const char *prefer_other)
{
    refresh_pane(&panes[active], prefer_active);
    refresh_pane(&panes[1 - active], prefer_other);
}

static void make_directory(struct pane *pane)
{
    char name[STRINGSIZE], path[STRINGSIZE];
    if (!prompt("New directory: ", name) || !*name || !child_path(pane, name, path)) return;
    if (mkdir(path, 0777) < 0) {
        status_errno("Cannot make directory", errno);
        return;
    }
    strcpy(message, "Directory created");
    refresh_views(name, NULL);
}

static void use_selection(struct pane *pane, int key)
{
    const struct mcp_folder_entry *entry = selected_entry(pane);
    if (!entry) return;
    bool opening = key == KEY_F2 || key == '\r' || key == '\n';
    if (opening && is_directory(entry)) {
        change_path(pane, entry->name);
        return;
    }

    char path[STRINGSIZE], name[STRINGSIZE];
    if (!child_path(pane, entry->name, path)) return;
    switch (key) {
    case KEY_F2: case '\r': case '\n':
        if (!McpIsBasicFile(path)) strcpy(message, "Use F4 to edit this file");
        else {
            strcpy(launch_path, path);
            launch_action = FILE_RUN;
        }
        break;
    case KEY_F4:
        if (is_directory(entry)) strcpy(message, "Select a file to edit");
        else {
            strcpy(launch_path, path);
            launch_action = FILE_EDIT;
        }
        break;
    case KEY_F5: {
        if (is_directory(entry)) {
            strcpy(message, "Select a file to copy");
            break;
        }
        char destination[STRINGSIZE];
        if (!child_path(&panes[1 - active], entry->name, destination)) break;
        if (!strcasecmp(path, destination)) {
            strcpy(message, "Source and destination are the same file");
            break;
        }
        struct stat info;
        if (stat(destination, &info) == 0) {
            if (!S_ISREG(info.st_mode)) {
                strcpy(message, "Destination is a directory");
                break;
            }
            if (!confirm("Overwrite", destination)) break;
        } else if (errno != ENOENT) {
            status_errno("Cannot inspect destination", errno);
            break;
        }
        if (perform_action(FILE_COPY, path, destination)) {
            strcpy(name, entry->name);
            refresh_views(name, name);
        }
        break;
    }
    case 'r': {
        if (is_directory(entry) && path_is_open(path)) break;
        char destination[STRINGSIZE];
        if (!prompt("New name: ", name) || !*name || !child_path(pane, name, destination)) break;
        if (!strcasecmp(path, destination)) break;
        struct stat info;
        if (stat(destination, &info) == 0) {
            strcpy(message, "Name already exists");
        } else if (errno != ENOENT) {
            status_errno("Cannot inspect destination", errno);
        } else if (rename(path, destination) < 0) {
            status_errno("Cannot rename", errno);
        } else {
            strcpy(message, "Renamed");
            refresh_views(name, NULL);
        }
        break;
    }
    case KEY_DELETE:
        if (is_directory(entry) && (path_is_open(path) || !empty_directory(path))) break;
        if (!confirm("Delete", path)) break;
        if (unlink(path) < 0) status_errno("Cannot delete", errno);
        else {
            strcpy(message, "Deleted");
            refresh_views(NULL, NULL);
        }
        break;
    }
}

static void close_manager(void)
{
    for (int i = 0; i < 2; i++) {
        const struct mcp_folder_entry *entry = selected_entry(&panes[i]);
        strcpy(panes[i].remembered, entry ? entry->name : "");
        free(panes[i].entries);
        panes[i].entries = NULL;
        panes[i].count = 0;
    }
    if (screen_open) McpEditorScreenClose();
    McpGraphicsResume();
    screen_open = false;
}

static void open_manager(void)
{
    McpGraphicsSuspend();
    McpEditorScreenOpen(screen);
    screen_open = true;
    while (launch_action == NO_ACTION) {
        draw_panes();
        int key = fm_key();
        *message = 0;
        if (key >= 'A' && key <= 'Z') key = tolower(key);
        struct pane *pane = &panes[active];
        switch (key) {
        case KEY_ESCAPE: case BREAK_KEY:
            close_manager();
            if (keys.pending >= 0) McpUnreadConsoleKey(keys.pending);
            return;
        case '\t': active = 1 - active; break;
        case KEY_LEFT: active = 0; break;
        case KEY_RIGHT: active = 1; break;
        case KEY_UP: case KEY_DOWN: case KEY_HOME: case KEY_END: case KEY_FIRST: case KEY_LAST:
        case KEY_PAGE_UP: case KEY_PAGE_DOWN:
            move_selection(pane, key);
            break;
        case '\b': case 127: change_path(pane, ".."); break;
        case KEY_F1: case 'h': case '?': show_help(); break;
        case 'g': {
            char name[STRINGSIZE];
            if (prompt("Go to directory: ", name) && *name) change_path(pane, name);
            break;
        }
        case 's': cycle_sort(pane); break;
        case '/': select_prefix(pane); break;
        case KEY_F6: refresh_views(NULL, NULL); break;
        case KEY_F9: case 'f': filter_pane(pane, false); break;
        case KEY_F10: case 'w': filter_pane(pane, true); break;
        case KEY_F11: case 'k': make_directory(pane); break;
        case 'e': use_selection(pane, KEY_F4); break;
        case 'y': use_selection(pane, KEY_F5); break;
        case '\r': case '\n': case KEY_F2: case KEY_F4: case KEY_F5: case 'r': case KEY_DELETE:
            use_selection(pane, key);
            break;
        }
    }
    close_manager();
}

static void start_manager(const char *left, const char *right)
{
    McpGraphicsSuspend();
    screen = McpEditorScreenSize();
    char cwd[STRINGSIZE], base[STRINGSIZE];
    if (McpGetCurrentDirectory(cwd) < 0 || !McpResolvePath(base, "/", cwd))
        error("Cannot read current directory");
    const char *initial[2] = { left, right };
    for (int i = 0; i < 2; i++) {
        struct pane *pane = &panes[i];
        char path[STRINGSIZE];
        const char *filter = *pane->filter ? pane->filter : "*";
        bool have_path = true;
        if (initial[i]) pane->selected = pane->top = 0;
        if (!initial[i] && *pane->path) strcpy(path, pane->path);
        else have_path = McpResolvePath(path, base, initial[i] ? initial[i] : "");
        if (!have_path) strcpy(message, "Path is too long");
        if (!have_path || !read_pane(pane, path, filter, initial[i] ? "" : pane->remembered)) {
            if (!read_pane(pane, base, filter, "")) {
                if (strcmp(base, pane->path)) {
                    strcpy(pane->path, base);
                    pane->selected = pane->top = 0;
                }
                if (!*pane->filter) strcpy(pane->filter, "*");
            }
        }
    }
    keys = (struct mcp_key_reader){ .pending = -1, .previous = '\r' };
    open_manager();
}

/* Run the file manager and launch its editor or program from the command
   loop. This releases the pane and command stack frames before entering
   the MCP file loader or invoking the BASIC interpreter again. */
bool McpResumeFileManager(void)
{
    if (!requested && !running) return false;
    int initial = requested ? path_args : 0;
    requested = running = false;
    for (;;) {
        start_manager(initial >= 1 ? initial_paths[0] : NULL,
                      initial == 2 ? initial_paths[1] : NULL);
        initial = 0;
        if (launch_action == NO_ACTION) return false;

        enum file_action action = launch_action;
        launch_action = NO_ACTION;
        perform_action(action, launch_path, NULL);
        if (running) return true;
    }
}

void cmd_fm(void)
{
    if (CurrentLinePtr) error("FM requires the BASIC prompt");
    if (nextstmt[1]) error("Use FM at the end of the line");
    getargs(&cmdline, 3, ",");
    if (argc != 0 && argc != 1 && argc != 3) error("Syntax");
    for (int i = 0; i < (argc + 1) / 2; i++) {
        char *path = getstring(argv[2 * i]);
        size_t length = (unsigned char)*path++;
        if (memchr(path, 0, length)) error("Invalid path");
        memcpy(initial_paths[i], path, length);
        initial_paths[i][length] = 0;
    }
    *message = 0;
    path_args = (argc + 1) / 2;
    requested = true;
}
