#include "telemetry_engine.h"

#include <cmath>
#include <ctime>

const float ACCEL_MAX_MS2 = 25.0f;
const float GYRO_MAX_RADS = 10.0f;
const float BATTERY_MIN_PERCENT = 15.0f;
const float MEMORY_MIN_MB = 200.0f;

const int64_t WINDOW_NS = 60LL * 1000 * 1000 * 1000;

// Java stamps samples with SystemClock.elapsedRealtimeNanos(), which reads
// CLOCK_BOOTTIME, so "now" must come from the same clock
static int64_t now_ns() {
    timespec ts;
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return (int64_t) ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static bool is_valid_source(int source_id) {
    return source_id >= 0 && source_id < SOURCE_COUNT;
}

TelemetryEngine::TelemetryEngine(int capacity_per_source)
    : buffers_{CircularBuffer<Sample>(capacity_per_source),
               CircularBuffer<Sample>(capacity_per_source),
               CircularBuffer<Sample>(capacity_per_source),
               CircularBuffer<Sample>(capacity_per_source)},
      anomaly_count_(0) {}

void TelemetryEngine::push(int source_id, int64_t ts_ns, float value) {
    if (!is_valid_source(source_id)) {
        return;
    }
    buffers_[source_id].push(Sample{ts_ns, value});
    if (is_anomaly(source_id, value)) {
        anomaly_count_++;
    }
}

Stats TelemetryEngine::stats(int source_id) const {
    Stats result = {0, 0.0f, 0.0f, 0.0f, 0.0f};
    if (!is_valid_source(source_id)) {
        return result;
    }

    std::vector<Sample> samples = buffers_[source_id].snapshot_since(now_ns() - WINDOW_NS);
    if (samples.empty()) {
        return result;
    }

    double sum = 0.0;
    float min = samples[0].value;
    float max = samples[0].value;
    for (size_t i = 0; i < samples.size(); i++) {
        float v = samples[i].value;
        sum += v;
        if (v < min) min = v;
        if (v > max) max = v;
    }
    double mean = sum / samples.size();

    double squared_diff_sum = 0.0;
    for (size_t i = 0; i < samples.size(); i++) {
        double diff = samples[i].value - mean;
        squared_diff_sum += diff * diff;
    }

    result.count = (int) samples.size();
    result.mean = (float) mean;
    result.min = min;
    result.max = max;
    result.stddev = (float) std::sqrt(squared_diff_sum / samples.size());
    return result;
}

int TelemetryEngine::anomaly_count() const {
    return anomaly_count_.load();
}

bool TelemetryEngine::is_anomaly(int source_id, float value) const {
    switch (source_id) {
        case SOURCE_ACCELEROMETER: return value > ACCEL_MAX_MS2;
        case SOURCE_GYROSCOPE:     return value > GYRO_MAX_RADS;
        case SOURCE_BATTERY:       return value < BATTERY_MIN_PERCENT;
        case SOURCE_MEMORY:        return value < MEMORY_MIN_MB;
        default:                   return false;
    }
}
