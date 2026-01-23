// util/hash.cpp
#include "hash.h"

namespace NanoKV {

// Fowler–Noll–Vo hash (FNV-1a variant)
uint32_t Hash(const char* data, size_t n, uint32_t seed) {
    uint32_t h = seed;
    for (size_t i = 0; i < n; ++i) {
        h ^= static_cast<uint32_t>(data[i]);
        h *= 0x1000193; // FNV prime
    }
    return h;
}

} // namespace NanoKV