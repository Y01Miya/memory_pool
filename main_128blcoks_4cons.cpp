#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <random>
#include "ThreadSafeQueue.hpp"
#include "MemoryPool.hpp"

int main() {
    // 【压力测试】把 1024 改成 128，模拟显存紧张
    MemoryPool pool(128, 64); 
    ThreadSafeQueue<int> task_queue;
    
    std::atomic<int> processed_count{0};
    std::atomic<int> oom_count{0};
    
    const int PRODUCER_NUM = 8;
    const int CONSUMER_NUM = 4;
    const int TASKS_PER_PRODUCER = 500;

    std::vector<std::thread> consumers;
    for (int i = 0; i < CONSUMER_NUM; ++i) {
        consumers.emplace_back([&task_queue, &pool, &processed_count, &oom_count]() {
            std::random_device rd;
            std::mt19937 gen(rd());
            // 【压力测试】从 1~5 改成 1~15，增大显存需求
            std::uniform_int_distribution<> block_req(1, 15);

            while (auto task_id = task_queue.pop()) {
                int need_blocks = block_req(gen);
                std::vector<int> allocated_indices;
                
                bool success = true;
                for (int b = 0; b < need_blocks; ++b) {
                    int idx = pool.allocate();
                    if (idx == -1) {
                        success = false;
                        oom_count++;
                        for (int idx2 : allocated_indices) {
                            pool.deallocate(idx2);
                        }
                        break;
                    }
                    allocated_indices.push_back(idx);
                }

                if (success) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(20 + (*task_id % 30)));
                    for (int idx : allocated_indices) {
                        pool.deallocate(idx);
                    }
                    processed_count++;
                }

                if (processed_count % 50 == 0 && processed_count > 0) {
                    std::cout << "📊 [状态] 已处理: " << processed_count.load() 
                              << " | 占用率: " << pool.get_usage() * 100 << "%"
                              << " | 碎片率: " << pool.get_fragmentation() * 100 << "%"
                              << std::endl;
                }
            }
        });
    }

    std::vector<std::thread> producers;
    for (int i = 0; i < PRODUCER_NUM; ++i) {
        producers.emplace_back([&task_queue, i]() {
            for (int j = 0; j < TASKS_PER_PRODUCER; ++j) {
                task_queue.push(i * 1000 + j);
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        });
    }

    for (auto &t : producers) t.join();

    while (task_queue.size() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    task_queue.shutdown();
    for (auto &t : consumers) t.join();

    std::cout << "\n========== 模拟结束 ==========" << std::endl;
    std::cout << "✅ 成功处理任务数: " << processed_count.load() << std::endl;
    std::cout << "💥 显存不足（OOM）次数: " << oom_count.load() << std::endl;
    std::cout << "📈 最终显存占用率: " << pool.get_usage() * 100 << "%" << std::endl;
    std::cout << "📉 最终碎片率: " << pool.get_fragmentation() * 100 << "%" << std::endl;
    std::cout << "===============================" << std::endl;

    return 0;
}
