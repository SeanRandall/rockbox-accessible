#include "rb_espeak.h"
#include "dtalk.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

dtalk *engine;
std::vector<unsigned char> rom;
unsigned long long total_samples;

void init_log(const char *stage)
{
    FILE *output = std::fopen(
        "/mnt/sd_0/.rockbox/doubletalk/init.log", "a");
    if (output)
    {
        std::fprintf(output, "%s\n", stage);
        std::fclose(output);
    }
}

void timing_log(size_t characters, size_t samples, long long milliseconds)
{
    FILE *output = std::fopen(
        "/mnt/sd_0/.rockbox/doubletalk/timing.log", "a");
    if (output)
    {
        std::fprintf(output, "chars=%zu samples=%zu audio_ms=%llu generation_ms=%lld ratio=%.3f\n",
            characters, samples,
            (unsigned long long)(samples * 1000ull / 10504ull), milliseconds,
            samples ? (double(milliseconds) * 10504.0 / (double(samples) * 1000.0)) : 0.0);
        std::fclose(output);
    }
}

const char *const voice_names[] = {
    "Perfect Paul", "Vader", "Big Bob", "Precise Pete", "Ricochet Randy",
    "Biff", "Skip", "Robo Robert", "Goliath", "Alvin"
};

bool read_rom(const char *parent)
{
    char path[512];
    /* Hosted Rockbox presents PIVOT_ROOT as its virtual filesystem root.
       This backend uses the C library directly, so expand that virtual path
       before calling fopen rather than looking in the Linux root filesystem. */
    if (!parent || std::snprintf(path, sizeof(path),
            "/mnt/sd_0%s/doubletalk/doubletalkpc.bin", parent) >=
            (int)sizeof(path))
        return false;
    FILE *input = std::fopen(path, "rb");
    if (!input)
        return false;
    rom.resize(512 * 1024);
    bool okay = std::fread(rom.data(), 1, rom.size(), input) == rom.size() &&
                std::fgetc(input) == EOF && !std::ferror(input);
    std::fclose(input);
    if (!okay)
        rom.clear();
    return okay;
}

int voice_number(const char *variant)
{
    if (!variant || !*variant)
        return 3; /* Precise Pete is the project default. */
    char *end = NULL;
    long value = std::strtol(variant, &end, 10);
    return end && !*end && value >= 0 && value < 10 ? (int)value : -1;
}

int speed_number(int rate)
{
    /* Rockbox presents eSpeak-compatible words per minute.  Map 175 WPM to
       DoubleTalk rate 6, retaining useful room either side. */
    return std::max(0, std::min(9, (rate * 6 + 87) / 175));
}

int volume_number(int volume)
{
    return std::max(0, std::min(9, (volume * 7 + 50) / 100));
}

struct PositionMark {
    unsigned char number;
    int character;
};

std::string marked_text(const char *text, std::vector<PositionMark> &marks)
{
    std::string result;
    size_t length = std::strlen(text);
    result.reserve(length + length / 48 * 5);
    size_t last_mark = 0;
    int characters = 1;
    for (size_t offset = 0; offset < length;)
    {
        unsigned char leading = (unsigned char)text[offset];
        size_t width = leading < 0x80 ? 1 :
                       (leading & 0xe0) == 0xc0 ? 2 :
                       (leading & 0xf0) == 0xe0 ? 3 : 4;
        bool boundary = leading == ' ' || leading == '\n' || leading == '\r' ||
                        leading == '\t';
        if (boundary && offset - last_mark >= 48 && marks.size() < 99)
        {
            unsigned char number = (unsigned char)(marks.size() + 1);
            char command[8];
            int count = std::snprintf(command, sizeof(command), "\x01%uI", number);
            result.append(command, (size_t)count);
            marks.push_back({number, characters});
            last_mark = offset;
        }
        result.append(text + offset, std::min(width, length - offset));
        offset += std::min(width, length - offset);
        ++characters;
    }
    return result;
}

int synthesize(const char *text, const char *variant, int rate, int pitch,
               int volume, rb_espeak_callback callback,
               rb_espeak_position_callback position_callback, void *user)
{
    if (!engine)
        return RB_ESPEAK_NOT_INITIALIZED;
    if (!text || !callback)
        return RB_ESPEAK_INVALID_ARGUMENT;
    int voice = voice_number(variant);
    if (voice < 0)
        return RB_ESPEAK_INVALID_VOICE;

    dtalk_stop(engine);
    dtalk_set_voice(engine, voice);
    dtalk_set_rate_boost(engine, 0);
    char prefix[96];
    int length = std::snprintf(prefix, sizeof(prefix),
        "\x01%dO\x01%dS\x01%dV\x01%dP\x01%uB",
        voice, speed_number(rate), volume_number(volume),
        std::max(0, std::min(99, pitch)), 14u);
    if (length <= 0 || length >= (int)sizeof(prefix))
        return RB_ESPEAK_ERROR;
    dtalk_queue(engine, prefix, (size_t)length);
    std::vector<PositionMark> positions;
    std::string utterance = position_callback ? marked_text(text, positions) : text;
    dtalk_say(engine, utterance.c_str());

    short samples[1024];
    const size_t reading_lead_samples = std::strlen(text) <= 80 ?
        1536 : 5 * 10504;
    std::vector<short> rendered;
    rendered.reserve(reading_lead_samples + 1024);
    auto started = std::chrono::steady_clock::now();
    long long callback_milliseconds = 0;
    size_t utterance_samples = 0;
    bool streaming = false;
    unsigned long long origin = total_samples;
    while (dtalk_active(engine))
    {
        size_t count = dtalk_synth16(engine, samples,
                                     sizeof(samples) / sizeof(samples[0]));
        if (!count)
            continue;
        total_samples += count;
        utterance_samples += count;
        rendered.insert(rendered.end(), samples, samples + count);
        dtalk_index_mark reached[16];
        size_t reached_count;
        while (position_callback &&
               (reached_count = dtalk_read_index_marks(engine, reached,
                   sizeof(reached) / sizeof(reached[0]))) != 0)
        {
            for (size_t index = 0; index < reached_count; ++index)
            {
                for (size_t item = 0; item < positions.size(); ++item)
                    if (positions[item].number == reached[index].value)
                    {
                        unsigned long long relative = reached[index].sample_pos > origin ?
                            reached[index].sample_pos - origin : 0;
                        position_callback(positions[item].character,
                            (int)(relative * 1000 / dtalk_sample_rate(engine)), user);
                        break;
                    }
            }
        }
        /* Short announcements are rendered in full.  Once a long reading
           reaches five seconds, release that runway and continue streaming
           behind it. */
        if (streaming || rendered.size() >= reading_lead_samples)
        {
            streaming = true;
            auto callback_started = std::chrono::steady_clock::now();
            bool aborted = callback(rendered.data(), (int)rendered.size(), user);
            callback_milliseconds += std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - callback_started).count();
            rendered.clear();
            if (aborted)
            {
                dtalk_stop(engine);
                return RB_ESPEAK_ABORTED;
            }
        }
        else if (callback(NULL, 0, user))
        {
            dtalk_stop(engine);
            return RB_ESPEAK_ABORTED;
        }
    }

    auto finished = std::chrono::steady_clock::now();
    long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        finished - started).count();
    timing_log(std::strlen(text), utterance_samples,
        std::max<long long>(0, elapsed - callback_milliseconds));

    /* Delivery can now block behind Rockbox's PCM queue without starving it:
       the emulator has already produced every sample in this utterance. */
    if (!rendered.empty() && callback(rendered.data(), (int)rendered.size(), user))
    {
        dtalk_stop(engine);
        return RB_ESPEAK_ABORTED;
    }
    return RB_ESPEAK_OK;
}

} // namespace

extern "C" {

int rb_espeak_init(const char *data_parent)
{
    init_log("init entered");
    if (engine)
        return (int)dtalk_sample_rate(engine);
    init_log("reading rom");
    if (!read_rom(data_parent))
    {
        init_log("rom read failed");
        return RB_ESPEAK_ERROR;
    }
    init_log("rom read complete");
    engine = dtalk_create(rom.data(), rom.size());
    init_log(engine ? "engine created" : "engine creation failed");
    return engine ? (int)dtalk_sample_rate(engine) : RB_ESPEAK_ERROR;
}

int rb_espeak_synth(const char *text, const char *, const char *variant,
                    int rate, int pitch, int volume, int, int, int,
                    rb_espeak_callback callback, void *user)
{
    return synthesize(text, variant, rate, pitch, volume, callback, NULL, user);
}

int rb_espeak_synth_tracked(const char *text, const char *language,
                    const char *variant, int rate, int pitch, int volume,
                    int range, int wordgap, int punctuation,
                    rb_espeak_callback callback,
                    rb_espeak_position_callback position_callback, void *user)
{
    (void)language;
    (void)range;
    (void)wordgap;
    (void)punctuation;
    return synthesize(text, variant, rate, pitch, volume, callback,
                      position_callback, user);
}

int rb_espeak_synth_character(unsigned int character, const char *language,
                    const char *variant, int rate, int pitch, int volume,
                    int range, int wordgap,
                    rb_espeak_callback callback, void *user)
{
    char text[16] = {};
    if (character < 0x80)
        text[0] = (char)character;
    else
        std::snprintf(text, sizeof(text), "U %04X", character);
    return rb_espeak_synth(text, language, variant, rate, pitch, volume,
                           range, wordgap, 0, callback, user);
}

int rb_espeak_voice_count(bool variants)
{
    return variants ? 10 : 1;
}

const char *rb_espeak_voice_name(bool variants, int index)
{
    if (variants)
        return index >= 0 && index < 10 ? voice_names[index] : NULL;
    return index == 0 ? "English" : NULL;
}

const char *rb_espeak_voice_id(bool variants, int index)
{
    static const char *const ids[] = {"0", "1", "2", "3", "4",
                                      "5", "6", "7", "8", "9"};
    if (variants)
        return index >= 0 && index < 10 ? ids[index] : NULL;
    return index == 0 ? "en" : NULL;
}

int rb_espeak_validate_voice(const char *language, const char *variant)
{
    if (language && *language && std::strcmp(language, "en") &&
        std::strcmp(language, "en-us"))
        return RB_ESPEAK_INVALID_VOICE;
    return voice_number(variant) >= 0 ? RB_ESPEAK_OK : RB_ESPEAK_INVALID_VOICE;
}

} // extern "C"
