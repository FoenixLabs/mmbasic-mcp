/* Read ProTracker-compatible files and produce interleaved little-endian PCM. */
#include <sys/stat.h>

#include "../Version.h"
#include "Module.h"
#include "hxcmod.h"

enum { MODULE_HEADER = 1084, MODULE_MAX_BYTES = 1024 * 1024 };
static modcontext module_player;
static unsigned char *module_data;

static int module_channels(const unsigned char *tag)
{
    if (!memcmp(tag, "M.K.", 4) || !memcmp(tag, "M!K!", 4) || !memcmp(tag, "M&K!", 4) ||
        !memcmp(tag, "N.T.", 4)) return 4;
    if (!memcmp(tag, "OKTA", 4) || !memcmp(tag, "OCTA", 4)) return 8;
    if (tag[0] >= '1' && tag[0] <= '9' && !memcmp(tag + 1, "CHN", 3)) return tag[0] - '0';
    if (tag[0] >= '1' && tag[0] <= '3' && isdigit(tag[1]) && !memcmp(tag + 2, "CH", 2))
        return (tag[0] - '0') * 10 + tag[1] - '0';
    return 0;
}

static unsigned be16(const unsigned char *word)
{
    return (unsigned)word[0] << 8 | word[1];
}

static bool valid_module(const unsigned char *data, size_t size)
{
    int channels = module_channels(data + 1080);
    if (!channels || channels > NUMMAXCHANNELS || !data[950] || data[950] > 128) return false;
    unsigned max_pattern = 0;
    for (unsigned order = 0; order < 128; order++) {
        unsigned p = data[952 + order];
        if (p > 127) return false;
        if (max_pattern < p) max_pattern = p;
    }
    size_t pattern_end = MODULE_HEADER + (max_pattern + 1) * channels * 256;
    if (pattern_end >= size) return false;
    for (size_t note_pos = MODULE_HEADER; note_pos < pattern_end; note_pos += 4) {
        const unsigned char *note = data + note_pos;
        if (((note[0] & 0xf0) | (note[2] >> 4)) > 31) return false;
    }
    size_t end = pattern_end;
    for (unsigned n = 0; n < 31; n++) {
        const unsigned char *sample_header = data + 20 + n * 30;
        unsigned words = be16(sample_header + 22), loop = be16(sample_header + 26);
        if (words && (sample_header[25] > 64 || loop > words)) return false;
        end += words * 2u;
    }
    return end <= size;
}

const char *McpModuleOpen(const char *path, unsigned rate)
{
    FILE *file = McpOpenTextFile(path);
    if (!file) return "Cannot open MOD file";
    struct stat info;
    if (fstat(fileno(file), &info) || info.st_size < MODULE_HEADER || info.st_size > MODULE_MAX_BYTES) {
        fclose(file);
        return "Unsupported MOD file size";
    }
    size_t size = (size_t)info.st_size;
    unsigned char *data = malloc(size);
    if (!data) {
        fclose(file);
        return "Not enough memory for MOD file";
    }
    bool complete = fread(data, 1, size, file) == size;
    fclose(file);
    if (complete && valid_module(data, size)) {
        hxcmod_init(&module_player);
        hxcmod_setcfg(&module_player, rate, 1, 1);
        if (hxcmod_load(&module_player, data, size)) {
            module_data = data;
            return NULL;
        }
    }
    free(data);
    return "Invalid or unsupported MOD file";
}

void McpModuleClose(void)
{
    free(module_data);
    module_data = NULL;
}

void McpModuleRender(unsigned char *pcm, unsigned frames)
{
    hxcmod_fillbuffer(&module_player, (msample *)pcm, frames, NULL, 0);
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    for (unsigned i = 0; i < frames * 4; i += 2) {
        unsigned char high = pcm[i];
        pcm[i] = pcm[i + 1];
        pcm[i + 1] = high;
    }
#endif
}

bool McpModuleSample(unsigned instrument, unsigned slot, unsigned volume, unsigned rate)
{
    if (!module_player.sampledata[instrument]) return false;
    hxcmod_playsoundeffect(&module_player, instrument, slot, volume, 3579545u / rate);
    return true;
}

bool McpModuleSamplePlaying(unsigned slot)
{
    return module_data && hxcmod_effectplaying(&module_player, slot);
}
