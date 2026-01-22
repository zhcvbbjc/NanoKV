// util/status.cpp
#include "status.h"
#include <string>

namespace NanoKV {

std::string Status::ToString() const {
    if (code_ == StatusCode::kOk) {
        return "OK";
    }

    const char* type;
    switch (code_)
    {
        case StatusCode::kNotFound: type = "NotFound"; break;
        case StatusCode::kCorruption: type = "Corruption"; break;
        case StatusCode::kNotSupported: type = "NotSupported"; break;
        case StatusCode::kInvalidArgument: type = "InvalidArgument"; break;
        case StatusCode::kIOError: type = "IOError"; break;
        default: type = "Unknown";
    }
    std::string result(type);
    if (!msg_.empty()) {
        result += ": " + msg_;
    }
    return result;
}

} // namespace NanoKV

