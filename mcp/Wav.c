#include <sys/stat.h>
#include <unistd.h>

#include "../Version.h"
#include "Wav.h"

static uint16_t le16(const unsigned char *bytes)
{
    return bytes[0] | (uint16_t)bytes[1] << 8;
}

static uint32_t le32(const unsigned char *bytes)
{
    return le16(bytes) | (uint32_t)le16(bytes + 2) << 16;
}

static const char *read_header(struct mcp_wav *wav)
{
    FILE *file = wav->file;
    unsigned char header[16];
    if (fread(header, 1, 12, file) != 12 || memcmp(header, "RIFF", 4) ||
        memcmp(header + 8, "WAVE", 4) || le32(header + 4) < 4)
        return "Invalid WAV header";

    uint32_t remaining = le32(header + 4) - 4;
    unsigned align = 0;
    while (remaining >= 8) {
        if (fread(header, 1, 8, file) != 8) return "Truncated WAV chunk";
        remaining -= 8;
        uint32_t size = le32(header + 4);
        if (size > remaining || ((size & 1) && size == remaining)) return "Invalid WAV chunk size";
        uint32_t skip = size + (size & 1);
        remaining -= skip;
        if (!memcmp(header, "fmt ", 4)) {
            if (size < sizeof(header) || fread(header, 1, sizeof(header), file) != sizeof(header))
                return "Invalid WAV format";
            unsigned channels = le16(header + 2), bits = le16(header + 14);
            uint32_t rate = le32(header + 4);
            align = le16(header + 12);
            if (le16(header) != 1 || (channels != 1 && channels != 2) ||
                (bits != 8 && bits != 16) || align != channels * (bits / 8) ||
                rate < 10 || rate > 48000)
                return "WAV requires 8- or 16-bit mono or stereo PCM at 10 to 48000 Hz";
            wav->channels = channels;
            wav->sample_bytes = bits / 8;
            wav->rate = rate;
            skip -= sizeof(header);
        } else if (!memcmp(header, "data", 4)) {
            if (!align || !size || size % align) return "Invalid WAV sample data";
            struct stat info;
            long position = ftell(file);
            if (position < 0 || fstat(fileno(file), &info) < 0 || position > info.st_size ||
                skip > (uint32_t)(info.st_size - position))
                return "Truncated WAV sample data";
            wav->frames = wav->remaining = size / align;
            return NULL;
        }
        if (skip && (skip > LONG_MAX || fseek(file, skip, SEEK_CUR) != 0))
            return "Cannot skip WAV chunk";
    }
    return "WAV has no sample data";
}

void McpWavClose(struct mcp_wav *wav)
{
    if (wav->file) fclose(wav->file);
    wav->file = NULL;
}

const char *McpWavOpen(struct mcp_wav *wav, const char *path)
{
    *wav = (struct mcp_wav){ .file = McpOpenTextFile(path) };
    if (!wav->file) return "Cannot open WAV file";
    const char *failure = read_header(wav);
    if (failure) McpWavClose(wav);
    return failure;
}

/* Convert to the DAC's interleaved signed little-endian PCM16. The last
   partial chunk is padded with silence so the stream can drain at EOF. */
bool McpWavRead(struct mcp_wav *wav, unsigned char *output, uint32_t frames)
{
    uint32_t count = frames < wav->remaining ? frames : wav->remaining;
    unsigned align = wav->channels * wav->sample_bytes;
    if (align == 4) {
        if (count && fread(output, 4, count, wav->file) != count) return false;
    } else {
        unsigned char input[512];
        for (uint32_t first = 0; first < count;) {
            uint32_t block = count - first;
            if (block > sizeof(input) / align) block = sizeof(input) / align;
            if (fread(input, align, block, wav->file) != block) return false;
            for (uint32_t i = 0; i < block; i++) {
                const unsigned char *sample = input + i * align;
                unsigned char *out = output + (first + i) * 4;
                out[0] = wav->sample_bytes == 2 ? sample[0] : 0;
                out[1] = wav->sample_bytes == 2 ? sample[1] : sample[0] ^ 128u;
                out[2] = wav->channels == 1 ? out[0] : 0;
                out[3] = wav->channels == 1 ? out[1] : sample[1] ^ 128u;
            }
            first += block;
        }
    }
    wav->remaining -= count;
    if (!wav->remaining) McpWavClose(wav);
    memset(output + count * 4, 0, (frames - count) * 4);
    return true;
}
