#include <inttypes.h>
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

static int UNITS_TO_WRITE = 2;

/**
 * Converts milliseconds to a compact duration string: e.g. "18d3h4m32s", "45m7s", "9s", "2d12h"
 * 
 * @param ms        Milliseconds (can be uint64_t to handle very long durations)
 * @param buffer    Caller-provided buffer (recommended size: at least 32 bytes)
 * @param bufsize   Size of the buffer (including space for null terminator)
 * @return          Pointer to the buffer (for convenience), or NULL if buffer too small
 */
char* ms_to_duration(uint64_t ms, char* buffer, size_t bufsize) {
    if (!buffer || bufsize < 4) {
        return NULL;
    }

    buffer[0] = '\0';

    uint64_t total_seconds = ms / 1000;
    if (total_seconds == 0) {
        snprintf(buffer, bufsize, "0s");
        return buffer;
    }

    // Break down into units
    uint64_t d = total_seconds / 86400;
    uint64_t rem = total_seconds % 86400;
    uint64_t h = rem / 3600;
    rem %= 3600;
    uint64_t m = rem / 60;
    uint64_t s = rem % 60;

    char* p = buffer;
    size_t rem_size = bufsize;
    int units_written = 0;

    // 1. Days (highest unit)
    if (d > 0) {
        int len = snprintf(p, rem_size, "%u", (unsigned)d);
        if (len <= 0 || (size_t)len >= rem_size) return NULL;
        p += len; rem_size -= len;
        *p++ = 'd'; rem_size--;
        units_written++;
    }

    // 2. Hours — include if days present or hours significant
    if (units_written < UNITS_TO_WRITE && (h > 0 || d > 0)) {
        int len = snprintf(p, rem_size, "%u", (unsigned)h);
        if (len <= 0 || (size_t)len >= rem_size) return NULL;
        p += len; rem_size -= len;
        *p++ = 'h'; rem_size--;
        units_written++;
    }

    // 3. Minutes — include if we still have room and minutes > 0 (or if no higher units)
    if (units_written < UNITS_TO_WRITE && (m > 0 || (h == 0 && d == 0))) {
        int len = snprintf(p, rem_size, "%u", (unsigned)m);
        if (len <= 0 || (size_t)len >= rem_size) return NULL;
        p += len; rem_size -= len;
        *p++ = 'm'; rem_size--;
        units_written++;
    }

    // 4. Seconds — include if we still have room and seconds > 0 (or if nothing else written)
    if (units_written < UNITS_TO_WRITE && (s > 0 || units_written == 0)) {
        int len = snprintf(p, rem_size, "%u", (unsigned)s);
        if (len <= 0 || (size_t)len >= rem_size) return NULL;
        p += len; rem_size -= len;
        *p++ = 's'; rem_size--;
        units_written++;
    }

    *p = '\0';
    return buffer;
}