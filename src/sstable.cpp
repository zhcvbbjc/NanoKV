// src/sstable.cpp（简化版，无 Reader）
#include "../include/sstable.h"
#include "../include/bloom.h"   // ← 需要 BloomFilter
#include <cstdio>
#include <cstring>
#include <vector>

namespace NanoKV {

static const uint64_t kMagicNumber = 0x4E414E4F4B560001ULL; // "NANOKV\0\1"

Status SSTable::Create(
    const std::string& filename,
    const std::vector<std::pair<std::string, std::string>>& entries) {
    
    FILE* file = fopen(filename.c_str(), "wb");
    if (!file) return Status::IOError("Cannot create SSTable: " + filename);

    fwrite(&kMagicNumber, sizeof(kMagicNumber), 1, file);

    uint32_t num = static_cast<uint32_t>(entries.size());
    fwrite(&num, sizeof(uint32_t), 1, file);

    for (const auto& kv : entries) {
        uint32_t ksize = static_cast<uint32_t>(kv.first.size());
        uint32_t vsize = static_cast<uint32_t>(kv.second.size());
        fwrite(&ksize, sizeof(uint32_t), 1, file);
        fwrite(kv.first.data(), 1, ksize, file);
        fwrite(&vsize, sizeof(uint32_t), 1, file);
        fwrite(kv.second.data(), 1, vsize, file);
    }

    // 构建并写入 Bloom Filter
    std::vector<char> bloom_data;
    if (!entries.empty()) {
        BloomFilter bloom(10); // 10 bits per key
        for (const auto& kv : entries) {
            bloom.Add(kv.first);
        }
        bloom.WriteTo(&bloom_data);
    }

    uint64_t bloom_size = bloom_data.size();
    fwrite(&bloom_size, sizeof(bloom_size), 1, file);
    if (bloom_size > 0) {
        fwrite(bloom_data.data(), 1, bloom_size, file);
    }

    fclose(file);
    return Status::OK();
}

// 辅助函数：从文件末尾读取 Bloom Filter
static bool LoadBloomFilterFromFile(const std::string& filename, BloomFilter* bloom) {
    FILE* file = fopen(filename.c_str(), "rb");
    if (!file) return false;

    // 跳到 magic + num_entries + 所有 KV 数据之后
    uint64_t magic;
    if (fread(&magic, sizeof(magic), 1, file) != 1 || magic != kMagicNumber) {
        fclose(file);
        return false;
    }

    uint32_t num;
    if (fread(&num, sizeof(num), 1, file) != 1) {
        fclose(file);
        return false;
    }

    // 跳过所有 KV 对
    for (uint32_t i = 0; i < num; ++i) {
        uint32_t ksize, vsize;
        if (fread(&ksize, sizeof(ksize), 1, file) != 1) break;
        fseek(file, ksize, SEEK_CUR);
        if (fread(&vsize, sizeof(vsize), 1, file) != 1) break;
        fseek(file, vsize, SEEK_CUR);
    }

    // 读取 Bloom Filter 大小
    uint64_t bloom_size;
    if (fread(&bloom_size, sizeof(bloom_size), 1, file) != 1 || bloom_size == 0) {
        fclose(file);
        return false;
    }

    std::vector<char> buf(bloom_size);
    if (fread(buf.data(), 1, bloom_size, file) != bloom_size) {
        fclose(file);
        return false;
    }

    *bloom = BloomFilter::ReadFrom(buf.data(), bloom_size);
    fclose(file);
    return true;
}

Status SSTable::Read(
    const std::string& filename,
    const Slice& key,
    std::string* value,
    bool* found,
    bool use_bloom) {
    
    *found = false;

    // ✅ Bloom Filter 快速路径
    if (use_bloom) {
        BloomFilter bloom(10); // dummy，会被覆盖
        if (LoadBloomFilterFromFile(filename, &bloom)) {
            if (!bloom.MayContain(key)) {
                return Status::OK(); // 一定不存在，直接返回
            }
        }
        // 如果加载失败，继续正常读取（降级）
    }

    // 正常读取 SSTable
    FILE* file = fopen(filename.c_str(), "rb");
    if (!file) return Status::IOError("Cannot open SSTable: " + filename);

    uint64_t magic;
    fread(&magic, sizeof(magic), 1, file);
    if (magic != kMagicNumber) {
        fclose(file);
        return Status::Corruption("Bad magic number");
    }

    uint32_t num;
    fread(&num, sizeof(num), 1, file);

    char key_buf[1024], val_buf[1024];
    for (uint32_t i = 0; i < num; ++i) {
        uint32_t ksize, vsize;
        if (fread(&ksize, sizeof(ksize), 1, file) != 1) break;
        if (ksize > sizeof(key_buf)) break;
        if (fread(key_buf, 1, ksize, file) != ksize) break;

        if (fread(&vsize, sizeof(vsize), 1, file) != 1) break;
        if (vsize > sizeof(val_buf)) break;
        if (fread(val_buf, 1, vsize, file) != vsize) break;

        if (Slice(key_buf, ksize) == key) {
            if (vsize == 0) {
                *found = false; // ← tombstone
            } else {
                *value = std::string(val_buf, vsize);
                *found = true;
            }
            break;
        }
    }
    fclose(file);
    return Status::OK();
}

} // namespace NanoKV