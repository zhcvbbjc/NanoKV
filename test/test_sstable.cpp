// test/test_sstable.cpp
#include "../include/db.h"
#include <iostream>
#include <cassert>

using namespace NanoKV;

int main() {
    std::string dbname = "./testdb3";
    
    // 写入大量数据（超过 4MB 会触发 flush）
    {
        DB* db;
        Status s = DB::Open(dbname, &db);
        assert(s.ok());

        // 写入 ～5MB 数据
        std::string value(1024, 'x'); // 1KB value
        for (int i = 0; i < 5000; ++i) {
            std::string key = "key_" + std::to_string(i);
            s = db->Put(key, value);
            assert(s.ok());
        }

        // 读一个 key
        std::string result;
        s = db->Get("key_100", &result);
        assert(s.ok() && result.size() == 1024);

        delete db;
    }

    // 重启后验证
    {
        DB* db;
        Status s = DB::Open(dbname, &db);
        assert(s.ok());

        std::string result;
        s = db->Get("key_2000", &result);
        assert(s.ok() && result.size() == 1024);

        delete db;
    }

    std::cout << "SSTable test passed! Data flushed to disk and recovered." << std::endl;
    return 0;
}