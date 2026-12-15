package com.vishal.droidscope;

public class NativeEngine {

    static {
        System.loadLibrary("droidscope");
    }

    public static native long nativeInit(int capacityPerSource);

    public static native void nativePush(long handle, int sourceId, long tsNanos, float value);

    // returns {count, mean, min, max, stddev} over the last 60 seconds
    public static native float[] nativeGetStats(long handle, int sourceId);

    public static native int nativeGetAnomalyCount(long handle);

    public static native void nativeDestroy(long handle);
}
