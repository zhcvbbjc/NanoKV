// include/memtable.h
#ifndef NANO_KV_MEMTABLE_H
#define NANO_KV_MEMTABLE_H

#include "../util/slice.h"
#include "../util/status.h"
#include <map>
#include <string>
#include <vector>

namespace NanoKV {

class MemTable {
public:
    MemTable() = default;

    void Put(const Slice& key, const Slice& value) {
        table_[key.ToString()] = value.ToString();
    }

    void Delete(const Slice& key) {
        table_[key.ToString()] = ""; // 或者用特殊标记如 "__TOMBSTONE__"
    }

    bool Get(const Slice& key, std::string* value) {
        auto it = table_.find(key.ToString());
        if (it == table_.end()) return false;
        
        // 如果 value 是空（tombstone），视为不存在
        if (it->second.empty()) {
            return false; // ← 关键！
        }
        
        *value = it->second;
        return true;
    }

    size_t ApproximateMemoryUsage() const {
        size_t total = 0;
        for (const auto& kv : table_) {
            total += kv.first.size() + kv.second.size();
        }
        return total;
    }

    // 返回所有键值对（用于 flush 到 SSTable）
    std::vector<std::pair<std::string, std::string>> Entries() const {
        std::vector<std::pair<std::string, std::string>> result;
        for (const auto& kv : table_) {
            result.emplace_back(kv.first, kv.second);
        }
        // 按 key 排序（std::map 已有序）
        return result;
    }

private:
    std::map<std::string, std::string> table_;
};

} // namespace NanoKV

#endif // NANO_KV_MEMTABLE_H