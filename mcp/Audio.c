/* Shared BASIC playback with the K25 and A2560Me native PCM players. */
#include <strings.h>

#include "../Version.h"
#include "Module.h"
#include "Wav.h"
#if MCP_GENERATION == 2
#include "Mp3.h"
#endif

enum {
    AUD_CTRL = 0x00, AUD_STATUS = 0x04, AUD_EVENT = 0x0c, AUD_IRQ = 0x10, AUD_PLAYING = 0x14,
    V_CTRL = 0x00, V_ADDR = 0x04, V_LEN = 0x08, V_LOOP = 0x0c,
    V_STEP = 0x10, V_VOL = 0x14, V_POS = 0x18,
    ENABLE = 1, TEST_TONE = 2, START = 1, STOP = 2, PCM16 = 4, STEREO = 16, LOOP = 32, STREAM = 128, STARVE = 2,
    EFFECT_VOICE = 2, EFFECT_MASK = 1 << EFFECT_VOICE, VOICE_MASK = 3 | EFFECT_MASK,
    OUTPUT_RATE = 48000, SINE_FRAMES = 32,
    CACHE_LINE = 16, DMA_ALIGNMENT = 128, PCM_BYTES = 256 * 1024, MAX_FRAMES = PCM_BYTES / 4,
    MOD_RING_FRAMES = 16384, REFILL_FRAMES = 2048, MOD_REFILL_FRAMES = 512, PREFETCH_GUARD = 256, MAX_TRACKS = 20
};

#if MCP_GENERATION == 1
#define DAC_BASE UINT32_C(0xfec22000)
static void *allocation;
static void *effect_allocation;
#else
#define DAC_BASE UINT32_C(0xfd004000)
#define DDR3_SLOT UINT32_C(0x01000000)
static const volatile unsigned char dma_marker
    __attribute__((used, section(".pcm_dma"))) = 0x71;
static unsigned char dma_buffer[PCM_BYTES]
    __attribute__((aligned(DMA_ALIGNMENT), section(".pcm_buffer")));
static unsigned char effect_dma_buffer[PCM_BYTES]
    __attribute__((aligned(DMA_ALIGNMENT), section(".pcm_buffer")));
#endif

uint32_t pcm_publish(const void *data, unsigned lines);

enum audio_mode { AUDIO_OFF, AUDIO_TONE, AUDIO_WAV, AUDIO_ARRAY, AUDIO_MP3, AUDIO_MOD };

static struct {
    enum audio_mode mode;
    bool program, paused, timed;
    unsigned voices;
    uint32_t control, deadline, remaining;
    char *handler;
    char track[STRINGSIZE];
} audio;

static char *completion, *effect_completion;
static struct {
    char *handler;
    uint32_t tick;
    bool active;
} effect;
static struct mcp_wav wav;
static struct {
    unsigned char *buffer;
    bool starting;
    uint32_t frames, position, tick, max_ticks;
    uint64_t played, end;
    uint32_t refill, refill_end;
} stream;
static _Alignas(2) unsigned char refill_pcm[REFILL_FRAMES * 4];
static struct {
    unsigned count, current;
    enum audio_mode mode;
    char directory[STRINGSIZE];
    char name[MAX_TRACKS][STRINGSIZE];
} playlist;
static unsigned left_volume = 100, right_volume = 100;
static bool transport_failed;

static volatile uint32_t *reg(unsigned offset)
{
    return (volatile uint32_t *)(uintptr_t)(DAC_BASE + offset);
}

static volatile uint32_t *voice(unsigned number, unsigned offset)
{
    return reg(0x400 + number * 0x20 + offset);
}

#if MCP_GENERATION == 1
static unsigned char *allocate_dma(size_t bytes, void **slot)
{
    *slot = malloc(bytes + DMA_ALIGNMENT - 1);
    if (!*slot) return NULL;
    uintptr_t aligned = ((uintptr_t)*slot + DMA_ALIGNMENT - 1) &
                        ~(uintptr_t)(DMA_ALIGNMENT - 1);
    if (aligned + bytes <= 0x003d0000) return (unsigned char *)aligned;
    free(*slot);
    *slot = NULL;
    return NULL;
}
#endif

static unsigned char *pcm_buffer(size_t bytes)
{
#if MCP_GENERATION == 1
    return allocate_dma(bytes, &allocation);
#else
    (void)bytes;
    return dma_buffer;
#endif
}

static void free_buffer(void)
{
#if MCP_GENERATION == 1
    free(allocation);
    allocation = NULL;
#endif
}

static void wait_ticks(unsigned ticks)
{
    uint32_t start = McpClockTicks();
    while (McpClockTicks() - start < ticks) {
    }
}

static void update_volume(bool mute)
{
    unsigned left = mute ? 0 : (left_volume * 128 + 50) / 100;
    unsigned right = mute ? 0 : (right_volume * 128 + 50) / 100;
    if (audio.mode == AUDIO_TONE) {
        if (audio.voices & 1) *voice(0, V_VOL) = left;
        if (audio.voices & 2) *voice(1, V_VOL) = right << 8;
    } else {
        *voice(0, V_VOL) = left | (right << 8);
    }
    if (effect.active) *voice(EFFECT_VOICE, V_VOL) = left | (right << 8);
}

static void free_effect(void)
{
#if MCP_GENERATION == 1
    free(effect_allocation);
    effect_allocation = NULL;
#endif
    effect.active = false;
    effect.handler = NULL;
}

static bool voices_active(unsigned voices)
{
    if (*reg(AUD_PLAYING) & voices) return true;
    for (unsigned i = 0; i <= EFFECT_VOICE; ++i)
        if ((voices & (1u << i)) && (*voice(i, V_CTRL) & START)) return true;
    return false;
}

static bool stop_voices(unsigned voices)
{
    if (!voices_active(voices)) return true;
    *reg(AUD_CTRL) = audio.control | ENABLE;  /* Also lets a paused voice take STOP. */
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        for (unsigned i = 0; i <= EFFECT_VOICE; ++i) {
            if (voices & (1u << i)) *voice(i, V_CTRL) = (*voice(i, V_CTRL) & ~START) | STOP;
        }
        uint32_t tick = McpClockTicks();
        do {
            if (!voices_active(voices)) return true;
        } while (McpClockTicks() == tick);
    }
    return false;
}

static void finish(bool natural)
{
#if MCP_GENERATION == 2
    if (audio.mode == AUDIO_MP3) {
        McpMp3Stop();
        if (natural && audio.handler) completion = audio.handler;
        memset(&audio, 0, sizeof(audio));
        return;
    }
#endif
    McpWavClose(&wav);
    McpModuleClose();
    memset(&stream, 0, sizeof(stream));
    if (audio.mode == AUDIO_OFF) {
        if (!transport_failed) free_buffer();
        return;
    }
    unsigned owned = audio.voices | (effect.active ? EFFECT_MASK : 0);
    if (stop_voices(owned)) {
        *reg(AUD_CTRL) = audio.control;
        free_buffer();
        free_effect();
    } else {
        /* Keep DMA disabled and its source allocated if the hardware failed to stop. */
        *reg(AUD_CTRL) = 0;
        transport_failed = true;
    }
    *reg(AUD_EVENT) = owned;
    if (natural && !transport_failed && audio.handler) completion = audio.handler;
    memset(&audio, 0, sizeof(audio));
}

void McpAudioStop(void)
{
    finish(false);
    playlist.count = 0;
    completion = NULL;
    effect_completion = NULL;
}

void McpAudioReset(void)
{
    McpAudioStop();
    left_volume = right_volume = 100;
}

void McpAudioEndProgram(void)
{
    if (audio.program) McpAudioStop();
    completion = NULL;
    effect_completion = NULL;
}

char *McpAudioTakeCompletion(void)
{
    char *handler;
    if (completion) {
        handler = completion;
        completion = NULL;
    } else {
        handler = effect_completion;
        effect_completion = NULL;
    }
    return handler;
}

static char *completion_handler(char *argument)
{
    if (!*argument) return NULL;
    if (!CurrentLinePtr) error("PLAY handler requires a running program");
    return McpInterruptHandler(argument);
}

static const char *player_failure(bool streaming)
{
#if MCP_GENERATION == 2
    uint32_t build = *(const volatile uint32_t *)(uintptr_t)0xfec0003c;
    if (build < 66 || build == UINT32_MAX) return "Audio requires FPGA build 66 or later";
    if (streaming && build < 67) return "WAV streaming requires FPGA build 67 or later";
    if ((uintptr_t)&dma_marker != DDR3_SLOT || dma_marker != 0x71)
        return "PCM DMA segment not loaded";
#else
    (void)streaming;
#endif
    if (transport_failed || *reg(AUD_PLAYING) || (*reg(AUD_CTRL) & TEST_TONE) ||
        (*reg(AUD_IRQ) & VOICE_MASK))
        return "Sound output in use or unavailable";
    return NULL;
}

static void require_player(void)
{
    const char *failure = player_failure(false);
    if (failure) error((char *)failure);
}

static void require_mode(enum audio_mode replaceable)
{
    McpAudioPoll();
    if (audio.mode != AUDIO_OFF && audio.mode != replaceable) error("Sound output in use");
}

static bool publish_samples(unsigned char *buffer, size_t bytes)
{
    return pcm_publish(buffer, (bytes + CACHE_LINE - 1) / CACHE_LINE) != UINT32_MAX;
}

static bool publish_initial(unsigned char *buffer, size_t bytes)
{
    if (!publish_samples(buffer, bytes)) return false;
#if MCP_GENERATION == 2
    /* Let posted DDR3 writes drain before the first DMA request. Streaming
       publishes refills well before the hardware prefetch reaches them. */
    wait_ticks(2);
#endif
    return true;
}

static void publish(unsigned char *buffer, size_t bytes)
{
    if (publish_initial(buffer, bytes)) return;
    free_buffer();
    error("Cannot publish PCM DMA buffer");
}

static void put_sample(unsigned char *out, uint16_t bits)
{
    out[0] = (unsigned char)bits;
    out[1] = (unsigned char)(bits >> 8);
}

static uint32_t sample_step(MMFLOAT rate)
{
    return (uint32_t)(rate * 65536.0f / OUTPUT_RATE + 0.5f);
}

static void prepare_voice(unsigned number, const unsigned char *buffer, uint32_t frames, uint32_t step)
{
    *voice(number, V_ADDR) = (uintptr_t)buffer;
    *voice(number, V_LEN) = frames;
    *voice(number, V_LOOP) = 0;
    *voice(number, V_STEP) = step;
}

static void prepare_stream(unsigned char *buffer, uint32_t frames, unsigned rate, uint64_t end)
{
    stream.buffer = buffer;
    stream.frames = frames;
    stream.end = end;
    stream.starting = true;
    stream.tick = McpClockTicks();
    stream.max_ticks = (frames / 2) * MCP_TICKS_PER_SECOND / rate;
    *reg(AUD_STATUS) = STARVE;
}

static void start(enum audio_mode mode, unsigned voices, char *handler, bool paused)
{
    audio.mode = mode;
    audio.voices = voices;
    audio.handler = handler;
    audio.program = CurrentLinePtr != NULL;
    audio.paused = paused;
    audio.control = *reg(AUD_CTRL);
    *reg(AUD_EVENT) = voices;
    if (paused) *reg(AUD_CTRL) = audio.control & ~ENABLE;
    update_volume(paused);
    unsigned format = PCM16 | (mode == AUDIO_TONE ? LOOP : STEREO);
    if (stream.buffer) format |= STREAM;
    for (unsigned i = 0; i < 2; ++i) {
        if (voices & (1u << i)) *voice(i, V_CTRL) = START | format;
    }
    if (!paused) *reg(AUD_CTRL) = audio.control | ENABLE;
}

static void play_tone(char *args)
{
    getargs(&args, 7, ",");
    if (argc != 3 && argc != 5 && argc != 7) error("Syntax");
    MMFLOAT left = getnumber(argv[0]), right = getnumber(argv[2]);
    if (!(left >= 0 && left <= 20000 && right >= 0 && right <= 20000))
        error("Tone frequency must be 0 to 20000 Hz");
    bool timed = argc >= 5 && *argv[4];
    uint32_t duration = timed ? (uint32_t)getint(argv[4], 0, INT_MAX) : 0;
    char *handler = argc == 7 ? completion_handler(argv[6]) : NULL;
    if (handler && !timed) error("PLAY TONE handler requires a duration");
    require_mode(AUDIO_TONE);
    bool paused = audio.paused;
    finish(false);
    if (timed && !duration) {
        if (handler) completion = handler;
        return;
    }

    require_player();
    static const int16_t sine[SINE_FRAMES] = {
        0, 2341, 4592, 6667, 8485, 9978, 11087, 11769,
        12000, 11769, 11087, 9978, 8485, 6667, 4592, 2341,
        0, -2341, -4592, -6667, -8485, -9978, -11087, -11769,
        -12000, -11769, -11087, -9978, -8485, -6667, -4592, -2341
    };
    unsigned char *buffer = pcm_buffer(sizeof(sine));
    if (!buffer) error("Not enough PCM buffer memory");
    for (unsigned i = 0; i < SINE_FRAMES; i++) put_sample(buffer + 2 * i, (uint16_t)sine[i]);
    publish(buffer, sizeof(sine));
    unsigned voices = (left ? 1 : 0) | (right ? 2 : 0);
    if (left) prepare_voice(0, buffer, SINE_FRAMES, sample_step(left * SINE_FRAMES));
    if (right) prepare_voice(1, buffer, SINE_FRAMES, sample_step(right * SINE_FRAMES));
    start(AUDIO_TONE, voices, handler, paused);
    audio.timed = timed;
    audio.remaining = ((uint64_t)duration * MCP_TICKS_PER_SECOND + 999) / 1000;
    if (timed) audio.deadline = McpClockTicks() + audio.remaining;
}

static void play_array(char *args)
{
    getargs(&args, 11, ",");
    if (argc < 5 || !(argc & 1)) error("Syntax");
    int left_count, right_count;
    const MMUINT *left = McpWholeArray(argv[0], T_INT, false, &left_count);
    const MMUINT *right = McpWholeArray(argv[2], T_INT, false, &right_count);
    if (left_count != right_count) error("PCM arrays must be the same size");
    MMFLOAT rate = getnumber(argv[4]);
    if (!(rate >= 10 && rate <= OUTPUT_RATE)) error("Sample rate must be 10 to 48000 Hz");
    const int samples_per_word = sizeof(*left) / sizeof(int16_t);
    int frames = left_count * samples_per_word;
    int first = argc >= 7 && *argv[6] ? getint(argv[6], 0, frames - 1) : 0;
    int end = argc >= 9 && *argv[8] ? getint(argv[8], first + 1, frames) : frames;
    char *handler = argc == 11 ? completion_handler(argv[10]) : NULL;
    if (end - first > MAX_FRAMES) error("PCM buffer limit is 65536 frames");
    require_mode(AUDIO_ARRAY);
    finish(false);
    require_player();
    size_t bytes = (end - first) * 4u;
    unsigned char *buffer = pcm_buffer(bytes);
    if (!buffer) error("Not enough PCM buffer memory");
    for (int n = first; n < end; n++) {
        unsigned shift = (n % samples_per_word) * 16;
        unsigned char *frame = buffer + (n - first) * 4;
        put_sample(frame, left[n / samples_per_word] >> shift);
        put_sample(frame + 2, right[n / samples_per_word] >> shift);
    }

    publish(buffer, bytes);
    prepare_voice(0, buffer, end - first, sample_step(rate));
    start(AUDIO_ARRAY, 1, handler, false);
}

static const char *switch_wav(const char *path, char *handler, bool paused, bool program)
{
    struct mcp_wav next;
    const char *failure = McpWavOpen(&next, path);
    if (failure) return failure;

    finish(false);
    wav = next;
    bool streaming = wav.frames > MAX_FRAMES;
    failure = player_failure(streaming);
    if (failure) {
        finish(false);
        return failure;
    }

    uint32_t frames = streaming ? MAX_FRAMES : wav.frames;
    unsigned char *buffer = pcm_buffer(frames * 4);
    if (!buffer) {
        finish(false);
        return "Not enough PCM buffer memory";
    }
    for (uint32_t first = 0; first < frames;) {
        uint32_t count = frames - first;
        if (count > REFILL_FRAMES) count = REFILL_FRAMES;
        if (!McpWavRead(&wav, buffer + first * 4, count)) {
            finish(false);
            return "Truncated WAV sample data";
        }
        first += count;
    }
    if (!publish_initial(buffer, frames * 4)) {
        finish(false);
        return "Cannot publish PCM DMA buffer";
    }
    if (streaming) prepare_stream(buffer, frames, wav.rate, wav.frames);
    prepare_voice(0, buffer, frames, sample_step(wav.rate));
    start(AUDIO_WAV, 1, handler, paused);
    audio.program = program;
    strcpy(audio.track, path);
    return NULL;
}

static const char *switch_file(enum audio_mode mode, const char *path, char *handler, bool paused, bool program)
{
#if MCP_GENERATION == 2
    if (mode == AUDIO_MP3) {
        const char *failure;
        FILE *file = McpMp3Open(path, &failure);
        if (!file) return failure;
        finish(false);
        failure = McpMp3Start(file, left_volume, right_volume, paused);
        if (failure) {
            fclose(file);
            return failure;
        }
        audio.mode = AUDIO_MP3;
        audio.program = program;
        audio.paused = paused;
        audio.handler = handler;
        strcpy(audio.track, path);
        return NULL;
    }
#else
    (void)mode;
#endif
    return switch_wav(path, handler, paused, program);
}

static void insert_track(const char *name)
{
    unsigned index = playlist.count;
    while (index && strcasecmp(playlist.name[index - 1], name) > 0) index--;
    if (index == MAX_TRACKS) return;
    if (playlist.count < MAX_TRACKS) playlist.count++;
    if (index + 1 < playlist.count)
        memmove(playlist.name[index + 1], playlist.name[index],
                (playlist.count - index - 1) * sizeof(playlist.name[0]));
    strcpy(playlist.name[index], name);
}

static const char *read_playlist(int dir, const char *absolute, enum audio_mode mode)
{
    strcpy(playlist.directory, absolute);
    playlist.count = 0;
    playlist.mode = mode;
    const char *pattern = mode == AUDIO_MP3 ? "*.mp3" : "*.wav";
    struct mcp_folder_entry entry;
    int status;
    while ((status = McpReadFolder(dir, &entry)) > 0) {
        if (entry.attributes & (FAT_DIRECTORY | FAT_VOLUME_LABEL)) continue;
        if (strlen(absolute) + 1 + strlen(entry.name) > MAXSTRLEN) continue;
        if (McpMatchName(pattern, entry.name)) insert_track(entry.name);
    }
    if (McpCloseFolder(dir) < 0 || status < 0) return "Cannot read audio directory";
    if (!playlist.count) return mode == AUDIO_MP3 ? "No MP3 files in directory" : "No WAV files in directory";
    return NULL;
}

static const char *start_track(unsigned index, char *handler, bool paused, bool program)
{
    char path[STRINGSIZE];
    if (!McpResolvePath(path, playlist.directory, playlist.name[index]))
        return "Audio path is too long";
    const char *failure = switch_file(playlist.mode, path, handler, paused, program);
    if (!failure) playlist.current = index;
    return failure;
}

static void play_file(char *args, enum audio_mode mode)
{
    getargs(&args, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");
    char *handler = argc == 3 ? completion_handler(argv[2]) : NULL;
    char *name = getstring(argv[0]);
    size_t length = (unsigned char)*name++;
    if (memchr(name, 0, length)) error("Invalid audio filename");
    char path[STRINGSIZE];
    memcpy(path, name, length);
    path[length] = 0;
    require_mode(AUDIO_OFF);

    char cwd[STRINGSIZE], directory[STRINGSIZE];
    if (McpGetCurrentDirectory(cwd) < 0 || !McpResolvePath(directory, "/", cwd))
        error("Cannot read current directory");
    int dir = McpResolvePath(directory, directory, path) ? McpOpenFolder(directory) : -1;
    const char *failure;
    if (dir >= 0) {
        failure = read_playlist(dir, directory, mode);
        if (!failure) failure = start_track(0, handler, false, CurrentLinePtr != NULL);
    } else {
        if (!length || path[length - 1] == '/') error("Cannot open audio directory");
        const char *slash = strrchr(path, '/');
        if (!strchr(slash ? slash + 1 : path, '.')) {
            if (length > MAXSTRLEN - 4) error("Audio path is too long");
            memcpy(path + length, mode == AUDIO_MP3 ? ".mp3" : ".wav", 5);
        }
        failure = switch_file(mode, path, handler, false, CurrentLinePtr != NULL);
    }
    if (failure) {
        playlist.count = 0;
        error("$", (char *)failure);
    }
}

static void navigate(int direction)
{
    if (!playlist.count) error("No audio playlist playing");
    int index = (int)playlist.current + direction;
    if (index < 0 || (unsigned)index >= playlist.count) return;

    const char *failure = start_track(index, audio.handler, audio.paused, audio.program);
    if (!failure) return;
    if (audio.mode == AUDIO_OFF) playlist.count = 0;
    error("$", (char *)failure);
}

static void media_path(char *path, char *expression, const char *suffix)
{
    const char *name = getCstring(expression);
    size_t length = strlen(name);
    const char *base = strrchr(name, '/');
    if (!*name || name[length - 1] == '/') error("Invalid audio filename");
    if (strchr(base ? base + 1 : name, '.')) suffix = "";
    if (length + strlen(suffix) >= STRINGSIZE) error("Audio path is too long");
    strcpy(path, name);
    strcat(path, suffix);
}

static void play_module(char *args)
{
    getargs(&args, 3, ",");
    if (argc != 1 && argc != 3) error("Invalid PLAY MODFILE");
    unsigned rate = argc == 3 ? getint(argv[2], 8000, OUTPUT_RATE) : 22050;
    char path[STRINGSIZE];
    media_path(path, argv[0], ".mod");
    require_mode(AUDIO_OFF);
    finish(false);
    const char *failure = player_failure(true);
    if (failure) error("$", (char *)failure);
    failure = McpModuleOpen(path, rate);
    if (failure) error("$", (char *)failure);

    unsigned char *buffer = pcm_buffer(MOD_RING_FRAMES * 4);
    if (!buffer) {
        finish(false);
        error("Not enough PCM buffer memory");
    }
    for (unsigned first = 0; first < MOD_RING_FRAMES; first += REFILL_FRAMES)
        McpModuleRender(buffer + first * 4, REFILL_FRAMES);
    if (!publish_initial(buffer, MOD_RING_FRAMES * 4)) {
        finish(false);
        error("Cannot publish PCM DMA buffer");
    }
    prepare_stream(buffer, MOD_RING_FRAMES, rate, UINT64_MAX);
    prepare_voice(0, buffer, MOD_RING_FRAMES, sample_step(rate));
    start(AUDIO_MOD, 1, NULL, false);
    strcpy(audio.track, path);
}

static void play_module_sample(char *args)
{
    getargs(&args, 7, ",");
    if (argc != 3 && argc != 5 && argc != 7) error("Invalid PLAY MODSAMPLE");
    if (audio.mode != AUDIO_MOD) error("Samples require PLAY MODFILE");
    unsigned instrument = getint(argv[0], 1, 31) - 1;
    unsigned slot = getint(argv[2], 1, 4) - 1;
    unsigned volume = argc >= 5 && *argv[4] ? getint(argv[4], 0, 64) : 64;
    unsigned rate = argc == 7 ? getint(argv[6], 150, OUTPUT_RATE) : 16000;
    if (volume && !McpModuleSample(instrument, slot, volume - 1, rate)) error("MOD sample is empty");
}

static const char *service_stream(void);

static void play_effect(char *args)
{
    getargs(&args, 3, ",");
    if (argc != 1 && argc != 3) error("Invalid PLAY EFFECT");
    if (audio.mode != AUDIO_MOD || audio.paused) error("Effects require a playing MOD file");
    char *handler = argc == 3 ? completion_handler(argv[2]) : NULL;
    char path[STRINGSIZE];
    media_path(path, argv[0], ".wav");
    struct mcp_wav source;
    const char *failure = McpWavOpen(&source, path);
    if (failure) error("$", (char *)failure);
    if (source.frames > MAX_FRAMES) {
        McpWavClose(&source);
        error("PLAY EFFECT is limited to 65536 frames");
    }
    if (!stop_voices(EFFECT_MASK)) {
        McpWavClose(&source);
        error("PCM effect did not stop");
    }
    free_effect();
    effect_completion = NULL;
    unsigned frames = source.frames, rate = source.rate;
#if MCP_GENERATION == 1
    unsigned char *buffer = allocate_dma(frames * 4, &effect_allocation);
#else
    unsigned char *buffer = effect_dma_buffer;
#endif
    for (unsigned first = 0; buffer && first < frames && !failure;) {
        unsigned count = frames - first;
        if (count > REFILL_FRAMES) count = REFILL_FRAMES;
        if (!McpWavRead(&source, buffer + first * 4, count)) failure = "Truncated WAV sample data";
        else failure = service_stream();
        first += count;
    }
    McpWavClose(&source);
    if (!buffer || failure || !publish_initial(buffer, frames * 4)) {
        free_effect();
        if (!buffer) error("Not enough PCM buffer memory");
        if (failure) error("$", (char *)failure);
        error("Cannot publish PCM effect buffer");
    }
    effect.active = true;
    effect.handler = handler;
    effect.tick = McpClockTicks();
    prepare_voice(EFFECT_VOICE, buffer, frames, sample_step(rate));
    *reg(AUD_EVENT) = EFFECT_MASK;
    update_volume(false);
    *voice(EFFECT_VOICE, V_CTRL) = START | PCM16 | STEREO;
}

/* Finish only after the DAC has consumed the final real frame, even when
   the last read and the player's position are in different ring halves. */
static const char *service_stream(void)
{
    uint32_t tick = McpClockTicks();
    /* START is applied at a sample boundary. Until then V_POS can still
       report the previous track's position. */
    if (stream.starting && tick - stream.tick < 2) return NULL;
    stream.starting = false;
    uint32_t half_frames = stream.frames / 2;
    const char *underrun = audio.mode == AUDIO_MOD ? "MOD stream underrun" : "WAV stream underrun";
    uint32_t position = *voice(0, V_POS);
    uint32_t advance = (position - stream.position) & (stream.frames - 1);
    if (tick - stream.tick > stream.max_ticks || advance >= half_frames ||
        (*reg(AUD_STATUS) & STARVE))
        return underrun;
    stream.tick = tick;
    stream.played += advance;
    if (stream.played >= stream.end) return NULL;

    uint32_t half = position / half_frames;
    if (half != stream.position / half_frames) {
        if (stream.refill != stream.refill_end) return underrun;
        *reg(AUD_EVENT) = audio.voices;
        stream.refill = (1 - half) * half_frames;
        stream.refill_end = stream.refill + half_frames;
    }
    stream.position = position;
    if (stream.refill == stream.refill_end) return NULL;

    uint32_t count = stream.refill_end - stream.refill;
    uint32_t limit = audio.mode == AUDIO_MOD ? MOD_REFILL_FRAMES : REFILL_FRAMES;
    if (count > limit) count = limit;
    if (audio.mode == AUDIO_MOD) McpModuleRender(refill_pcm, count);
    else if (!McpWavRead(&wav, refill_pcm, count)) return "WAV stream read failed";
    position = *voice(0, V_POS);
    if (McpClockTicks() - tick > stream.max_ticks ||
        position / half_frames != half ||
        (half + 1) * half_frames - position <= PREFETCH_GUARD)
        return underrun;

    unsigned char *target = stream.buffer + stream.refill * 4;
    memcpy(target, refill_pcm, count * 4);
    if (!publish_samples(target, count * 4)) return "Cannot publish PCM DMA buffer";
    stream.refill += count;
    return NULL;
}

static void background_failure(const char *message)
{
    McpAudioStop();
    MMerrno = 16;
    snprintf(MMErrMsg, MAXERRMSG, "%s", message);
}

static void complete_playback(bool pause_next)
{
    if (playlist.count && playlist.current + 1 < playlist.count) {
        const char *failure = start_track(playlist.current + 1, audio.handler, pause_next, audio.program);
        if (failure) background_failure(failure);
    } else {
        playlist.count = 0;
        finish(true);
    }
}

void McpAudioPoll(void)
{
    if (audio.mode == AUDIO_OFF || audio.paused) return;
    if (effect.active && McpClockTicks() - effect.tick >= 2 && !voices_active(EFFECT_MASK)) {
        effect_completion = effect.handler;
        *reg(AUD_EVENT) = EFFECT_MASK;
        free_effect();
    }
    if (audio.mode == AUDIO_TONE) {
        if (audio.timed && (int32_t)(McpClockTicks() - audio.deadline) >= 0) finish(true);
        return;
    }
#if MCP_GENERATION == 2
    if (audio.mode == AUDIO_MP3) {
        bool done;
        const char *failure = McpMp3Poll(&done);
        if (failure) background_failure(failure);
        else if (done) complete_playback(false);
        return;
    }
#endif
    if (stream.buffer) {
        const char *failure = service_stream();
        if (failure) {
            background_failure(failure);
            return;
        }
        if (stream.played < stream.end) return;
    } else if (*reg(AUD_PLAYING) & audio.voices) {
        return;
    }
    complete_playback(false);
}

static void set_volume(char *args)
{
    getargs(&args, 3, ",");
    unsigned left = left_volume, right = right_volume;
    if (!argc) error("Syntax");
    if (*argv[0] == ',') {
        if (argc != 2) error("Syntax");
        right = getint(argv[1], 0, 100);
    } else {
        left = getint(argv[0], 0, 100);
        if (argc == 3) right = getint(argv[2], 0, 100);
    }
    left_volume = left;
    right_volume = right;
#if MCP_GENERATION == 2
    if (audio.mode == AUDIO_MP3) {
        if (!McpMp3Volume(left, right)) error("Cannot set MP3 volume");
        return;
    }
#endif
    if (audio.mode != AUDIO_OFF && !audio.paused) update_volume(false);
}

static void pause_audio(void)
{
    if (audio.mode == AUDIO_OFF) error("Nothing playing");
    if (audio.paused) return;
#if MCP_GENERATION == 2
    if (audio.mode == AUDIO_MP3) {
        /* The chip plays out its queued data when feeding is suspended. */
        audio.paused = true;
        return;
    }
#endif
    if (audio.timed) {
        int32_t remaining = audio.deadline - McpClockTicks();
        if (remaining <= 0) {
            finish(true);
            return;
        }
        audio.remaining = remaining;
    }
    update_volume(true);
    if (audio.voices) wait_ticks(2);  /* Wait out the hardware gain ramp. */
    if (stream.buffer) {
        const char *failure = service_stream();
        if (failure) {
            background_failure(failure);
            return;
        }
        if (stream.played >= stream.end) {
            complete_playback(true);
            return;
        }
    } else if (audio.mode != AUDIO_TONE && !(*reg(AUD_PLAYING) & audio.voices)) {
        complete_playback(true);
        return;
    }
    *reg(AUD_CTRL) = audio.control & ~ENABLE;
    audio.paused = true;
}

static void resume_audio(void)
{
    if (!audio.paused) error("Nothing to resume");
#if MCP_GENERATION == 2
    if (audio.mode == AUDIO_MP3) {
        McpMp3Resume();
        audio.paused = false;
        return;
    }
#endif
    if (audio.timed) audio.deadline = McpClockTicks() + audio.remaining;
    if (stream.buffer) stream.tick = McpClockTicks();
    update_volume(false);
    *reg(AUD_CTRL) = audio.control | ENABLE;
    audio.paused = false;
}

void cmd_play(void)
{
    McpAudioPoll();
    char *args;
    if ((args = checkstring(cmdline, "TONE"))) play_tone(args);
    else if ((args = checkstring(cmdline, "WAV"))) play_file(args, AUDIO_WAV);
    else if ((args = checkstring(cmdline, "MODFILE"))) play_module(args);
    else if ((args = checkstring(cmdline, "MODSAMPLE"))) play_module_sample(args);
    else if ((args = checkstring(cmdline, "EFFECT"))) play_effect(args);
    else if ((args = checkstring(cmdline, "MP3"))) {
#if MCP_GENERATION == 2
        play_file(args, AUDIO_MP3);
#else
        error("PLAY MP3 requires mcp-gen2");
#endif
    }
    else if ((args = checkstring(cmdline, "ARRAY"))) play_array(args);
    else if ((args = checkstring(cmdline, "VOLUME"))) set_volume(args);
    else if ((args = checkstring(cmdline, "STOP")) || (args = checkstring(cmdline, "CLOSE"))) {
        checkend(args);
        bool pcm = audio.mode != AUDIO_MP3;
        McpAudioStop();
        if (pcm && transport_failed) error("PCM player did not stop");
    } else if ((args = checkstring(cmdline, "NEXT"))) {
        checkend(args);
        navigate(1);
    } else if ((args = checkstring(cmdline, "PREVIOUS"))) {
        checkend(args);
        navigate(-1);
    } else if ((args = checkstring(cmdline, "PAUSE"))) {
        checkend(args);
        pause_audio();
    } else if ((args = checkstring(cmdline, "RESUME"))) {
        checkend(args);
        resume_audio();
    } else error("Unknown PLAY command");
}

static void info_text(const char *text)
{
    sret = GetTempStrMemory();
    strcpy(sret, text);
    CtoM(sret);
    targ = T_STR;
}

void fun_audio_sound(void)
{
    static const char *const names[] = {"OFF", "TONE", "WAV", "ARRAY", "MP3", "MODFILE"};
    McpAudioPoll();
    info_text(audio.paused ? "PAUSED" : names[audio.mode]);
}

void fun_sample_playing(char *arg)
{
    int slot = getint(arg, 1, 4) - 1;
    iret = McpModuleSamplePlaying(slot);
    targ = T_INT;
}

void fun_audio_track(void)
{
    McpAudioPoll();
    info_text(audio.mode == AUDIO_WAV || audio.mode == AUDIO_MP3 || audio.mode == AUDIO_MOD ? audio.track : "OFF");
}
