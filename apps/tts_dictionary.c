#include "tts_dictionary.h"

#include <ctype.h>
#include <stdint.h>
#include <string.h>

static bool ascii_word(unsigned char value)
{
    return value >= 0x80 || isalnum(value) || value == '_';
}

static int hex_value(unsigned char value)
{
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

static bool append_utf8(char *output, size_t capacity, size_t *used, uint32_t value)
{
    unsigned char encoded[4];
    size_t count;
    if (!value || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
        return false;
    if (value < 0x80) encoded[0] = value, count = 1;
    else if (value < 0x800) {
        encoded[0] = 0xc0 | (value >> 6); encoded[1] = 0x80 | (value & 0x3f); count = 2;
    } else if (value < 0x10000) {
        encoded[0] = 0xe0 | (value >> 12); encoded[1] = 0x80 | ((value >> 6) & 0x3f);
        encoded[2] = 0x80 | (value & 0x3f); count = 3;
    } else {
        encoded[0] = 0xf0 | (value >> 18); encoded[1] = 0x80 | ((value >> 12) & 0x3f);
        encoded[2] = 0x80 | ((value >> 6) & 0x3f); encoded[3] = 0x80 | (value & 0x3f); count = 4;
    }
    if (*used + count >= capacity) return false;
    memcpy(output + *used, encoded, count); *used += count;
    return true;
}

static bool decode(const char *input, size_t length, char *output,
                   size_t capacity, size_t *written)
{
    size_t used = 0;
    for (size_t at = 0; at < length; ++at) {
        unsigned char value = input[at];
        if (value != '\\') {
            if (!value || used + 1 >= capacity) return false;
            output[used++] = value; continue;
        }
        if (++at >= length) return false;
        value = input[at];
        if (value == 'n') value = '\n';
        else if (value == 'r') value = '\r';
        else if (value == 't') value = '\t';
        else if (value == '\\') value = '\\';
        else if (value == 'x') {
            if (at + 2 >= length) return false;
            int high = hex_value(input[++at]), low = hex_value(input[++at]);
            if (high < 0 || low < 0 || !(value = (unsigned char)((high << 4) | low)))
                return false;
        } else if (value == 'u') {
            if (at + 4 >= length) return false;
            uint32_t codepoint = 0;
            for (int digit = 0; digit < 4; ++digit) {
                int part = hex_value(input[++at]);
                if (part < 0) return false;
                codepoint = (codepoint << 4) | (unsigned int)part;
            }
            if (!append_utf8(output, capacity, &used, codepoint)) return false;
            continue;
        } else return false;
        if (used + 1 >= capacity) return false;
        output[used++] = value;
    }
    output[used] = '\0'; *written = used;
    return true;
}

void tts_dictionary_clear(struct tts_dictionary *dictionary)
{
    if (dictionary) memset(dictionary, 0, sizeof(*dictionary));
}

static bool flag(const char *value, size_t length, const char *wanted)
{
    size_t wanted_length = strlen(wanted);
    for (size_t at = 0; at < length;) {
        while (at < length && (value[at] == ' ' || value[at] == ',')) ++at;
        size_t end = at;
        while (end < length && value[end] != ',' && value[end] != ' ') ++end;
        if (end - at == wanted_length && !memcmp(value + at, wanted, wanted_length)) return true;
        at = end + 1;
    }
    return false;
}

bool tts_dictionary_load(struct tts_dictionary *dictionary,
                         const char *data, size_t length)
{
    if (!dictionary || (!data && length)) return false;
    tts_dictionary_clear(dictionary);
    for (size_t line = 0; line < length;) {
        size_t end = line;
        while (end < length && data[end] != '\n' && data[end] != '\r') ++end;
        size_t next = end;
        while (next < length && (data[next] == '\n' || data[next] == '\r')) ++next;
        if (end > line && data[line] != '#') {
            const char *first = memchr(data + line, '\t', end - line);
            const char *second = first ? memchr(first + 1, '\t', data + end - first - 1) : NULL;
            if (!first || first == data + line ||
                dictionary->entry_count == TTS_DICTIONARY_MAX_ENTRIES)
                goto invalid;
            size_t pattern_length, replacement_length;
            char *pattern = dictionary->patterns + dictionary->pattern_used;
            char *replacement = dictionary->replacements + dictionary->replacement_used;
            if (!decode(data + line, first - (data + line), pattern,
                        sizeof(dictionary->patterns) - dictionary->pattern_used, &pattern_length) ||
                !decode(first + 1, (second ? second : data + end) - first - 1, replacement,
                        sizeof(dictionary->replacements) - dictionary->replacement_used,
                        &replacement_length))
                goto invalid;
            const char *flags = second ? second + 1 : "";
            size_t flags_length = second ? data + end - flags : 0;
            struct tts_dictionary_entry *entry =
                &dictionary->entries[dictionary->entry_count++];
            entry->pattern = pattern; entry->replacement = replacement;
            entry->pattern_length = pattern_length; entry->replacement_length = replacement_length;
            entry->literal = flag(flags, flags_length, "literal");
            entry->ignore_case = flag(flags, flags_length, "nocase");
            dictionary->pattern_used += pattern_length + 1;
            dictionary->replacement_used += replacement_length + 1;
        }
        line = next;
    }
    return true;
invalid:
    tts_dictionary_clear(dictionary);
    return false;
}

static bool matches(const struct tts_dictionary_entry *entry,
                    const char *source, size_t at, size_t source_length)
{
    if (entry->pattern_length > source_length - at) return false;
    for (size_t n = 0; n < entry->pattern_length; ++n) {
        unsigned char left = source[at + n], right = entry->pattern[n];
        if (entry->ignore_case && left < 0x80 && right < 0x80)
            left = tolower(left), right = tolower(right);
        if (left != right) return false;
    }
    if (!entry->literal &&
        ((at && ascii_word(source[at - 1])) ||
         (at + entry->pattern_length < source_length &&
          ascii_word(source[at + entry->pattern_length]))))
        return false;
    return true;
}

bool tts_dictionary_apply(const struct tts_dictionary *dictionary,
                          const char *source, char *output, size_t capacity,
                          size_t *source_offsets, size_t offsets_capacity)
{
    if (!dictionary || !source || !output || !capacity ||
        !source_offsets || offsets_capacity < capacity) return false;
    size_t source_length = strlen(source), used = 0;
    for (size_t at = 0; at < source_length;) {
        const struct tts_dictionary_entry *best = NULL;
        for (size_t index = 0; index < dictionary->entry_count; ++index)
            if (matches(&dictionary->entries[index], source, at, source_length) &&
                (!best || dictionary->entries[index].pattern_length > best->pattern_length))
                best = &dictionary->entries[index];
        if (best) {
            if (used + best->replacement_length >= capacity) return false;
            memcpy(output + used, best->replacement, best->replacement_length);
            for (size_t n = 0; n < best->replacement_length; ++n) source_offsets[used + n] = at;
            used += best->replacement_length; at += best->pattern_length;
        } else {
            if (used + 1 >= capacity) return false;
            output[used] = source[at]; source_offsets[used++] = at++;
        }
    }
    output[used] = '\0'; source_offsets[used] = source_length;
    return true;
}
