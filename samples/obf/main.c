// Hand-obfuscated by common techniques, to see how each decompiler copes:
// control-flow flattening, opaque predicates, mixed boolean arithmetic and
// an xor-encoded string. Behavior is ordinary and deterministic from argv.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define KEEP __attribute__((noinline))

// MBA identities, each exactly its plain operator at 32 bits.
static inline uint32_t mba_add(uint32_t a, uint32_t b) {
    return (a ^ b) + 2u * (a & b);
}

static inline uint32_t mba_xor(uint32_t a, uint32_t b) {
    return (a | b) - (a & b);
}

// n * n - n is always even, so the guarded branch always runs; a decompiler
// that cannot prove it must keep the dead else.
static inline int opaque_true(uint32_t n) { return ((n * n - n) & 1u) == 0; }

KEEP uint32_t obf_checksum(const uint8_t* data, size_t len) {
    uint32_t hash = 0x811c9dc5u;
    size_t index = 0;
    // volatile so -O2 keeps the dispatcher: a real flattened control flow.
    volatile int state = 1;

    while (state) {
        switch (state) {
            case 1:
                state = index < len ? 2 : 0;
                break;
            case 2:
                if (opaque_true(hash)) {
                    hash = mba_xor(hash, data[index]);
                    state = 3;
                } else {
                    hash = ~hash;  // dead: opaque_true is always true
                    state = 3;
                }
                break;
            case 3:
                hash = mba_add(hash * 16777619u, index & 0xff);
                index++;
                state = 1;
                break;
        }
    }
    return hash;
}

KEEP int obf_classify(int32_t value) {
    int bucket = 0;
    uint32_t v = (uint32_t)value;

    for (int round = 0; round < 3; round++) {
        if (opaque_true(v + round)) {
            if (value < 0) {
                bucket = mba_add(bucket, 1);
            } else if (value == 0) {
                bucket = mba_add(bucket, 10);
            } else {
                bucket = mba_add(bucket, 100);
            }
        }
        v = mba_xor(v, 0x5bd1e995u);
    }
    return bucket;
}

KEEP int obf_decode(char* out, size_t cap) {
    // "reverse" xor 0x42, decoded at runtime so the plain string is not in
    // the binary.
    static const uint8_t cipher[] = {0x30, 0x27, 0x34, 0x27, 0x30, 0x31, 0x27};
    size_t count = sizeof cipher;
    if (cap <= count) return -1;

    for (size_t i = 0; i < count; i++) out[i] = (char)(cipher[i] ^ 0x42);
    out[count] = 0;
    return (int)count;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <text> [number]\n", argv[0]);
        return 2;
    }

    uint32_t sum = obf_checksum((const uint8_t*)argv[1], strlen(argv[1]));
    int bucket = obf_classify(argc > 2 ? atoi(argv[2]) : argc);
    char word[16];
    int size = obf_decode(word, sizeof word);

    printf("checksum %08x\n", sum);
    printf("bucket %d\n", bucket);
    printf("decoded %d %s\n", size, word);
    return 0;
}
