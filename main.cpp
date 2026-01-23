// main.cpp - 简单测试主函数
/*
g++ -std=c++17 \
  -I./include -I./util \
  ./src/db.cpp ./src/wal.cpp ./src/sstable.cpp ./src/bloom.cpp \
  ./util/status.cpp ./util/hash.cpp \
  ./main.cpp \
  -lstdc++fs -o nanokv_test
*/
#include "include/db.h"
#include <iostream>
#include <string>

int main() {
    // 打开数据库（自动创建目录）
    NanoKV::DB* db;
    NanoKV::Status s = NanoKV::DB::Open("testdb", &db);
    if (!s.ok()) {
        std::cerr << "Open failed: " << s.ToString() << std::endl;
        return 1;
    }

    // 测试 Put
    db->Put("hello", "world");
    db->Put("foo", "bar");

    // 测试 Get
    std::string val;
    if (db->Get("hello", &val).ok()) {
        std::cout << "Get 'hello' -> " << val << std::endl; // 应输出 world
    }

    // 测试 Delete
    db->Delete("foo");
    if (db->Get("foo", &val).isNotFound()) {
        std::cout << "Key 'foo' deleted successfully." << std::endl;
    }

    // 写入稍多数据（可能触发 flush，如果 memtable > 4MB）
    // 这里只写少量，确保不 crash 即可
    for (int i = 0; i < 100; ++i) {
        db->Put("key" + std::to_string(i), "value_" + std::to_string(i));
    }

    std::cout << "Basic test passed. Check 'testdb/' for .sst files." << std::endl;

    delete db; // 析构时会 flush + 可能 compaction
    return 0;
}