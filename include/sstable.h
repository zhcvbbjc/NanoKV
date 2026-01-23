// include/sstable.h（简化版，无 Reader）
#ifndef NANO_KV_SSTABLE_H
#define NANO_KV_SSTABLE_H

#include "../util/slice.h"
#include "../util/status.h"
#include <string>
#include <vector>

namespace NanoKV {

class SSTable {
public:
    // 创建 SSTable（自动包含 Bloom Filter）
    static Status Create(
        const std::string& filename,
        const std::vector<std::pair<std::string, std::string>>& entries);

    // 读取 key（可选启用 Bloom Filter 快速跳过）
    static Status Read(
        const std::string& filename,
        const Slice& key,
        std::string* value,
        bool* found,
        bool use_bloom = true); // ← 新增参数，默认启用 BF
};

} // namespace NanoKV

#endif