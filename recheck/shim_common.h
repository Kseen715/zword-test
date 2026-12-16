#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Both tools print unaligned 16-byte stores; the plain type would fault.
typedef unsigned __int128 u128 __attribute__((aligned(1), may_alias));

extern uint8_t fake_tls[64];
extern uint8_t fake_stack[65536];
uint64_t unexpected_call();
uint32_t crc32c_update(uint32_t crc, const uint8_t *data, size_t len);
int mz_compress2(uint8_t *out, unsigned long *out_size, const uint8_t *in,
                 unsigned long in_size, int level);

#define __memcpy_chk(d, s, n, cap) memcpy(d, s, n)
#define __fprintf_chk(file, flag, ...) fprintf(file, __VA_ARGS__)

#define OVERFLOWS(op, a, b)                                             \
    ({                                                                  \
        int64_t ignored;                                                \
        __builtin_##op##_overflow((int64_t)(a), (int64_t)(b), &ignored); \
    })
