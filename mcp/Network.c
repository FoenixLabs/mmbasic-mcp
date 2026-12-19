#include <ctype.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../Version.h"
#include "Network.h"

extern uint32_t McpNetTrap(uint32_t fn, uint32_t d1, uint32_t d2,
                           uint32_t d3, uint32_t d4, uint32_t d5);

enum {
    MCP_NET_INIT     = 0x80,
    MCP_NET_SHUTDOWN = 0x81,
    MCP_NET_POLL     = 0x82,
    MCP_NET_SOCKET   = 0x83,
    MCP_NET_BIND     = 0x84,
    MCP_NET_CLOSE    = 0x85,
    MCP_NET_RECVFROM = 0x86,
    MCP_NET_SENDTO   = 0x87,
    MCP_NET_LISTEN   = 0x88,
    MCP_NET_ACCEPT   = 0x89,
    MCP_NET_CONNECT  = 0x8A,
    MCP_NET_RECV     = 0x8B,
    MCP_NET_SEND     = 0x8C,
    MCP_NET_RESOLVE  = 0x8D,
    MCP_NET_INFO     = 0x8E,
    MCP_NET_PRINT    = 0x8F,

    FELINC_AF_INET     = 2,
    FELINC_SOCK_STREAM = 0,
    FELINC_SOCK_DGRAM  = 1,
    FELINC_PROTO_TCP   = 6,
    FELINC_PROTO_UDP   = 17,

    FELINC_RECV_EOF      = -2,
    FELINC_UDP_MAX       = 1472,
    FELINC_TCP_BUFSZ     = 4096,
    FELINC_UDP_BUFSZ     = 4096,

    NET_TCP_RX_CAP       = 2048,
    NET_UDP_QUEUE_CAP    = 8,
    NET_TX_STAGE_CAP     = 1472,
    NET_DEFAULT_TIMEOUT  = 10000,
    NET_DHCP_TIMEOUT     = 10000,
    NET_WRITE_TIMEOUT    = 5000,
    NET_DNS_TIMEOUT      = 5000
};

typedef struct {
    uint16_t family;
    uint16_t port;
    uint32_t addr;
    uint8_t  zero[8];
} felinc_sockaddr_t;

typedef enum {
    NET_KIND_NONE = 0,
    NET_KIND_TCP_CLIENT,
    NET_KIND_TCP_LISTEN,
    NET_KIND_UDP
} net_kind_t;

typedef enum {
    NET_STATE_IDLE = 0,
    NET_STATE_WAIT_IP,
    NET_STATE_RESOLVING,
    NET_STATE_CONNECTING,
    NET_STATE_ESTABLISHED,
    NET_STATE_FAILED
} net_state_t;

typedef struct {
    uint32_t src_ip;
    uint16_t src_port;
    uint16_t len;
    uint8_t  data[FELINC_UDP_MAX];
} net_udp_dgram_t;

typedef struct {
    net_kind_t kind;
    net_state_t state;
    int fd;
    int pending_fd;
    felinc_sockaddr_t pending_peer;

    uint32_t local_ip;
    uint16_t local_port;
    uint32_t remote_ip;
    uint16_t remote_port;

    /* UDP addressing and filtering */
    uint32_t target_ip;
    uint16_t target_port;
    uint32_t filter_ip;
    uint16_t filter_port;
    uint32_t last_peer_ip;
    uint16_t last_peer_port;
    bool has_target;
    bool filter_peer;
    bool has_last_peer;
    bool allow_broadcast;

    /* Non-blocking connect / DNS tracking */
    char host[128];
    bool has_timeout;
    uint32_t connect_start;
    uint32_t connect_timeout_ticks;
    bool connect_event_pending;

    /* TCP stream receive ring buffer */
    uint8_t *rx_buf;
    unsigned int rx_head;
    unsigned int rx_count;
    bool remote_eof;

    /* UDP datagram receive queue */
    net_udp_dgram_t *udp_q;
    unsigned int udp_q_head;
    unsigned int udp_q_count;

    /* Event interrupt handler */
    char *on_socket_handler;
    bool opened_in_program;
} net_channel_t;

static net_channel_t channels[MAXOPENFILES];
static int open_socket_count;
static int handler_count;
static int active_socket_fnbr;
static int last_serviced_fnbr;
static int connecting_fd = -1;
static uint8_t *connecting_rx;
static uint16_t next_ephemeral_port = 49152;

/* Staging buffer for atomic UDP datagrams and batched TCP PRINT # output */
static int print_stage_fnbr;
static uint8_t print_stage_buf[NET_TX_STAGE_CAP];
static size_t print_stage_len;

/* Defer level-triggered re-entry until the main program steps forward */
static char *socket_unwind_resume;
static uint32_t socket_unwind_tick;

/* ---------------------------------------------------------------------------
 * Low-level FELINC syscall wrappers
 * ------------------------------------------------------------------------- */

static int32_t felinc_init(void)
{
    return (int32_t)McpNetTrap(MCP_NET_INIT, 0, 0, 0, 0, 0);
}

static void felinc_poll(void)
{
    McpNetTrap(MCP_NET_POLL, 0, 0, 0, 0, 0);
}

static int32_t felinc_socket(uint32_t type, uint32_t proto, uint32_t bufsize)
{
    return (int32_t)McpNetTrap(MCP_NET_SOCKET, FELINC_AF_INET, type, proto, bufsize, 0);
}

static int32_t felinc_bind(int fd, uint32_t ip, uint16_t port)
{
    return (int32_t)McpNetTrap(MCP_NET_BIND, (uint32_t)fd, ip, (uint32_t)port, 0, 0);
}

static int32_t felinc_close(int fd)
{
    return (int32_t)McpNetTrap(MCP_NET_CLOSE, (uint32_t)fd, 0, 0, 0, 0);
}

static int32_t felinc_recvfrom(int fd, void *buf, uint32_t len, felinc_sockaddr_t *src)
{
    return (int32_t)McpNetTrap(MCP_NET_RECVFROM, (uint32_t)fd,
                               (uintptr_t)buf, len, 0, (uintptr_t)src);
}

static int32_t felinc_sendto(int fd, const void *buf, uint32_t len, const felinc_sockaddr_t *dst)
{
    return (int32_t)McpNetTrap(MCP_NET_SENDTO, (uint32_t)fd,
                               (uintptr_t)buf, len, 0, (uintptr_t)dst);
}

static int32_t felinc_listen(int fd, uint32_t backlog)
{
    return (int32_t)McpNetTrap(MCP_NET_LISTEN, (uint32_t)fd, backlog, 0, 0, 0);
}

static int32_t felinc_accept(int fd, felinc_sockaddr_t *peer)
{
    return (int32_t)McpNetTrap(MCP_NET_ACCEPT, (uint32_t)fd, (uintptr_t)peer, 0, 0, 0);
}

static int32_t felinc_connect(int fd, const felinc_sockaddr_t *remote)
{
    return (int32_t)McpNetTrap(MCP_NET_CONNECT, (uint32_t)fd, (uintptr_t)remote, 0, 0, 0);
}

static int32_t felinc_recv(int fd, void *buf, uint32_t len)
{
    return (int32_t)McpNetTrap(MCP_NET_RECV, (uint32_t)fd, (uintptr_t)buf, len, 0, 0);
}

static int32_t felinc_send(int fd, const void *buf, uint32_t len)
{
    return (int32_t)McpNetTrap(MCP_NET_SEND, (uint32_t)fd, (uintptr_t)buf, len, 0, 0);
}

static int32_t felinc_resolve(const char *host, uint32_t *ip_out)
{
    return (int32_t)McpNetTrap(MCP_NET_RESOLVE, (uintptr_t)host, (uintptr_t)ip_out, 0, 0, 0);
}

static uint32_t felinc_get_ip(void)
{
    return McpNetTrap(MCP_NET_INFO, 0, 0, 0, 0, 0);
}

/* ---------------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------------- */

static uint32_t ms_to_ticks(uint32_t ms)
{
    if (ms == 0) return 0;
    uint32_t ticks = (uint32_t)(((uint64_t)ms * MCP_TICKS_PER_SECOND + 999u) / 1000u);
    return ticks ? ticks : 1u;
}

static net_channel_t *get_channel(int fnbr)
{
    if (fnbr < 1 || fnbr > MAXOPENFILES) error("Invalid file number");
    net_channel_t *ch = &channels[fnbr - 1];
    if (ch->kind == NET_KIND_NONE) error("File number is not open");
    return ch;
}

static bool is_broadcast_ip(uint32_t ip)
{
    return ip == 0xFFFFFFFFu || (ip & 0xFFu) == 0xFFu;
}

static void format_ip_port(uint32_t ip, uint16_t port, char *out, size_t out_size)
{
    snprintf(out, out_size, "%u.%u.%u.%u:%u",
             (unsigned)((ip >> 24) & 0xFFu),
             (unsigned)((ip >> 16) & 0xFFu),
             (unsigned)((ip >> 8) & 0xFFu),
             (unsigned)(ip & 0xFFu),
             (unsigned)port);
}

static bool parse_ipv4(const char *s, uint32_t *out)
{
    if (!s || !*s) return false;
    uint32_t acc = 0;
    const char *p = s;
    for (int part = 0; part < 4; part++) {
        if (!isdigit((unsigned char)*p)) return false;
        unsigned val = 0;
        int digits = 0;
        while (isdigit((unsigned char)*p)) {
            val = val * 10u + (unsigned)(*p++ - '0');
            if (++digits > 3 || val > 255u) return false;
        }
        acc = (acc << 8) | val;
        if (part < 3) {
            if (*p != '.') return false;
            p++;
        }
    }
    if (*p != '\0') return false;
    *out = acc;
    return true;
}

static uint16_t parse_port(const char *s)
{
    if (!s || !*s) error("Invalid port number");
    unsigned long val = 0;
    const char *p = s;
    while (*p) {
        if (!isdigit((unsigned char)*p)) error("Invalid port number");
        val = val * 10ul + (unsigned long)(*p++ - '0');
        if (val > 65535ul) error("Invalid port number");
    }
    if (val < 1ul || val > 65535ul) error("Invalid port number");
    return (uint16_t)val;
}

static void parse_host_port(const char *addr_part, char *host_out, size_t host_cap, uint16_t *port_out)
{
    while (isspace((unsigned char)*addr_part)) addr_part++;
    size_t len = strlen(addr_part);
    while (len > 0 && isspace((unsigned char)addr_part[len - 1])) len--;
    if (len == 0) error("Invalid network specification");

    if (addr_part[0] == '[') {
        const char *close = memchr(addr_part + 1, ']', len - 1);
        if (!close) error("Invalid network specification");
        size_t hlen = (size_t)(close - (addr_part + 1));
        if (memchr(addr_part + 1, ':', hlen)) error("IPv6 is not supported");
        if (hlen >= host_cap) error("Host name is too long");
        memcpy(host_out, addr_part + 1, hlen);
        host_out[hlen] = '\0';
        const char *rest = close + 1;
        size_t rest_len = (size_t)((addr_part + len) - rest);
        if (rest_len < 2 || rest[0] != ':') error("Invalid network specification");
        char port_buf[16];
        if (rest_len - 1 >= sizeof(port_buf)) error("Invalid port number");
        memcpy(port_buf, rest + 1, rest_len - 1);
        port_buf[rest_len - 1] = '\0';
        *port_out = parse_port(port_buf);
        return;
    }

    const char *last_colon = NULL;
    int colon_count = 0;
    for (size_t i = 0; i < len; i++) {
        if (addr_part[i] == ':') {
            last_colon = addr_part + i;
            colon_count++;
        }
    }
    if (colon_count == 0) error("Invalid network specification");
    if (colon_count > 1) error("IPv6 is not supported");

    size_t hlen = (size_t)(last_colon - addr_part);
    while (hlen > 0 && isspace((unsigned char)addr_part[hlen - 1])) hlen--;
    if (hlen >= host_cap) error("Host name is too long");
    memcpy(host_out, addr_part, hlen);
    host_out[hlen] = '\0';

    const char *pstart = last_colon + 1;
    size_t plen = (size_t)((addr_part + len) - pstart);
    char port_buf[16];
    if (plen == 0 || plen >= sizeof(port_buf)) error("Invalid port number");
    memcpy(port_buf, pstart, plen);
    port_buf[plen] = '\0';
    *port_out = parse_port(port_buf);
}

static void ensure_network_init(void)
{
    if (McpGeneration != 1) error("Network unavailable");
    if (felinc_init() != 1) error("Network unavailable");
}

static bool wait_for_local_ip(uint32_t start_tick, uint32_t timeout_ticks)
{
    if (felinc_get_ip() != 0) return true;
    while (felinc_get_ip() == 0) {
        CheckAbort();
        felinc_poll();
        if ((uint32_t)(McpClockTicks() - start_tick) >= timeout_ticks) return false;
    }
    return true;
}

static bool resolve_host_blocking(const char *host, uint32_t *ip_out,
                                  uint32_t start_tick, uint32_t timeout_ticks)
{
    if (parse_ipv4(host, ip_out)) return true;
    if (!wait_for_local_ip(start_tick, timeout_ticks)) return false;
    for (;;) {
        CheckAbort();
        int32_t r = felinc_resolve(host, ip_out);
        if (r == 0) return true;
        if (r < 0) return false;
        felinc_poll();
        if ((uint32_t)(McpClockTicks() - start_tick) >= timeout_ticks) return false;
    }
}

static bool port_in_use(net_kind_t kind, uint16_t port)
{
    for (int i = 0; i < MAXOPENFILES; i++) {
        if (channels[i].kind == kind && channels[i].local_port == port) return true;
    }
    return false;
}

static uint16_t alloc_ephemeral_udp_port(void)
{
    for (int tries = 0; tries < 16384; tries++) {
        uint16_t p = next_ephemeral_port++;
        if (next_ephemeral_port < 49152) next_ephemeral_port = 49152;
        if (!port_in_use(NET_KIND_UDP, p)) return p;
    }
    error("No free local UDP port");
    return 0;
}

/* ---------------------------------------------------------------------------
 * Per-channel polling
 * ------------------------------------------------------------------------- */

static void poll_tcp_client(net_channel_t *ch)
{
    if (ch->state == NET_STATE_WAIT_IP) {
        if (felinc_get_ip() != 0) {
            uint32_t ip = 0;
            if (parse_ipv4(ch->host, &ip)) {
                ch->remote_ip = ip;
                felinc_sockaddr_t remote = {0};
                remote.family = FELINC_AF_INET;
                remote.port = ch->remote_port;
                remote.addr = ch->remote_ip;
                int32_t st = felinc_connect(ch->fd, &remote);
                if (st == 0) {
                    ch->state = NET_STATE_ESTABLISHED;
                    ch->connect_event_pending = true;
                } else if (st == 1) {
                    ch->state = NET_STATE_CONNECTING;
                } else {
                    felinc_close(ch->fd);
                    ch->fd = -1;
                    ch->state = NET_STATE_FAILED;
                    ch->connect_event_pending = true;
                }
            } else {
                ch->state = NET_STATE_RESOLVING;
            }
        }
    }

    if (ch->state == NET_STATE_RESOLVING) {
        uint32_t ip = 0;
        int32_t r = felinc_resolve(ch->host, &ip);
        if (r == 0) {
            ch->remote_ip = ip;
            felinc_sockaddr_t remote = {0};
            remote.family = FELINC_AF_INET;
            remote.port = ch->remote_port;
            remote.addr = ch->remote_ip;
            int32_t st = felinc_connect(ch->fd, &remote);
            if (st == 0) {
                ch->state = NET_STATE_ESTABLISHED;
                ch->connect_event_pending = true;
            } else if (st == 1) {
                ch->state = NET_STATE_CONNECTING;
            } else {
                felinc_close(ch->fd);
                ch->fd = -1;
                ch->state = NET_STATE_FAILED;
                ch->connect_event_pending = true;
            }
        } else if (r < 0) {
            felinc_close(ch->fd);
            ch->fd = -1;
            ch->state = NET_STATE_FAILED;
            ch->connect_event_pending = true;
        }
    }

    if (ch->state == NET_STATE_CONNECTING) {
        felinc_sockaddr_t remote = {0};
        remote.family = FELINC_AF_INET;
        remote.port = ch->remote_port;
        remote.addr = ch->remote_ip;
        int32_t st = felinc_connect(ch->fd, &remote);
        if (st == 0) {
            ch->state = NET_STATE_ESTABLISHED;
            ch->connect_event_pending = true;
        } else if (st < 0) {
            felinc_close(ch->fd);
            ch->fd = -1;
            ch->state = NET_STATE_FAILED;
            ch->connect_event_pending = true;
        }
    }

    if (ch->state == NET_STATE_WAIT_IP || ch->state == NET_STATE_RESOLVING ||
        ch->state == NET_STATE_CONNECTING) {
        if (ch->has_timeout &&
            (uint32_t)(McpClockTicks() - ch->connect_start) >= ch->connect_timeout_ticks) {
            if (ch->fd >= 0) {
                felinc_close(ch->fd);
                ch->fd = -1;
            }
            ch->state = NET_STATE_FAILED;
            ch->connect_event_pending = true;
        }
        return;
    }

    if (ch->state != NET_STATE_ESTABLISHED || ch->fd < 0 || ch->remote_eof || !ch->rx_buf)
        return;

    while (ch->rx_count < NET_TCP_RX_CAP) {
        unsigned int tail = (ch->rx_head + ch->rx_count) % NET_TCP_RX_CAP;
        unsigned int free_total = NET_TCP_RX_CAP - ch->rx_count;
        unsigned int contig = NET_TCP_RX_CAP - tail;
        if (contig > free_total) contig = free_total;
        int32_t n = felinc_recv(ch->fd, ch->rx_buf + tail, contig);
        if (n > 0) {
            ch->rx_count += (unsigned int)n;
        } else if (n == 0) {
            break;
        } else {
            /* FELINC_RECV_EOF (-2) or error (-1): remote closed */
            ch->remote_eof = true;
            break;
        }
    }
}

static void poll_tcp_listener(net_channel_t *ch)
{
    if (ch->fd < 0 || ch->pending_fd >= 0) return;
    felinc_sockaddr_t peer = {0};
    int32_t cfd = felinc_accept(ch->fd, &peer);
    if (cfd >= 0) {
        ch->pending_fd = (int)cfd;
        ch->pending_peer = peer;
    }
}

static void poll_udp(net_channel_t *ch)
{
    if (ch->fd < 0 || !ch->udp_q) return;
    while (ch->udp_q_count < NET_UDP_QUEUE_CAP) {
        unsigned int tail = (ch->udp_q_head + ch->udp_q_count) % NET_UDP_QUEUE_CAP;
        net_udp_dgram_t *slot = &ch->udp_q[tail];
        felinc_sockaddr_t src = {0};
        int32_t n = felinc_recvfrom(ch->fd, slot->data, FELINC_UDP_MAX, &src);
        if (n <= 0) break;
        if (ch->filter_peer &&
            (src.addr != ch->filter_ip || src.port != ch->filter_port)) {
            continue;
        }
        slot->src_ip = src.addr;
        slot->src_port = src.port;
        slot->len = (uint16_t)n;
        ch->udp_q_count++;
    }
}

static void poll_channel(net_channel_t *ch)
{
    switch (ch->kind) {
        case NET_KIND_TCP_CLIENT: poll_tcp_client(ch); break;
        case NET_KIND_TCP_LISTEN: poll_tcp_listener(ch); break;
        case NET_KIND_UDP:        poll_udp(ch); break;
        default: break;
    }
}

void McpNetPoll(void)
{
    if (open_socket_count <= 0) return;
    felinc_poll();
    for (int i = 0; i < MAXOPENFILES; i++) {
        if (channels[i].kind != NET_KIND_NONE) poll_channel(&channels[i]);
    }
}

static void poll_one(net_channel_t *ch)
{
    felinc_poll();
    poll_channel(ch);
}

/* ---------------------------------------------------------------------------
 * Open & Close
 * ------------------------------------------------------------------------- */

static void free_channel_resources(net_channel_t *ch)
{
    if (ch->on_socket_handler) {
        ch->on_socket_handler = NULL;
        if (handler_count > 0) handler_count--;
    }
    if (ch->pending_fd >= 0) {
        felinc_close(ch->pending_fd);
        ch->pending_fd = -1;
    }
    if (ch->fd >= 0) {
        felinc_close(ch->fd);
        ch->fd = -1;
    }
    if (ch->rx_buf) {
        free(ch->rx_buf);
        ch->rx_buf = NULL;
    }
    if (ch->udp_q) {
        free(ch->udp_q);
        ch->udp_q = NULL;
    }
    if (ch->kind != NET_KIND_NONE) {
        ch->kind = NET_KIND_NONE;
        if (open_socket_count > 0) open_socket_count--;
    }
    memset(ch, 0, sizeof(*ch));
    ch->fd = -1;
    ch->pending_fd = -1;
}

static void open_tcp(int fnbr, const char *rest)
{
    char copy[STRINGSIZE];
    if (strlen(rest) >= sizeof(copy)) error("Network specification is too long");
    strcpy(copy, rest);

    char *comma = strchr(copy, ',');
    char *opts = NULL;
    if (comma) {
        *comma = '\0';
        opts = comma + 1;
    }

    char host[128];
    uint16_t port = 0;
    parse_host_port(copy, host, sizeof(host), &port);

    bool has_timeout = false;
    uint32_t timeout_ms = NET_DEFAULT_TIMEOUT;
    bool nonblock = false;

    while (opts && *opts) {
        char *next = strchr(opts, ',');
        if (next) *next++ = '\0';
        while (isspace((unsigned char)*opts)) opts++;
        size_t olen = strlen(opts);
        while (olen > 0 && isspace((unsigned char)opts[olen - 1])) opts[--olen] = '\0';
        if (olen == 0) {
            opts = next;
            continue;
        }
        if (!strcasecmp(opts, "NONBLOCK")) {
            nonblock = true;
        } else if (!strncasecmp(opts, "TIMEOUT=", 8)) {
            const char *v = opts + 8;
            if (!*v) error("Invalid TIMEOUT value");
            char *end = NULL;
            unsigned long val = strtoul(v, &end, 10);
            if (end == v || *end != '\0' || val < 1ul || val > 600000ul)
                error("Invalid TIMEOUT value");
            timeout_ms = (uint32_t)val;
            has_timeout = true;
        } else {
            error("Unknown TCP option $", opts);
        }
        opts = next;
    }

    uint32_t explicit_bind_ip = 0;
    bool is_listener = (host[0] == '\0' || !strcmp(host, "0.0.0.0") || !strcmp(host, "*"));
    if (is_listener && (nonblock || has_timeout))
        error("TIMEOUT and NONBLOCK are only valid for TCP client");

    ensure_network_init();

    if (!is_listener && !nonblock && !has_timeout && parse_ipv4(host, &explicit_bind_ip)) {
        uint32_t dhcp_start = McpClockTicks();
        if (wait_for_local_ip(dhcp_start, ms_to_ticks(NET_DHCP_TIMEOUT)) &&
            explicit_bind_ip == felinc_get_ip()) {
            is_listener = true;
        }
    }

    net_channel_t *ch = &channels[fnbr - 1];
    memset(ch, 0, sizeof(*ch));
    ch->fd = -1;
    ch->pending_fd = -1;

    if (is_listener) {
        uint32_t start = McpClockTicks();
        if (!wait_for_local_ip(start, ms_to_ticks(NET_DHCP_TIMEOUT)))
            error("Network not ready");
        if (port_in_use(NET_KIND_TCP_LISTEN, port))
            error("Address already in use");

        int32_t fd = felinc_socket(FELINC_SOCK_STREAM, FELINC_PROTO_TCP, FELINC_TCP_BUFSZ);
        if (fd < 0) error("Cannot create TCP socket");
        if (felinc_bind((int)fd, explicit_bind_ip, port) < 0) {
            felinc_close((int)fd);
            error("Cannot bind TCP port");
        }
        if (felinc_listen((int)fd, 4) < 0) {
            felinc_close((int)fd);
            error("Cannot listen on TCP port");
        }
        ch->kind = NET_KIND_TCP_LISTEN;
        ch->state = NET_STATE_ESTABLISHED;
        ch->fd = (int)fd;
        ch->pending_fd = -1;
        ch->local_ip = explicit_bind_ip;
        ch->local_port = port;
        ch->opened_in_program = CurrentLinePtr != NULL;
        open_socket_count++;
        return;
    }

    /* TCP Client */
    uint8_t *rx = malloc(NET_TCP_RX_CAP);
    if (!rx) error("Not enough memory");

    uint32_t start_tick = McpClockTicks();
    uint32_t timeout_ticks = ms_to_ticks(timeout_ms);

    if (nonblock) {
        int32_t fd = felinc_socket(FELINC_SOCK_STREAM, FELINC_PROTO_TCP, FELINC_TCP_BUFSZ);
        if (fd < 0) {
            free(rx);
            error("Cannot create TCP socket");
        }
        ch->kind = NET_KIND_TCP_CLIENT;
        ch->fd = (int)fd;
        ch->pending_fd = -1;
        ch->remote_port = port;
        ch->rx_buf = rx;
        ch->has_timeout = has_timeout;
        ch->connect_start = start_tick;
        ch->connect_timeout_ticks = has_timeout ? timeout_ticks : 0;
        ch->opened_in_program = CurrentLinePtr != NULL;
        strncpy(ch->host, host, sizeof(ch->host) - 1);
        ch->host[sizeof(ch->host) - 1] = '\0';
        open_socket_count++;

        uint32_t ip = 0;
        if (felinc_get_ip() == 0) {
            ch->state = NET_STATE_WAIT_IP;
        } else if (parse_ipv4(host, &ip)) {
            ch->remote_ip = ip;
            felinc_sockaddr_t remote = {0};
            remote.family = FELINC_AF_INET;
            remote.port = port;
            remote.addr = ip;
            int32_t st = felinc_connect(ch->fd, &remote);
            if (st == 0) {
                ch->state = NET_STATE_ESTABLISHED;
                ch->connect_event_pending = true;
            } else if (st == 1) {
                ch->state = NET_STATE_CONNECTING;
            } else {
                felinc_close(ch->fd);
                ch->fd = -1;
                ch->state = NET_STATE_FAILED;
                ch->connect_event_pending = true;
            }
        } else {
            ch->state = NET_STATE_RESOLVING;
            poll_tcp_client(ch);
        }
        return;
    }

    /* Blocking TCP client connect */
    uint32_t dhcp_start = McpClockTicks();
    if (!wait_for_local_ip(dhcp_start, ms_to_ticks(NET_DHCP_TIMEOUT))) {
        free(rx);
        error("Network not ready");
    }
    start_tick = McpClockTicks();

    connecting_rx = rx;
    uint32_t ip = 0;
    if (!resolve_host_blocking(host, &ip, start_tick, timeout_ticks)) {
        connecting_rx = NULL;
        free(rx);
        if ((uint32_t)(McpClockTicks() - start_tick) >= timeout_ticks)
            error("Connection timed out");
        error("Cannot resolve host $", host);
    }

    int32_t fd = felinc_socket(FELINC_SOCK_STREAM, FELINC_PROTO_TCP, FELINC_TCP_BUFSZ);
    if (fd < 0) {
        connecting_rx = NULL;
        free(rx);
        error("Cannot create TCP socket");
    }
    connecting_fd = (int)fd;

    felinc_sockaddr_t remote = {0};
    remote.family = FELINC_AF_INET;
    remote.port = port;
    remote.addr = ip;

    int32_t st = felinc_connect((int)fd, &remote);
    if (st < 0) {
        connecting_fd = -1;
        connecting_rx = NULL;
        felinc_close((int)fd);
        free(rx);
        error("Connection failed");
    }

    while (st != 0) {
        if ((uint32_t)(McpClockTicks() - start_tick) >= timeout_ticks) {
            connecting_fd = -1;
            connecting_rx = NULL;
            felinc_close((int)fd);
            free(rx);
            error("Connection timed out");
        }
        /* Poll before CheckAbort so Ctrl+C cleans up connecting_fd via McpNetCloseAll */
        CheckAbort();
        felinc_poll();
        st = felinc_connect((int)fd, &remote);
        if (st < 0) {
            connecting_fd = -1;
            connecting_rx = NULL;
            felinc_close((int)fd);
            free(rx);
            error("Connection failed");
        }
    }

    connecting_fd = -1;
    connecting_rx = NULL;
    ch->kind = NET_KIND_TCP_CLIENT;
    ch->state = NET_STATE_ESTABLISHED;
    ch->fd = (int)fd;
    ch->pending_fd = -1;
    ch->remote_ip = ip;
    ch->remote_port = port;
    ch->rx_buf = rx;
    ch->opened_in_program = CurrentLinePtr != NULL;
    open_socket_count++;
}

static void open_udp(int fnbr, const char *rest)
{
    char copy[STRINGSIZE];
    if (strlen(rest) >= sizeof(copy)) error("Network specification is too long");
    strcpy(copy, rest);

    char *comma = strchr(copy, ',');
    char *opts = NULL;
    if (comma) {
        *comma = '\0';
        opts = comma + 1;
    }

    char host[128];
    uint16_t port = 0;
    parse_host_port(copy, host, sizeof(host), &port);

    bool has_local = false;
    uint16_t local_port = 0;
    bool allow_broadcast = false;

    while (opts && *opts) {
        char *next = strchr(opts, ',');
        if (next) *next++ = '\0';
        while (isspace((unsigned char)*opts)) opts++;
        size_t olen = strlen(opts);
        while (olen > 0 && isspace((unsigned char)opts[olen - 1])) opts[--olen] = '\0';
        if (olen == 0) {
            opts = next;
            continue;
        }
        if (!strcasecmp(opts, "BROADCAST")) {
            allow_broadcast = true;
        } else if (!strncasecmp(opts, "LOCAL=", 6)) {
            local_port = parse_port(opts + 6);
            has_local = true;
        } else {
            error("Unknown UDP option $", opts);
        }
        opts = next;
    }

    ensure_network_init();
    uint32_t start = McpClockTicks();
    if (!wait_for_local_ip(start, ms_to_ticks(NET_DHCP_TIMEOUT)))
        error("Network not ready");

    bool connected = (host[0] != '\0');
    uint32_t target_ip = 0;
    uint16_t bind_port = 0;

    if (connected) {
        if (!resolve_host_blocking(host, &target_ip, start, ms_to_ticks(NET_DNS_TIMEOUT)))
            error("Cannot resolve host $", host);
        if (is_broadcast_ip(target_ip) && !allow_broadcast)
            error("Broadcast requires BROADCAST option");
        bind_port = has_local ? local_port : alloc_ephemeral_udp_port();
    } else {
        if (has_local && local_port != port)
            error("LOCAL port conflicts with bound UDP port");
        bind_port = port;
    }

    if (port_in_use(NET_KIND_UDP, bind_port))
        error("Address already in use");

    net_udp_dgram_t *queue = malloc(sizeof(net_udp_dgram_t) * NET_UDP_QUEUE_CAP);
    if (!queue) error("Not enough memory");

    int32_t fd = felinc_socket(FELINC_SOCK_DGRAM, FELINC_PROTO_UDP, FELINC_UDP_BUFSZ);
    if (fd < 0) {
        free(queue);
        error("Cannot create UDP socket");
    }
    if (felinc_bind((int)fd, 0, bind_port) < 0) {
        felinc_close((int)fd);
        free(queue);
        error("Cannot bind UDP port");
    }

    net_channel_t *ch = &channels[fnbr - 1];
    memset(ch, 0, sizeof(*ch));
    ch->kind = NET_KIND_UDP;
    ch->state = NET_STATE_ESTABLISHED;
    ch->fd = (int)fd;
    ch->pending_fd = -1;
    ch->local_ip = 0;
    ch->local_port = bind_port;
    ch->allow_broadcast = allow_broadcast;
    ch->udp_q = queue;
    ch->opened_in_program = CurrentLinePtr != NULL;
    if (connected) {
        ch->target_ip = target_ip;
        ch->target_port = port;
        ch->has_target = true;
        if (!is_broadcast_ip(target_ip)) {
            ch->filter_ip = target_ip;
            ch->filter_port = port;
            ch->filter_peer = true;
        }
    }
    open_socket_count++;
}

void McpNetOpen(int fnbr, const char *spec)
{
    if (fnbr < 1 || fnbr > MAXOPENFILES) error("Invalid file number");
    if (!strncasecmp(spec, "tcp:", 4)) {
        open_tcp(fnbr, spec + 4);
    } else if (!strncasecmp(spec, "udp:", 4)) {
        open_udp(fnbr, spec + 4);
    } else {
        error("Invalid network specification");
    }
}

bool McpNetClose(int fnbr)
{
    if (fnbr < 1 || fnbr > MAXOPENFILES) return true;
    if (print_stage_fnbr == fnbr) {
        print_stage_fnbr = 0;
        print_stage_len = 0;
    }
    net_channel_t *ch = &channels[fnbr - 1];
    if (ch->kind == NET_KIND_NONE) return true;
    free_channel_resources(ch);
    /* Give FELINC a turn so FIN/RST packets are sent immediately. */
    if (McpGeneration == 1) felinc_poll();
    return true;
}

void McpNetCloseAll(void)
{
    print_stage_fnbr = 0;
    print_stage_len = 0;
    active_socket_fnbr = 0;
    socket_unwind_resume = NULL;
    if (connecting_fd >= 0) {
        felinc_close(connecting_fd);
        connecting_fd = -1;
    }
    if (connecting_rx) {
        free(connecting_rx);
        connecting_rx = NULL;
    }
    bool had_any = open_socket_count > 0;
    for (int i = 0; i < MAXOPENFILES; i++) {
        if (channels[i].kind != NET_KIND_NONE) {
            free_channel_resources(&channels[i]);
            McpFileClearNetSlot(i + 1);
        }
    }
    open_socket_count = 0;
    handler_count = 0;
    if (had_any && McpGeneration == 1) felinc_poll();
}

void McpNetEndProgram(void)
{
    print_stage_fnbr = 0;
    print_stage_len = 0;
    active_socket_fnbr = 0;
    socket_unwind_resume = NULL;
    bool closed_any = false;
    for (int i = 0; i < MAXOPENFILES; i++) {
        if (channels[i].kind != NET_KIND_NONE) {
            if (channels[i].on_socket_handler) {
                channels[i].on_socket_handler = NULL;
                if (handler_count > 0) handler_count--;
            }
            if (channels[i].opened_in_program) {
                free_channel_resources(&channels[i]);
                McpFileClearNetSlot(i + 1);
                closed_any = true;
            }
        }
    }
    if (closed_any && McpGeneration == 1) felinc_poll();
}

/* ---------------------------------------------------------------------------
 * LOC(), EOF(), Read, Line Input, Write / Atomic PRINT #
 * ------------------------------------------------------------------------- */

int32_t McpNetLoc(int fnbr)
{
    net_channel_t *ch = get_channel(fnbr);
    poll_one(ch);
    switch (ch->kind) {
        case NET_KIND_TCP_LISTEN:
            return ch->pending_fd >= 0 ? 1 : 0;
        case NET_KIND_TCP_CLIENT:
            return (int32_t)ch->rx_count;
        case NET_KIND_UDP:
            return ch->udp_q_count > 0 ? (int32_t)ch->udp_q[ch->udp_q_head].len : 0;
        default:
            return 0;
    }
}

int McpNetEof(int fnbr)
{
    net_channel_t *ch = get_channel(fnbr);
    poll_one(ch);
    switch (ch->kind) {
        case NET_KIND_TCP_LISTEN:
            return 0;
        case NET_KIND_UDP:
            return 0;
        case NET_KIND_TCP_CLIENT:
            if (ch->state == NET_STATE_WAIT_IP ||
                ch->state == NET_STATE_RESOLVING ||
                ch->state == NET_STATE_CONNECTING)
                return 0;
            if (ch->state == NET_STATE_FAILED)
                return 1;
            if (ch->rx_count > 0)
                return 0;
            return ch->remote_eof ? 1 : 0;
        default:
            return 1;
    }
}

static int tcp_pop_byte(net_channel_t *ch)
{
    if (ch->rx_count == 0) return -1;
    int b = ch->rx_buf[ch->rx_head];
    ch->rx_head = (ch->rx_head + 1u) % NET_TCP_RX_CAP;
    ch->rx_count--;
    return b;
}

int McpNetReadByte(int fnbr)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind == NET_KIND_TCP_LISTEN) error("Invalid operation for TCP listener");
    poll_one(ch);
    if (ch->kind == NET_KIND_TCP_CLIENT) {
        return tcp_pop_byte(ch);
    }
    if (ch->kind == NET_KIND_UDP) {
        if (ch->udp_q_count == 0) return -1;
        net_udp_dgram_t *dg = &ch->udp_q[ch->udp_q_head];
        ch->udp_q_head = (ch->udp_q_head + 1u) % NET_UDP_QUEUE_CAP;
        ch->udp_q_count--;
        ch->last_peer_ip = dg->src_ip;
        ch->last_peer_port = dg->src_port;
        ch->has_last_peer = true;
        return dg->len > 0 ? (int)dg->data[0] : -1;
    }
    return -1;
}

void McpNetReadBytes(int fnbr, unsigned char *data, size_t size, int32_t *received)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind == NET_KIND_TCP_LISTEN) error("Invalid operation for TCP listener");
    *received = 0;
    poll_one(ch);

    if (ch->kind == NET_KIND_TCP_CLIENT) {
        size_t n = size < ch->rx_count ? size : ch->rx_count;
        for (size_t i = 0; i < n; i++) {
            data[i] = (unsigned char)tcp_pop_byte(ch);
        }
        *received = (int32_t)n;
        return;
    }

    if (ch->kind == NET_KIND_UDP) {
        if (ch->udp_q_count == 0) return;
        net_udp_dgram_t *dg = &ch->udp_q[ch->udp_q_head];
        ch->udp_q_head = (ch->udp_q_head + 1u) % NET_UDP_QUEUE_CAP;
        ch->udp_q_count--;
        ch->last_peer_ip = dg->src_ip;
        ch->last_peer_port = dg->src_port;
        ch->has_last_peer = true;
        size_t n = size < dg->len ? size : dg->len;
        if (n > 0) memcpy(data, dg->data, n);
        *received = (int32_t)n;
    }
}

void McpNetReadLine(int fnbr, char *line)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind == NET_KIND_TCP_LISTEN) error("Invalid operation for TCP listener");

    if (ch->kind == NET_KIND_UDP) {
        while (ch->udp_q_count == 0) {
            CheckAbort();
            poll_one(ch);
        }
        net_udp_dgram_t *dg = &ch->udp_q[ch->udp_q_head];
        ch->udp_q_head = (ch->udp_q_head + 1u) % NET_UDP_QUEUE_CAP;
        ch->udp_q_count--;
        ch->last_peer_ip = dg->src_ip;
        ch->last_peer_port = dg->src_port;
        ch->has_last_peer = true;

        size_t out_len = 0;
        for (size_t i = 0; i < dg->len; i++) {
            unsigned char c = dg->data[i];
            if (c == '\n') break;
            if (c == '\r') {
                if (i + 1 < dg->len && dg->data[i + 1] == '\n') break;
                continue;
            }
            if (out_len == MAXSTRLEN) error("Line is too long");
            line[out_len++] = (char)c;
        }
        line[out_len] = '\0';
        return;
    }

    /* TCP Stream: read until LF (stripping optional CR) or EOF */
    size_t out_len = 0;
    for (;;) {
        poll_one(ch);
        if (ch->rx_count > 0) {
            int c = tcp_pop_byte(ch);
            if (c == '\n') {
                if (out_len > 0 && line[out_len - 1] == '\r') out_len--;
                break;
            }
            if (out_len == MAXSTRLEN) error("Line is too long");
            line[out_len++] = (char)c;
            continue;
        }
        if (ch->state == NET_STATE_FAILED || ch->remote_eof) {
            if (out_len > 0 && line[out_len - 1] == '\r') out_len--;
            break;
        }
        CheckAbort();
    }
    line[out_len] = '\0';
}

static void tcp_send_all(net_channel_t *ch, const uint8_t *data, size_t len)
{
    /* Wait for non-blocking connect if still in progress */
    while (ch->state == NET_STATE_WAIT_IP ||
           ch->state == NET_STATE_RESOLVING ||
           ch->state == NET_STATE_CONNECTING) {
        CheckAbort();
        poll_one(ch);
    }
    if (ch->state != NET_STATE_ESTABLISHED || ch->fd < 0 || ch->remote_eof)
        error("Network write failed");

    size_t sent = 0;
    uint32_t stall_start = McpClockTicks();
    uint32_t stall_limit = ms_to_ticks(NET_WRITE_TIMEOUT);

    while (sent < len) {
        CheckAbort();
        int32_t n = felinc_send(ch->fd, data + sent, (uint32_t)(len - sent));
        if (n > 0) {
            sent += (size_t)n;
            stall_start = McpClockTicks();
            felinc_poll();
        } else if (n == 0) {
            poll_one(ch);
            if (ch->remote_eof || ch->state == NET_STATE_FAILED)
                error("Network write failed");
            if ((uint32_t)(McpClockTicks() - stall_start) >= stall_limit)
                error("Network write timed out");
        } else {
            ch->remote_eof = true;
            error("Network write failed");
        }
    }
}

static void udp_send_datagram(net_channel_t *ch, const uint8_t *data, size_t len)
{
    if (!ch->has_target) error("No UDP destination peer set");
    if (ch->fd < 0) error("Network write failed");
    if (len > FELINC_UDP_MAX) error("UDP datagram too large");
    if (is_broadcast_ip(ch->target_ip) && !ch->allow_broadcast)
        error("Broadcast requires BROADCAST option");

    felinc_sockaddr_t dst = {0};
    dst.family = FELINC_AF_INET;
    dst.port = ch->target_port;
    dst.addr = ch->target_ip;

    uint32_t start = McpClockTicks();
    uint32_t limit = ms_to_ticks(500);
    for (;;) {
        int32_t r = felinc_sendto(ch->fd, data, (uint32_t)len, &dst);
        if (r >= 0) {
            felinc_poll();
            return;
        }
        CheckAbort();
        felinc_poll();
        if ((uint32_t)(McpClockTicks() - start) >= limit)
            error("Network write failed");
    }
}

void McpNetPrintBegin(int fnbr)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind == NET_KIND_TCP_LISTEN) error("Invalid operation for TCP listener");
    if (ch->kind == NET_KIND_UDP && !ch->has_target) error("No UDP destination peer set");
    print_stage_fnbr = fnbr;
    print_stage_len = 0;
}

void McpNetWriteByte(int fnbr, unsigned char byte)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind == NET_KIND_TCP_LISTEN) error("Invalid operation for TCP listener");

    if (print_stage_fnbr == fnbr) {
        if (ch->kind == NET_KIND_UDP) {
            if (print_stage_len >= NET_TX_STAGE_CAP) {
                print_stage_fnbr = 0;
                print_stage_len = 0;
                error("UDP datagram too large");
            }
            print_stage_buf[print_stage_len++] = byte;
            return;
        }
        /* TCP stream: flush staged chunk when full */
        if (print_stage_len >= NET_TX_STAGE_CAP) {
            size_t n = print_stage_len;
            print_stage_len = 0;
            tcp_send_all(ch, print_stage_buf, n);
        }
        print_stage_buf[print_stage_len++] = byte;
        return;
    }

    /* Direct write outside cmd_print */
    if (ch->kind == NET_KIND_UDP) {
        udp_send_datagram(ch, &byte, 1);
    } else {
        tcp_send_all(ch, &byte, 1);
    }
}

void McpNetWriteBytes(int fnbr, const unsigned char *data, size_t size)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind == NET_KIND_TCP_LISTEN) error("Invalid operation for TCP listener");
    if (ch->kind == NET_KIND_UDP) {
        udp_send_datagram(ch, data, size);
    } else {
        tcp_send_all(ch, data, size);
    }
}

void McpNetPrintEnd(int fnbr)
{
    if (print_stage_fnbr != fnbr) return;
    size_t n = print_stage_len;
    print_stage_fnbr = 0;
    print_stage_len = 0;
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind == NET_KIND_UDP) {
        udp_send_datagram(ch, print_stage_buf, n);
    } else if (n > 0) {
        tcp_send_all(ch, print_stage_buf, n);
    }
}

void McpNetAbortPendingPrint(void)
{
    print_stage_fnbr = 0;
    print_stage_len = 0;
}

/* ---------------------------------------------------------------------------
 * ACCEPT() and PEER$()
 * ------------------------------------------------------------------------- */

int McpNetAccept(int fnbr)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind != NET_KIND_TCP_LISTEN) error("Channel is not a TCP listener");
    poll_one(ch);
    if (ch->pending_fd < 0) return 0;

    int client_fd = ch->pending_fd;
    felinc_sockaddr_t peer = ch->pending_peer;
    ch->pending_fd = -1;

    uint8_t *rx = malloc(NET_TCP_RX_CAP);
    if (!rx) {
        felinc_close(client_fd);
        felinc_poll();
        error("Not enough memory");
    }

    int new_fnbr = McpFileAllocNetSlot();
    if (new_fnbr < 0) {
        free(rx);
        felinc_close(client_fd);
        felinc_poll();
        return -1;
    }

    net_channel_t *client = &channels[new_fnbr - 1];
    memset(client, 0, sizeof(*client));
    client->kind = NET_KIND_TCP_CLIENT;
    client->state = NET_STATE_ESTABLISHED;
    client->fd = client_fd;
    client->pending_fd = -1;
    client->remote_ip = peer.addr;
    client->remote_port = peer.port;
    client->rx_buf = rx;
    client->opened_in_program = CurrentLinePtr != NULL;
    open_socket_count++;
    return new_fnbr;
}

void McpNetGetPeer(int fnbr, char *out, size_t out_size)
{
    net_channel_t *ch = get_channel(fnbr);
    switch (ch->kind) {
        case NET_KIND_TCP_CLIENT:
            format_ip_port(ch->remote_ip, ch->remote_port, out, out_size);
            break;
        case NET_KIND_TCP_LISTEN:
            format_ip_port(ch->local_ip, ch->local_port, out, out_size);
            break;
        case NET_KIND_UDP:
            if (ch->has_last_peer)
                format_ip_port(ch->last_peer_ip, ch->last_peer_port, out, out_size);
            else if (out_size > 0)
                out[0] = '\0';
            break;
        default:
            if (out_size > 0) out[0] = '\0';
            break;
    }
}

void McpNetSetPeer(int fnbr, const char *target)
{
    net_channel_t *ch = get_channel(fnbr);
    if (ch->kind != NET_KIND_UDP) error("PEER$ target requires a UDP channel");

    char host[128];
    uint16_t port = 0;
    parse_host_port(target, host, sizeof(host), &port);
    if (host[0] == '\0') error("Invalid target address");

    uint32_t ip = 0;
    uint32_t start = McpClockTicks();
    if (!resolve_host_blocking(host, &ip, start, ms_to_ticks(NET_DNS_TIMEOUT)))
        error("Cannot resolve host $", host);
    if (is_broadcast_ip(ip) && !ch->allow_broadcast)
        error("Broadcast requires BROADCAST option");

    ch->target_ip = ip;
    ch->target_port = port;
    ch->has_target = true;
    ch->filter_peer = false;
}

/* ---------------------------------------------------------------------------
 * ON SOCKET & MM.SOCKET%
 * ------------------------------------------------------------------------- */

void McpNetOnSocket(char *args)
{
    getargs(&args, 3, ",");
    if (argc != 3) error("Syntax");
    char *num = argv[0];
    if (*num == '#') num++;
    int fnbr = getint(num, 1, MAXOPENFILES);
    net_channel_t *ch = &channels[fnbr - 1];

    /* Check for disable form: ON SOCKET #fn, 0 */
    char *harg = argv[2];
    skipspace(harg);
    if (*harg == '0' && !isnamechar((unsigned char)harg[1])) {
        checkend(harg + 1);
        if (ch->on_socket_handler) {
            ch->on_socket_handler = NULL;
            if (handler_count > 0) handler_count--;
        }
        return;
    }

    if (ch->kind == NET_KIND_NONE) error("Channel is not an open socket");
    if (!CurrentLinePtr) error("ON SOCKET requires a running program");
    char *handler = McpInterruptHandler(harg);
    if (!ch->on_socket_handler) handler_count++;
    ch->on_socket_handler = handler;
}

static bool channel_is_ready(net_channel_t *ch)
{
    switch (ch->kind) {
        case NET_KIND_TCP_LISTEN:
            return ch->pending_fd >= 0;
        case NET_KIND_TCP_CLIENT:
            return ch->rx_count > 0 ||
                   ch->connect_event_pending ||
                   ch->remote_eof ||
                   ch->state == NET_STATE_FAILED;
        case NET_KIND_UDP:
            return ch->udp_q_count > 0;
        default:
            return false;
    }
}

char *McpNetTakeInterrupt(char *resume)
{
    if (handler_count <= 0 || open_socket_count <= 0) return NULL;
    if (socket_unwind_resume) {
        if (resume == socket_unwind_resume) {
            socket_unwind_resume = NULL;
            return NULL;
        }
        socket_unwind_resume = NULL;
    }

    McpNetPoll();

    for (int step = 0; step < MAXOPENFILES; step++) {
        int fnbr = ((last_serviced_fnbr + step) % MAXOPENFILES) + 1;
        net_channel_t *ch = &channels[fnbr - 1];
        if (ch->kind == NET_KIND_NONE || !ch->on_socket_handler) continue;
        if (!channel_is_ready(ch)) continue;
        ch->connect_event_pending = false;
        active_socket_fnbr = fnbr;
        last_serviced_fnbr = fnbr;
        return ch->on_socket_handler;
    }
    return NULL;
}

void McpNetUnwindInterrupt(void)
{
    if (active_socket_fnbr) {
        socket_unwind_resume = InterruptReturn;
        socket_unwind_tick = McpClockTicks();
        active_socket_fnbr = 0;
    }
}

void McpNetClearHandlers(void)
{
    for (int i = 0; i < MAXOPENFILES; i++) {
        channels[i].on_socket_handler = NULL;
    }
    handler_count = 0;
    active_socket_fnbr = 0;
    socket_unwind_resume = NULL;
}

int McpNetActiveSocket(void)
{
    return active_socket_fnbr;
}

/* ---------------------------------------------------------------------------
 * BASIC Commands & Functions
 * ------------------------------------------------------------------------- */

void fun_accept(void)
{
    int number = McpFileNumber(ep);
    if (number < 1) error("Invalid file number");
    iret = McpNetAccept(number);
    targ = T_INT;
}

void fun_peer(void)
{
    getargs(&ep, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");
    int number = McpFileNumber(argv[0]);
    if (number < 1) error("Invalid file number");
    if (argc == 3) {
        const char *target = getCstring(argv[2]);
        McpNetSetPeer(number, target);
    }
    char buf[64];
    McpNetGetPeer(number, buf, sizeof(buf));
    sret = GetTempStrMemory();
    strcpy(sret, buf);
    CtoM(sret);
    targ = T_STR;
}

void cmd_peer(void)
{
    char arguments[STRINGSIZE];
    arguments[0] = '(';
    size_t size = strlen(cmdline) + 1;
    if (size >= sizeof(arguments)) error("Line is too long");
    memcpy(arguments + 1, cmdline, size);
    char *close = getclosebracket(arguments);
    checkend(close + 1);
    *close = '\0';
    char *inner = arguments + 1;
    getargs(&inner, 3, ",");
    if (argc != 3) error("Syntax");
    int number = McpFileNumber(argv[0]);
    if (number < 1) error("Invalid file number");
    const char *target = getCstring(argv[2]);
    McpNetSetPeer(number, target);
}

void fun_socket(void)
{
    iret = McpNetActiveSocket();
    targ = T_INT;
}
