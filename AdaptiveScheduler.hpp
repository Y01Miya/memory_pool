#pragma once
#include <vector>
#include <thread>
#include <chrono>
#include <iostream>
#include "ThreadSafeQueue.hpp"
#include "MemoryPool.hpp"

struct Task {
    int id;
    int need_blocks;
    int priority;
};

class AdaptiveScheduler {
private:
    ThreadSafeQueue<Task>& task_queue;
    MemoryPool& pool;
    int max_batch_size;
    bool running = true;
    int total_tasks_processed = 0;

public:
    AdaptiveScheduler(ThreadSafeQueue<Task>& q, MemoryPool& p, int batch = 8)
        : task_queue(q), pool(p), max_batch_size(batch) {}

    void run() {
        while (running) {
            // 1. 查看当前显存空闲情况
            size_t free_blocks = pool.get_free_count();
            if (free_blocks == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }

            // 设定安全水位线：最多使用空闲块的 90%（留出 10% 的余量，防止极端情况）
            int limit_blocks = static_cast<int>(free_blocks * 0.9);
            if (limit_blocks == 0) limit_blocks = 1;

            std::vector<Task> batch;
            int accumulated_blocks = 0;

            // 2. 攒批逻辑（带“回退”机制）
            while (batch.size() < max_batch_size) {
                // 如果队列为空，停止攒批
                if (task_queue.size() == 0) break;

                // 尝试取出一个任务（队列非空，pop 不会阻塞）
                auto opt_task = task_queue.pop();
                if (!opt_task.has_value()) break;

                Task t = opt_task.value();

                // 核心判断：如果这个任务需要的块数，加上当前累计块数，会超过安全水位线
                if (accumulated_blocks + t.need_blocks > limit_blocks) {
                    // 🆕 关键操作：放回队首，留给下一批处理
                    task_queue.push_front(t);
                    break;  // 停止攒批，处理当前批次
                }

                // 安全：加入批次
                batch.push_back(t);
                accumulated_blocks += t.need_blocks;
            }

            // 3. 如果批次不为空，执行推理
            if (!batch.empty()) {
                // 原子化批量分配显存（此时 accumulated_blocks 一定 <= 空闲块，不会死锁）
                std::vector<int> allocated_indices = pool.allocate_blocks_wait(accumulated_blocks);

                // 模拟推理计算（批次越大，模拟时间稍长，但每个任务平均耗时降低）
                std::this_thread::sleep_for(std::chrono::milliseconds(10 + batch.size() * 5));

                // 释放显存
                for (int idx : allocated_indices) {
                    pool.deallocate(idx);
                }

                total_tasks_processed += batch.size();

                // 每处理 200 个任务打印一次状态
                if (total_tasks_processed % 200 == 0) {
                    std::cout << "📊 [自适应调度] 批次大小: " << batch.size() 
                              << " | 占用块数: " << accumulated_blocks
                              << " | 已处理总数: " << total_tasks_processed
                              << " | 占用率: " << pool.get_usage() * 100 << "%"
                              << " | 碎片率: " << pool.get_fragmentation() * 100 << "%"
                              << std::endl;
                }
            } else {
                // 队列为空，短暂休眠避免 CPU 空转
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        }
    }

    void stop() { running = false; }
    int get_processed() const { return total_tasks_processed; }
};
