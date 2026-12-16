#pragma once
#include <stdbool.h>

#include "shim_common.h"

typedef u128 uint128_t;
typedef int flags_t;

static uint64_t mxcsr, src, rax;
static u128 xmm0, xmm1, xmm2;

#define rsp ((uint64_t)(intptr_t)(fake_stack + 32768 + 8))
#define __opaque(reason, ...) unexpected_call()
#define __trap() unexpected_call()
#define __no_fallthrough() unexpected_call()
#define __rotate_left16(v, n) ((uint16_t)((v) << (n) | (v) >> (16 - (n))))

static inline double as_double(uint64_t bits) {
    double value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static inline u128 as_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static inline u128 result_xmm0(void) {
    double value;
    __asm__ volatile("movsd %%xmm0, %0" : "=m"(value));
    return as_bits(value);
}

#define __result_xmm0 result_xmm0
#define FLOAT_OP(x, op, y) as_bits(as_double(x) op as_double(y))
#define __x86_float_bits64_add__xmm0(c, x, y) FLOAT_OP(x, +, y)
#define __x86_float_bits64_add__xmm2(c, x, y) FLOAT_OP(x, +, y)
#define __x86_float_bits64_subtract__xmm1(c, x, y) FLOAT_OP(x, -, y)
#define __x86_float_bits64_multiply__xmm1(c, x, y) FLOAT_OP(x, *, y)
#define __x86_float_bits64_divide__xmm0(c, x, y) FLOAT_OP(x, /, y)
#define __x86_float_bits64_divide__xmm2(c, x, y) FLOAT_OP(x, /, y)
#define __x86_float_bits64_integer_bits64_from_signed__xmm0(c, x, y) \
    as_bits((double)(int64_t)(y))
#define __x86_float_bits64_integer_bits64_from_signed__xmm1(c, x, y) \
    as_bits((double)(int64_t)(y))

#define __x86_wide_multiply_bits64__rax__flags(a, b, low, flags) \
    (*(flags) = __builtin_mul_overflow((uint64_t)(a), (uint64_t)(b), low))
#define __x86_cond_o(flags) (flags)
#define __x86_cond_no(flags) (!(flags))
#define __flags_x86_subtract_subtract64(a, b) OVERFLOWS(sub, a, b)
#define __flags_x86_add_add64(a, b) OVERFLOWS(add, a, b)
#define __flags_x86_signed_multiply_multiply64(a, b) OVERFLOWS(mul, a, b)
