// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "gpu_reader.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// One set of measurements, all in base units: bytes and percent.
struct Sample
{
    double cpuPercent = 0;
    int cpuCores = 0;
    std::string cpuName;
    // One value per core, in kernel numbering order.
    std::vector<double> cores;

    GpuReading gpu;

    uint64_t memTotal = 0;
    uint64_t memUsed = 0;
    double memPercent = 0;

    uint64_t diskTotal = 0;
    uint64_t diskUsed = 0;
    uint64_t diskFree = 0;
    double diskPercent = 0;

    double netDown = 0;
    double netUp = 0;
    std::string netInterface;
    bool netWireless = false;
};

// Reads /proc, /sys and statvfs. Meant to be used from one worker thread at a
// time: it keeps the previous counters in itself.
class Collector
{
public:
    Collector();

    Sample sample();

private:
    struct CpuCounters
    {
        uint64_t total = 0;
        uint64_t idle = 0;
    };

    struct NetCounters
    {
        uint64_t rx = 0;
        uint64_t tx = 0;
    };

    static std::unordered_map<std::string, CpuCounters> readCpuCounters();
    static void readMemory(uint64_t* total, uint64_t* used, double* percent);
    static void readDisk(uint64_t* total, uint64_t* used, uint64_t* free, double* percent);

    std::unordered_map<std::string, CpuCounters> m_previousCores;
    std::unordered_map<std::string, NetCounters> m_previousNet;
    std::chrono::steady_clock::time_point m_previousTime;
    bool m_haveTime = false;

    int m_cpuCores = 0;
    std::string m_cpuName;

    GpuReader m_gpu;
};
