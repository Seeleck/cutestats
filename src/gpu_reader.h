// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

struct GpuReading
{
    // False when no driver here reports GPU activity.
    bool available = false;
    double percent = 0;
};

// The first of these that reports anything:
//  - the amdgpu driver's gpu_busy_percent file,
//  - NVML for an NVIDIA card (loaded only when its library is there),
//  - the DRM clients' fdinfo busy counters, which Intel and others expose.
class GpuReader
{
public:
    GpuReader();
    ~GpuReader();

    GpuReading sample();

private:
    struct Engine
    {
        uint64_t busyTime = 0;
        uint64_t cycles = 0;
        uint64_t totalCycles = 0;
        int capacity = 1;
        bool hasTime = false;
        bool hasCycles = false;
    };

    struct Client
    {
        std::map<std::string, Engine> engines;
    };

    void scanSysfs();
    bool loadNvml();
    GpuReading sampleSysfs();
    GpuReading sampleNvml();
    GpuReading sampleFdinfo();

    std::vector<std::string> m_busyFiles;
    bool m_scanned = false;

    std::unordered_map<std::string, Client> m_previousClients;
    std::chrono::steady_clock::time_point m_previousTime;
    bool m_havePrevious = false;

    // libnvidia-ml, resolved by hand so the program does not need it to run.
    void* m_nvmlLibrary = nullptr;
    bool m_nvmlTried = false;
    bool m_nvmlReady = false;
    int (*m_nvmlShutdown)() = nullptr;
    int (*m_nvmlDeviceGetCount)(unsigned int*) = nullptr;
    int (*m_nvmlDeviceGetHandleByIndex)(unsigned int, void**) = nullptr;
    int (*m_nvmlDeviceGetUtilizationRates)(void*, void*) = nullptr;
};
