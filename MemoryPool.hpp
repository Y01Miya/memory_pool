#pragma once
#include <vector>
#include <mutex>
#include <iostream>

class MemoryPool {
private:
    size_t total_blocks;          // 总块数
    size_t block_size;            // 每块大小（字节）
    std::vector<char> pool;       // 模拟显存的连续内存
    std::vector<bool> is_free;    // true=空闲，false=已分配
    mutable std::mutex mtx;       // 保证线程安全
    size_t allocated_count = 0;   // 当前已分配块数

public:
    // 构造函数：总块数，每块大小（默认64字节，模拟一个Block）
    MemoryPool(size_t blocks = 1024, size_t size = 64) 
        : total_blocks(blocks), block_size(size) {
        pool.resize(blocks * size);
        is_free.resize(blocks, true);
        std::cout << "✅ MemoryPool 初始化成功！总块数: " << blocks 
                  << ", 每块大小: " << size << " 字节" << std::endl;
    }

    // 分配一块：返回块索引（-1 表示分配失败，即显存已满）
    int allocate() {
        std::lock_guard<std::mutex> lock(mtx);
        for (size_t i = 0; i < total_blocks; ++i) {
            if (is_free[i]) {
                is_free[i] = false;
                allocated_count++;
                return static_cast<int>(i);
            }
        }
        return -1; // 无空闲块（模拟OOM：Out Of Memory）
    }

    // 释放一块：传入块索引
    void deallocate(int index) {
        if (index < 0 || index >= static_cast<int>(total_blocks)) return;
        std::lock_guard<std::mutex> lock(mtx);
        if (!is_free[index]) {
            is_free[index] = true;
            allocated_count--;
        }
    }

    // 获取当前碎片率（模拟显存碎片）
    // 算法：扫描空闲块，计算连续空闲段数量 / 总空闲块数
    double get_fragmentation() const {
        std::lock_guard<std::mutex> lock(mtx);
        size_t free_count = total_blocks - allocated_count;
        if (free_count == 0) return 0.0;

        size_t segments = 0;
        bool in_segment = false;
        for (size_t i = 0; i < total_blocks; ++i) {
            if (is_free[i] && !in_segment) {
                segments++;
                in_segment = true;
            } else if (!is_free[i] && in_segment) {
                in_segment = false;
            }
        }
        // 碎片率 = (连续段数 - 1) / 总空闲块数，值越高碎片越严重
        return static_cast<double>(segments - 1) / free_count;
    }

    // 获取当前占用率
    double get_usage() const {
        std::lock_guard<std::mutex> lock(mtx);
        return static_cast<double>(allocated_count) / total_blocks;
    }

    // 获取空闲块数量
    size_t get_free_count() const {
        std::lock_guard<std::mutex> lock(mtx);
        return total_blocks - allocated_count;
    }
};
