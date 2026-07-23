#pragma once
#include <vector>
#include <mutex>
#include <condition_variable>
#include <iostream>
#include <chrono>  // 🆕 引入时间库

class MemoryPool {
private:
    size_t total_blocks;
    size_t block_size;
    std::vector<char> pool;
    std::vector<bool> is_free;
    mutable std::mutex mtx;
    std::condition_variable cv;
    size_t allocated_count = 0;

public:
    MemoryPool(size_t blocks = 1024, size_t size = 64) 
        : total_blocks(blocks), block_size(size) {
        pool.resize(blocks * size);
        is_free.resize(blocks, true);
        std::cout << "✅ MemoryPool 初始化成功！总块数: " << blocks 
                  << ", 每块大小: " << size << " 字节" << std::endl;
    }

    // 1. 非阻塞分配（保留测试）
    int allocate() {
        std::lock_guard<std::mutex> lock(mtx);
        for (size_t i = 0; i < total_blocks; ++i) {
            if (is_free[i]) {
                is_free[i] = false;
                allocated_count++;
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    // 2. 无限等待（之前写的，保留）
    std::vector<int> allocate_blocks_wait(int n) {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [this, n] {
            size_t free_count = 0;
            for (bool free : is_free) if (free) free_count++;
            return free_count >= static_cast<size_t>(n);
        });
        std::vector<int> indices;
        for (size_t i = 0; i < total_blocks && indices.size() < static_cast<size_t>(n); ++i) {
            if (is_free[i]) {
                is_free[i] = false;
                allocated_count++;
                indices.push_back(static_cast<int>(i));
            }
        }
        return indices;
    }

    // 🆕 3. 超时等待（新增核心方法）
    // 返回值：pair<是否超时, 分配的块索引列表>
    std::pair<bool, std::vector<int>> allocate_blocks_wait_timeout(int n, int timeout_ms) {
        std::unique_lock<std::mutex> lock(mtx);
        
        // 等待条件：空闲块数 >= n，或超时
        bool success = cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this, n] {
            size_t free_count = 0;
            for (bool free : is_free) if (free) free_count++;
            return free_count >= static_cast<size_t>(n);
        });

        if (!success) {
            // 超时了，一块都不分配
            return {false, {}};
        }

        // 成功获取到资源，执行分配
        std::vector<int> indices;
        for (size_t i = 0; i < total_blocks && indices.size() < static_cast<size_t>(n); ++i) {
            if (is_free[i]) {
                is_free[i] = false;
                allocated_count++;
                indices.push_back(static_cast<int>(i));
            }
        }
        return {true, indices};
    }

    void deallocate(int index) {
        if (index < 0 || index >= static_cast<int>(total_blocks)) return;
        {
            std::lock_guard<std::mutex> lock(mtx);
            if (!is_free[index]) {
                is_free[index] = true;
                allocated_count--;
            }
        }
        cv.notify_one();
    }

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
        return static_cast<double>(segments - 1) / free_count;
    }

    double get_usage() const {
        std::lock_guard<std::mutex> lock(mtx);
        return static_cast<double>(allocated_count) / total_blocks;
    }

    size_t get_free_count() const {
        std::lock_guard<std::mutex> lock(mtx);
        return total_blocks - allocated_count;
    }
};