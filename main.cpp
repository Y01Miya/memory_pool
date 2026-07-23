#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <random>
#include "ThreadSafeQueue.hpp"
#include "MemoryPool.hpp"

int main() {
    MemoryPool pool(32, 64);
    ThreadSafeQueue<int> task_queue;
    
    std::atomic<int> processed_count{0};
    std::atomic<int> timeout_count{0};  // 记录超时次数
    
    const int PRODUCER_NUM = 8;
    const int CONSUMER_NUM = 8;   
    const int TASKS_PER_PRODUCER = 500;

    std::vector<std::thread> consumers;
    for (int i = 0; i < CONSUMER_NUM; ++i) {
        consumers.emplace_back([&task_queue, &pool, &processed_count, &timeout_count, i]() {
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_int_distribution<> block_req(1, 15);

            while (auto task_id = task_queue.pop()) {
                int need_blocks = block_req(gen);
                std::vector<int> allocated_indices;
                bool allocated = false;

                // 前 4 个消费者使用“无限等待”，后 4 个使用“超时等待”
                if (i < 4) {
                    // 无限等待
                    allocated_indices = pool.allocate_blocks_wait(need_blocks);
                    allocated = true;
                } else {
                    // 超时等待：最多等 100 毫秒
                    auto [success, indices] = pool.allocate_blocks_wait_timeout(need_blocks, 100);
                    if (success) {
                        allocated_indices = std::move(indices);
                        allocated = true;
                    } else {
                        timeout_count++;
                        // 超时了，跳过该任务（模拟请求被丢弃或重试）
                        continue;
                    }
                }

                if (allocated) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(20 + (*task_id % 30)));
                    for (int idx : allocated_indices) {
                        pool.deallocate(idx);
                    }
                    processed_count++;
                }

                if (processed_count % 200 == 0 && processed_count > 0) {
                    std::cout << "📊 [状态] 已处理: " << processed_count.load() 
                              << " | 超时计数: " << timeout_count.load()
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
    std::cout << "⏱️  超时失败次数: " << timeout_count.load() << std::endl;
    std::cout << "📈 最终显存占用率: " << pool.get_usage() * 100 << "%" << std::endl;
    std::cout << "📉 最终碎片率: " << pool.get_fragmentation() * 100 << "%" << std::endl;
    std::cout << "===============================" << std::endl;

    return 0;
}