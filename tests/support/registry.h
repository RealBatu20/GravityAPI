// SPDX-License-Identifier: MIT
#pragma once
#include "gravityapi/engine/Engine.h"
#include <cstdlib>
#include <vector>
using gravityapi::engine::field;

/// An entt registry with the layout Engine.cpp reads; the game's functions read the same memory.
struct Registry {
    alignas(16) char raw[0x400]{};
    std::vector<std::uint64_t> buckets;
    std::vector<char> nodes;
    std::vector<char *> pools;
    explicit Registry(size_t n = 64) : buckets(n, ~0ull) { nodes.reserve(32 * 256); sync(); }
    void sync() {
        field<void *>(raw, 0x38) = buckets.data();
        field<void *>(raw, 0x40) = field<void *>(raw, 0x48) = buckets.data() + buckets.size();
        field<void *>(raw, 0x50) = nodes.data();
        field<void *>(raw, 0x58) = field<void *>(raw, 0x60) = nodes.data() + nodes.size();
    }
    char *pool(std::uint32_t number, size_t size) {
        for (size_t i = 0; i < nodes.size(); i += 32) if (field<std::uint32_t>(nodes.data() + i, 8) == number) return field<char *>(nodes.data() + i, 0x10);
        char *p = (char *)calloc(1, 0x100);
        auto **sparse = (std::uint32_t **)calloc(128, 8);
        for (int i = 0; i < 128; i++) { sparse[i] = (std::uint32_t *)malloc(2048 * 4); memset(sparse[i], 0xff, 2048 * 4); }
        field<void *>(p, 8) = sparse; field<void *>(p, 0x10) = field<void *>(p, 0x18) = sparse + 128;
        auto **pages = (char **)calloc(8, 8);
        for (int i = 0; i < 8; i++) pages[i] = (char *)calloc(128, size ? size : 1);
        field<void *>(p, 0x50) = pages; field<void *>(p, 0x58) = field<void *>(p, 0x60) = pages + 8;
        const size_t at = nodes.size();
        nodes.resize(at + 32);
        auto &b = buckets[number & (buckets.size() - 1)];
        field<std::uint64_t>(nodes.data() + at, 0) = b;
        field<std::uint32_t>(nodes.data() + at, 8) = number;
        field<void *>(nodes.data() + at, 0x10) = p;
        b = at / 32;
        sync();
        return p;
    }
    char *put(std::uint32_t number, size_t size, std::uint32_t e, std::uint32_t dense) {
        char *p = pool(number, size);
        field<std::uint32_t **>(p, 8)[e >> 11 & 0x7f][e & 0x7ff] = dense | (e & 0xfffc0000);
        return field<char **>(p, 0x50)[dense >> 7] + (dense & 0x7f) * size;
    }
};
