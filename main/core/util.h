#ifndef CORE_UTIL_H
#define CORE_UTIL_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

char* ms_to_duration(uint64_t ms, char* buffer, size_t bufsize);

#endif // CORE_UTIL_H