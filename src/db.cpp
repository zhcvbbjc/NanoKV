// src/db.cpp
#include "../include/db.h"
#include "../include/wal.h"
#include <map>
#include <string>

namespace NanoKV {

// 前向声明回调函数
static bool ReplayCallback(void* arg, char type, const Slice& key, const Slice& value);

class MemDB : public DB {
public:
    explicit MemDB(WAL* wal) : wal_(wal) {
        // 构造时立即重放 WAL 恢复状态
        Status s = wal_->Replay(&map_, ReplayCallback);
        // 注意：真实项目中应处理错误，这里简化
    }

    ~MemDB() override {
        delete wal_;
    }

    Status Put(const Slice& key, const Slice& value) override {
        Status s = wal_->AppendPut(key, value);
        if (!s.ok()) return s;
        s = wal_->Sync();
        if (!s.ok()) return s;

        map_[key.ToString()] = value.ToString();
        return Status::OK();
    }

    Status Get(const Slice& key, std::string* value) override {
        auto it = map_.find(key.ToString());
        if (it == map_.end()) {
            return Status::NotFound("Key not found");
        }
        *value = it->second;
        return Status::OK();
    }

    Status Delete(const Slice& key) override {
        Status s = wal_->AppendDelete(key);
        if (!s.ok()) return s;
        s = wal_->Sync();
        if (!s.ok()) return s;

        auto it = map_.find(key.ToString());
        if (it == map_.end()) {
            return Status::NotFound("Key not found");
        }
        map_.erase(it);
        return Status::OK();
    }

private:
    std::map<std::string, std::string> map_;
    WAL* wal_;
};

// 回调函数定义（必须在命名空间内，且在类定义之后）
static bool ReplayCallback(void* arg, char type, const Slice& key, const Slice& value) {
    auto* memtable = static_cast<std::map<std::string, std::string>*>(arg);
    if (type == 0x01) { // Put
        (*memtable)[key.ToString()] = value.ToString();
    } else if (type == 0x02) { // Delete
        memtable->erase(key.ToString());
    }
    return true;
}

Status DB::Open(const std::string& dbname, DB** db) {
    std::string wal_file = dbname + "/LOG";
    WAL* wal;
    Status s = WAL::Open(wal_file, &wal);
    if (!s.ok()) {
        return s;
    }

    *db = new MemDB(wal);
    return Status::OK();
}

} // namespace NanoKV