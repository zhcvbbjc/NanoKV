// util/status.h
#ifndef NANO_KV_STATUS_H
#define NANO_KV_STATUS_H

#include <string>

namespace NanoKV {

enum class StatusCode {
    kOk = 0,
    kNotFound = 1,
    kCorruption = 2,
    kNotSupported = 3,
    kInvalidArgument = 4,
    kIOError = 5,
};


class Status {
public:
    Status(): code_(StatusCode::kOk) {}
    Status(StatusCode code, const std::string& msg): code_(code), msg_(msg) {}

    // 静态工厂方法
    static Status OK() { return Status();}
    static Status NotFound(const std::string& msg = "") {
        return Status(StatusCode::kNotFound, msg);
    }
    static Status IOError(const std::string& msg = "") {
        return Status(StatusCode::kIOError, msg);
    }
    static Status Corruption(const std::string& msg = "") {
        return Status(StatusCode::kCorruption, msg);
    }

    // 检查状态
    bool ok() const { return code_ == StatusCode::kOk; }
    bool isNotFound() const { return code_ == StatusCode::kNotFound; }

    // 获取错误信息
    std::string ToString() const;

private:
    StatusCode code_;
    std::string msg_;
};

}// namespace NanoKV

#endif