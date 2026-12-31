// SPDX-License-Identifier: MIT
// Loads the real libminecraftpe.so into a static arm64 test program (run with qemu-aarch64 -static).
// Data and code are the game's; imports it needs are given by the program, everything else stops with its name.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <elf.h>
#include <fcntl.h>
#include <map>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

inline std::uintptr_t loadGame(const char *path, const std::map<std::string, void *> &imports) {
    const int fd = open(path, O_RDONLY);
    struct stat st{};
    if (fd < 0 || fstat(fd, &st)) { perror(path); exit(2); }
    const char *file = (const char *)mmap(nullptr, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    const auto *eh = (const Elf64_Ehdr *)file;
    const auto *ph = (const Elf64_Phdr *)(file + eh->e_phoff);
    std::uintptr_t top = 0;
    for (int i = 0; i < eh->e_phnum; i++) if (ph[i].p_type == PT_LOAD) top = std::max(top, (std::uintptr_t)(ph[i].p_vaddr + ph[i].p_memsz));
    char *base = (char *)mmap(nullptr, top + 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    const Elf64_Dyn *dyn = nullptr;
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_DYNAMIC) dyn = (const Elf64_Dyn *)(base + ph[i].p_vaddr);
        if (ph[i].p_type != PT_LOAD) continue;
        const std::uintptr_t v = ph[i].p_vaddr & ~0xfffull, o = ph[i].p_offset & ~0xfffull;
        if ((ph[i].p_vaddr & 0xfff) == (ph[i].p_offset & 0xfff))
            mmap(base + v, ph[i].p_filesz + (ph[i].p_vaddr - v), PROT_READ | PROT_WRITE | (ph[i].p_flags & PF_X ? PROT_EXEC : 0), MAP_PRIVATE | MAP_FIXED, fd, (off_t)o);
        else memcpy(base + ph[i].p_vaddr, file + ph[i].p_offset, ph[i].p_filesz);
        const std::uintptr_t end = ph[i].p_vaddr + ph[i].p_filesz; // .bss
        if (ph[i].p_memsz > ph[i].p_filesz) memset(base + end, 0, (4096 - (end & 0xfff)) & 0xfff);
    }
    const Elf64_Sym *sym = nullptr;
    const char *str = nullptr;
    std::uintptr_t rela[2]{}, size[2]{};
    for (; dyn->d_tag; dyn++) {
        if (dyn->d_tag == DT_SYMTAB) sym = (const Elf64_Sym *)(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_STRTAB) str = base + dyn->d_un.d_ptr;
        if (dyn->d_tag == DT_RELA) rela[0] = dyn->d_un.d_ptr;
        if (dyn->d_tag == DT_RELASZ) size[0] = dyn->d_un.d_val;
        if (dyn->d_tag == DT_JMPREL) rela[1] = dyn->d_un.d_ptr;
        if (dyn->d_tag == DT_PLTRELSZ) size[1] = dyn->d_un.d_val;
    }
    auto *stubs = (std::uint32_t *)mmap(nullptr, 1 << 20, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    std::map<std::string, void *> missing;
    for (int k = 0; k < 2; k++) {
        const auto *r = (const Elf64_Rela *)(base + rela[k]);
        for (size_t i = 0; i < size[k] / sizeof *r; i++) {
            const auto type = ELF64_R_TYPE(r[i].r_info);
            auto *at = (std::uintptr_t *)(base + r[i].r_offset);
            if (type == R_AARCH64_RELATIVE) { *at = (std::uintptr_t)base + (std::uintptr_t)r[i].r_addend; continue; }
            if (type != R_AARCH64_JUMP_SLOT && type != R_AARCH64_GLOB_DAT && type != R_AARCH64_ABS64) continue;
            const auto &s = sym[ELF64_R_SYM(r[i].r_info)];
            const char *n = str + s.st_name;
            if (const auto f = imports.find(n); f != imports.end()) { *at = (std::uintptr_t)f->second; continue; }
            if (s.st_shndx) { *at = (std::uintptr_t)base + s.st_value + (std::uintptr_t)r[i].r_addend; continue; }
            void *&p = missing[n];
            if (!p) { // ldr x0, name; ldr x1, stop; br x1
                p = stubs;
                stubs[0] = 0x58000080; stubs[1] = 0x580000a1; stubs[2] = 0xd61f0020; stubs[3] = 0xd503201f;
                *(const char **)(stubs + 4) = strdup(n);
                *(void (**)(const char *))(stubs + 6) = [](const char *name) { fprintf(stderr, "import used: %s\n", name); _exit(3); };
                stubs += 8;
            }
            *at = (std::uintptr_t)p;
        }
    }
    __builtin___clear_cache((char *)base, (char *)base + 4096);
    return (std::uintptr_t)base;
}
