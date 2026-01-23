// src/sstable.cpp
#include "../include/sstable.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace NanoKV {

// 简单二进制格式: [num_entries(4B)][key_size(4B)][key][value_size(4B)][value]...
Status SSTable::Create(const std::string& filename,
                       const std::vector<std::pair<std::string, std::string>>& entries) {
    FILE* file = fopen(filename.c_str(), "wb");
    if (!file) {
        return Status::IOError("Cannot create SSTable: " + filename);
    }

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

    fclose(file);
    return Status::OK();
}

Status SSTable::Read(const std::string& filename, const Slice& key, std::string* value, bool* found) {
    *found = false;
    FILE* file = fopen(filename.c_str(), "rb");
    if (!file) {
        return Status::IOError("Cannot open SSTable: " + filename);
    }

    uint32_t num_entries;
    if (fread(&num_entries, sizeof(uint32_t), 1, file) != 1) {
        fclose(file);
        return Status::Corruption("Bad SSTable header");
    }

    char key_buf[1024], val_buf[1024];
    for (uint32_t i = 0; i < num_entries; ++i) {
        uint32_t ksize, vsize;
        if (fread(&ksize, sizeof(uint32_t), 1, file) != 1) break;
        if (ksize > sizeof(key_buf)) break;
        if (fread(key_buf, 1, ksize, file) != ksize) break;

        if (fread(&vsize, sizeof(uint32_t), 1, file) != 1) break;
        if (vsize > sizeof(val_buf)) break;
        if (fread(val_buf, 1, vsize, file) != vsize) break;

        if (Slice(key_buf, ksize) == key) {
            *value = std::string(val_buf, vsize);
            *found = true;
            break;
        }
    }

    fclose(file);
    return Status::OK();
}

} // namespace NanoKV