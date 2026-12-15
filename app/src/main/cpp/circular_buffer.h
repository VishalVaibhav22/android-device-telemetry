#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

struct Sample {
    int64_t timestamp_ns;
    float value;
};

// T must have a timestamp_ns field. Once full, each push overwrites the oldest entry.
template <typename T>
class CircularBuffer {
public:
    explicit CircularBuffer(size_t capacity)
        : data_(capacity), capacity_(capacity), next_index_(0), count_(0) {}

    void push(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        data_[next_index_] = item;
        next_index_ = (next_index_ + 1) % capacity_;
        if (count_ < capacity_) {
            count_++;
        }
    }

    // returns a copy, so the caller never holds a reference into the buffer
    // after the lock is released
    std::vector<T> snapshot_since(int64_t oldest_ns) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<T> result;
        result.reserve(count_);

        size_t oldest_index = (next_index_ + capacity_ - count_) % capacity_;
        for (size_t i = 0; i < count_; i++) {
            const T& item = data_[(oldest_index + i) % capacity_];
            if (item.timestamp_ns >= oldest_ns) {
                result.push_back(item);
            }
        }
        return result;
    }

private:
    std::vector<T> data_;
    size_t capacity_;
    size_t next_index_;
    size_t count_;
    // mutable so that the const snapshot_since() can still take the lock
    mutable std::mutex mutex_;
};
