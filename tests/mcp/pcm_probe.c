/* Standalone Foenix/MCP probe for native stereo PCM16. */
#include <inttypes.h>
#include <mcp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    AUD_CTRL = 0x00, AUD_STATUS = 0x04, AUD_MASTER = 0x08, AUD_EVENT = 0x0c,
    AUD_IRQ = 0x10, AUD_PLAYING = 0x14,
    V_CTRL = 0x400, V_ADDR = 0x404, V_LEN = 0x408, V_LOOP = 0x40c,
    V_STEP = 0x410, V_VOL = 0x414, V_POS = 0x418,
    ENABLE = 1, TEST_TONE = 2, PLAY = 1, STOP = 2, PCM16 = 4, STEREO = 16, LOOP = 32,
    VOICE = 1, STEREO_PAIR = 3, UNITY = 0x8080, ONE_FRAME = 0x10000,
    CACHE_ALIGNMENT = 128, CACHE_LINE = 16, FRAMES = 2048, LOOP_START = 512,
    BYTES = FRAMES * 4, TICKS_TIMEOUT = 120, MCP_JIFFIES = 0x50
};

#if MCP_GENERATION == 1
#define DAC_BASE UINT32_C(0xfec22000)
#else
#define DAC_BASE UINT32_C(0xfd004000)
#define DDR3_SLOT UINT32_C(0x01000000)
static unsigned char pcm_area[BYTES]
    __attribute__((aligned(CACHE_ALIGNMENT), section(".pcm_dma"))) = {0x71, 0x26};
#endif

uint32_t pcm_publish(const void *data, unsigned lines);

static volatile uint32_t *reg(unsigned offset)
{
    return (volatile uint32_t *)(uintptr_t)(DAC_BASE + offset);
}

static uint32_t ticks(void)
{
    return mcp_trap(MCP_JIFFIES, 0, 0, 0);
}

static void wait_ticks(unsigned count)
{
    uint32_t start = ticks();
    while (ticks() - start < count) {
    }
}

static bool wait_for(unsigned offset, uint32_t mask, uint32_t expected)
{
    uint32_t start = ticks();
    do {
        if ((*reg(offset) & mask) == expected) return true;
    } while (ticks() - start < TICKS_TIMEOUT);
    return false;
}

static void store_sample(unsigned char *p, int value)
{
    uint16_t bits = (uint16_t)value;
    p[0] = (unsigned char)bits;
    p[1] = (unsigned char)(bits >> 8);
}

static void fill(unsigned char *buffer, bool looping)
{
    for (unsigned i = 0; i < FRAMES; ++i, buffer += 4) {
        int left, right;
        if (!looping) {
            left = i % 48 < 24 ? 12000 : -12000;
            right = i % 32 < 16 ? 7000 : -7000;
        } else if (i < LOOP_START) {
            left = i % 32 < 16 ? 17000 : -17000;
            right = i % 24 < 12 ? 3000 : -3000;
        } else {
            unsigned phase = i - LOOP_START;
            left = phase % 32 < 16 ? 10000 : -10000;
            right = phase % 24 < 12 ? 5000 : -5000;
        }
        store_sample(buffer, left);
        store_sample(buffer + 2, right);
    }
}

static bool publish(unsigned char *buffer)
{
    uint32_t cacr = pcm_publish(buffer, BYTES / CACHE_LINE);
    if (cacr == UINT32_MAX) {
        puts("PCM FAIL: MCP did not enter supervisor mode for the cache push");
        return false;
    }
    printf("PCM cache: CACR=%08" PRIx32 ", pushed %u lines\n", cacr, BYTES / CACHE_LINE);
#if MCP_GENERATION == 2
    /* Let the FPGA's posted DDR3 writes drain before the player reads them.
     * Two jiffy edges give at least a full tick, even near a tick boundary. */
    wait_ticks(2);
#endif
    return true;
}

static bool play(unsigned char *buffer, bool looping)
{
    unsigned mode = PCM16 | STEREO | (looping ? LOOP : 0);
    fill(buffer, looping);
    if (!publish(buffer)) return false;

    *reg(AUD_EVENT) = VOICE;
    *reg(V_ADDR) = (uintptr_t)buffer;
    *reg(V_LEN) = FRAMES;
    *reg(V_LOOP) = looping ? LOOP_START : 0;
    *reg(V_STEP) = ONE_FRAME;
    *reg(V_VOL) = UNITY;
    *reg(V_CTRL) = mode | PLAY;
    if (!wait_for(AUD_PLAYING, VOICE, VOICE)) return false;

    if (!looping) {
        if (!wait_for(AUD_PLAYING, VOICE, 0) || !(*reg(AUD_EVENT) & VOICE)) {
            puts("PCM FAIL: one-shot completion event missing");
            return false;
        }
        puts("PCM one-shot: completed");
        return true;
    }

    for (unsigned wrap = 0; wrap < 5; ++wrap) {
        if (!wait_for(AUD_EVENT, VOICE, VOICE) || !(*reg(AUD_PLAYING) & VOICE) ||
            *reg(V_POS) < LOOP_START) {
            puts("PCM FAIL: playback did not wrap to the loop point");
            return false;
        }
        *reg(AUD_EVENT) = VOICE;
    }
    puts("PCM loop: 5 hardware wraps");

    *reg(V_CTRL) = mode | STOP;
    if (!wait_for(AUD_PLAYING, VOICE, 0) || !(*reg(AUD_EVENT) & VOICE)) {
        puts("PCM FAIL: stop completion event missing");
        return false;
    }
    puts("PCM stop: voice idle");
    return true;
}

int main(void)
{
    unsigned char *buffer;
    unsigned char *allocation = NULL;
    uint32_t ramtop = mcp_trap(MCP_RAMTOP, 0, 0, 0);

#if MCP_GENERATION == 1
    allocation = malloc(BYTES + CACHE_ALIGNMENT - 1);
    if (!allocation) {
        puts("PCM FAIL: SRAM allocation");
        return 1;
    }
    uintptr_t aligned = ((uintptr_t)allocation + CACHE_ALIGNMENT - 1) &
                        ~(uintptr_t)(CACHE_ALIGNMENT - 1);
    buffer = (unsigned char *)aligned;
    const char *bank = "SRAM heap";
    bool valid = aligned >= 0x10000 && aligned + BYTES <= ramtop &&
                 aligned + BYTES <= 0x003d0000;
#else
    buffer = pcm_area;
    const char *bank = "DDR3 PGZ segment";
    const volatile unsigned char *loaded = buffer;
    bool valid = (uintptr_t)buffer == DDR3_SLOT && loaded[0] == 0x71 && loaded[1] == 0x26;
    uint32_t fpga_build = *(volatile uint32_t *)(uintptr_t)0xfec0003c;
    if (fpga_build < 66) {
        puts("PCM FAIL: FPGA build too old for the GGE DAC player");
        return 1;
    }
    printf("PCM FPGA build: %" PRIu32 "\n", fpga_build);
#endif

    if (!valid || (uintptr_t)buffer % CACHE_ALIGNMENT) {
        puts("PCM FAIL: DMA buffer outside the expected memory");
        free(allocation);
        return 1;
    }
    printf("PCM gen%d: %s %08" PRIxPTR " + %u bytes, RAMTOP=%08" PRIx32 "\n",
           MCP_GENERATION, bank, (uintptr_t)buffer, BYTES, ramtop);

    if (*reg(AUD_PLAYING) || (*reg(AUD_CTRL) & TEST_TONE) ||
        (*reg(AUD_IRQ) & STEREO_PAIR) || (*reg(AUD_EVENT) & VOICE)) {
        puts("PCM FAIL: player already in use");
        free(allocation);
        return 1;
    }

    uint32_t control = *reg(AUD_CTRL);
    uint32_t master = *reg(AUD_MASTER);
    uint32_t voice_control = *reg(V_CTRL);
    const unsigned settings[] = {V_ADDR, V_LEN, V_LOOP, V_STEP, V_VOL};
    uint32_t saved[sizeof(settings) / sizeof(settings[0])];
    for (unsigned i = 0; i < sizeof(settings) / sizeof(settings[0]); ++i)
        saved[i] = *reg(settings[i]);

    *reg(AUD_MASTER) = UNITY;
    *reg(AUD_CTRL) = control | ENABLE;
    *reg(AUD_STATUS) = 3;

    bool ok = play(buffer, false);
    wait_ticks(15);
    if (ok) ok = play(buffer, true);
    if (*reg(AUD_PLAYING) & VOICE) {
        *reg(V_CTRL) = (*reg(V_CTRL) & ~PLAY) | STOP;
        if (!wait_for(AUD_PLAYING, VOICE, 0)) {
            /* The probe was the only player. Prevent further DMA on failure. */
            *reg(AUD_CTRL) = 0;
            puts("PCM FAIL: player did not stop");
            return 1;
        }
    }
    uint32_t status = *reg(AUD_STATUS);
    *reg(AUD_EVENT) = VOICE;
    for (unsigned i = 0; i < sizeof(settings) / sizeof(settings[0]); ++i)
        *reg(settings[i]) = saved[i];
    *reg(V_CTRL) = voice_control;
    *reg(AUD_MASTER) = master;
    *reg(AUD_CTRL) = control;
    wait_ticks(18);
    free(allocation);

    printf("PCM status: %08" PRIx32 "\n", status);
    puts(ok && !status ? "PCM PASS" : "PCM FAIL: playback or cache publish");
    return ok && !status ? 0 : 1;
}
