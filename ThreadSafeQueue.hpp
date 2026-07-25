#pragma once
#include <deque>
#include <mutex>
#include <condition_variable>
#include <optional>

template<typename T>
class ThreadSafeQueue {
private:
    std::deque<T> deque_;          // 改用 deque，支持前后插入
    mutable std::mutex mtx_;
    std::condition_variable cv_;
    bool shutdown_ = false;

public:
    void push(T value) {
        std::lock_guard<std::mutex> lock(mtx_);
        deque_.push_back(std::move(value));
        cv_.notify_one();
    }

    // 🆕 核心升级：放回队首（用于调度器的"回退"操作）
    void push_front(T value) {
        std::lock_guard<std::mutex> lock(mtx_);
        deque_.push_front(std::move(value));
        cv_.notify_one();
    }

    std::optional<T> pop() {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this] { return !deque_.empty() || shutdown_; });
        if (shutdown_ && deque_.empty()) return std::nullopt;
        T value = std::move(deque_.front());
        deque_.pop_front();
        return value;
    }

    void shutdown() {
        std::lock_guard<std::mutex> lock(mtx_);
        shutdown_ = true;
        cv_.notify_all();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return deque_.size();
    }
};