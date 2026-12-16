# DroidScope — Android Telemetry & Diagnostics

DroidScope records accelerometer, gyroscope, battery and memory telemetry from a
foreground service that runs in its own process. The app talks to that service
over AIDL and Binder IPC. The service passes each sample through JNI into a C++
engine, which keeps a rolling 60-second window per source and uses it for
statistics and threshold anomaly detection. Each recording session is also
written to a timestamped CSV file.

**Stack:** Java, C++, AIDL, Binder IPC, JNI, Android SDK

> **Status:** Stage 1 (Gradle/CMake build, C++ engine, JNI bridge, stub
> activity) is written. Stages 2–3 (the AIDL service, collectors and CSV export)
> are in progress, so parts of this README describe the planned design.

## Architecture

```mermaid
flowchart LR
    subgraph UI["Process 1: com.vishal.droidscope"]
        A["MainActivity<br/>polls getStatus() at 1 Hz"]
    end

    subgraph SVC["Process 2: com.vishal.droidscope:telemetry"]
        S["TelemetryService<br/>(foreground, dataSync)"]
        C["SensorCollector<br/>BatteryCollector<br/>MemoryCollector"]
        W["SessionWriter<br/>sessions/&lt;id&gt;.csv"]
        N["NativeEngine.java"]
        E["C++ TelemetryEngine<br/>4 circular buffers<br/>60 s stats + anomalies"]
    end

    A -- "AIDL / Binder" --> S
    S --> C
    C -- "full sample" --> W
    C -- "one float" --> N
    N -- "JNI" --> E
```

The two layers split the work like this:

- **C++** owns only the rolling 60-second analysis window. It never touches the
  filesystem.
- **Java** owns the durable session log and appends every sample to a CSV.
- **Only one float crosses JNI per sample.** For example, the accelerometer
  sends its magnitude `sqrt(x²+y²+z²)`, while the CSV gets the full x, y, z.

## Prerequisites

The app is built and tested on **Windows 11 with WSL2 Ubuntu**, using the
command-line Android SDK and no Android Studio. The phone connects over USB and
is passed into WSL with **usbipd-win**.

| Tool                  | Version              |
| --------------------- | -------------------- |
| JDK                   | 17                   |
| Gradle                | 8.7, via the wrapper |
| Android Gradle Plugin | 8.5.2                |
| Android SDK platform  | 34                   |
| Build tools           | 34.0.0               |
| NDK                   | 26.1.10909125        |
| CMake                 | 3.22.1               |

Inside WSL Ubuntu, install the JDK:

```bash
sudo apt install openjdk-17-jdk adb
```

Then download the Android command-line tools from developer.android.com and
unpack them to `~/android-sdk/cmdline-tools/latest`. After that:

```bash
export ANDROID_HOME=$HOME/android-sdk
export PATH=$ANDROID_HOME/cmdline-tools/latest/bin:$ANDROID_HOME/platform-tools:$PATH

sdkmanager "platform-tools" "platforms;android-34" "build-tools;34.0.0" \
           "ndk;26.1.10909125" "cmake;3.22.1"
```

## Connecting the phone to WSL

In an administrator PowerShell on Windows:

```powershell
usbipd list                      # find the phone's BUSID
usbipd bind --busid <BUSID>      # one-time
usbipd attach --wsl --busid <BUSID>
```

Then in WSL, check that the phone is listed:

```bash
adb devices
```

## Build and install

```bash
./gradlew assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

There is only a debug build type. The debug APK is debuggable by design.

To confirm that the service runs in its own process, start the app and run:

```bash
adb shell ps -A | grep droidscope
```

You should see two processes: `com.vishal.droidscope` and
`com.vishal.droidscope:telemetry`.

```
<paste real ps output here>
```

## The three AIDL operations

`ITelemetryService.aidl` exposes exactly three methods:

| Method                                | What it does                                                                                                                         |
| ------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| `String startRecording(String label)` | Creates a session id of the form `yyyyMMdd_HHmmss_<label>`, opens a new CSV file, starts all collectors, and returns the session id. |
| `String stopRecording()`              | Stops the collectors, closes the CSV, and returns its absolute path.                                                                 |
| `TelemetryStatus getStatus()`         | Returns a small Parcelable: recording flag, session id, sample count, anomaly count and service uptime.                              |

There are no callbacks. The activity polls `getStatus()` once a second.

## The four telemetry sources

| Source        | API                          | Rate                | Sent to C++  | Written to CSV         | Anomaly when |
| ------------- | ---------------------------- | ------------------- | ------------ | ---------------------- | ------------ |
| Accelerometer | `SensorManager`              | `SENSOR_DELAY_GAME` | magnitude    | x, y, z                | > 25.0 m/s²  |
| Gyroscope     | `SensorManager`              | `SENSOR_DELAY_GAME` | magnitude    | x, y, z                | > 10.0 rad/s |
| Battery       | `ACTION_BATTERY_CHANGED`     | 1 Hz                | level %      | level, temperature     | < 15 %       |
| Memory        | `ActivityManager.MemoryInfo` | 1 Hz                | available MB | available MB, total MB | < 200 MB     |

The C++ engine keeps 3000 samples per source. The 60-second window is enforced
by timestamp inside `stats()`, so it stays exact whatever the real sample rate is.

## CSV output

Each session is saved on the phone as:

```
/sdcard/Android/data/com.vishal.droidscope/files/sessions/<sessionId>.csv
```

To copy it to your computer:

```bash
adb pull /sdcard/Android/data/com.vishal.droidscope/files/sessions/<sessionId>.csv
```

Each sample is one row, and unused columns are left empty:

```
timestamp_ms,source,v1,v2,v3
<paste a few real rows from a recorded session here>
```

## Design notes

**Why a separate process?**
It isolates the recording service from the UI. An activity crash does not stop
telemetry, and the app has to use a real IPC boundary instead of shared memory.

**Why AIDL rather than a Messenger or a bound local service?**
AIDL gives a typed, generated interface that works across processes. A local
binder cannot cross the process boundary at all.

**Why is the mutex in the circular buffer necessary?**
Sensor callbacks push samples on a sensor thread, while `stats()` is called from
a Binder thread. Reading while another thread writes is a real race, not a
theoretical one.

**Why does C++ not write the CSV?**
Persistence is not an analysis concern. Keeping file I/O in Java keeps the JNI
surface at five functions that only pass plain values. Only the small
`TelemetryStatus` snapshot crosses AIDL, which stays far below Binder's ~1 MB
transaction limit.

**Why poll instead of using a callback?**
A `oneway` callback interface would double the AIDL surface and its failure
modes. At a 1 Hz refresh, that buys nothing.

## Testing

See [TESTING.md](TESTING.md) for the manual test log. It covers service
lifecycle and reconnection across 10 sessions on Android 14.
