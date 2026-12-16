// Maps a stripped sample at its own addresses, so that its original machine
// code can be called and its constants read.
#include "image.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <elf.h>
#include <sys/mman.h>
#endif

static uint8_t* read_file(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) abort();
    fseek(file, 0, SEEK_END);
    size_t size = (size_t)ftell(file);
    rewind(file);

    uint8_t* data = malloc(size);
    if (!data || fread(data, 1, size, file) != size) abort();
    fclose(file);
    return data;
}

#ifdef _WIN32
void map_image(const char* path) {
    uint8_t* data = read_file(path);
    IMAGE_DOS_HEADER* dos = (void*)data;
    IMAGE_NT_HEADERS64* nt = (void*)(data + dos->e_lfanew);
    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    void* want = (void*)(uintptr_t)nt->OptionalHeader.ImageBase;

    uint8_t* base =
        VirtualAlloc(want, nt->OptionalHeader.SizeOfImage,
                     MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (base != want) abort();
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
        memcpy(base + section->VirtualAddress, data + section->PointerToRawData,
               min(section->SizeOfRawData, section->Misc.VirtualSize));
}
#else
void map_image(const char* path) {
    uint8_t* data = read_file(path);
    Elf64_Ehdr* header = (void*)data;
    Elf64_Phdr* part = (void*)(data + header->e_phoff);

    for (int i = 0; i < header->e_phnum; i++, part++) {
        if (part->p_type != PT_LOAD) continue;
        uintptr_t start = part->p_vaddr & ~(uintptr_t)4095;
        size_t size = part->p_vaddr + part->p_memsz - start;
        void* got =
            mmap((void*)start, size, PROT_READ | PROT_WRITE | PROT_EXEC,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (got != (void*)start) abort();
        memcpy((void*)part->p_vaddr, data + part->p_offset, part->p_filesz);
    }
}
#endif
