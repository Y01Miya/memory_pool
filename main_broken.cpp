#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <random>
#include "ThreadSafeQueue.hpp"
#include "MemoryPool.hpp"

int main() {
    // 1. 初始化内存池：1024个块，每块64字节
    MemoryPool pool(1024, 64);
    
    // 2. 任务队列（存的是模拟的“请求ID”，用于模拟不同的推理任务）
    ThreadSafeQueue<int> task_queue;
    
    std::atomic<int> processed_count{0};
    std::atomic<int> oom_count{0};  // 记录显存分配失败的次数
    
    const int PRODUCER_NUM = 8;
    const int CONSUMER_NUM = 4;
    const int TASKS_PER_PRODUCER = 500; // 每个生产者生产500个任务（共4000个）

    // ----- 消费者线程（模拟AI推理Worker） -----
    std::vector<std::thread> consumers;
    for (int i = 0; i < CONSUMER_NUM; ++i) {
        consumers.emplace_back([&task_queue, &pool, &processed_count, &oom_count]() {
            // 每个线程有自己的随机数生成器（模拟不同推理任务的显存需求）
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_int_distribution<> block_req(1, 5); // 每次请求1~5个块

            while (auto task_id = task_queue.pop()) {
                // 模拟：每个任务需要申请若干个Block来存KV Cache
                int need_blocks = block_req(gen);
                std::vector<int> allocated_indices;
                
                // 尝试分配内存
                bool success = true;
                for (int b = 0; b < need_blocks; ++b) {
                    int idx = pool.allocate();
                    if (idx == -1) {
                        success = false;
                        oom_count++;
                        // 分配失败，释放已申请的部分，跳出
                        for (int idx2 : allocated_indices) {
                            pool.deallocate(idx2);
                        }
                        break;
                    }
                    allocated_indices.push_back(idx);
                }

                if (success) {
                    // 模拟推理计算（耗时 20~50ms）
                    std::this_thread::sleep_for(std::chrono::milliseconds(20 + (task_id % 30)));
                    
                    // 推理完成，释放显存
                    for (int idx : allocated_indices) {
                        pool.deallocate(idx);
                    }
                    processed_count++;
                }

                // 每处理50个任务，打印一次内存池状态（方便观察）
                if (processed_count % 50 == 0) {
                    std::cout << "📊 [状态] 已处理: " << processed_count.load() 
                              << " | 占用率: " << pool.get_usage() * 100 << "%"
                              << " | 碎片率: " << pool.get_fragmentation() * 100 << "%"
                              << std::endl;
                }
            }
        });
    }

    // ----- 生产者线程（模拟外部请求涌入） -----
    std::vector<std::thread> producers;
    for (int i = 0; i < PRODUCER_NUM; ++i) {
        producers.emplace_back([&task_queue, i]() {
            for (int j = 0; j < TASKS_PER_PRODUCER; ++j) {
                task_queue.push(i * 1000 + j);
                // 模拟请求到达间隔
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        });
    }

    // 等待所有生产者完成
    for (auto &t : producers) t.join();

    // 等待队列任务全部被消费
    while (task_queue.size() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // 关闭队列，让消费者线程优雅退出
    task_queue.shutdown();
    for (auto &t : consumers) t.join();

    // ----- 最终报告 -----
    std::cout << "\n========== 模拟结束 ==========" << std::endl;
    std::cout << "✅ 成功处理任务数: " << processed_count.load() << std::endl;
    std::cout << "💥 显存不足（OOM）次数: " << oom_count.load() << std::endl;
    std::cout << "📈 最终显存占用率: " << pool.get_usage() * 100 << "%" << std::endl;
    std::cout << "📉 最终碎片率: " << pool.get_fragmentation() * 100 << "%" << std::endl;
    std::cout << "===============================" << std::endl;

    return 0;
}
