// test/test_wal.cpp
#include "../include/db.h"
#include <iostream>
#include <cassert>
#include <filesystem>

using namespace NanoKV;

int main() {
    std::string dbname = "./testdb";
    std::filesystem::create_directories(dbname);

    // 第一次运行：写入数据
    {
        DB* db;
        Status s = DB::Open(dbname, &db);
        assert(s.ok());

        s = db->Put("name", "Bob");
        assert(s.ok());

        s = db->Put("age", "30");
        assert(s.ok());

        std::string value;
        s = db->Get("name", &value);
        assert(s.ok() && value == "Bob");

        delete db; // 析构时会关闭 WAL
    }

    // 第二次运行：重启后数据应还在
    {
        DB* db;
        Status s = DB::Open(dbname, &db);
        assert(s.ok());

        std::string value;
        s = db->Get("name", &value);
        assert(s.ok() && value == "Bob");

        s = db->Get("age", &value);
        assert(s.ok() && value == "30");

        s = db->Delete("age");
        assert(s.ok());

        s = db->Get("age", &value);
        assert(s.isNotFound());

        delete db;
    }

    std::cout << "WAL test passed! Data persists after restart." << std::endl;
    return 0;
}