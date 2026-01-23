// src/bloom.cpp
#include "../include/bloom.h"
#include "../util/hash.h"
#include <cmath>
#include <cstring>

namespace NanoKV {

BloomFilter::BloomFilter(int bits_per_key)
    : k_(0) {
    if (bits_per_key <= 0) bits_per_key = 1;
    double ln2 = 0.6931471805599453;
    k_ = static_cast<size_t>(bits_per_key * ln2);

    if (k_ < 1) k_ = 1;
    if (k_ > 30) k_ = 30; // 安全上限
}

void BloomFilter::Add(const Slice& key) {
    if (bits_.empty()) return;

    uint32_t hash = BloomHash(key.ToString());
    uint32_t delta = (hash >> 17) | (hash << 15); // 循环移位
    for (size_t i = 0; i < k_; ++i) {
        uint32_t bitpos = hash % (bits_.size() * 8);
        bits_[bitpos / 8] |= (1 << (bitpos % 8));
        hash += delta;
    }
}

bool BloomFilter::MayContain(const Slice& key) const {
    if (bits_.empty()) return true; // 兜底

    uint32_t hash = BloomHash(key.ToString());
    uint32_t delta = (hash >> 17) | (hash << 15);
    for (size_t i = 0; i < k_; ++i) {
        uint32_t bitpos = hash % (bits_.size() * 8);
        if ((bits_[bitpos / 8] & (1 << (bitpos % 8))) == 0) {
            return false;
        }
        hash += delta;
    }
    return true;
}

void BloomFilter::WriteTo(std::vector<char>* dst) const {
    dst->push_back(static_cast<char>(k_));
    size_t bytes = bits_.size();
    dst->insert(dst->end(), reinterpret_cast<const char*>(&bytes), 
                reinterpret_cast<const char*>(&bytes) + sizeof(bytes));
    dst->insert(dst->end(), bits_.begin(), bits_.end());
}

BloomFilter BloomFilter::ReadFrom(const char* data, size_t len) {
    if (len < sizeof(size_t) + 1) return BloomFilter(1);
    
    size_t pos = 0;
    uint8_t k = static_cast<uint8_t>(data[pos++]);
    size_t bytes;
    memcpy(&bytes, data + pos, sizeof(bytes));
    pos += sizeof(bytes);

    BloomFilter bf(1);
    bf.k_ = k;
    if (pos + bytes <= len) {
        bf.bits_.assign(data + pos, data + pos + bytes);
    }
    return bf;
}

} // namespace NanoKV