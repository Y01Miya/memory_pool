#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <random>
#include "ThreadSafeQueue.hpp"
#include "MemoryPool.hpp"

// 任务结构
struct Task {
    int id;
    int need_blocks;
    int priority;
};

int main() {
    // 显存容量设大一些（256块），避免任何阻塞风险
    MemoryPool pool(256, 64);
    ThreadSafeQueue<Task> task_queue;

    const int PRODUCER_NUM = 8;
    const int TASKS_PER_PRODUCER = 500;
    std::atomic<int> processed_count{0};

    // 生产者线程（8个）
    std::vector<std::thread> producers;
    for (int i = 0; i < PRODUCER_NUM; ++i) {
        producers.emplace_back([&task_queue, i]() {
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_int_distribution<> block_req(1, 10);
            for (int j = 0; j < TASKS_PER_PRODUCER; ++j) {
                Task t{i * 1000 + j, block_req(gen), 0};
                task_queue.push(t);
            }
        });
    }

    // 消费者（单线程，扮演“调度器”角色）
    std::thread consumer([&task_queue, &pool, &processed_count]() {
        while (auto opt = task_queue.pop()) {
            Task t = opt.value();
            // 一次性分配所需全部块（显存充足，不会阻塞）
            std::vector<int> blocks = pool.allocate_blocks_wait(t.need_blocks);
            // 模拟推理计算
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            // 释放显存
            for (int b : blocks) pool.deallocate(b);
            processed_count++;
            if (processed_count % 100 == 0) {
                std::cout << "📊 已处理: " << processed_count.load() 
                          << " | 占用率: " << pool.get_usage() * 100 << "%"
                          << " | 碎片率: " << pool.get_fragmentation() * 100 << "%" << std::endl;
            }
        }
    });

    // 等待生产者全部完成
    for (auto &t : producers) t.join();
    std::cout << "✅ 所有生产者已完成，总任务数: " << PRODUCER_NUM * TASKS_PER_PRODUCER << std::endl;

    // 等待队列清空
    while (task_queue.size() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // 关闭队列，让消费者退出
    task_queue.shutdown();
    consumer.join();

    std::cout << "\n========== 模拟结束 ==========" << std::endl;
    std::cout << "✅ 成功处理任务数: " << processed_count.load() << std::endl;
    std::cout << "📈 最终显存占用率: " << pool.get_usage() * 100 << "%" << std::endl;
    std::cout << "📉 最终碎片率: " << pool.get_fragmentation() * 100 << "%" << std::endl;
    std::cout << "===============================" << std::endl;

    return 0;
}