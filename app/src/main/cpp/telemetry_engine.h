#pragma once

#include <atomic>
#include <cstdint>

#include "circular_buffer.h"

// source ids: 0 = accelerometer, 1 = gyroscope, 2 = battery, 3 = memory
const int SOURCE_ACCELEROMETER = 0;
const int SOURCE_GYROSCOPE = 1;
const int SOURCE_BATTERY = 2;
const int SOURCE_MEMORY = 3;
const int SOURCE_COUNT = 4;

struct Stats {
    int count;
    float mean;
    float min;
    float max;
    float stddev;
};

class TelemetryEngine {
public:
    explicit TelemetryEngine(int capacity_per_source);

    void push(int source_id, int64_t ts_ns, float value);
    Stats stats(int source_id) const;
    int anomaly_count() const;

private:
    bool is_anomaly(int source_id, float value) const;

    CircularBuffer<Sample> buffers_[SOURCE_COUNT];
    // push() runs on the sensor thread and anomaly_count() on a Binder thread
    std::atomic<int> anomaly_count_;
};
