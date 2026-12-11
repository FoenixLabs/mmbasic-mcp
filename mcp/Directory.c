#include <dirent.h>
#include <errno.h>
#include <mcp.h>
#include <sys/stat.h>

#include "../Version.h"

enum {
    MCP_MKDIR = 0x39,
    MCP_SET_CWD = 0x3d,
    MCP_GET_CWD = 0x3e
};

static DIR *search;
static int search_type;
static char search_pattern[STRINGSIZE];

/* MCP and the SDK report these statuses in the low 16 bits of D0. */
static int directory_result(uint32_t result)
{
    int status = (int16_t)result;
    if (status >= 0) return status;
    switch (status) {
    case -2: case -8: case -20: case -28: errno = ENODEV; break;
    case -9: case -27: errno = EROFS; break;
    case -17: case -21: case -22: errno = ENOENT; break;
    case -23: case -36: case -38: errno = EINVAL; break;
    case -24: errno = EACCES; break;
    case -25: errno = EEXIST; break;
    case -37: errno = ENOSYS; break;
    default: errno = EIO; break;
    }
    return -1;
}

/* This SDK's newlib has _mkdir_r but does not export mkdir or _mkdir.
   FAT has no POSIX permission bits. The MCP service owns directory creation. */
__attribute__((weak)) int mkdir(const char *path, mode_t mode)
{
    (void)mode;
    return directory_result(mcp_trap(MCP_MKDIR, (uintptr_t)path, 0, 0));
}

int McpChangeDirectory(const char *path)
{
    return directory_result(mcp_trap(MCP_SET_CWD, (uintptr_t)path, 0, 0));
}

int McpGetCurrentDirectory(char *path)
{
    memset(path, 0, STRINGSIZE);
    if (directory_result(mcp_trap(MCP_GET_CWD, (uintptr_t)path, STRINGSIZE, 0)) < 0)
        return -1;
    if (path[MAXSTRLEN]) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

bool McpResolvePath(char *path, const char *base, const char *name)
{
    char result[STRINGSIZE] = "/";
    size_t used = 1;
    if (*name != '/') {
        strcpy(result, base);
        used = strlen(result);
    }
    while (*name) {
        if (*name == '/') {
            name++;
            continue;
        }
        size_t length = strcspn(name, "/");
        if (length == 2 && !strncmp(name, "..", 2)) {
            char *slash = strrchr(result, '/');
            if (slash != result) {
                *slash = 0;
                used = slash - result;
            }
        } else if (length != 1 || *name != '.') {
            if (used + (used > 1) + length >= sizeof(result)) return false;
            if (used > 1) result[used++] = '/';
            memcpy(result + used, name, length);
            used += length;
            result[used] = 0;
        }
        name += length;
    }
    strcpy(path, result);
    return true;
}

/* The SDK's dirent drops the FAT size and timestamp. FM uses the same
   directory service with its full result for sorting and display. */
int McpOpenFolder(const char *path)
{
    return directory_result(mcp_trap(MCP_OPENDIR, (uintptr_t)path, 0, 0));
}

int McpReadFolder(int handle, struct mcp_folder_entry *entry)
{
    memset(entry, 0, sizeof(*entry));
    if (directory_result(mcp_trap(MCP_READDIR, handle, (uintptr_t)entry, 0)) < 0)
        return -1;
    entry->name[sizeof(entry->name) - 1] = 0;
    return *entry->name != 0;
}

int McpCloseFolder(int handle)
{
    return directory_result(mcp_trap(MCP_CLOSEDIR, handle, 0, 0));
}

void fun_cwd(void)
{
    char *result = GetTempStrMemory();
    if (McpGetCurrentDirectory(result) < 0) error("Cannot read current directory");
    sret = CtoM(result);
    targ = T_STR;
}

void McpCloseDirectorySearch(void)
{
    if (search) {
        DIR *dir = search;
        search = NULL;
        closedir(dir);
    }
}

/* FAT names are matched case-insensitively. Save the last star so it can
   consume another character when the remainder of the pattern fails. */
int McpMatchName(const char *pattern, const char *name)
{
    const char *after_star = NULL, *retry = NULL;
    while (*name) {
        if (*pattern == '*') {
            after_star = ++pattern;
            retry = name;
        } else if (*pattern == '?' || toupper((unsigned char)*pattern) ==
                                      toupper((unsigned char)*name)) {
            pattern++;
            name++;
        } else if (after_star) {
            pattern = after_star;
            name = ++retry;
        } else {
            return false;
        }
    }
    while (*pattern == '*') pattern++;
    return *pattern == 0;
}

void fun_dir(void)
{
    getargs(&ep, 3, ",");
    if (argc != 0 && argc != 3) error("Syntax");
    if (argc == 3) {
        char *tail;
        int type = 0;
        if ((tail = checkstring(argv[2], "DIR"))) type = DT_DIR;
        else if ((tail = checkstring(argv[2], "FILE"))) type = DT_REG;
        else if (!(tail = checkstring(argv[2], "ALL"))) error("Expected DIR, FILE or ALL");
        checkend(tail);

        char *path = getCstring(argv[0]);
        char directory[STRINGSIZE];
        const char *pattern = strrchr(path, '/');
        if (pattern) {
            size_t length = ++pattern - path;
            memcpy(directory, path, length);
            directory[length] = '\0';
        } else {
            strcpy(directory, ".");
            pattern = path;
        }
        if (!*pattern) error("Expected a file pattern");

        McpCloseDirectorySearch();
        search = opendir(directory);
        if (!search) error("Cannot open directory $", directory);
        search_type = type;
        strcpy(search_pattern, strcmp(pattern, "*.*") ? pattern : "*");
    }

    char *result = GetTempStrMemory();
    *result = 0;
    if (search) {
        struct dirent *entry;
        errno = 0;
        while ((entry = readdir(search))) {
            if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..") &&
                (!search_type || entry->d_type == search_type) &&
                McpMatchName(search_pattern, entry->d_name)) {
                strcpy(result, entry->d_name);
                CtoM(result);
                break;
            }
        }
        if (!entry) {
            int failed = errno != 0;
            McpCloseDirectorySearch();
            if (failed) error("Cannot read directory");
        }
    }
    sret = result;
    targ = T_STR;
}

