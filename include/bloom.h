// include/bloom.h
#ifndef NANO_KV_BLOOM_H
#define NANO_KV_BLOOM_H

#include <string>
#include <vector>
#include "../util/slice.h"

namespace NanoKV {

class BloomFilter {
public:
    explicit BloomFilter(int bits_per_key);
    void Add(const Slice& key);
    bool MayContain(const Slice& key) const;

    // 序列化
    void WriteTo(std::vector<char>* dst) const;
    static BloomFilter ReadFrom(const char* data, size_t len);

private:
    size_t k_;               // 哈希函数个数
    std::vector<unsigned char> bits_;
};

} // namespace NanoKV

#endif