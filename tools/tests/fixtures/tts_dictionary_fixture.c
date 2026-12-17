#include "tts_dictionary.h"
#include <string.h>

static struct tts_dictionary dictionary;

int dictionary_fixture_load(const char *data)
{
    return tts_dictionary_load(&dictionary, data, strlen(data));
}

int dictionary_fixture_apply(const char *source, char *output, size_t capacity,
                             size_t *offsets)
{
    return tts_dictionary_apply(&dictionary, source, output, capacity,
                                offsets, capacity);
}

size_t dictionary_fixture_count(void)
{
    return dictionary.entry_count;
}
