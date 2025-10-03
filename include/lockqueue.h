/*this file is a lockqueue*/

#pragma once
#include <queue>
#include <mutex>
#include <condition_variable>

// 异步队列
template <typename T>
class LockQueue {
public:
    void Push(const T &data) {
        // 多个Worker会写日志
        std::lock_guard<std::mutex> lock(_mutex);
        _queue.push(data);
        _cond.notify_one(); // 通知消费者
    }

    // read log queue, write to file
    T Pop() {
        std::unique_lock<std::mutex> lock(_mutex);
        // 队列为空，等待
        _cond.wait(lock, [this]() {
            return !_queue.empty();
        });
        T data = _queue.front();
        _queue.pop();
        return data;
    }

private:
    std::queue<T> _queue;
    std::mutex _mutex;
    std::condition_variable _cond;
};