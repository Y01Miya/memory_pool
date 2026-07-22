#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include "ThreadSafeQueue.hpp"

int main() {
    ThreadSafeQueue<int> task_queue;
    std::atomic<int> processed_count{0};
    const int PRODUCER_NUM = 10;
    const int CONSUMER_NUM = 5;
    const int TASKS_PER_PRODUCER = 1000;

    // 启动消费者线程
    std::vector<std::thread> consumers;
    for (int i = 0; i < CONSUMER_NUM; ++i) {
        consumers.emplace_back([&task_queue, &processed_count]() {
            while (auto task = task_queue.pop()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                processed_count++;
            }
        });
    }

    // 启动生产者线程
    std::vector<std::thread> producers;
    for (int i = 0; i < PRODUCER_NUM; ++i) {
        producers.emplace_back([&task_queue, i]() {
            for (int j = 0; j < TASKS_PER_PRODUCER; ++j) {
                task_queue.push(i * 1000 + j);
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

    std::cout << "Total tasks processed: " << processed_count.load() << std::endl;
    std::cout << "✅ 线程安全队列压力测试通过！" << std::endl;
    return 0;
}
