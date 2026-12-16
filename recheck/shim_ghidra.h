#pragma once
#include <stdbool.h>

#include "shim_common.h"

typedef uint8_t undefined, undefined1, byte;
typedef uint16_t undefined2, ushort;
typedef uint32_t undefined4, uint;
typedef unsigned long long undefined8, ulonglong;
typedef long long longlong;
typedef unsigned _BitInt(40) undefined5;
typedef unsigned _BitInt(24) undefined3;
typedef unsigned _BitInt(104) undefined13;
typedef void out_of_range;
typedef uint64_t code();

// `long` is 8 bytes in the ELF and 4 in the PE, as in Ghidra's own output.
typedef unsigned long ulong;

#define FRAME_TOP 512
#define in_FS_OFFSET ((long)(intptr_t)fake_tls)
#define __stack_chk_fail unexpected_call
#define invalidInstructionException (code*)unexpected_call

#define SET_LOW8(v, x) ((v) = ((v) >> 64 << 64) | (uint64_t)(x))
#define SET_HIGH8(v, x) ((v) = ((u128)(uint64_t)(x) << 64) | (uint64_t)(v))
#define ZEXT816(x) ((u128)(uint64_t)(x))
#define SEXT816(x) ((__int128)(int64_t)(x))
#define SUB168(v, at) ((uint64_t)((u128)(v) >> ((at) * 8)))
#define SUB1613(v, at) ((undefined13)((u128)(v) >> ((at) * 8)))
#define SBORROW8(a, b) OVERFLOWS(sub, a, b)
#define SCARRY8(a, b) OVERFLOWS(add, a, b)
