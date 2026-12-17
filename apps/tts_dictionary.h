#ifndef TTS_DICTIONARY_H
#define TTS_DICTIONARY_H

#include <stdbool.h>
#include <stddef.h>

#define TTS_DICTIONARY_MAX_ENTRIES 128
#define TTS_DICTIONARY_PATTERN_BYTES 8192
#define TTS_DICTIONARY_REPLACEMENT_BYTES 16384

struct tts_dictionary_entry {
    const char *pattern;
    const char *replacement;
    unsigned short pattern_length;
    unsigned short replacement_length;
    bool literal;
    bool ignore_case;
};

struct tts_dictionary {
    struct tts_dictionary_entry entries[TTS_DICTIONARY_MAX_ENTRIES];
    char patterns[TTS_DICTIONARY_PATTERN_BYTES];
    char replacements[TTS_DICTIONARY_REPLACEMENT_BYTES];
    size_t entry_count;
    size_t pattern_used;
    size_t replacement_used;
};

void tts_dictionary_clear(struct tts_dictionary *dictionary);
bool tts_dictionary_load(struct tts_dictionary *dictionary,
                         const char *data, size_t length);
bool tts_dictionary_apply(const struct tts_dictionary *dictionary,
                          const char *source, char *output, size_t capacity,
                          size_t *source_offsets, size_t offsets_capacity);

#endif
