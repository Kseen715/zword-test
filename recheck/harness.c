// Runs one decompiled function and the original on the same random inputs.
// TEST is the function's test below, REF the original's address in the image.
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "image.h"

#define main sample_main
#include "../samples/c/main.c"
#undef main

#define ROUNDS 20000
#define CALL(type, fn, ...) ((type)(fn))(__VA_ARGS__)

uint8_t fake_tls[64];
uint8_t fake_stack[65536];
extern uint64_t decompiled();

static void* const original = (void*)(uintptr_t)REF;
static jmp_buf escape;

uint64_t unexpected_call(void) { longjmp(escape, 1); }

static void on_crash(int signal_number) {
    signal(signal_number, on_crash);
    longjmp(escape, 2);
}

static uint32_t next(uint32_t limit) {
    static uint64_t state = 88172645463325252u;
    state ^= state << 13, state ^= state >> 7, state ^= state << 17;
    return (uint32_t)(state >> 16) % limit;
}

static void fill(void* out, size_t size) {
    for (size_t i = 0; i < size; i++) ((uint8_t*)out)[i] = (uint8_t)next(256);
}

static int test_crc32c_update(void) {
    typedef uint32_t (*F)(uint32_t, const uint8_t*, size_t);
    uint8_t data[64];
    fill(data, sizeof data);
    uint32_t crc = next(UINT32_MAX);
    size_t size = next(65);
    return CALL(F, original, crc, data, size) ==
           CALL(F, decompiled, crc, data, size);
}

static int test_parse_duration(void) {
    typedef int (*F)(const char*, uint32_t*);
    static const char alphabet[] = "0123456789dhms123dhmsx";
    char text[12] = "";
    size_t size = next(sizeof text);
    for (size_t i = 0; i < size; i++)
        text[i] = i % 2 && next(4) ? "dhms"[next(4)]
                                   : alphabet[next(sizeof alphabet - 1)];
    uint32_t a = 7, b = 7;
    return CALL(F, original, text, &a) == CALL(F, decompiled, text, &b) &&
           a == b;
}

static int test_vm_run(void) {
    typedef int (*F)(const uint8_t*, size_t, int32_t*);
    uint8_t code[24];
    size_t size = 0;
    for (int i = 0; i < 4; i++) {
        code[size++] = OP_PUSH;
        code[size++] = (uint8_t)next(256);
    }
    while (size < sizeof code - 1) code[size++] = (uint8_t)next(10);
    code[size++] = OP_HALT;
    int32_t a = 7, b = 7;
    return CALL(F, original, code, size, &a) ==
               CALL(F, decompiled, code, size, &b) &&
           a == b;
}

static int same_tables(const Table *a, const Table *b) {
    for (int i = 0; i < BUCKETS; i++) {
        const Entry *x = a->buckets[i], *y = b->buckets[i];
        for (; x && y; x = x->next, y = y->next)
            if (strcmp(x->key, y->key) || x->value != y->value ||
                x->hits != y->hits)
                return 0;
        if (x || y) return 0;
    }
    return a->count == b->count;
}

static int test_table_put(void) {
    typedef Entry *(*F)(Table *, const char *, int32_t);
    Table a = {0}, b = {0};
    for (int i = 0; i < 12; i++) {
        char key[3] = {(char)('a' + next(3)), (char)('a' + next(3)), 0};
        if (!next(6)) key[0] = 0;
        Entry *x = table_put(&a, key, i);
        Entry *y = CALL(F, decompiled, &b, key, i);
#ifndef LOST_RESULT
        if (strcmp(x->key, y->key) || x->value != y->value) return 0;
#endif
    }
    return same_tables(&a, &b);
}

static int test_sort_items(void) {
    typedef void (*F)(int32_t*, size_t, Compare);
    int32_t a[20], b[20];
    for (int i = 0; i < 20; i++) a[i] = b[i] = (int32_t)next(50) - 25;
    size_t size = next(21);
    Compare compare = next(2) ? ascending : descending;
    CALL(F, original, a, size, compare);
    CALL(F, decompiled, b, size, compare);
    return !memcmp(a, b, sizeof a);
}

static int test_variance(void) {
    typedef double (*F)(const double*, size_t);
    typedef uint64_t (*Bits)(const double*, size_t);
    double values[9];
    for (int i = 0; i < 9; i++) values[i] = next(1000) / 8.0 - 60;
    size_t size = next(10);
    double a = CALL(F, original, values, size), b;
#ifdef BITS
    uint64_t bits = CALL(Bits, decompiled, values, size);
    memcpy(&b, &bits, sizeof b);
#else
    b = CALL(F, decompiled, values, size);
#endif
    return a == b;
}

static int test_pack_record(void) {
    typedef int (*F)(const Record*, uint8_t*, size_t);
    Record record;
    fill(&record, sizeof record);
    uint8_t a[128] = {0}, b[128] = {0};
    size_t cap = 64 + next(65);
    return pack_record(&record, a, cap) ==
               CALL(F, decompiled, &record, b, cap) &&
           !memcmp(a, b, sizeof a);
}

typedef struct FakeShape {
    const void* const* vtable;
    double area;
    int sides;
} FakeShape;

static double fake_area(const FakeShape* shape) { return shape->area; }
static int fake_sides(const FakeShape* shape) { return shape->sides; }

static int test_total_area(void) {
    typedef double (*F)(const FakeShape* const*, size_t, int);
    typedef uint64_t (*Bits)(const FakeShape* const*, size_t, int);
    static const void* const vtable[] = {0, 0, fake_area, fake_sides};
    FakeShape shapes[6];
    const FakeShape* list[6];
    for (int i = 0; i < 6; i++) {
        shapes[i] = (FakeShape){vtable, next(100) / 4.0, (int)next(6)};
        list[i] = &shapes[i];
    }
    size_t size = next(7);
    int sides = (int)next(5);
    double a = CALL(F, original, list, size, sides), b;
#ifdef BITS
    uint64_t bits = CALL(Bits, decompiled, list, size, sides);
    memcpy(&b, &bits, sizeof b);
#else
    b = CALL(F, decompiled, list, size, sides);
#endif
    return a == b;
}

typedef struct {
    int32_t slots[8];
    size_t head, used;
} FakeRing;

static int test_ring_push(void) {
    typedef int (*F)(FakeRing*, int32_t);
    FakeRing a;
    fill(a.slots, sizeof a.slots);
    a.head = next(8), a.used = next(9);
    FakeRing b = a;
    int32_t value = (int32_t)next(UINT32_MAX);
    return CALL(F, original, &a, value) == CALL(F, decompiled, &b, value) &&
           !memcmp(&a, &b, sizeof a);
}

static int test_ring_drain(void) {
    typedef int (*F)(FakeRing*, int);
    FakeRing a;
    fill(a.slots, sizeof a.slots);
    a.head = next(8), a.used = next(9);
    FakeRing b = a;
    int count = (int)next((uint32_t)a.used + 1) - (int)next(2);
    return CALL(F, original, &a, count) == CALL(F, decompiled, &b, count) &&
           !memcmp(&a, &b, sizeof a);
}

static int test_weighted_sum(void) {
    typedef int64_t (*F)(const int32_t*, size_t, int32_t);
    int32_t items[10];
    for (int i = 0; i < 10; i++) items[i] = (int32_t)next(400) - 200;
    size_t size = next(11);
    int32_t limit = (int32_t)next(150);
    return CALL(F, original, items, size, limit) ==
           CALL(F, decompiled, items, size, limit);
}

static int test_fletcher32(void) {
    typedef uint32_t (*F)(const uint16_t*, size_t);
    uint16_t words[40];
    fill(words, sizeof words);
    size_t size = next(41);
    return CALL(F, original, words, size) == CALL(F, decompiled, words, size);
}

static int test_collatz_peak(void) {
    typedef uint64_t (*F)(uint64_t, uint32_t*);
    uint64_t start = (uint64_t)next(UINT32_MAX) << next(33);
    uint32_t a = 7, b = 7;
    return CALL(F, original, start, &a) == CALL(F, decompiled, start, &b) &&
           a == b;
}

static int test_month_days(void) {
    typedef uint32_t (*F)(size_t, _Bool);
    size_t month = 1 + next(12);
    _Bool leap = next(2);
    return CALL(F, original, month, leap) == CALL(F, decompiled, month, leap);
}

static uint8_t add_key(const uint8_t* key, uint8_t v) { return v + *key; }
static uint8_t xor_key(const uint8_t* key, uint8_t v) { return v ^ *key; }

static int test_encode_all(void) {
    typedef void (*F)(const void*, size_t, uint8_t*, size_t);
    static const void* const add[] = {0, 0, 0, add_key};
    static const void* const xor[] = {0, 0, 0, xor_key};
    uint8_t keys[3], a[16], b[16];
    fill(keys, sizeof keys);
    fill(a, sizeof a);
    memcpy(b, a, sizeof a);
    const void* codecs[6] = {&keys[0], add, &keys[1], xor, &keys[2], add};
    size_t used = next(4), size = next(17);
    CALL(F, original, codecs, used, a, size);
    CALL(F, decompiled, codecs, used, b, size);
    return !memcmp(a, b, sizeof a);
}

typedef struct Node {
    uint32_t tag, op;
    union {
        int64_t value;
        struct Node* left;
    };
    struct Node* right;
} Node;

static Node* random_node(Node** pool, int depth) {
    static const char ops[] = "+-*/";
    Node* node = (*pool)++;
    node->tag = depth ? next(3) : 0;
    if (node->tag == 0) {
        node->value = (int64_t)next(9) - 3;
        if (!next(8)) node->value = next(2) ? INT64_MIN : INT64_MAX;
        return node;
    }
    node->op = (uint32_t)ops[next(4)];
    node->left = random_node(pool, depth - 1);
    if (node->tag == 2) node->right = random_node(pool, depth - 1);
    return node;
}

static int test_expr_eval(void) {
    typedef void (*F)(void*, const Node*);
    typedef struct {
        uint8_t failed, error;
        int64_t value;
    } Result;
    Node nodes[32], *pool = nodes;
    Node* root = random_node(&pool, 3);
    Result a = {0}, b = {0};
    CALL(F, original, &a, root);
    CALL(F, decompiled, &b, root);
    return a.failed == b.failed &&
           (a.failed ? a.error == b.error : a.value == b.value);
}

static int test_obf_checksum(void) {
    typedef uint32_t (*F)(const uint8_t*, size_t);
    uint8_t data[32];
    fill(data, sizeof data);
    size_t size = next(33);
    return CALL(F, original, data, size) == CALL(F, decompiled, data, size);
}

static int test_obf_classify(void) {
    typedef int (*F)(int32_t);
    int32_t value = (int32_t)next(UINT32_MAX) - (int32_t)next(UINT32_MAX);
    return CALL(F, original, value) == CALL(F, decompiled, value);
}

static int test_obf_decode(void) {
    typedef int (*F)(char*, size_t);
    char a[16] = {0}, b[16] = {0};
    size_t cap = next(17);
    return CALL(F, original, a, cap) == CALL(F, decompiled, b, cap) &&
           !memcmp(a, b, sizeof a);
}

int main(int argc, char** argv) {
    volatile int equal = 0, stopped = 0, crashed = 0;
    if (argc != 2) return 2;
    map_image(argv[1]);
    signal(SIGSEGV, on_crash);
    signal(SIGILL, on_crash);
    if (!freopen("sample.err", "w", stderr)) return 2;

    for (volatile int i = 0; i < ROUNDS; i++) {
        int reason = setjmp(escape);
        if (reason == 0) equal += TEST();
        stopped += reason == 1;
        crashed += reason == 2;
        if (crashed > 50) break;
    }
    printf("equal %d of %d, stopped %d, crashed %d\n", equal, ROUNDS, stopped,
           crashed);
    return equal != ROUNDS;
}
