#include <iostream>
#include <thread>
#include <vector>
#include <random>
#include <chrono>
#include "ThreadSafeQueue.hpp"
#include "MemoryPool.hpp"
#include "AdaptiveScheduler.hpp"

int main() {
    // 恢复极限压力配置：32 块显存，看看自适应调度器能不能顶住
    MemoryPool pool(32, 64);
    ThreadSafeQueue<Task> task_queue;

    const int PRODUCER_NUM = 8;
    const int TASKS_PER_PRODUCER = 500;

    // 生产者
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

    // 启动自适应调度器
    AdaptiveScheduler scheduler(task_queue, pool, 8);  // 最大批次 8
    std::thread scheduler_thread(&AdaptiveScheduler::run, &scheduler);

    // 等待生产者完成
    for (auto &t : producers) t.join();
    std::cout << "✅ 所有生产者已完成，总任务数: 4000" << std::endl;

    // 等待队列清空（调度器会处理完所有任务）
    while (task_queue.size() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // 优雅关闭
    task_queue.shutdown();
    scheduler.stop();
    scheduler_thread.join();

    std::cout << "\n========== 模拟结束 ==========" << std::endl;
    std::cout << "📦 调度策略: 自适应攒批（最大批次 8，动态水位线 90%）" << std::endl;
    std::cout << "✅ 成功处理任务数: " << scheduler.get_processed() << std::endl;
    std::cout << "📈 最终显存占用率: " << pool.get_usage() * 100 << "%" << std::endl;
    std::cout << "📉 最终碎片率: " << pool.get_fragmentation() * 100 << "%" << std::endl;
    std::cout << "===============================" << std::endl;

    return 0;
}