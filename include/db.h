// include/db.h
#ifndef NANO_KV_DB_H
#define NANO_KV_DB_H

#include "../util/status.h"
#include "../util/slice.h"
#include <string>
#include <map>

namespace NanoKV {

class DB {
public:
    virtual ~DB() = default;

    // 核心接口
    virtual Status Put(const Slice& key, const Slice& value) = 0;
    virtual Status Get(const Slice& key, std::string* value) = 0;
    virtual Status Delete(const Slice& key) = 0;

    // 工厂方法：创建一个内存数据库
    static Status Open(const std::string& dbname, DB** db);
};

} // namespace NanoKV

#endif // NANO_KV_DB_H