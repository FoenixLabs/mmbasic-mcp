#include "../Version.h"

static uintptr_t address_argument(char *expression, size_t bytes, unsigned int alignment)
{
    uintptr_t address = (MMUINT)getinteger(expression);
    if (address > UINTPTR_MAX - (bytes - 1)) error("Invalid address");
    if (address % alignment) error("Unaligned address");
    return address;
}

static uintptr_t split_address(char *high_expression, char *low_expression)
{
    uint32_t high = getint(high_expression, 0, 0xffff);
    uint32_t low = getint(low_expression, 0, 0xffff);
    return (high << 16) | low;
}

static unsigned char *memory_variable(char *name)
{
    char *end = skipvar(name, false);
    checkend(end);
    return findvar(name, V_FIND | V_NOFIND_ERR);
}

static unsigned int variable_bytes(void)
{
    if (FoundType & T_STR) return FoundSize + 1u;
    if (FoundType & T_INT) return sizeof(MMINT);
    return sizeof(MMFLOAT);
}

static void poke_variable(char *name, char *offset, char *expression)
{
    unsigned char *data = memory_variable(name);
    if (FoundType & T_CONST) error("Cannot change a constant");

    unsigned int bytes = variable_bytes();
    int string = (FoundType & T_STR) != 0;
    int index = getint(offset, 0, bytes - 1);
    uint8_t value = (uint8_t)getinteger(expression);
    if (string && index == 0 && value >= bytes) error("String too long");
    data[index] = value;
}

static void program_write(uintptr_t address, size_t bytes)
{
    uintptr_t start = (uintptr_t)ProgMemory;
    if (address < start + PROG_FLASH_SIZE && address + (bytes - 1) >= start)
        McpClearFlowTargets();
}

void cmd_poke(void)
{
    getargs(&cmdline, 5, ",");
    if (argc != 3 && argc != 5) error("Syntax");

    char *address;
    if (argc == 5) {
        if ((address = checkstring(argv[0], "VAR"))) {
            poke_variable(address, argv[2], argv[4]);
        } else {
            uintptr_t target = split_address(argv[0], argv[2]);
            uint8_t value = (uint8_t)getinteger(argv[4]);
            *(volatile uint8_t *)target = value;
            program_write(target, sizeof(uint8_t));
        }
        return;
    }

    if ((address = checkstring(argv[0], "BYTE"))) {
        uintptr_t target = address_argument(address, 1, 1);
        *(volatile uint8_t *)target = (uint8_t)getinteger(argv[2]);
        program_write(target, sizeof(uint8_t));
    } else if ((address = checkstring(argv[0], "WORD"))) {
        uintptr_t target = address_argument(address, 4, 4);
        *(volatile uint32_t *)target = (uint32_t)getinteger(argv[2]);
        program_write(target, sizeof(uint32_t));
    } else if ((address = checkstring(argv[0], "INTEGER"))) {
        uintptr_t target = address_argument(address, sizeof(MMINT), _Alignof(MMINT));
        *(volatile MMINT *)target = getinteger(argv[2]);
        program_write(target, sizeof(MMINT));
    } else if ((address = checkstring(argv[0], "FLOAT"))) {
        uintptr_t target = address_argument(address, sizeof(MMFLOAT), _Alignof(MMFLOAT));
        *(volatile MMFLOAT *)target = getnumber(argv[2]);
        program_write(target, sizeof(MMFLOAT));
    } else {
        error("Syntax");
    }
}

void fun_peek(void)
{
    getargs(&ep, 3, ",");
    char *address;

    if (argc == 1) {
        if ((address = checkstring(argv[0], "BYTE"))) {
            iret = *(const volatile uint8_t *)address_argument(address, 1, 1);
        } else if ((address = checkstring(argv[0], "WORD"))) {
            iret = (MMINT)*(const volatile uint32_t *)address_argument(address, 4, 4);
        } else if ((address = checkstring(argv[0], "INTEGER"))) {
            iret = *(const volatile MMINT *)address_argument(address, sizeof(MMINT), _Alignof(MMINT));
        } else if ((address = checkstring(argv[0], "FLOAT"))) {
            fret = *(const volatile MMFLOAT *)address_argument(address, sizeof(MMFLOAT), _Alignof(MMFLOAT));
            targ = T_NBR;
            return;
        } else if ((address = checkstring(argv[0], "VARADDR"))) {
            iret = (MMINT)(uintptr_t)memory_variable(address);
        } else {
            error("Syntax");
        }
    } else if (argc == 3) {
        if ((address = checkstring(argv[0], "VAR"))) {
            const unsigned char *data = memory_variable(address);
            int offset = getint(argv[2], 0, variable_bytes() - 1);
            iret = data[offset];
        } else if ((address = checkstring(argv[0], "PROGMEM"))) {
            checkend(address);
            iret = ProgMemory[getint(argv[2], 0, PROG_FLASH_SIZE - 1)];
        } else {
            iret = *(const volatile uint8_t *)split_address(argv[0], argv[2]);
        }
    } else {
        error("Syntax");
    }
    targ = T_INT;
}
