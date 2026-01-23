// include/iterator.h
#ifndef NANO_KV_ITERATOR_H
#define NANO_KV_ITERATOR_H

#include "../util/slice.h"
#include <vector>
#include <map>
#include <string>

namespace NanoKV {

// 前向声明 DBImpl（避免循环依赖）
class DBImpl;

class Iterator {
public:
    virtual ~Iterator() = default;
    virtual bool Valid() const = 0;
    virtual void Next() = 0;
    virtual void Seek(const Slice& target) = 0;
    virtual Slice key() const = 0;
    virtual Slice value() const = 0;
};

// 创建遍历整个 DB 的迭代器（由 DB 调用）
Iterator* NewDBIterator(
    const std::map<std::string, std::string>* mem,
    const std::map<std::string, std::string>* imm,
    const std::vector<std::string>& sst_files
);

} // namespace NanoKV

#endif