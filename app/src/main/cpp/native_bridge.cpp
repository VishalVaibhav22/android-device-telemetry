// JNI entry points for NativeEngine.java. The jlong handle is a TelemetryEngine
// pointer, so there is no global state on the C++ side.

#include <jni.h>

#include "telemetry_engine.h"

static TelemetryEngine* to_engine(jlong handle) {
    return reinterpret_cast<TelemetryEngine*>(handle);
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_vishal_droidscope_NativeEngine_nativeInit(JNIEnv*, jclass, jint capacityPerSource) {
    return reinterpret_cast<jlong>(new TelemetryEngine(capacityPerSource));
}

extern "C" JNIEXPORT void JNICALL
Java_com_vishal_droidscope_NativeEngine_nativePush(JNIEnv*, jclass, jlong h, jint sourceId,
                                                   jlong tsNanos, jfloat value) {
    to_engine(h)->push(sourceId, tsNanos, value);
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_vishal_droidscope_NativeEngine_nativeGetStats(JNIEnv* env, jclass, jlong h, jint sourceId) {
    Stats s = to_engine(h)->stats(sourceId);
    jfloat values[5] = {(jfloat) s.count, s.mean, s.min, s.max, s.stddev};

    jfloatArray result = env->NewFloatArray(5);
    if (result == nullptr) {
        // out of memory: the JVM has already queued an OutOfMemoryError for Java
        return nullptr;
    }
    env->SetFloatArrayRegion(result, 0, 5, values);
    return result;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_vishal_droidscope_NativeEngine_nativeGetAnomalyCount(JNIEnv*, jclass, jlong h) {
    return to_engine(h)->anomaly_count();
}

extern "C" JNIEXPORT void JNICALL
Java_com_vishal_droidscope_NativeEngine_nativeDestroy(JNIEnv*, jclass, jlong h) {
    delete to_engine(h);
}
