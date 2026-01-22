// util/slice.h
#ifndef NANO_KV_SLICE_H
#define NANO_KV_SLICE_H

#include <string>
#include <cstddef>
#include <cstring>

namespace NanoKV {

class Slice {
public:
    // 创建空slice
    Slice(): data_(""), size_(0) {}

    // 从 C 字符串创建
    Slice(const char* d, size_t n): data_(d), size_(n) {} 

    // 从 std::string 创建
    Slice(const std::string& s): data_(s.data()), size_(s.size()) {}

    // 从 C 字符串字面量创建
    Slice(const char* d): data_(d), size_(strlen(d)) {}

    const char* data() const { return data_; }
    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    // 转为 std::string
    std::string ToString() const {
        return std::string(data_, size_);
    }

    // 比较操作符
    int compare(const Slice& b) const;
    bool operator==(const Slice& b) { return compare(b) == 0; }
    bool operator!=(const Slice& b) { return compare(b) != 0; }
    bool operator<(const Slice& b) { return compare(b) < 0; }

private:
    const char* data_;
    size_t size_;
};

// 全局比较函数
inline int Slice::compare(const Slice& b) const {
    const size_t min_len = (size_ < b.size())? size_:b.size();
    int r = memcmp(data_, b.data_, min_len);
    if (r == 0) {
        if (size_ < b.size_) r = -1;
        else if (size_ > b.size_) r = +1;
    }
    return r;
}

} // namespace NanoKV

#endif // NANO_KV_SLICE_H