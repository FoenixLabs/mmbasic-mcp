#include <dirent.h>
#include <errno.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../Version.h"
#include "Graphics.h"
#include "Serial.h"

static struct basic_file {
    FILE *stream;
    int writable, serial, net;
} files[MAXOPENFILES];
enum { PROGRAM_FILES = 8 };
static FILE *program_files[PROGRAM_FILES];
static unsigned program_depth;
static FILE *copy_input, *copy_output;
static char copy_stage[STRINGSIZE];
static unsigned char staged_program[PROG_FLASH_SIZE];
static size_t program_size;

static void copy_error(const char *message);

/* The SDK's FINDFIRST size lookup needs a directory component. Give bare
   names an explicit relative directory so they follow MCP's working directory. */
static int normalize_path(char *result, const char *path)
{
    if (!*path) return EINVAL;
    size_t prefix = strpbrk(path, "/:") ? 0 : 2;
    size_t length = strlen(path);
    if (length >= STRINGSIZE - prefix) return ENAMETOOLONG;
    if (prefix) memcpy(result, "./", prefix);
    memcpy(result + prefix, path, length + 1);
    return 0;
}

static void file_path(char *result, const char *path)
{
    int status = normalize_path(result, path);
    if (status) error(status == EINVAL ? "Invalid file name" : "Path is too long");
}

struct open_location {
    char cwd[STRINGSIZE], relative[STRINGSIZE];
    bool changed;
};

/* The Gen2 ROM checks the drive before opening a file. For a long absolute
   path (or long CWD), open relative to the short volume root. The actual
   file open still sees the entire path. Restore CWD before returning. */
static const char *enter_open_location(struct open_location *location, const char *path)
{
    location->changed = false;
    if (McpGeneration != 2 || (*path == '/' && strlen(path) <= 19)) return path;
    if (McpGetCurrentDirectory(location->cwd) < 0) return NULL;
    if (*path != '/' && strlen(location->cwd) <= 19) return path;

    const char *absolute = *path == '/' ? path : location->cwd;
    const char *slash = strchr(absolute + 1, '/');
    if (!slash || slash - absolute > 19) {
        errno = EINVAL;
        return NULL;
    }
    char root[20];
    size_t root_length = slash - absolute;
    memcpy(root, absolute, root_length);
    root[root_length] = 0;
    if (*path == '/') {
        strcpy(location->relative, slash + 1);
    } else {
        const char *directory = slash + 1;
        size_t length = strlen(directory);
        if (snprintf(location->relative, sizeof(location->relative), "%s%s%s",
                     directory, length && directory[length - 1] != '/' ? "/" : "", path)
                >= (int)sizeof(location->relative)) {
            errno = ENAMETOOLONG;
            return NULL;
        }
    }

    if (McpChangeDirectory(root) < 0) return NULL;
    location->changed = true;
    return location->relative;
}

static int leave_open_location(const struct open_location *location)
{
    if (!location->changed) return 0;
    int saved_errno = errno;
    if (McpChangeDirectory(location->cwd) < 0) return -1;
    errno = saved_errno;
    return 0;
}

static FILE *open_file(const char *path, const char *mode)
{
    struct open_location location;
    const char *relative = enter_open_location(&location, path);
    if (!relative) return NULL;
    FILE *file = fopen(relative, mode);
    if (leave_open_location(&location) < 0) {
        int saved_errno = errno;
        if (file) fclose(file);
        errno = saved_errno;
        return NULL;
    }
    return file;
}

static FILE *open_stream(const char *path, const char *mode)
{
    char full_path[STRINGSIZE];
    file_path(full_path, path);
    FILE *file = open_file(full_path, mode);
    if (!file) error("Cannot open $", path);
    return file;
}

long long McpFileSize(const char *path)
{
    char normalized[STRINGSIZE];
    file_path(normalized, path);
    size_t length = strlen(normalized);
    int trailing_slash = normalized[length - 1] == '/';
    while (length > 1 && normalized[length - 1] == '/') normalized[--length] = 0;

    struct stat info;
    if (stat(normalized, &info) == 0) {
        if (S_ISDIR(info.st_mode)) return -2;
        if (!trailing_slash && S_ISREG(info.st_mode)) return info.st_size;
        return -1;
    }

    /* FINDFIRST cannot stat "." or the volume root. The directory API can
       answer these queries without affecting the BASIC DIR$ iterator. */
    const char *component = strrchr(normalized, '/');
    component = component ? component + 1 : normalized;
    if (trailing_slash || !strcmp(component, ".") || !strcmp(component, "..")) {
        DIR *dir = opendir(path);
        if (dir) {
            if (closedir(dir) < 0) error("Cannot close directory $", path);
            return -2;
        }
    }
    return -1;
}

static struct basic_file *file_slot(long long number)
{
    if (number < 1 || number > MAXOPENFILES) error("Invalid file number");
    return &files[number - 1];
}

static FILE *file_stream(long long number)
{
    struct basic_file *slot = file_slot(number);
    if (slot->serial || slot->net) error("Operation requires a disk file");
    if (!slot->stream) error("File number is not open");
    return slot->stream;
}

int McpFileIsNet(int fnbr)
{
    if (fnbr < 1 || fnbr > MAXOPENFILES) return 0;
    return files[fnbr - 1].net != 0;
}

int McpFileAllocNetSlot(void)
{
    for (int i = 0; i < MAXOPENFILES; i++) {
        if (!files[i].stream && !files[i].serial && !files[i].net) {
            files[i].net = i + 1;
            return i + 1;
        }
    }
    return -1;
}

void McpFileClearNetSlot(int fnbr)
{
    if (fnbr < 1 || fnbr > MAXOPENFILES) return;
    if (files[fnbr - 1].net) {
        files[fnbr - 1] = (struct basic_file){0};
    }
}

static int close_slot(struct basic_file *slot)
{
    int success = true;
    if (slot->net) success = McpNetClose(slot->net);
    else if (slot->serial) success = McpSerialClose(slot->serial);
    else if (slot->stream) success = fclose(slot->stream) != EOF;
    *slot = (struct basic_file){0};
    return success;
}

void CloseAllFiles(void)
{
    for (int i = 0; i < MAXOPENFILES; i++) close_slot(&files[i]);
    McpNetCloseAll();
    McpCloseDirectorySearch();
}

void McpCloseProgramFile(void)
{
    while (program_depth) fclose(program_files[--program_depth]);
}

void McpCancelCopy(void)
{
    if (copy_input) fclose(copy_input);
    if (copy_output) fclose(copy_output);
    copy_input = copy_output = NULL;
    if (*copy_stage) unlink(copy_stage);
    *copy_stage = 0;
}

int MMfgetc(int fnbr)
{
    if (!fnbr) return MMgetchar();
    struct basic_file *slot = file_slot(fnbr);
    if (slot->net) return McpNetReadByte(slot->net);
    if (slot->serial) return McpSerialRead(slot->serial);
    FILE *file = file_stream(fnbr);
    int c = fgetc(file);
    if (c == EOF && ferror(file)) error("File read failed");
    return c;
}

char MMfputc(char c, int fnbr)
{
    if (!fnbr) return MMputchar(c);
    struct basic_file *slot = file_slot(fnbr);
    if (slot->net) McpNetWriteByte(slot->net, (unsigned char)c);
    else if (slot->serial) McpSerialWrite(slot->serial, (unsigned char)c);
    else if (fputc((unsigned char)c, file_stream(fnbr)) == EOF)
        error("File write failed");
    return c;
}

int MMfeof(int fnbr)
{
    if (!fnbr) return false;
    struct basic_file *slot = file_slot(fnbr);
    if (slot->net) return McpNetEof(slot->net);
    if (slot->serial) return McpSerialAvailable(slot->serial) == 0;
    int c = MMfgetc(fnbr);
    if (c == EOF) return true;
    ungetc(c, file_stream(fnbr));
    return false;
}

/* Returns false only when already at EOF. A final unterminated line is valid. */
static int read_line(FILE *file, int serial, char *line)
{
    size_t length = 0;
    int console = !file && !serial;
    int c;

    while ((c = serial ? McpSerialReadLineByte(serial) : (file ? fgetc(file) : MMgetchar())) != EOF) {
        if (file && c == '\r') {
            int after = fgetc(file);
            if (after != '\n' && after != EOF) ungetc(after, file);
        }
        if (c == '\r' || c == '\n') {
            if (console) MMPrintString("\r\n");
            break;
        }
        if (console && (c == '\b' || c == 127)) {
            if (length) {
                length--;
                MMPrintString("\b \b");
            }
            continue;
        }
        if (c == '\t') {
            do {
                if (length == MAXSTRLEN) error("Line is too long");
                line[length++] = ' ';
                if (console) MMputchar(' ');
            } while (length % Option.Tab);
            continue;
        }
        if (!isprint(c)) continue;
        if (length == MAXSTRLEN) error("Line is too long");
        line[length++] = c;
        if (console) MMputchar(c);
    }
    if (file && ferror(file)) error("File read failed");
    line[length] = 0;
    return c != EOF || length != 0;
}

void MMgetline(int fnbr, char *line)
{
    if (fnbr && file_slot(fnbr)->net) {
        McpNetReadLine(fnbr, line);
        return;
    }
    int serial = fnbr ? file_slot(fnbr)->serial : 0;
    read_line(fnbr && !serial ? file_stream(fnbr) : NULL, serial, line);
}

void McpBasicPath(char *path, const char *name)
{
    size_t length = strlen(name);
    const char *base = name;
    for (const char *p = name; *p; p++) {
        if (*p == '/' || *p == '\\' || *p == ':') base = p + 1;
    }
    const char *suffix = strchr(base, '.') ? "" : ".bas";
    if (!*base || length + strlen(suffix) >= STRINGSIZE)
        error("Invalid file name");
    strcpy(path, name);
    strcat(path, suffix);
}

bool McpIsBasicFile(const char *path)
{
    const char *suffix = strrchr(path, '.');
    return suffix && !strcasecmp(suffix, ".bas");
}

static size_t append_line(unsigned char *program, size_t used)
{
    char tokens[STRINGSIZE], listing[STRINGSIZE];
    TokeniseTo(false, tokens);
    llist(listing, tokens);
    size_t length = GetLineLength(tokens) + 1;
    if (used + length + 2 > PROG_FLASH_SIZE) error("Program is too large");
    memcpy(program + used, tokens, length);
    used += length;
    program[used] = program[used + 1] = 0;
    return used;
}

size_t McpStageProgramLine(size_t used)
{
    return append_line(staged_program, used);
}

void McpCommitStagedProgram(size_t used)
{
    ClearProgram();
    memcpy(ProgMemory, staged_program, used);
    ProgMemory[used] = ProgMemory[used + 1] = 0;
    program_size = used;
}

void FlashWriteInit(char *p, int size)
{
    (void)size;
    memset(p, 0, 3);
    program_size = 0;
}

static bool include_path(const char *line, const char *parent, char *path)
{
    while (*line == ' ') line++;
    const char directive[] = "#INCLUDE";
    if (strncasecmp(line, directive, sizeof directive - 1)) return false;
    const char *name = line + sizeof directive - 1;
    if (*name && *name != ' ' && *name != '"') return false;
    while (*name == ' ') name++;
    if (*name++ != '"') error("Expected quoted #INCLUDE file");
    const char *end = strchr(name, '"');
    if (!end || end == name) error("Expected quoted #INCLUDE file");
    checkend((char *)end + 1);

    size_t prefix = 0, length = end - name;
    if (*name != '/' && !memchr(name, ':', length)) {
        for (const char *p = parent; *p; p++)
            if (*p == '/' || *p == ':') prefix = p - parent + 1;
    }
    if (prefix + length >= STRINGSIZE) error("#INCLUDE path is too long");
    memcpy(path, parent, prefix);
    memcpy(path + prefix, name, length);
    path[prefix + length] = 0;
    return true;
}

static size_t stage_program_file(const char *path, size_t used)
{
    if (program_depth == PROGRAM_FILES) error("#INCLUDE nested too deeply");
    FILE *file = open_stream(path, "rb");
    program_files[program_depth++] = file;
    char include[STRINGSIZE];
    while (read_line(file, 0, inpbuf)) {
        CheckAbort();
        if (include_path(inpbuf, path, include)) used = stage_program_file(include, used);
        else used = McpStageProgramLine(used);
    }
    fclose(program_files[--program_depth]);
    return used;
}

static size_t load_staged_program(const char *name)
{
    char path[STRINGSIZE];
    McpBasicPath(path, name);
    staged_program[0] = staged_program[1] = 0;
    return stage_program_file(path, 0);
}

void McpLoadProgram(const char *name)
{
    McpCommitStagedProgram(load_staged_program(name));
}

void cmd_chain(void)
{
    if (LocalIndex || InterruptReturn || (CurrentLinePtr && gosubindex))
        error("CHAIN requires top level");
    getargs(&cmdline, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");

    char path[STRINGSIZE], args[STRINGSIZE] = {0};
    char *name = getstring(argv[0]);
    size_t length = (unsigned char)*name++;
    if (memchr(name, 0, length)) error("Invalid file name");
    memcpy(path, name, length);
    path[length] = 0;
    if (argc == 3) Mstrcpy(args, getstring(argv[2]));

    size_t used = load_staged_program(path);
    McpPrepareChain((char *)staged_program);
    CheckAbort();
    McpCommitChain((char *)staged_program, used, args);
    program_size = used;
}

int FileLoadProgram(char *expression)
{
    McpLoadProgram(getCstring(expression));
    return true;
}

void cmd_append(void)
{
    if (CurrentLinePtr) error("Invalid in a program");
    strcpy(inpbuf, getCstring(cmdline));
    McpClearFlowTargets();
    program_size = append_line(ProgMemory, program_size);
}

void cmd_autosave(void)
{
    if (CurrentLinePtr) error("Invalid in a program");
    char *option = checkstring(cmdline, "C");
    checkend(option ? option : cmdline);

    size_t length = 0, used = 0;
    int quoted = false, comment = false;
    while (true) {
        int key = MMgetchar();
        if (key == 0x1a || key == '\r') {
            if (length || (!option && key != 0x1a)) {
                inpbuf[length] = 0;
                used = McpStageProgramLine(used);
            }
            if (key == 0x1a) break;
            MMPrintString("\r\n");
            length = 0;
            quoted = comment = false;
            continue;
        }
        if (key == '\t') key = ' ';
        if (!isprint(key)) continue;
        MMputchar(key);
        if (option) {
            if (comment) continue;
            if (key == '"') quoted = !quoted;
            if (!quoted && key == '\'') {
                comment = true;
                continue;
            }
            if (!quoted && key == ' ' && (!length || inpbuf[length - 1] == ' ' ||
                                            inpbuf[length - 1] == ',')) continue;
        }
        if (length == MAXSTRLEN) error("Line is too long");
        inpbuf[length++] = key;
    }
    if (MMCharPos > 1) MMPrintString("\r\n");
    McpCommitStagedProgram(used);
}

void cmd_load(void)
{
    char *png = checkstring(cmdline, "PNG");
    if (png) {
        McpLoadPng(png);
        return;
    }
    if (CurrentLinePtr) error("Invalid in a program");
    getargs(&cmdline, 3, ",");
    if (argc != 1 && (argc != 3 || strcasecmp(argv[2], "R")))
        error("Syntax");
    int run = argc == 3;
    FileLoadProgram(argv[0]);
    if (run) {
        PrepareProgram(true);
        nextstmt = (char *)ProgMemory;
    }
}

static void write_program(FILE *file, void *unused)
{
    (void)unused;
    char line[STRINGSIZE];
    char *p = (char *)ProgMemory;
    while (*p == T_NEWLINE) {
        p = llist(line, p);
        if (fputs(line, file) == EOF || fputs("\r\n", file) == EOF)
            copy_error("File write failed");
    }
}

void cmd_save(void)
{
    char path[STRINGSIZE];
    McpBasicPath(path, getCstring(cmdline));
    McpWriteFile(path, write_program, NULL);
}

void cmd_files(void)
{
    char *path = *cmdline && *cmdline != '\'' ? getCstring(cmdline) : ".";
    DIR *dir = opendir(path);
    if (!dir) error("Cannot open directory $", path);
    struct dirent *entry;
    errno = 0;
    while ((entry = readdir(dir))) {
        MMPrintString(entry->d_name);
        MMPrintString("\r\n");
    }
    int failed = errno != 0;
    if (closedir(dir) < 0 || failed) error("Cannot read directory");
}

void cmd_open(void)
{
    char separators[] = {tokenFOR, tokenAS, 0};
    getargs(&cmdline, 5, separators);
    int serial = argc == 3 && *argv[1] == tokenAS;
    if (!serial && (argc != 5 || *argv[1] != tokenFOR || *argv[3] != tokenAS)) error("Syntax");
    char *number = argv[serial ? 2 : 4];
    if (*number == '#') number++;
    long long fnbr = getinteger(number);
    struct basic_file *slot = file_slot(fnbr);
    if (slot->stream || slot->serial || slot->net) error("File number is already open");
    if (serial) {
        slot->serial = McpSerialOpen(getCstring(argv[0]));
        return;
    }

    char *spec = getCstring(argv[0]);
    if (!strncasecmp(spec, "tcp:", 4) || !strncasecmp(spec, "udp:", 4)) {
        if (strcasecmp(argv[2], "RANDOM") &&
            strcasecmp(argv[2], "INPUT") &&
            strcasecmp(argv[2], "OUTPUT"))
            error("Invalid file access mode");
        McpNetOpen((int)fnbr, spec);
        slot->net = (int)fnbr;
        return;
    }

    const char *mode = NULL;
    if (!strcasecmp(argv[2], "INPUT")) mode = "rb";
    else if (!strcasecmp(argv[2], "OUTPUT")) mode = "wb";
    else if (!strcasecmp(argv[2], "APPEND")) mode = "ab";
    else error("Invalid file access mode");

    slot->stream = open_stream(spec, mode);
    slot->writable = *mode != 'r';
}

void cmd_close(void)
{
    getargs(&cmdline, MAX_ARG_COUNT * 2 - 1, ",");
    if (!(argc & 1)) error("Syntax");
    for (int i = 0; i < argc; i += 2) {
        char *number = argv[i];
        if (*number == '#') number++;
        struct basic_file *slot = file_slot(getinteger(number));
        if (!slot->stream && !slot->serial && !slot->net) error("File number is not open");
        int serial = slot->serial;
        if (!close_slot(slot)) error(serial ? "Serial transmit timed out" : "File close failed");
    }
}

void fun_eof(void)
{
    if (*ep == '#') ep++;
    int number = getint(ep, 1, MAXOPENFILES);
    if (file_slot(number)->net) {
        iret = McpNetEof(number) ? 1 : 0;
    } else {
        iret = MMfeof(number) ? -1 : 0;
    }
    targ = T_INT;
}

int McpFileNumber(char *expression)
{
    if (*expression == '#') expression++;
    return getint(expression, 0, MAXOPENFILES);
}

void McpReadBytes(int number, unsigned char *data, size_t size, int32_t *received)
{
    struct basic_file *slot = number ? file_slot(number) : NULL;
    if (slot && slot->net) {
        McpNetReadBytes(slot->net, data, size, received);
        return;
    }
    if (slot && !slot->serial) {
        if (!slot->stream) error("File number is not open");
        if (slot->writable) error("File is not open for input");
    }
    *received = 0;
    size_t used = 0;
    if (slot && !slot->serial) {
        while (used < size) {
            CheckAbort();
            size_t chunk = size - used < 4096 ? size - used : 4096;
            size_t n = fread(data + used, 1, chunk, slot->stream);
            used += n;
            *received = used;
            if (ferror(slot->stream)) error("File read failed");
            if (n < chunk) break;
        }
        return;
    }
    while (used < size) {
        if (slot && !(used & 63u)) CheckAbort();
        int byte = slot ? McpSerialRead(slot->serial) : MMInkey();
        if (byte < 0) break;
        data[used++] = byte;
        *received = used;
    }
}

void McpWriteBytes(int number, const unsigned char *data, size_t size)
{
    struct basic_file *slot = number ? file_slot(number) : NULL;
    if (slot && slot->net) {
        McpNetWriteBytes(slot->net, data, size);
        return;
    }
    if (slot && !slot->serial) {
        if (!slot->stream) error("File number is not open");
        if (!slot->writable) error("File is not open for output");
        while (size) {
            CheckAbort();
            size_t chunk = size < 4096 ? size : 4096;
            if (fwrite(data, 1, chunk, slot->stream) != chunk) error("File write failed");
            data += chunk;
            size -= chunk;
        }
        return;
    }
    for (size_t i = 0; i < size; i++) {
        if (!(i & 63u)) CheckAbort();
        if (slot) McpSerialWrite(slot->serial, data[i]);
        else MMputchar(data[i]);
    }
}

void fun_inputstr(void)
{
    getargs(&ep, 3, ",");
    if (argc != 3) error("Syntax");
    int limit = getint(argv[0], 1, MAXSTRLEN);
    int number = McpFileNumber(argv[2]);
    char *result = GetTempStrMemory();
    MMINT count;
    McpReadBytes(number, (unsigned char *)result + 1, limit, &count);
    result[0] = count;
    sret = result;
    targ = T_STR;
}

void fun_loc(void)
{
    int number = McpFileNumber(ep);
    if (number) {
        struct basic_file *slot = file_slot(number);
        if (slot->net) {
            iret = McpNetLoc(slot->net);
        } else if (slot->serial) {
            iret = McpSerialAvailable(slot->serial);
        } else {
            long position = ftell(file_stream(number));
            if (position < 0) error("Cannot read file position");
            if (position >= INT32_MAX) error("File position exceeds INTEGER range");
            iret = position + 1;
        }
    } else {
        iret = McpQueuedKeys();
    }
    targ = T_INT;
}

void fun_lof(void)
{
    int number = McpFileNumber(ep);
    iret = 0;
    if (number && !file_slot(number)->serial && !file_slot(number)->net) {
        FILE *file = file_stream(number);
        struct stat info;
        if ((file_slot(number)->writable && fflush(file) == EOF) ||
            fstat(fileno(file), &info) < 0)
            error("Cannot read file length");
        if ((uintmax_t)info.st_size > INT32_MAX) error("File size exceeds INTEGER range");
        iret = info.st_size;
    }
    targ = T_INT;
}

void cmd_chdir(void)
{
    char *path = getCstring(cmdline);
    if (McpChangeDirectory(path) < 0)
        error("Cannot change directory $: $", path, strerror(errno));
}

static int create_copy_temp(const char *destination, char *name)
{
    /* Newlib stats the temporary file's parent. MCP's stat cannot resolve
       ".", so leave current-directory templates as bare filenames. */
    if (destination[0] == '.' && destination[1] == '/') destination += 2;
    const char *base = strrchr(destination, '/');
    if (!base) base = strrchr(destination, ':');
    size_t prefix = base ? base + 1 - destination : 0;
    static const char template[] = "MBXXXXXX";
    if (prefix + sizeof(template) > STRINGSIZE) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memcpy(name, destination, prefix);
    memcpy(name + prefix, template, sizeof(template));
    struct open_location location;
    const char *path = enter_open_location(&location, name);
    if (!path) return -1;
    char *temporary = location.changed ? location.relative : name;
    int fd = mkstemp(temporary);
    if (leave_open_location(&location) < 0) {
        int saved_errno = errno;
        if (fd >= 0) {
            close(fd);
            unlink(temporary);
        }
        errno = saved_errno;
        return -1;
    }
    if (fd >= 0 && location.changed) {
        const char *leaf = strrchr(temporary, '/');
        strcpy(name + prefix, leaf ? leaf + 1 : temporary);
    }
    return fd;
}

static void copy_error(const char *message)
{
    McpCancelCopy();
    error("$", message);
}

/* COPY, SAVE and EDIT write into a sibling temporary file first. MCP FAT
   rename cannot overwrite, so keep the old file until the new one is installed. */
void McpWriteFile(const char *destination, void (*write)(FILE *, void *), void *data)
{
    char target[STRINGSIZE];
    file_path(target, destination);
    if (target[strlen(target) - 1] == '/') copy_error("Expected a destination filename");
    struct stat info;
    int replacing = stat(target, &info) == 0;
    if (replacing && !S_ISREG(info.st_mode)) copy_error("Destination is not a file");
    if (!replacing && errno != ENOENT) {
        McpCancelCopy();
        error("Cannot inspect destination $", destination);
    }

    char stage[STRINGSIZE];
    int fd = create_copy_temp(target, stage);
    if (fd < 0) copy_error("Cannot create temporary file");
    strcpy(copy_stage, stage);
    copy_output = fdopen(fd, "wb");
    if (!copy_output) {
        close(fd);
        copy_error("Cannot open temporary file");
    }
    write(copy_output, data);
    int output_status = fclose(copy_output);
    copy_output = NULL;
    if (output_status == EOF) copy_error("File close failed");

    if (replacing) {
        char backup[STRINGSIZE];
        int backup_fd = create_copy_temp(target, backup);
        if (backup_fd < 0) copy_error("Cannot reserve backup name");
        int backup_status = close(backup_fd);
        if (unlink(backup) < 0 || backup_status < 0 ||
            rename(target, backup) < 0) copy_error("Cannot move old destination");
        if (rename(copy_stage, target) < 0) {
            if (rename(backup, target) < 0) {
                McpCancelCopy();
                error("Old destination is at $", backup);
            }
            copy_error("Cannot install new file");
        }
        *copy_stage = 0;
        if (unlink(backup) < 0) error("Cannot remove backup $", backup);
    } else {
        if (rename(copy_stage, target) < 0) copy_error("Cannot install new file");
        *copy_stage = 0;
    }
}

FILE *McpOpenTextFile(const char *path)
{
    char normalized[STRINGSIZE];
    int status = normalize_path(normalized, path);
    if (status) {
        errno = status;
        return NULL;
    }

    struct stat info;
    if (stat(normalized, &info) < 0) return NULL;
    if (!S_ISREG(info.st_mode)) {
        errno = EISDIR;
        return NULL;
    }
    FILE *file = open_file(normalized, "rb");
    if (!file && errno == ENOENT) errno = EIO;  // stat found an existing entry
    return file;
}

static void copy_contents(FILE *output, void *unused)
{
    (void)unused;
    char buffer[1024];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), copy_input)) != 0) {
        if (fwrite(buffer, 1, count, output) != count) copy_error("File write failed");
        CheckAbort();
    }
    if (ferror(copy_input)) copy_error("File read failed");
    int input_status = fclose(copy_input);
    copy_input = NULL;
    if (input_status == EOF) copy_error("File close failed");
}

void McpCopyFile(const char *source, const char *destination)
{
    copy_input = open_stream(source, "rb");
    McpWriteFile(destination, copy_contents, NULL);
}

void cmd_copy(void)
{
    char separator[] = {tokenTO, 0};
    getargs(&cmdline, 3, separator);
    if (argc != 3) error("Syntax");
    char *source = getCstring(argv[0]);
    char *destination = getCstring(argv[2]);
    McpCopyFile(source, destination);
}

void cmd_mkdir(void)
{
    char *path = getCstring(cmdline);
    if (mkdir(path, 0777) < 0)
        error("Cannot create directory $: $", path, strerror(errno));
}

static void delete_path(char *path, int directory)
{
    size_t length = strlen(path);
    while (length > 1 && path[length - 1] == '/') path[--length] = 0;
    char full_path[STRINGSIZE];
    file_path(full_path, path);
    struct stat info;
    if (stat(full_path, &info) < 0)
        error("Cannot find $: $", path, strerror(errno));
    if (directory ? !S_ISDIR(info.st_mode) : !S_ISREG(info.st_mode))
        error(directory ? "Not a directory: $" : "Not a file: $", path);

    /* MCP's FAT delete service removes files and empty directories. */
    if (unlink(full_path) < 0) error("Cannot remove $: $", path, strerror(errno));
}

void cmd_kill(void)
{
    delete_path(getCstring(cmdline), false);
}

void cmd_rmdir(void)
{
    delete_path(getCstring(cmdline), true);
}

void cmd_name(void)
{
    char separator[] = {tokenAS, 0};
    getargs(&cmdline, 3, separator);
    if (argc != 3) error("Syntax");
    char *old_path = getCstring(argv[0]);
    char *new_path = getCstring(argv[2]);
    if (rename(old_path, new_path) < 0)
        error("Cannot rename $ to $: $", old_path, new_path, strerror(errno));
}

void cmd_seek(void)
{
    getargs(&cmdline, 3, ",");
    if (argc != 3) error("Syntax");
    char *number = argv[0];
    if (*number == '#') number++;
    FILE *file = file_stream(getinteger(number));
    MMINT position = getinteger(argv[2]);
    if (position < 1) error("Invalid seek position");
    if (fseek(file, (long)(position - 1), SEEK_SET) != 0)
        error("Cannot seek: $", strerror(errno));
}
