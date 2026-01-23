// src/iterator.cpp
#include "../include/iterator.h"
#include "../include/sstable.h"
#include <queue>
#include <algorithm>

namespace NanoKV {

// 子迭代器抽象（内部类）
struct ChildIter {
    enum Type { MEM, SST };
    Type type;
    
    // MemTable 数据
    const std::map<std::string, std::string>* mem_map = nullptr;
    std::map<std::string, std::string>::const_iterator mem_it;
    std::map<std::string, std::string>::const_iterator mem_end;

    // SSTable 数据
    std::vector<std::pair<std::string, std::string>> sst_entries;
    size_t sst_index = 0;

    std::string current_key;
    std::string current_value;

    bool valid = false;

    // 初始化 MemTable 迭代器
    static ChildIter FromMem(const std::map<std::string, std::string>* m) {
        ChildIter it;
        it.type = MEM;
        it.mem_map = m;
        if (m) {
            it.mem_it = m->begin();
            it.mem_end = m->end();
            it.UpdateCurrent();
        }
        return it;
    }

    // 初始化 SSTable 迭代器
    static ChildIter FromSST(const std::string& filename) {
        ChildIter it;
        it.type = SST;
        bool found;
        std::string value;
        
        // 为简单起见，一次性加载整个 SSTable（小文件没问题）
        FILE* f = fopen(filename.c_str(), "rb");
        if (!f) return it;

        uint32_t num;
        fread(&num, sizeof(uint32_t), 1, f);
        for (uint32_t i = 0; i < num; ++i) {
            uint32_t ksize, vsize;
            fread(&ksize, 1, sizeof(uint32_t), f);
            std::string key(ksize, '\0');
            fread(key.data(), 1, ksize, f);
            fread(&vsize, 1, sizeof(uint32_t), f);
            std::string value(vsize, '\0');
            fread(value.data(), 1, vsize, f);
            it.sst_entries.emplace_back(std::move(key), std::move(value));
        }
        fclose(f);
        it.UpdateCurrent();
        return it;
    }

    void UpdateCurrent() {
        valid = false;
        if (type == MEM) {
            if (mem_it != mem_end) {
                current_key = mem_it->first;
                current_value = mem_it->second;
                valid = true;
            }
        } else if (type == SST) {
            if (sst_index < sst_entries.size()) {
                current_key = sst_entries[sst_index].first;
                current_value = sst_entries[sst_index].second;
                valid = true;
            }
        }
    }

    void Next() {
        if (type == MEM) {
            ++mem_it;
        } else if (type == SST) {
            ++sst_index;
        }
        UpdateCurrent();
    }

    void Seek(const Slice& target) {
        if (type == MEM) {
            mem_it = mem_map->lower_bound(target.ToString());
            UpdateCurrent();
        } else if (type == SST) {
            // 线性查找（小文件可接受，大文件需二分）
            sst_index = 0;
            for (size_t i = 0; i < sst_entries.size(); ++i) {
                if (sst_entries[i].first >= target.ToString()) {
                    sst_index = i;
                    break;
                }
            }
            UpdateCurrent();
        }
    }
};

// 比较函数：用于最小堆
struct IterComparator {
    bool operator()(const ChildIter* a, const ChildIter* b) const {
        return a->current_key > b->current_key; // min-heap
    }
};

// MergingIterator 实现
class MergingIterator : public Iterator {
private:
    std::vector<ChildIter> children_;
    std::priority_queue<ChildIter*, std::vector<ChildIter*>, IterComparator> min_heap_;
    ChildIter* current_ = nullptr;

    void RebuildHeap() {
        while (!min_heap_.empty()) min_heap_.pop();
        for (auto& child : children_) {
            if (child.valid) {
                min_heap_.push(&child);
            }
        }
        current_ = min_heap_.empty() ? nullptr : min_heap_.top();
    }

public:
    MergingIterator(
        const std::map<std::string, std::string>* mem,
        const std::map<std::string, std::string>* imm,
        const std::vector<std::string>& sst_files)
    {
        if (mem && !mem->empty()) {
            children_.push_back(ChildIter::FromMem(mem));
        }
        if (imm && !imm->empty()) {
            children_.push_back(ChildIter::FromMem(imm));
        }
        for (const auto& file : sst_files) {
            children_.push_back(ChildIter::FromSST(file));
        }
        RebuildHeap();
    }

    bool Valid() const override {
        return current_ != nullptr;
    }

    void Next() override {
        if (!Valid()) return;
        current_->Next();
        min_heap_.pop();
        if (current_->valid) {
            min_heap_.push(current_);
        }
        RebuildHeap();
    }

    void Seek(const Slice& target) override {
        for (auto& child : children_) {
            child.Seek(target);
        }
        RebuildHeap();
    }

    Slice key() const override {
        return Slice(current_->current_key);
    }

    Slice value() const override {
        return Slice(current_->current_value);
    }
};

// 工厂函数
Iterator* NewDBIterator(
    const std::map<std::string, std::string>* mem,
    const std::map<std::string, std::string>* imm,
    const std::vector<std::string>& sst_files)
{
    return new MergingIterator(mem, imm, sst_files);
}

} // namespace NanoKV