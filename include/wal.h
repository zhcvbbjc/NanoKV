// include/wal.h
#ifndef NANO_KV_WAL_H
#define NANO_KV_WAL_H

#include "../util/status.h"
#include "../util/slice.h"
#include <string>
#include <vector>

namespace NanoKV {

class WAL {
public:
    // 打开或创建 WAL 文件
    static Status Open(const std::string& filename, WAL** wal);

    ~WAL();

    // 追加一条 Put 记录
    Status AppendPut(const Slice& key, const Slice& value);

    // 追加一条 Delete 记录
    Status AppendDelete(const Slice& key);

    // 强制将缓冲区数据刷入磁盘
    Status Sync();

    // 重放日志，调用回调函数处理每条记录
    using ReplayCallback = bool (*)(void* arg, char type, const Slice& key, const Slice& value);
    Status Replay(void* arg, ReplayCallback callback);
private:
    WAL() = default;
    Status WriteRecord(char type, const Slice& key, const Slice& value = Slice());

    std::string filename_;
    FILE* file_ = nullptr;
};

} // namespace Nano_KV

#endif