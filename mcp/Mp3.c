/* A2560Me VS1053b transport. The FPGA handles DREQ and SPI pacing. */
#include <sys/stat.h>
#include <unistd.h>

#include "../Version.h"
#include "Mp3.h"

enum {
    VS_CTRL = 0x00, VS_STATUS = 0x04, VS_SCI = 0x08, VS_ROOM = 0x0c, VS_DATA = 0x10,
    RUN = 1, FLUSH = 2, READY = 1, SCI_BUSY = 4, SCI_FULL = 8, LOW = 16, OVF = 32,
    SCI_MODE = 0, SCI_STATUS = 1, SCI_CLOCKF = 3, SCI_WRAM = 6, SCI_WRAMADDR = 7,
    SCI_HDAT0 = 8, SCI_HDAT1 = 9, SCI_VOL = 11, SOFT_RESET = 4, SM_CANCEL = 8,
    END_FILL_ADDRESS = 0x1e06, END_FILL_BYTES = 2052, CANCEL_BYTES = 2048,
    SCI_TICKS = 10, START_TICKS = 45, STALL_TICKS = 2 * MCP_TICKS_PER_SECOND,
    FINAL_PCM_TICKS = 6, CANCEL_TICKS = MCP_TICKS_PER_SECOND,
    FIFO_WORDS = 1024, BURST = 32, BLOCK = 2048
};

static struct {
    FILE *file;
    uint32_t saved_ctrl, progress, drained;
    unsigned first, used, padding, cancel_bytes, left, right;
    _Alignas(uint32_t) unsigned char data[BLOCK], fill[BURST];
    enum { FEED, PAD, CANCEL, DONE } phase;
    bool owned, running, pad_drained, cancelled;
} player;

static volatile uint32_t *reg(unsigned offset)
{
    return (volatile uint32_t *)(uintptr_t)(UINT32_C(0xfec22200) + offset);
}

/* Recognize a complete initial MPEG Layer III frame. Skip ID3v2 at the
   source, where artwork and other metadata consume no decoder bandwidth. */
static unsigned frame_size(const unsigned char *header)
{
    static const unsigned mpeg1[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
    static const unsigned mpeg2[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
    static const unsigned rates[] = {44100, 48000, 32000};
    unsigned version = (header[1] >> 3) & 3;
    unsigned rate_index = (header[2] >> 2) & 3;
    if (header[0] != 0xff || (header[1] & 0xe6) != 0xe2 || version == 1 || rate_index == 3)
        return 0;
    unsigned bitrate = (version == 3 ? mpeg1 : mpeg2)[header[2] >> 4];
    if (!bitrate) return 0;
    unsigned rate = rates[rate_index] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
    return (version == 3 ? 144000u : 72000u) * bitrate / rate + ((header[2] >> 1) & 1);
}

static bool locate_audio(FILE *file)
{
    struct stat info;
    if (fstat(fileno(file), &info) < 0) return false;
    long position = 0;
    unsigned char header[10];
    for (;;) {
        if (fread(header, 1, 4, file) != 4) return false;
        if (memcmp(header, "ID3", 3)) break;
        if (fread(header + 4, 1, 6, file) != 6 ||
            ((header[6] | header[7] | header[8] | header[9]) & 0x80))
            return false;
        unsigned size = ((unsigned)header[6] << 21) | ((unsigned)header[7] << 14) |
                        ((unsigned)header[8] << 7) | header[9];
        if (header[3] == 4 && (header[5] & 0x10)) size += 10;  /* ID3v2.4 footer. */
        size += sizeof(header);
        if (position > info.st_size || size > (unsigned long)(info.st_size - position))
            return false;
        position += size;
        if (fseek(file, position, SEEK_SET) != 0) return false;
    }
    unsigned size = frame_size(header);
    return size && info.st_size - position >= (long)size && fseek(file, position, SEEK_SET) == 0;
}

FILE *McpMp3Open(const char *path, const char **failure)
{
    uint32_t build = *(const volatile uint32_t *)(uintptr_t)UINT32_C(0xfec0003c);
    if (build < 70 || build == UINT32_MAX) {
        *failure = "MP3 requires FPGA build 70+";
        return NULL;
    }
    FILE *file = McpOpenTextFile(path);
    if (!file) {
        *failure = "Cannot open MP3 file";
        return NULL;
    }
    if (locate_audio(file)) return file;
    fclose(file);
    *failure = "Invalid or unsupported MP3 file";
    return NULL;
}

static bool wait_status(uint32_t mask, uint32_t value, unsigned ticks)
{
    uint32_t start = McpClockTicks();
    do {
        if ((*reg(VS_STATUS) & mask) == value) return true;
    } while (McpClockTicks() - start < ticks);
    return false;
}

static bool sci_write(unsigned address, uint16_t value)
{
    if (!wait_status(SCI_BUSY | SCI_FULL, 0, SCI_TICKS)) return false;
    *reg(VS_SCI) = (address << 16) | value;
    return wait_status(SCI_BUSY, 0, SCI_TICKS);
}

static bool sci_read(unsigned address, uint16_t *value)
{
    if (!wait_status(SCI_BUSY | SCI_FULL, 0, SCI_TICKS)) return false;
    *reg(VS_SCI) = UINT32_C(0x01000000) | (address << 16);
    if (!wait_status(SCI_BUSY, 0, SCI_TICKS)) return false;
    *value = *reg(VS_SCI);
    return true;
}

static unsigned attenuation(unsigned level)
{
    /* SCI_VOL is in half-dB steps. FE is the maximum attenuation
       without powering down the analogue output. */
    return level ? (unsigned)(-40.0f * log10f(level / 100.0f) + 0.5f) : 0xfe;
}

bool McpMp3Volume(unsigned left, unsigned right)
{
    player.left = left;
    player.right = right;
    if (!player.running) return true;
    return sci_write(SCI_VOL, (attenuation(left) << 8) | attenuation(right));
}

static void release_link(void)
{
    *reg(VS_CTRL) = player.saved_ctrl | FLUSH;
    *reg(VS_STATUS) = LOW | OVF;
    player.owned = player.running = false;
}

void McpMp3Resume(void)
{
    player.progress = McpClockTicks();
}

static unsigned queue(const unsigned char *data, unsigned size, unsigned room)
{
    typedef uint32_t fifo_word __attribute__((may_alias));
    if (size > room * 4) size = room * 4;
    unsigned i = 0;
    /* Buffers and refill offsets are long-aligned while a full word
       remains. The CPU and the FIFO use the same big-endian order. */
    for (; i < (size & ~3u); i += 4) {
        *reg(VS_DATA) = *(const fifo_word *)(data + i);
    }
    room -= i / 4;
    if (size - i >= 2) {
        *(volatile uint16_t *)reg(VS_DATA) = ((unsigned)data[i] << 8) | data[i + 1];
        i += 2;
        room--;
    }
    if (i < size && room) *(volatile unsigned char *)reg(VS_DATA) = data[i++];
    if (i) McpMp3Resume();
    return i;
}

static unsigned fill_input(void)
{
    if (player.first == player.used) {
        player.used = fread(player.data, 1, sizeof(player.data), player.file);
        player.first = 0;
    }
    return player.used - player.first;
}

static const char *start_decoder(void)
{
    uint16_t status, mode, clock;
    unsigned size = fill_input();
    if (!size || ferror(player.file)) return "MP3 stream read failed";
    /* Prime before RUN. The FPGA keeps data queued while idle and sends
       it after initialization once the chip has asserted DREQ. */
    player.first += queue(player.data, size, FIFO_WORDS);
    *reg(VS_CTRL) = RUN;
    if (!wait_status(READY, READY, START_TICKS) || !sci_read(SCI_STATUS, &status) ||
        !sci_read(SCI_MODE, &mode) || !sci_read(SCI_CLOCKF, &clock) ||
        (status & 0xf0) != 0x40 || (mode & 0xc800) != 0x4800 || clock != 0x8800)
        return "Cannot initialize MP3 decoder";
    player.running = true;
    if (!McpMp3Volume(player.left, player.right)) return "Cannot set MP3 volume";
    McpMp3Resume();
    return NULL;
}

const char *McpMp3Start(FILE *file, unsigned left, unsigned right, bool paused)
{
    player.saved_ctrl = *reg(VS_CTRL);
    if (player.saved_ctrl & RUN) return "MP3 decoder is already in use";
    player.owned = true;
    *reg(VS_CTRL) = FLUSH;
    *reg(VS_STATUS) = LOW | OVF;
    player.file = file;
    player.left = left;
    player.right = right;
    player.phase = FEED;
    player.first = player.used = player.padding = player.cancel_bytes = 0;
    player.pad_drained = player.cancelled = false;
    if (paused) return NULL;
    const char *failure = start_decoder();
    if (failure) {
        release_link();
        player.file = NULL;  /* The caller closes a file we could not start. */
    }
    return failure;
}

static bool set_fill(void)
{
    uint16_t value;
    if (!sci_write(SCI_WRAMADDR, END_FILL_ADDRESS) || !sci_read(SCI_WRAM, &value))
        return false;
    memset(player.fill, (unsigned char)value, sizeof(player.fill));
    return true;
}

static bool request_cancel(void)
{
    uint16_t mode;
    return sci_read(SCI_MODE, &mode) && sci_write(SCI_MODE, mode | SM_CANCEL);
}

/* End-of-file drain is cooperative, just like the input stream. */
const char *McpMp3Poll(bool *done)
{
    *done = false;
    if (!player.running) return start_decoder();
    uint32_t status = *reg(VS_STATUS);
    unsigned room = *reg(VS_ROOM) & 0x7ff;
    if (!(status & READY) || (status & OVF) || room > FIFO_WORDS)
        return "MP3 decoder FIFO error";
    if (McpClockTicks() - player.progress >= STALL_TICKS)
        return "MP3 decoder stopped accepting data";

    if (player.phase == FEED && room >= BURST / 4) {
        unsigned size = fill_input();
        if (ferror(player.file)) return "MP3 stream read failed";
        if (size) {
            player.first += queue(player.data + player.first, size, room);
        } else {
            if (!set_fill()) return "Cannot read MP3 decoder end-fill byte";
            player.phase = PAD;
            player.padding = END_FILL_BYTES;
        }
    } else if (player.phase == PAD) {
        if (player.padding) {
            unsigned size = player.padding < BURST ? player.padding : BURST;
            player.padding -= queue(player.fill, size, room);
        } else if (room == FIFO_WORDS) {
            /* Bytes have crossed SPI. Allow the last decoded frame to play
               before cancellation, even on decoders that need a reset. */
            if (!player.pad_drained) {
                player.pad_drained = true;
                player.drained = McpClockTicks();
            }
            if (McpClockTicks() - player.drained >= FINAL_PCM_TICKS) {
                if (!request_cancel()) return "Cannot cancel MP3 decoder stream";
                player.phase = CANCEL;
            }
        }
    } else if (player.phase == CANCEL && room == FIFO_WORDS) {
        uint16_t mode, hdat0, hdat1;
        if (!sci_read(SCI_MODE, &mode)) return "Cannot read MP3 decoder mode";
        if (!(mode & SM_CANCEL)) {
            if (!sci_read(SCI_HDAT0, &hdat0) || !sci_read(SCI_HDAT1, &hdat1))
                return "Cannot read MP3 decoder status";
            if (!hdat0 && !hdat1) player.cancelled = true;
        } else if (player.cancel_bytes < CANCEL_BYTES &&
                   McpClockTicks() - player.drained < CANCEL_TICKS + FINAL_PCM_TICKS) {
            player.cancel_bytes += queue(player.fill, BURST, room);
            return NULL;
        }
        /* Some chips or models leave CANCEL set. Use the documented
           software reset after the bounded end-fill attempt. */
        if (!player.cancelled && !sci_write(SCI_MODE, 0x4800 | SOFT_RESET))
            return "MP3 decoder did not reset";
        player.phase = DONE;
        *done = true;
    }
    return NULL;
}

static bool cancel_early(void)
{
    if (player.phase != FEED || !player.used || ferror(player.file) || !request_cancel())
        return false;
    uint32_t start = McpClockTicks();
    for (unsigned sent = 0; sent < CANCEL_BYTES && McpClockTicks() - start < CANCEL_TICKS; sent += BURST) {
        if (!wait_status(UINT32_C(0x1fff0000), 0, SCI_TICKS)) return false;
        _Alignas(uint32_t) unsigned char packet[BURST] = {0};
        for (unsigned copied = 0; copied < BURST;) {
            unsigned size = fill_input();
            if (!size) break;
            if (size > BURST - copied) size = BURST - copied;
            memcpy(packet + copied, player.data + player.first, size);
            player.first += size;
            copied += size;
        }
        unsigned room = *reg(VS_ROOM) & 0x7ff;
        if (room > FIFO_WORDS || queue(packet, BURST, room) != BURST ||
            !wait_status(UINT32_C(0x1fff0000), 0, SCI_TICKS))
            return false;
        uint16_t mode;
        if (!sci_read(SCI_MODE, &mode)) return false;
        if (!(mode & SM_CANCEL)) {
            if (!set_fill()) return false;
            for (unsigned left = END_FILL_BYTES; left;) {
                unsigned room = *reg(VS_ROOM) & 0x7ff;
                if (room > FIFO_WORDS || McpClockTicks() - start >= CANCEL_TICKS) return false;
                unsigned size = left < BURST ? left : BURST;
                left -= queue(player.fill, size, room);
            }
            return wait_status(UINT32_C(0x1fff0000), 0, SCI_TICKS);
        }
    }
    return false;
}

void McpMp3Stop(void)
{
    if (player.owned) {
        if (player.running) {
            (void)McpMp3Volume(0, 0);
            if (player.phase != DONE && !cancel_early())
                (void)sci_write(SCI_MODE, 0x4800 | SOFT_RESET);
        }
        release_link();
    }
    if (player.file) fclose(player.file);
    player.file = NULL;
}
