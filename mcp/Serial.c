#include <strings.h>

#include "../Version.h"
#include "Serial.h"

enum {
    DATA_16550 = 0, IER_16550 = 1, IIR_16550 = 2, FCR_16550 = 2,
    LCR_16550 = 3, LSR_16550 = 5,
    DLAB_16550 = 0x80, FIFO_16550 = 0x01, FIFO_STATUS_16550 = 0xc0,
    RX_READY_16550 = 0x01, TX_READY_16550 = 0x20, TX_EMPTY_16550 = 0x40,
    FPGA_STATUS = 0, FPGA_CONTROL = 0, FPGA_DATA = 1, FPGA_ID = 6,
    FPGA_FAST = 0x01, FPGA_RX_EMPTY = 0x02, FPGA_TX_EMPTY = 0x04,
    RX_CAPACITY = 1024, POLL_LIMIT = 32, TX_TIMEOUT = 2 * MCP_TICKS_PER_SECOND
};

static struct serial_port {
    volatile uint8_t *registers;
    uint8_t rx[RX_CAPACITY];
    unsigned int head, count;
    uint8_t old_control, old_interrupts;
    uint16_t old_divisor;
    int added_fifo, after_cr, transmitted;
} ports[3];

static int generation;

void McpSerialInit(int board_generation)
{
    generation = board_generation;
}

struct serial_settings {
    long baud;
    int data, parity, stop;
};

static void read_settings(char *text, struct serial_settings *settings)
{
    while (*text) {
        while (isspace((unsigned char)*text)) text++;
        if (!*text) return;
        char *key = text;
        while (isalpha((unsigned char)*text)) text++;
        char *key_end = text;
        while (isspace((unsigned char)*text)) text++;
        if (*text != '=') error("Expected serial option=value");
        *key_end = 0;
        text++;
        while (isspace((unsigned char)*text)) text++;
        char *value = text;
        while (*text && !isspace((unsigned char)*text)) text++;
        if (*text) *text++ = 0;

        if (!strcasecmp(key, "baud")) {
            char *end;
            settings->baud = strtol(value, &end, 10);
            if (end == value || *end || settings->baud < 1 || settings->baud > 960000)
                error("Invalid serial baud rate");
        } else if (!strcasecmp(key, "data")) {
            if (*value < '5' || *value > '8' || value[1]) error("Expected 5 to 8 data bits");
            settings->data = *value - '0';
        } else if (!strcasecmp(key, "parity")) {
            const char *names = "NOEMS";
            const char *parity = *value ? strchr(names, toupper((unsigned char)*value)) : NULL;
            if (!parity || value[1]) error("Expected parity N, O, E, M or S");
            static const int bits[] = {0, 0x08, 0x18, 0x28, 0x38};
            settings->parity = bits[parity - names];
        } else if (!strcasecmp(key, "stop")) {
            if (!strcmp(value, "1")) settings->stop = 10;
            else if (!strcmp(value, "1.5")) settings->stop = 15;
            else if (!strcmp(value, "2")) settings->stop = 20;
            else error("Expected 1, 1.5 or 2 stop bits");
        } else {
            error("Unknown serial option $", key);
        }
    }
}

int McpSerialOpen(char *specification)
{
    if (strncasecmp(specification, "COM", 3) || !isdigit((unsigned char)specification[3]) ||
        specification[4] != ':')
        error("Expected COMn: serial specification");
    int number = specification[3] - '0';
    if (number == (generation == 1 ? 1 : 4)) error("Serial port used by MCP console");
    if (number < 1 || number > (generation == 1 ? 2 : 3)) error("Serial port unavailable on this board");
    struct serial_port *port = &ports[number - 1];
    if (port->registers) error("Serial port is already open");
    static const uintptr_t bases[] = {0xfec023f8u, 0xfec022f8u, 0xfec00b00u};
    volatile uint8_t *uart = (volatile uint8_t *)bases[number - 1];

    struct serial_settings settings = {number == 3 ? 115200 : 9600, 8, 0, 10};
    read_settings(specification + 5, &settings);
    if (number == 3) {
        if (settings.data != 8 || settings.parity || settings.stop != 10)
            error("COM3 requires 8N1");
        if (settings.baud != 115200 && settings.baud != 921600 && settings.baud != 960000)
            error("COM3 requires baud 115200 or fast mode");
        if (uart[FPGA_ID] != 0x55) error("COM3 UART unavailable");
        port->old_control = uart[FPGA_STATUS] & FPGA_FAST;
        uart[FPGA_CONTROL] = settings.baud == 115200 ? 0 : FPGA_FAST;
    } else {
        if (settings.baud < 300 || 115200 % settings.baud)
            error("Unsupported 16550 baud rate");
        if ((settings.stop == 15 && settings.data != 5) ||
            (settings.stop == 20 && settings.data == 5))
            error("Stop bits do not match data bits");
        if (uart[LSR_16550] == 0xff) error("Super I/O UART unavailable");
        int divisor = 115200 / settings.baud;
        port->old_control = uart[LCR_16550] & ~DLAB_16550;
        uart[LCR_16550] = port->old_control;
        port->old_interrupts = uart[IER_16550];
        uart[IER_16550] = 0;
        port->added_fifo = !(uart[IIR_16550] & FIFO_STATUS_16550);
        if (port->added_fifo) uart[FCR_16550] = FIFO_16550;
        uart[LCR_16550] = port->old_control | DLAB_16550;
        port->old_divisor = uart[DATA_16550] | (uart[IER_16550] << 8);
        uart[DATA_16550] = divisor;
        uart[IER_16550] = divisor >> 8;
        uart[LCR_16550] = (settings.data - 5) | settings.parity | (settings.stop == 10 ? 0 : 4);
    }
    port->head = port->count = 0;
    port->after_cr = port->transmitted = false;
    port->registers = uart;
    return number;
}

static void poll_port(struct serial_port *port, int fpga, unsigned int limit)
{
    volatile uint8_t *uart = port->registers;
    while (limit-- && port->count < RX_CAPACITY) {
        uint8_t byte;
        if (fpga) {
            if (uart[FPGA_STATUS] & FPGA_RX_EMPTY) break;
            /* Like MCP's COM4 driver, pop once and read the latched result. */
            (void)uart[FPGA_DATA];
            byte = *(volatile uint16_t *)uart >> 8;
        } else {
            if (!(uart[LSR_16550] & RX_READY_16550)) break;
            byte = uart[DATA_16550];
        }
        port->rx[(port->head + port->count) % RX_CAPACITY] = byte;
        port->count++;
    }
}

void McpSerialPoll(void)
{
    for (int i = 0; i < 3; i++) {
        if (ports[i].registers) poll_port(&ports[i], i == 2, POLL_LIMIT);
    }
}

int McpSerialAvailable(int number)
{
    struct serial_port *port = &ports[number - 1];
    poll_port(port, number == 3, RX_CAPACITY);
    return port->count;
}

static int receive_byte(int number)
{
    struct serial_port *port = &ports[number - 1];
    if (!port->count) poll_port(port, number == 3, POLL_LIMIT);
    if (!port->count) return -1;
    int byte = port->rx[port->head];
    port->head = (port->head + 1) % RX_CAPACITY;
    port->count--;
    return byte;
}

int McpSerialRead(int number)
{
    int byte = receive_byte(number);
    if (byte >= 0) ports[number - 1].after_cr = false;
    return byte;
}

int McpSerialReadLineByte(int number)
{
    struct serial_port *port = &ports[number - 1];
    for (;;) {
        CheckAbort();
        int byte = receive_byte(number);
        if (byte < 0) continue;
        int skip = byte == '\n' && port->after_cr;
        port->after_cr = byte == '\r';
        if (!skip) return byte;
    }
}

static int transmit_ready(const struct serial_port *port, int fpga, int drain)
{
    if (fpga) return port->registers[FPGA_STATUS] & FPGA_TX_EMPTY;
    return port->registers[LSR_16550] & (drain ? TX_EMPTY_16550 : TX_READY_16550);
}

void McpSerialWrite(int number, unsigned char byte)
{
    struct serial_port *port = &ports[number - 1];
    int fpga = number == 3;
    uint32_t start = McpClockTicks();
    while (!transmit_ready(port, fpga, false)) {
        CheckAbort();
        if (McpClockTicks() - start >= TX_TIMEOUT) error("Serial transmit timed out");
    }
    port->registers[fpga ? FPGA_DATA : DATA_16550] = byte;
    port->transmitted = true;
}

int McpSerialClose(int number)
{
    struct serial_port *port = &ports[number - 1];
    volatile uint8_t *uart = port->registers;
    int fpga = number == 3;
    uint32_t start = McpClockTicks();
    while (port->transmitted && !transmit_ready(port, fpga, true) &&
           McpClockTicks() - start < TX_TIMEOUT) McpSerialPoll();
    int drained = !port->transmitted || transmit_ready(port, fpga, true);
    if (fpga) {
        if (port->transmitted && drained) {
            /* The FPGA empty bit covers the FIFO, so allow the last byte to shift out. */
            start = McpClockTicks();
            while (McpClockTicks() - start < 2) McpSerialPoll();
        }
        uart[FPGA_CONTROL] = port->old_control;
    } else {
        uart[LCR_16550] = port->old_control | DLAB_16550;
        uart[DATA_16550] = port->old_divisor;
        uart[IER_16550] = port->old_divisor >> 8;
        uart[LCR_16550] = port->old_control;
        if (port->added_fifo) uart[FCR_16550] = 0;
        uart[IER_16550] = port->old_interrupts;
    }
    port->registers = NULL;
    return drained;
}
