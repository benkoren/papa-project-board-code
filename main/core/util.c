#include "core/util.h"
#include <inttypes.h>
#include <stdio.h>

#define DURATION_MAX_UNITS 2

static int append_duration_unit(char **p, size_t *rem_size, uint64_t value, char suffix) {
    int len = snprintf(*p, *rem_size, "%" PRIu64 "%c", value, suffix);
    if (len <= 0 || (size_t)len >= *rem_size) {
        return -1;
    }
    *p += len;
    *rem_size -= (size_t)len;
    return 0;
}

/**
 * Converts milliseconds to a compact duration string (up to two largest units),
 * e.g. "18d3h", "45m7s", "9s", "2d12h".
 *
 * @param ms        Milliseconds
 * @param buffer    Caller-provided buffer (recommended size: at least 32 bytes)
 * @param bufsize   Size of the buffer (including space for null terminator)
 * @return          Pointer to the buffer on success, or NULL if buffer is too small
 */
char *ms_to_duration(uint64_t ms, char *buffer, size_t bufsize) {
    if (!buffer || bufsize < 3) {
        return NULL;
    }

    buffer[0] = '\0';

    uint64_t total_seconds = ms / 1000ULL;
    if (total_seconds == 0) {
        int len = snprintf(buffer, bufsize, "0s");
        return (len > 0 && (size_t)len < bufsize) ? buffer : NULL;
    }

    uint64_t d = total_seconds / 86400ULL;
    uint64_t rem = total_seconds % 86400ULL;
    uint64_t h = rem / 3600ULL;
    rem %= 3600ULL;
    uint64_t m = rem / 60ULL;
    uint64_t s = rem % 60ULL;

    char *p = buffer;
    size_t rem_size = bufsize;
    int units_written = 0;

    if (d > 0) {
        if (append_duration_unit(&p, &rem_size, d, 'd') != 0)
            return NULL;
        units_written++;
    }
    if (units_written < DURATION_MAX_UNITS && (h > 0 || d > 0)) {
        if (append_duration_unit(&p, &rem_size, h, 'h') != 0)
            return NULL;
        units_written++;
    }
    if (units_written < DURATION_MAX_UNITS && (m > 0 || (h == 0 && d == 0))) {
        if (append_duration_unit(&p, &rem_size, m, 'm') != 0)
            return NULL;
        units_written++;
    }
    if (units_written < DURATION_MAX_UNITS && (s > 0 || units_written == 0)) {
        if (append_duration_unit(&p, &rem_size, s, 's') != 0)
            return NULL;
        units_written++;
    }

    return buffer;
}
