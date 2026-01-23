// include/sstable.h
#ifndef NANO_KV_SSTABLE_H
#define NANO_KV_SSTABLE_H

#include "../util/status.h"
#include "../util/slice.h"
#include <string>
#include <map>
#include <vector>

namespace NanoKV {

class SSTable {
public:
    // 构建 SSTable 文件
    static Status Create(const std::string& filename, 
                         const std::vector<std::pair<std::string, std::string>>& entries);

    // 从 SSTable 查找 key
    static Status Read(const std::string& filename, const Slice& key, std::string* value, bool* found);

private:
    SSTable() = delete;
};

} // namespace NanoKV


#endif // NANO_KV_SSTABLE_H