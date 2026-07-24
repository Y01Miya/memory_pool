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

class Scheduler {
private:
    ThreadSafeQueue<Task>& task_queue;
    MemoryPool& pool;
    int max_batch_size;
    int capacity;
    bool running = true;

public:
    Scheduler(ThreadSafeQueue<Task>& q, MemoryPool& p, int batch = 4)
        : task_queue(q), pool(p), max_batch_size(batch), capacity(p.get_capacity()) {}

    void run() {
        while (running) {
            std::vector<Task> batch;
            int total_blocks_needed = 0;

            // 攒批逻辑：最多取 max_batch_size 个任务，但累计块数不能超过容量的 80%
            for (int i = 0; i < max_batch_size; ++i) {
                // 检查队列是否为空，如果为空则跳出
                if (task_queue.size() == 0) break;

                // 阻塞取出一个任务
                auto opt_task = task_queue.pop();
                if (!opt_task.has_value()) break;

                Task t = opt_task.value();
                if (total_blocks_needed + t.need_blocks > capacity) {

                }
            }
        }
    }
    void stop() { running = false; }
};