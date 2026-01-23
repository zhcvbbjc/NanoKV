// src/wal.cpp
#include "../include/wal.h"
#include <cstdio>
#include <cstring>
#include <unistd.h> // for fsync
#include <fcntl.h> // for fileno

// 简单的 CRC32 实现
static uint32_t crc32(const char* data, size_t len) {
    static const uint32_t table[256] = {
        0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f,
        0xe963a535, 0x9e6495a3, 0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988,
        // 简化版
    };
    uint32_t crc = 0xffffffff;
    for (size_t i = 0; i < len; ++i) {
        crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
    }
    return crc ^ 0xffffffff;
}

// 将 32 位整数编码为小端字节序
static void EncodeFixed32(char* buf, uint32_t value) {
    buf[0] = static_cast<char>(value & 0xff);
    buf[1] = static_cast<char>((value >> 8) & 0xff);
    buf[2] = static_cast<char>((value >> 16) & 0xff);
    buf[3] = static_cast<char>((value >> 24) & 0xff);
}

// 解码小端字节序
static uint32_t DecodeFixed32(const char* ptr) {
    return (static_cast<uint32_t>(static_cast<unsigned char>(ptr[0])) |
            (static_cast<uint32_t>(static_cast<unsigned char>(ptr[1])) << 8) |
            (static_cast<uint32_t>(static_cast<unsigned char>(ptr[2])) << 16) |
            (static_cast<uint32_t>(static_cast<unsigned char>(ptr[3])) << 24));
}

namespace NanoKV {

Status WAL::Open(const std::string& filename, WAL** wal) {
    *wal = new WAL();
    (*wal)->filename_ = filename;
    (*wal)->file_ = fopen(filename.c_str(), "ab+"); // 打开文件 a追加；b二进制；+读写
    if (!(*wal)->file_) {
        delete *wal;
        *wal = nullptr;
        return Status::IOError("Failed to open WAL file:" + filename);
    }
    return Status::OK();
}

WAL::~WAL() {
    if (file_) {
        fclose(file_);
    }
}

// [CRC][长度][类型][key长度][key][value长度][value]
Status WAL::WriteRecord(char type, const Slice& key, const Slice& value) {
    // 计算总长度：type(1) + key_size(4) + key + value_size(4) + value
    uint32_t key_size = static_cast<uint32_t>(key.size());
    uint32_t value_size = static_cast<uint32_t>(value.size());
    size_t total_data_len = 1 + 4 + key.size() + 4 + value.size();

    // 分配缓冲区：CRC(4) + Length(4) + Data(total_data_len)
    std::vector<char> buffer(8 + total_data_len);
    char* p = buffer.data();

    // 填充Data部分
    p[8] = type;
    EncodeFixed32(p + 9, key_size);
    memcpy(p + 13, key.data(), key.size());
    EncodeFixed32(p + 9 + 4 + key.size(), value_size);
    memcpy(p + 9 + 4 + key.size() + 4, value.data(), value.size());

    // 计算 CRC 和 Length
    uint32_t crc = crc32(p + 8, total_data_len);
    EncodeFixed32(p, crc);
    EncodeFixed32(p + 4, static_cast<uint32_t>(total_data_len));

    // 写入文件
    size_t written = fwrite(buffer.data(), 1, buffer.size(), file_);
    if (written != buffer.size()) {
        return Status::IOError("Failed to write WAL record");
    }

    return Status::OK();
}

Status WAL::AppendPut(const Slice& key, const Slice& value) {
    return WriteRecord(0x01, key, value);
}

Status WAL::AppendDelete(const Slice& key) {
    return WriteRecord(0x02, key, Slice());
}

Status WAL::Sync() {
    if (fflush(file_) != 0) {
        return Status::IOError("fflush failed");
    }

    if(fsync(fileno(file_)) != 0) {
        return Status::IOError("fsync failed");
    }

    return Status::OK();
}

Status WAL::Replay(void* arg, ReplayCallback callback) {
    // 回到文件开头
    rewind(file_);

    char header[8];
    while (fread(header, 1, 8, file_) == 8) {
        uint32_t expected_crc = DecodeFixed32(header);
        uint32_t data_len = DecodeFixed32(header + 4);

        std::vector<char> data(data_len);
        if (fread(data.data(), 1, data_len, file_) != data_len) {
            return Status::Corruption("Truncated record in WAL");
        }

        // 校验CRC
        uint32_t actual_crc = crc32(data.data(), data_len);
        if (actual_crc != expected_crc) {
            return Status::Corruption("CRC mismatch in WAL");
        }

        // 解析记录
        char type = data[0];
        uint32_t key_size = DecodeFixed32(data.data() + 1);

        Slice key(data.data() + 5, key_size);
        Slice value;
        if (type == 0x01) {
            uint32_t value_size = DecodeFixed32(data.data() + 5 + key_size);
            value = Slice(data.data() + 9 + key_size, value_size);
        }

        // 调用回调
        if (!callback(arg, type, key, value)) {
            break;
        }

    }

    return Status::OK();
}

}
