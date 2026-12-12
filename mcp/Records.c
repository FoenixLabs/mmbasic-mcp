#include "../Version.h"

enum { MAX_RECORD_TYPES = 32, MAX_RECORD_MEMBERS = 32 };

struct record_member {
    char name[MAXVARLEN + 1];
    unsigned char type;
    unsigned char capacity;
    unsigned char record;
    unsigned char dimensions;
    unsigned short upper[MAXDIM];
    size_t offset;
    size_t stride;
};

struct record_type {
    char name[MAXVARLEN + 1];
    size_t size;
    size_t alignment;
    char *declaration;
    char *end;
    int count;
    struct record_member members[];
};

struct record_table {
    struct record_type *types[MAX_RECORD_TYPES];
    int count;
};

static struct record_table active_records, chain_records;
static unsigned char chain_record_ids[MAX_RECORD_TYPES];
static int record_types_ready;

static int read_name(char **source, char *name)
{
    char *p = *source;
    skipspace(p);
    if (!isnamestart((unsigned char)*p)) return false;
    size_t length = 0;
    do {
        if (length == MAXVARLEN) error("Name too long");
        name[length++] = toupper((unsigned char)*p++);
    } while (isnamechar((unsigned char)*p) && *p != '.');
    name[length] = 0;
    *source = p;
    return true;
}

static int type_named(const struct record_table *table, const char *name)
{
    for (int i = 0; i < table->count; i++)
        if (!strcmp(name, table->types[i]->name)) return i + 1;
    return 0;
}

static int read_record_type(const struct record_table *table, char **source)
{
    char *p = *source;
    char name[MAXVARLEN + 1];
    if (!read_name(&p, name)) return 0;
    int id = type_named(table, name);
    if (id) *source = p;
    return id;
}

int McpRecordType(char **source)
{
    return record_types_ready ? read_record_type(&active_records, source) : 0;
}

size_t McpRecordSize(int id)
{
    return active_records.types[id - 1]->size;
}

int McpLookupRecordMember(int id, const char *upper_name, size_t *offset, int *field_type,
                          int *field_record, int *capacity, int *dimensions,
                          short *upper, size_t *stride)
{
    if (!record_types_ready || id <= 0 || id > active_records.count) return 0;
    const struct record_type *rec = active_records.types[id - 1];
    for (int i = 0; i < rec->count; i++) {
        const struct record_member *m = &rec->members[i];
        if (!strcmp(m->name, upper_name)) {
            if (offset) *offset = m->offset;
            if (field_type) *field_type = m->type;
            if (field_record) *field_record = m->record;
            if (capacity) *capacity = m->capacity;
            if (dimensions) *dimensions = m->dimensions;
            if (upper) {
                for (int d = 0; d < MAXDIM; d++) upper[d] = (short)m->upper[d];
            }
            if (stride) *stride = m->stride;
            return 1;
        }
    }
    return 0;
}

static void clear_record_table(struct record_table *table)
{
    while (table->count) FreeMemory(table->types[--table->count]);
}

void McpClearRecordTypes(void)
{
    clear_record_table(&active_records);
    record_types_ready = false;
}

void McpDiscardChainRecordTypes(void)
{
    clear_record_table(&chain_records);
}

static unsigned int read_decimal(char **source, unsigned int maximum)
{
    char *p = *source;
    skipspace(p);
    if (!isdigit((unsigned char)*p)) error("Expected a decimal literal in TYPE");
    unsigned int value = 0;
    do {
        value = 10 * value + (*p++ - '0');
        if (value > maximum) error("TYPE value out of range");
    } while (isdigit((unsigned char)*p));
    skipspace(p);
    *source = p;
    return value;
}

static void read_member(const struct record_table *table, char *p, struct record_member *member)
{
    // At the start of a line the tokenizer may recognize a member name as a command.
    if (*p >= C_BASETOKEN) {
        char *name = commandtbl[*p++ - C_BASETOKEN].name;
        if (!read_name(&name, member->name) || *name)
            error("Invalid member declaration");
    } else if (!read_name(&p, member->name)) {
        error("Invalid member declaration");
    }
    skipspace(p);

    if (*p == '(') {
        do {
            if (member->dimensions == MAXDIM) error("Too many member dimensions");
            p++;
            member->upper[member->dimensions++] = read_decimal(&p, 32767);
        } while (*p == ',');
        if (*p++ != ')') error("Expected closing bracket");
        skipspace(p);
    }

    if (*p++ != tokenAS) error("Expected AS in member declaration");
    char *tail;
    if ((tail = checkstring(p, "INTEGER")) || (tail = checkstring(p, "INT"))) {
        member->type = T_INT;
        member->stride = sizeof(MMINT);
        p = tail;
    } else if ((tail = checkstring(p, "FLOAT"))) {
        member->type = T_NBR;
        member->stride = sizeof(MMFLOAT);
        p = tail;
    } else if ((tail = checkstring(p, "STRING"))) {
        member->type = T_STR;
        member->capacity = MAXSTRLEN;
        p = tail;
        if ((tail = checkstring(p, "LENGTH"))) {
            member->capacity = read_decimal(&tail, MAXSTRLEN);
            if (!member->capacity) error("Invalid string length");
            p = tail;
        }
        member->stride = member->capacity + 1;
    } else {
        member->record = read_record_type(table, &p);
        if (!member->record) error("Unknown member type");
        member->type = T_RECORD;
        member->stride = table->types[member->record - 1]->size;
    }
    checkend(p);
}

static char *read_definition(struct record_table *table, char *p, int end_token, int rem_token, char **line)
{
    char name[MAXVARLEN + 1];
    p++;
    skipspace(p);
    char *declaration = p;
    if (!read_name(&p, name)) error("Expected a TYPE name");
    checkend(p);
    if (!strcmp(name, "INTEGER") || !strcmp(name, "INT") ||
        !strcmp(name, "FLOAT") || !strcmp(name, "STRING"))
        error("Cannot redefine a built-in type");
    if (type_named(table, name)) error("TYPE already defined");
    if (table->count == MAX_RECORD_TYPES) error("Too many structure types");

    struct record_member members[MAX_RECORD_MEMBERS] = {0};
    int count = 0;
    size_t size = 0, alignment = 1;
    skipelement(p);
    for (;;) {
        if (!p[1]) error("No matching END TYPE");
        p++;
        if (*p == T_NEWLINE) {
            if (line) *line = p;
            p++;
        }
        if (*p == T_LINENBR) p += 3;
        skipspace(p);
        if (*p == T_LABEL) error("Label in TYPE definition");
        if (*p == end_token) {
            checkend(p + 1);
            skipelement(p);
            break;
        }
        if (!*p || *p == '\'' || *p == rem_token) {
            skipelement(p);
            continue;
        }
        if (count == MAX_RECORD_MEMBERS) error("Too many members in TYPE");
        struct record_member *member = &members[count];
        read_member(table, p, member);
        for (int i = 0; i < count; i++)
            if (!strcmp(member->name, members[i].name)) error("Member already defined in TYPE");

        // Strings are packed. Numeric values begin on four-byte boundaries.
        size_t member_alignment = 1;
        if (member->record) member_alignment = table->types[member->record - 1]->alignment;
        else if (member->type != T_STR) member_alignment = 4;
        member->offset = (size + member_alignment - 1) & ~(member_alignment - 1);
        if (member_alignment > alignment) alignment = member_alignment;
        size_t bytes = member->stride;
        for (int i = 0; i < member->dimensions; i++) {
            unsigned int elements = member->upper[i] + 1;
            if (bytes > HEAP_SIZE / elements) error("TYPE is too large");
            bytes *= elements;
        }
        size = member->offset + bytes;
        if (size > HEAP_SIZE) error("TYPE is too large");
        count++;
        skipelement(p);
    }
    if (!count) error("TYPE has no members");

    struct record_type *type = McpTryGetMemory(sizeof(*type) + count * sizeof(*members));
    if (!type) error("Not enough memory for TYPE definitions");
    strcpy(type->name, name);
    type->size = (size + alignment - 1) & ~(alignment - 1);
    type->alignment = alignment;
    type->declaration = declaration;
    type->end = p;
    type->count = count;
    memcpy(type->members, members, count * sizeof(*members));
    table->types[table->count++] = type;
    return p;
}

static void scan_record_types(struct record_table *table, char *p, char **line)
{
    int type_token = GetCommandValue("Type");
    int end_token = GetCommandValue("End Type");
    int rem_token = GetCommandValue("Rem");
    while (*p != 0xff && (*p || p[1])) {
        p = GetNextCommand(p, line, NULL);
        if (!*p) break;
        if (*p == type_token) p = read_definition(table, p, end_token, rem_token, line);
        else if (*p == end_token) error("END TYPE without TYPE");
    }
}

void McpPrepareRecordTypes(void)
{
    if (record_types_ready) return;
    McpClearRecordTypes();
    char *saved_line = CurrentLinePtr;
    scan_record_types(&active_records, (char *)ProgMemory, &CurrentLinePtr);
    record_types_ready = true;
    CurrentLinePtr = saved_line;
}

static int match_chain_record(int id)
{
    if (chain_record_ids[id - 1]) return chain_record_ids[id - 1];
    struct record_type *old = active_records.types[id - 1];
    int new_id = type_named(&chain_records, old->name);
    if (!new_id) error("CHAIN needs TYPE $", old->name);
    const struct record_type *next = chain_records.types[new_id - 1];
    if (old->count != next->count || old->size != next->size)
        error("CHAIN changes TYPE $", old->name);
    for (int i = 0; i < old->count; i++) {
        const struct record_member *from = &old->members[i], *to = &next->members[i];
        if (strcmp(from->name, to->name) || from->type != to->type ||
            from->capacity != to->capacity || from->dimensions != to->dimensions ||
            from->offset != to->offset || from->stride != to->stride ||
            memcmp(from->upper, to->upper, sizeof(from->upper)))
            error("CHAIN changes TYPE $", old->name);
        if (from->record && match_chain_record(from->record) != to->record)
            error("CHAIN changes TYPE $", old->name);
    }
    chain_record_ids[id - 1] = new_id;
    return new_id;
}

void McpStageChainRecordTypes(char *program)
{
    McpDiscardChainRecordTypes();
    memset(chain_record_ids, 0, sizeof(chain_record_ids));
    scan_record_types(&chain_records, program, NULL);
    for (int i = 0; i < varcnt; i++)
        if (McpKeepGlobal(&vartbl[i]) && (vartbl[i].type & T_RECORD))
            match_chain_record(vartbl[i].record_type);
}

void McpCommitChainRecordTypes(char *staged, char *program)
{
    clear_record_table(&active_records);
    active_records = chain_records;
    chain_records.count = 0;
    record_types_ready = true;
    for (int i = 0; i < active_records.count; i++) {
        struct record_type *type = active_records.types[i];
        type->declaration = program + (type->declaration - staged);
        type->end = program + (type->end - staged);
    }
    for (int i = 0; i < varcnt; i++)
        if (vartbl[i].type & T_RECORD)
            vartbl[i].record_type = chain_record_ids[vartbl[i].record_type - 1];
}

static char *record_definition_end(const struct record_table *table, char *declaration)
{
    for (int i = 0; i < table->count; i++)
        if (table->types[i]->declaration == declaration) return table->types[i]->end;
    return NULL;
}

char *McpRecordDefinitionEnd(char *declaration)
{
    skipspace(declaration);
    char *end = record_definition_end(&active_records, declaration);
    return end ? end : record_definition_end(&chain_records, declaration);
}

void cmd_type(void)
{
    char *end = McpRecordDefinitionEnd(cmdline);
    if (!end) error("TYPE is a program declaration");
    nextstmt = end;
}

void cmd_endtype(void)
{
    error("END TYPE without TYPE");
}

static void print_unsigned(unsigned int number)
{
    char text[16];
    IntToStr(text, number, 10);
    MMPrintString(text);
}

void McpListRecordTypes(char *p)
{
    McpPrepareRecordTypes();
    int id = 0;
    if (*p && *p != '\'') {
        id = McpRecordType(&p);
        if (!id) error("TYPE not found");
        checkend(p);
    }
    if (!active_records.count) MMPrintString("No structure types defined\r\n");
    for (int n = 1; n <= active_records.count; n++) {
        if (id && n != id) continue;
        const struct record_type *type = active_records.types[n - 1];
        MMPrintString("TYPE ");
        MMPrintString((char *)type->name);
        MMPrintString("\r\n");
        for (int i = 0; i < type->count; i++) {
            const struct record_member *member = &type->members[i];
            MMPrintString("  ");
            MMPrintString((char *)member->name);
            for (int d = 0; d < member->dimensions; d++) {
                MMputchar(d ? ',' : '(');
                print_unsigned(member->upper[d]);
            }
            if (member->dimensions) MMputchar(')');
            MMPrintString(" AS ");
            if (member->type == T_RECORD) {
                MMPrintString(active_records.types[member->record - 1]->name);
            } else if (member->type == T_STR) {
                MMPrintString("STRING LENGTH ");
                print_unsigned(member->capacity);
            } else {
                MMPrintString(member->type == T_INT ? "INTEGER" : "FLOAT");
            }
            MMPrintString("  ' offset=");
            print_unsigned(member->offset);
            MMPrintString("\r\n");
        }
        MMPrintString("END TYPE  ' size=");
        print_unsigned(type->size);
        MMPrintString(" bytes\r\n");
    }
}

static const struct record_member *find_member(int id, char **path)
{
    char name[MAXVARLEN + 1];
    if (read_name(path, name)) {
        const struct record_type *type = active_records.types[id - 1];
        for (int i = 0; i < type->count; i++)
            if (!strcmp(type->members[i].name, name)) return &type->members[i];
    }
    error("Unknown structure member");
    return NULL;
}

static size_t member_index(char **path, const struct record_member *member)
{
    size_t index = 0, stride = 1;
    if (!member->dimensions) {
        if (**path == '(') error("Member is not an array");
        return 0;
    }
    if (**path != '(') error("Member array requires an index");
    char *end = getclosebracket(*path) + 1;
    getargs(path, MAXDIM * 2 + 1, "(,");
    *path = end;
    if (argc != 2 * member->dimensions - 1) error("Array dimensions");
    for (int d = 0; d < member->dimensions; d++) {
        MMINT subscript = getinteger(argv[2 * d]);
        if (subscript < OptionBase || subscript > member->upper[d]) error("Index out of bounds");
        index += (subscript - OptionBase) * stride;
        stride *= member->upper[d] + 1 - OptionBase;
    }
    return index;
}

void *McpRecordMember(void *record, int id, char *path, int action)
{
    char *data = record;
    const struct record_member *member;
    do {
        path++;
        member = find_member(id, &path);
        if (*path == '$' || *path == '%' || *path == '!')
            error("Structure member types are set by TYPE");
        size_t index = member_index(&path, member);
        data += member->offset + index * member->stride;
        id = member->record;
        if (*path == '.' && !id) error("Member is not a structure");
    } while (*path == '.');
    if (id && !(action & V_RECORD_OK)) error("Expected a structure member");
    FoundType = member->type;
    FoundSize = member->capacity;
    FoundRecord = id;
    FoundArray = false;
    return data;
}

void McpInitRecords(char *p, void *records, int id, size_t count)
{
    if (*p++ != '(') error("Expected '(' for structure initialisation");
    const struct record_type *type = active_records.types[id - 1];
    size_t bytes = count * type->size;
    unsigned char *data = GetTempMemory(bytes);
    int first = true;
    for (size_t n = 0; n < count; n++) {
        for (int i = 0; i < type->count; i++) {
            const struct record_member *member = &type->members[i];
            if (member->record) error("Nested structure initialisers are not supported");
            size_t elements = 1;
            for (int d = 0; d < member->dimensions; d++) {
                if (member->upper[d] < OptionBase) error("Array dimensions");
                elements *= member->upper[d] + 1 - OptionBase;
            }
            unsigned char *value = data + n * type->size + member->offset;
            for (size_t e = 0; e < elements; e++, value += member->stride) {
                skipspace(p);
                if (!first && *p++ != ',') error("Not enough initialisation values");
                skipspace(p);
                if (*p == ')' || !*p) error("Not enough initialisation values");
                first = false;
                MMFLOAT number;
                MMINT integer;
                char *string;
                int value_type = member->type;
                p = evaluate(p, &number, &integer, &string, &value_type, true);
                if (member->type == T_INT)
                    *(MMINT *)value = value_type == T_INT ? integer : FloatToInteger(number);
                else if (member->type == T_NBR)
                    *(MMFLOAT *)value = value_type == T_INT ? (MMFLOAT)integer : number;
                else {
                    if ((unsigned char)*string > member->capacity) error("String too long");
                    Mstrcpy((char *)value, string);
                }
            }
        }
    }
    skipspace(p);
    if (*p++ != ')') error("Too many initialisation values");
    checkend(p);
    memcpy(records, data, bytes);
}

void McpAssignRecord(void *destination, int id, char *source)
{
    skipspace(source);
    char *end = skipvar(source, false);
    if (end == source) error("Expected a structure variable or function");
    checkend(end);
    char *arguments = source;
    while (isnamechar((unsigned char)*arguments)) arguments++;
    int routine = *arguments == '(' ? FindSubFun(source, true) : -1;
    void *data;
    if (routine >= 0) {
        checkend(getclosebracket(arguments) + 1);
        int type = T_RECORD;
        MMFLOAT number;
        MMINT integer;
        char *result;
        FoundRecord = id;
        DefinedSubFun(true, source, routine, &number, &integer, &result, &type);
        data = result;
    } else {
        data = findvar(source, V_NOFIND_ERR | V_RECORD_OK);
    }
    if (FoundRecord != id) error("Structure types must match");
    memmove(destination, data, McpRecordSize(id));
}
