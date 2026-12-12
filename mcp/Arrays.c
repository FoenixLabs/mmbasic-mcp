#include "../Version.h"

char *McpWholeArrayEnd(char *p)
{
    skipspace(p);
    if (!isnamestart((unsigned char)*p)) return NULL;
    while (isnamechar((unsigned char)*p) && *p != '.') p++;
    if (*p == '$' || *p == '%' || *p == '!') p++;
    skipspace(p);
    if (*p++ != '(') return NULL;
    skipspace(p);
    return *p == ')' ? p + 1 : NULL;
}

static struct s_vartbl *find_array(char *expression, int assignment)
{
    char *end = McpWholeArrayEnd(expression);
    if (!end) error("Expected an array with empty parentheses");
    if (assignment) {
        skipspace(end);
        if (*end != tokenEQUAL) error("Syntax");
    } else {
        checkend(end);
    }
    void *data = findvar(expression, V_NOFIND_ERR | V_EMPTY_OK | V_RECORD_OK);
    if (!data || !FoundArray || !ArrayHasDimension(vartbl[VarIndex].dims[0]))
        error("Expected an array");
    return &vartbl[VarIndex];
}

static int array_rank(const short *dims)
{
    int rank = 0;
    while (rank < MAXDIM && ArrayHasDimension(dims[rank])) rank++;
    return rank;
}

size_t McpArrayBytes(const short *dims, size_t stride)
{
    size_t size = stride;
    for (int i = 0; i < MAXDIM && ArrayHasDimension(dims[i]); i++) {
        int extent = ArrayExtent(dims[i]);
        if (extent < 1) error("Array dimensions");
        if (size > HEAP_SIZE / (size_t)extent) error("Not enough memory");
        size *= extent;
    }
    return size;
}

static size_t element_size(const struct s_vartbl *array)
{
    if (array->type & T_RECORD) return McpRecordSize(array->record_type);
    if (array->type & T_STR) return array->size + 1u;
    if (array->type & T_INT) return sizeof(MMINT);
    return sizeof(MMFLOAT);
}

void *McpWholeArray(char *expression, int allowed_types, int writable, int *elements)
{
    const struct s_vartbl *array = find_array(expression, false);
    if (array->dims[1] || !(array->type & allowed_types)) error("Expected a one-dimensional array of the required type");
    if (writable && (array->type & T_CONST)) error("Cannot change a constant");
    *elements = ArrayExtent(array->dims[0]);
    return array->val.s;
}

void McpAssignArray(char *destination, char *source)
{
    const struct s_vartbl *dest = find_array(destination, true);
    if (dest->type & T_CONST) error("Cannot change a constant");
    const struct s_vartbl *src = find_array(source, false);
    int type = dest->type & (T_INT | T_NBR | T_STR | T_RECORD);
    if (type != (src->type & (T_INT | T_NBR | T_STR | T_RECORD))) error("Incompatible array element types");
    if ((type & T_STR) && dest->size != src->size) error("Array string lengths must match");
    if ((type & T_RECORD) && dest->record_type != src->record_type) error("Structure types must match");

    size_t stride = element_size(dest);
    size_t bytes = McpArrayBytes(dest->dims, stride);
    if (bytes != McpArrayBytes(src->dims, stride)) error("Array size mismatch");
    memmove(dest->val.s, src->val.s, bytes);
}

void fun_bound(void)
{
    getargs(&ep, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");
    int which = argc == 3 ? getint(argv[2], 0, MAXDIM) : 1;
    const struct s_vartbl *array = find_array(argv[0], false);
    if (which && !ArrayHasDimension(array->dims[which - 1])) error("Array dimensions");
    iret = which ? ArrayBound(array->dims[which - 1]) : OptionBase;
    targ = T_INT;
}

void McpCheckArrayStorage(int index)
{
    const struct s_vartbl *variable = &vartbl[index];
    if (variable->type & T_PTR) error("Array is a reference");
    if (McpArrayUsedByCaller(index)) error("Array is in use by a calling statement");
    size_t bytes = McpArrayBytes(variable->dims, element_size(variable));
    uintptr_t base = (uintptr_t)variable->val.s;
    for (int i = 0; i < varcnt; i++)
        if ((vartbl[i].type & T_PTR) && (uintptr_t)vartbl[i].val.s - base < bytes)
            error("Array or structure is in use by a reference");
    for (int i = 0; i < forindex; i++)
        if ((uintptr_t)forstack[i].var - base < bytes)
            error("Array or structure is in use by FOR");
}

struct array_resize {
    struct s_vartbl *array;
    short bounds[MAXDIM];
    size_t old_bytes, new_bytes;
    void *replacement;
};

static void resize_bounds(char *expression, short *bounds)
{
    char *open = strchr(expression, '(');
    if (!open) error("Expected array bounds");
    checkend(getclosebracket(open) + 1);
    char *p = open;
    getargs(&p, MAXDIM * 2 - 1, "(,");
    if (!(argc & 1)) error("Array dimensions");
    for (int i = 0; i < argc; i += 2) {
        int bound = getint(argv[i], OptionBase, 32767);
        bounds[i / 2] = ArrayStoreBound(bound);
    }
    // Reuse the name and suffix for lookup without evaluating subscripts again.
    open[1] = ')';
    open[2] = 0;
}

void cmd_redim(void)
{
    char *p = checkstring(cmdline, "PRESERVE");
    int preserve = p != NULL;
    if (!p) p = cmdline;
    getargs(&p, MAX_ARG_COUNT * 2 - 1, ",");
    if (!(argc & 1)) error("Syntax");
    int count = (argc + 1) / 2;
    struct array_resize changes[MAX_ARG_COUNT] = {0};
    // Evaluate every bound while the old arrays are available. A bound may call BASIC.
    for (int i = 0; i < count; i++) resize_bounds(argv[2 * i], changes[i].bounds);

    for (int i = 0; i < count; i++) {
        struct array_resize *change = &changes[i];
        struct s_vartbl *array = find_array(argv[2 * i], false);
        if (array->type & T_CONST) error("Cannot change a constant");
        McpCheckArrayStorage(VarIndex);
        change->array = array;
        for (int j = 0; j < i; j++)
            if (changes[j].array == array) error("Duplicate array in REDIM");
        if (preserve) {
            int rank = array_rank(array->dims);
            if (rank != array_rank(change->bounds) ||
                memcmp(array->dims, change->bounds, (rank - 1) * sizeof(*array->dims)))
                error("REDIM PRESERVE can change only the last bound");
        }
        size_t stride = element_size(array);
        change->old_bytes = McpArrayBytes(array->dims, stride);
        change->new_bytes = McpArrayBytes(change->bounds, stride);
    }

    // Validate and allocate all replacements before moving any array.
    for (int i = 0; i < count; i++) {
        struct array_resize *change = &changes[i];
        if (change->new_bytes == change->old_bytes) continue;
        change->replacement = McpTryGetMemory(change->new_bytes);
        if (!change->replacement) {
            for (int j = 0; j < i; j++)
                if (changes[j].replacement) FreeMemory(changes[j].replacement);
            error("Not enough memory");
        }
    }
    for (int i = 0; i < count; i++) {
        const struct array_resize *change = &changes[i];
        struct s_vartbl *array = change->array;
        if (change->replacement) {
            size_t keep = change->new_bytes < change->old_bytes ? change->new_bytes : change->old_bytes;
            if (preserve) memcpy(change->replacement, array->val.s, keep);
            FreeMemory(array->val.s);
            array->val.s = change->replacement;
        } else if (!preserve) {
            memset(array->val.s, 0, change->new_bytes);
        }
        memcpy(array->dims, change->bounds, sizeof(array->dims));
    }
    McpInvalidateGlobals();
}

enum { DESCENDING = 1, IGNORE_CASE = 2, EMPTY_LAST = 4 };

struct sort_range {
    unsigned char *data;
    size_t stride;
    int type, flags;
};

static int compare(const struct sort_range *range, unsigned int a, unsigned int b)
{
    const unsigned char *left = range->data + a * range->stride;
    const unsigned char *right = range->data + b * range->stride;
    int result;

    if (range->type == T_INT) {
        MMINT x = *(const MMINT *)left, y = *(const MMINT *)right;
        result = (x > y) - (x < y);
    } else if (range->type == T_NBR) {
        MMFLOAT x = *(const MMFLOAT *)left, y = *(const MMFLOAT *)right;
        if (isnan(x) || isnan(y)) return !!isnan(x) - !!isnan(y);
        result = (x > y) - (x < y);
    } else {
        int x = *left++, y = *right++;
        if ((range->flags & EMPTY_LAST) && (!x || !y)) return (!x) - (!y);
        int common = x < y ? x : y;
        if (range->flags & IGNORE_CASE) {
            result = 0;
            for (int i = 0; i < common && !result; i++)
                result = toupper(left[i]) - toupper(right[i]);
        } else {
            result = memcmp(left, right, common);
        }
        if (!result) result = x - y;
    }
    // Only the sign is relevant (including for memcmp).
    return (range->flags & DESCENDING) ? (result < 0) - (result > 0) : result;
}

static uint16_t *sort_order(const struct sort_range *range, unsigned int count)
{
    // The interpreter limits BASIC upper bounds to 32767. Sort offsets rather
    // than elements, so scratch space stays small even for large string arrays.
    uint16_t *order = GetTempMemory(2 * count * sizeof(*order));
    uint16_t *merged = order + count;
    for (unsigned int i = 0; i < count; i++) order[i] = i;
    for (unsigned int run = 1; run < count; run *= 2) {
        for (unsigned int start = 0; start < count; start += 2 * run) {
            unsigned int mid = start + run < count ? start + run : count;
            unsigned int end = mid + run < count ? mid + run : count;
            unsigned int left = start, right = mid;
            for (unsigned int dest = start; dest < end; dest++) {
                if (!(dest & 127u)) CheckAbort();
                if (right == end || (left < mid && compare(range, order[left], order[right]) <= 0))
                    merged[dest] = order[left++];
                else
                    merged[dest] = order[right++];
            }
        }
        uint16_t *swap = order;
        order = merged;
        merged = swap;
    }
    return order;
}

static void apply_order(const struct sort_range *range, uint16_t *order, unsigned int count)
{
    unsigned char saved[STRINGSIZE];
    for (unsigned int first = 0; first < count; first++) {
        if (order[first] == first) continue;
        memcpy(saved, range->data + first * range->stride, range->stride);
        unsigned int current = first;
        while (order[current] != first) {
            unsigned int next = order[current];
            memcpy(range->data + current * range->stride,
                   range->data + next * range->stride, range->stride);
            order[current] = current;
            current = next;
        }
        memcpy(range->data + current * range->stride, saved, range->stride);
        order[current] = current;
    }
}

void cmd_sort(void)
{
    getargs(&cmdline, 9, ",");
    if (!(argc & 1)) error("Syntax");
    int flags = argc >= 5 && *argv[4] ? getint(argv[4], 0, 7) : 0;
    int start = argc >= 7 && *argv[6] ? getint(argv[6], 0, 32767) : OptionBase;
    int count = argc == 9 ? getint(argv[8], 1, 32768) : 0;
    int elements;
    unsigned char *data = McpWholeArray(argv[0], T_INT | T_NBR | T_STR, true, &elements);
    int type = TypeMask(FoundType);
    size_t stride = type == T_STR ? FoundSize + 1u
                                 : type == T_INT ? sizeof(MMINT) : sizeof(MMFLOAT);
    int offset = start - OptionBase;
    if (offset < 0 || offset >= elements) error("SORT start outside array");
    if (!count) count = elements - offset;
    if (count > elements - offset) error("SORT range outside array");

    MMINT *indices = NULL;
    if (argc >= 3 && *argv[2]) {
        int index_elements;
        indices = McpWholeArray(argv[2], T_INT, true, &index_elements);
        if (index_elements != elements) error("SORT array sizes must match");
        if ((void *)indices == data) error("SORT arrays must be different");
    }

    const struct sort_range range = {data + offset * stride, stride, type, flags};
    if (count == 1 && !indices) return;
    uint16_t *order = sort_order(&range, count);
    // From here on, no operation can fail or interrupt the permutation.
    if (indices) {
        for (int i = 0; i < elements; i++) indices[i] = i + OptionBase;
        for (int i = 0; i < count; i++) indices[offset + i] = start + order[i];
    }
    apply_order(&range, order, count);
}
