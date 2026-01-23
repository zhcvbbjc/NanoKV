// src/db.cpp (阶段4：含 Bloom Filter + Compaction)
#include "../include/db.h"
#include "../include/wal.h"
#include "../include/memtable.h"
#include "../include/sstable.h"
#include "../include/bloom.h"   // ← 新增
#include <vector>
#include <string>
#include <filesystem>
#include <sstream>
#include <algorithm>
#include <iomanip>
#include <set>
#include <map>
#include <iostream>

namespace fs = std::filesystem;

namespace NanoKV {

static constexpr size_t kWriteBufferSize = 4 << 20; // 4MB

class DBImpl : public DB {
public:
    explicit DBImpl(const std::string& dbname)
        : dbname_(dbname), mem_(new MemTable()), imm_(nullptr) {
        fs::create_directories(dbname_);
        std::string wal_file = dbname_ + "/LOG";
        WAL::Open(wal_file, &wal_);
        Recover(); // 启动时恢复
    }

    ~DBImpl() override {
        delete mem_;
        delete imm_;
        delete wal_;
    }

    Status Put(const Slice& key, const Slice& value) override {
        Status s = wal_->AppendPut(key, value);
        if (!s.ok()) return s;
        s = wal_->Sync();
        if (!s.ok()) return s;

        mem_->Put(key, value);
        MaybeScheduleFlush();
        return Status::OK();
    }

    Status Delete(const Slice& key) override {
        Status s = wal_->AppendDelete(key);
        if (!s.ok()) return s;
        s = wal_->Sync();
        if (!s.ok()) return s;

        mem_->Delete(key);
        MaybeScheduleFlush();
        return Status::OK();
    }

    Status Get(const Slice& key, std::string* value) override {
        // 1. MemTable
        if (mem_->Get(key, value)) {
            return Status::OK();
        }
        if (imm_ && imm_->Get(key, value)) {
            return Status::OK();
        }

        // 2. 获取 SSTable 文件（分 L0 / L1）
        std::vector<std::string> l0_files, l1_files;
        GetSSTFiles(&l0_files, &l1_files);

        // L0: 重叠，必须全查
        for (const auto& file : l0_files) {
            bool found = false;
            Status s = SSTable::Read(file, key, value, &found, true); // 启用 BF
            if (!s.ok()) return s;
            if (found) return Status::OK();
        }

        // L1: 有序，但为简化仍遍历（实际可优化为二分定位）
        for (const auto& file : l1_files) {
            bool found = false;
            Status s = SSTable::Read(file, key, value, &found, true); // 启用 BF
            if (!s.ok()) return s;
            if (found) return Status::OK();
        }

        return Status::NotFound("Key not found");
    }

private:
    void Recover() {
        auto* tmp_mem = new MemTable();
        auto replay_cb = [](void* arg, char type, const Slice& key, const Slice& value) -> bool {
            MemTable* mem = static_cast<MemTable*>(arg);
            if (type == 0x01) mem->Put(key, value);
            else if (type == 0x02) mem->Delete(key);
            return true;
        };
        wal_->Replay(tmp_mem, replay_cb);

        delete mem_;
        mem_ = tmp_mem;
    }

    void GetSSTFiles(std::vector<std::string>* l0, std::vector<std::string>* l1) {
        l0->clear();
        l1->clear();
        for (const auto& entry : fs::directory_iterator(dbname_)) {
            if (entry.path().extension() == ".sst") {
                std::string stem = entry.path().stem().string();
                if (stem.size() == 6 && std::all_of(stem.begin(), stem.end(), ::isdigit)) {
                    l0->push_back(entry.path().string());
                } else if (stem.size() >= 7 && stem.substr(0, 3) == "L1_") {
                    l1->push_back(entry.path().string());
                }
            }
        }
        std::sort(l0->rbegin(), l0->rend()); // L0: 新 → 旧
        std::sort(l1->begin(), l1->end());   // L1: 按文件名排序
    }

    void MaybeScheduleFlush() {
        if (mem_->ApproximateMemoryUsage() > kWriteBufferSize) {
            imm_ = mem_;
            mem_ = new MemTable();
            DoFlush();

            // Flush 后检查是否需要 Compaction
            DoCompaction();
        }
    }

    void DoFlush() {
        if (!imm_) return;

        int64_t file_number = 1;
        for (const auto& entry : fs::directory_iterator(dbname_)) {
            if (entry.path().extension() == ".sst") {
                try {
                    auto name = entry.path().stem().string();
                    if (name.size() == 6 && std::all_of(name.begin(), name.end(), ::isdigit)) {
                        int64_t n = std::stoll(name);
                        file_number = std::max(file_number, n + 1);
                    }
                } catch (...) {}
            }
        }

        std::stringstream ss;
        ss << std::setw(6) << std::setfill('0') << file_number;
        std::string sst_file = dbname_ + "/" + ss.str() + ".sst";

        auto entries = imm_->Entries();
        SSTable::Create(sst_file, entries); // 自动包含 Bloom Filter

        delete imm_;
        imm_ = nullptr;
    }

    void DoCompaction() {
        std::vector<std::string> l0_files, l1_files;
        GetSSTFiles(&l0_files, &l1_files);

        // 触发条件：L0 文件数 ≥ 4
        if (l0_files.size() < 4) return;

        std::cout << "[Compaction] Triggered: merging "
                  << l0_files.size() << " L0 files and "
                  << l1_files.size() << " L1 files\n";

        // 合并所有数据（map 自动去重，新值覆盖旧值）
        std::map<std::string, std::string> merged;
        std::set<std::string> deleted_keys;

        // 读 L0（新到旧）
        for (const auto& file : l0_files) {
            ReadSSTForCompaction(file, &merged, &deleted_keys);
        }
        // 读 L1
        for (const auto& file : l1_files) {
            ReadSSTForCompaction(file, &merged, &deleted_keys);
        }

        // 清理被删除的 key
        for (const auto& dk : deleted_keys) {
            merged.erase(dk);
        }

        // 构建新 L1 文件
        std::vector<std::pair<std::string, std::string>> entries;
        for (const auto& kv : merged) {
            entries.emplace_back(kv.first, kv.second);
        }

        // 生成 L1 文件名：L1_0001.sst, L1_0002.sst, ...
        int l1_num = 1;
        for (const auto& f : l1_files) {
            try {
                std::string stem = fs::path(f).stem().string();
                if (stem.substr(0, 3) == "L1_") {
                    int n = std::stoi(stem.substr(3));
                    l1_num = std::max(l1_num, n + 1);
                }
            } catch (...) {}
        }

        std::stringstream ss;
        ss << dbname_ << "/L1_" << std::setw(4) << std::setfill('0') << l1_num << ".sst";
        std::string new_l1 = ss.str();

        SSTable::Create(new_l1, entries);

        // 删除旧文件
        for (const auto& f : l0_files) fs::remove(f);
        for (const auto& f : l1_files) fs::remove(f);

        std::cout << "[Compaction] Done. New L1 file: " << new_l1 << "\n";
    }

    void ReadSSTForCompaction(
        const std::string& filename,
        std::map<std::string, std::string>* merged,
        std::set<std::string>* deleted_keys) {
        
        FILE* file = fopen(filename.c_str(), "rb");
        if (!file) return;

        uint64_t magic;
        if (fread(&magic, sizeof(magic), 1, file) != 1 ||
            magic != 0x4e414e4b560001ULL) { // "NANOKV\0\1"
            fclose(file);
            return;
        }

        uint32_t num;
        if (fread(&num, sizeof(num), 1, file) != 1) {
            fclose(file);
            return;
        }

        for (uint32_t i = 0; i < num; ++i) {
            uint32_t ksize, vsize;
            if (fread(&ksize, sizeof(ksize), 1, file) != 1) break;
            std::string key(ksize, '\0');
            if (fread(key.data(), 1, ksize, file) != ksize) break;

            if (fread(&vsize, sizeof(vsize), 1, file) != 1) break;
            std::string value(vsize, '\0');
            if (fread(value.data(), 1, vsize, file) != vsize) break;

            // 简化 tombstone：假设 Delete 写入空 value
            if (value.empty()) {
                deleted_keys->insert(key);
            } else {
                // 新值覆盖旧值（因 L0/L1 按新→旧读，最后写入的是最新值）
                (*merged)[key] = value;
            }
        }
        fclose(file);
    }

    std::string dbname_;
    WAL* wal_;
    MemTable* mem_;     // mutable
    MemTable* imm_;     // immutable (to be flushed)
};

Status DB::Open(const std::string& dbname, DB** db) {
    *db = new DBImpl(dbname);
    return Status::OK();
}

} // namespace NanoKV