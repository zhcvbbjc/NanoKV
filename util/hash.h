// util/hash.h
#ifndef NANO_KV_HASH_H
#define NANO_KV_HASH_H

#include <cstdint>
#include <string>

namespace NanoKV {

// 简单哈希函数（来自 LevelDB）
uint32_t Hash(const char* data, size_t n, uint32_t seed);

inline uint32_t BloomHash(const std::string& key) {
    return Hash(key.data(), key.size(), 0xbc9f1d34);
}

} // namespace NanoKV

#endif