#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "miniz.h"

#define KEEP __attribute__((noinline))
#define BUCKETS 16

enum {
    OP_PUSH,
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_XOR,
    OP_SHL,
    OP_DUP,
    OP_JNZ,
    OP_HALT
};

typedef struct Entry {
    struct Entry* next;
    char* key;
    int32_t value;
    uint32_t hits;
} Entry;

typedef struct {
    Entry* buckets[BUCKETS];
    size_t count;
} Table;

typedef struct {
    uint16_t id;
    uint8_t kind;
    double score;
    char name[24];
} Record;

typedef int (*Compare)(const void*, const void*);

KEEP uint32_t crc32c_update(uint32_t crc, const uint8_t* data, size_t len) {
    crc = ~crc;
    while (len--) {
        crc ^= *data++;
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0x82F63B78u & -(crc & 1));
    }
    return ~crc;
}

KEEP int parse_duration(const char* text, uint32_t* seconds) {
    uint32_t total = 0;
    if (!*text) return -1;

    while (*text) {
        uint32_t number = 0;
        if (*text < '0' || *text > '9') return -2;
        while (*text >= '0' && *text <= '9')
            number = number * 10 + (uint32_t)(*text++ - '0');

        switch (*text++) {
            case 'd': total += number * 86400; break;
            case 'h': total += number * 3600; break;
            case 'm': total += number * 60; break;
            case 's': total += number; break;
            default: return -3;
        }
    }

    *seconds = total;
    return 0;
}

KEEP int vm_run(const uint8_t* code, size_t len, int32_t* result) {
    // Over 40 lines: one case per opcode, kept whole to give a jump table.
    int32_t stack[32];
    size_t pc = 0, steps = 0;
    int sp = 0;

    while (pc < len && steps++ < 10000) {
        uint8_t op = code[pc++];
        if (op >= OP_ADD && op <= OP_SHL && sp < 2) return -1;
        if ((op == OP_DUP || op == OP_JNZ || op == OP_HALT) && sp < 1)
            return -1;
        if ((op == OP_PUSH || op == OP_DUP) && sp >= 32) return -2;

        switch (op) {
            case OP_PUSH:
                if (pc >= len) return -3;
                stack[sp++] = (int8_t)code[pc++];
                break;
            case OP_ADD:
                sp--;
                stack[sp - 1] += stack[sp];
                break;
            case OP_SUB:
                sp--;
                stack[sp - 1] -= stack[sp];
                break;
            case OP_MUL:
                sp--;
                stack[sp - 1] *= stack[sp];
                break;
            case OP_XOR:
                sp--;
                stack[sp - 1] ^= stack[sp];
                break;
            case OP_SHL:
                sp--;
                stack[sp - 1] <<= stack[sp] & 31;
                break;
            case OP_DUP:
                stack[sp] = stack[sp - 1];
                sp++;
                break;
            case OP_JNZ:
                if (pc >= len) return -3;
                pc = stack[--sp] ? code[pc] : pc + 1;
                break;
            case OP_HALT: *result = stack[sp - 1]; return 0;
            default: return -4;
        }
    }
    return -5;
}

KEEP Entry* table_put(Table* table, const char* key, int32_t value) {
    uint32_t hash = 2166136261u;
    for (const char* p = key; *p; p++) hash = (hash ^ (uint8_t)*p) * 16777619u;

    Entry** slot = &table->buckets[hash % BUCKETS];
    for (Entry* e = *slot; e; e = e->next) {
        if (strcmp(e->key, key) == 0) {
            e->value = value;
            e->hits++;
            return e;
        }
    }

    Entry* entry = malloc(sizeof *entry);
    if (!entry) return NULL;
    size_t size = strlen(key) + 1;
    entry->key = malloc(size);
    if (!entry->key) {
        free(entry);
        return NULL;
    }
    memcpy(entry->key, key, size);
    entry->value = value;
    entry->hits = 1;
    entry->next = *slot;
    *slot = entry;
    table->count++;
    return entry;
}

KEEP void sort_items(int32_t* items, size_t count, Compare compare) {
    for (size_t i = 1; i < count; i++) {
        int32_t moving = items[i];
        size_t j = i;
        while (j > 0 && compare(&items[j - 1], &moving) > 0) {
            items[j] = items[j - 1];
            j--;
        }
        items[j] = moving;
    }
}

KEEP double variance(const double* values, size_t count) {
    double mean = 0, sum = 0;
    if (count < 2) return 0;

    for (size_t i = 0; i < count; i++) mean += values[i];
    mean /= (double)count;

    for (size_t i = 0; i < count; i++)
        sum += (values[i] - mean) * (values[i] - mean);
    return sum / (double)(count - 1);
}

KEEP int pack_record(const Record* rec, uint8_t* out, size_t cap) {
    uint8_t raw[64] = {0};
    raw[0] = (uint8_t)(rec->id >> 8);
    raw[1] = (uint8_t)rec->id;
    raw[2] = rec->kind;
    memcpy(raw + 3, &rec->score, sizeof rec->score);
    memcpy(raw + 11, rec->name, sizeof rec->name);

    mz_ulong size = (mz_ulong)cap - 4;
    if (cap < 8 || mz_compress2(out + 4, &size, raw, sizeof raw, 9) != MZ_OK) {
        fprintf(stderr, "pack_record: cannot compress id=%u\n", rec->id);
        return -1;
    }

    uint32_t crc = crc32c_update(0, out + 4, size);
    memcpy(out, &crc, sizeof crc);
    return (int)size + 4;
}

static int ascending(const void* a, const void* b) {
    int32_t x = *(const int32_t*)a, y = *(const int32_t*)b;
    return (x > y) - (x < y);
}

static int descending(const void* a, const void* b) { return ascending(b, a); }

static void print_sorted(int argc, char** argv) {
    int32_t items[64];
    double values[64];
    size_t count = 0;
    for (int i = 2; i < argc && count < 64; i++, count++) {
        items[count] = atoi(argv[i]);
        values[count] = atof(argv[i]);
    }

    sort_items(items, count, argv[1][0] == 'a' ? ascending : descending);
    for (size_t i = 0; i < count; i++) printf("%d ", (int)items[i]);
    printf("| variance %.4f\n", variance(values, count));
}

int main(int argc, char** argv) {
    static const uint8_t program[] = {OP_PUSH, 7, OP_PUSH, 6,      OP_MUL,
                                      OP_PUSH, 2, OP_SHL,  OP_HALT};
    if (argc < 3) {
        fprintf(stderr, "usage: %s <a|d|1h30m> <items...>\n", argv[0]);
        return 2;
    }

    uint32_t seconds = 0;
    int status = parse_duration(argv[1], &seconds);
    printf("duration %d %u\n", status, seconds);
    print_sorted(argc, argv);

    Table table = {0};
    for (int i = 1; i < argc; i++) table_put(&table, argv[i], i);
    printf("table %zu\n", table.count);

    int32_t result = 0;
    status = vm_run(program, sizeof program, &result);
    printf("vm %d %d\n", status, (int)result);

    Record record = {.id = (uint16_t)argc, .kind = 3, .score = 1.5};
    strncpy(record.name, argv[1], sizeof record.name - 1);
    uint8_t packed[128];
    int size = pack_record(&record, packed, sizeof packed);
    printf("packed %d crc %08x\n", size, crc32c_update(0, packed, 4));
    return 0;
}
