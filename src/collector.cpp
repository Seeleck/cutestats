// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "collector.h"

#include "base/file.h"
#include "base/strings.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <sys/statvfs.h>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;
namespace strings = cutefish::base::strings;

namespace {

std::string readFile(const std::string& path)
{
    const auto contents = cutefish::base::file::read(path);
    return contents ? *contents : std::string();
}

uint64_t toBytes(std::string_view text)
{
    return strings::toNumber<uint64_t>(text).value_or(0);
}

} // namespace

Collector::Collector()
{
    const std::string cpuinfo = readFile("/proc/cpuinfo");
    for (const std::string& line : strings::split(cpuinfo, '\n')) {
        if (line.starts_with("processor"))
            ++m_cpuCores;
        else if (m_cpuName.empty() && line.starts_with("model name")) {
            const size_t colon = line.find(':');
            if (colon != std::string::npos)
                m_cpuName = std::string(strings::trimmed(std::string_view(line).substr(colon + 1)));
        } else if (m_cpuName.empty() && line.starts_with("Hardware")) {
            const size_t colon = line.find(':');
            if (colon != std::string::npos)
                m_cpuName = std::string(strings::trimmed(std::string_view(line).substr(colon + 1)));
        }
    }
    if (m_cpuName.empty())
        m_cpuName = "CPU";
}

std::unordered_map<std::string, Collector::CpuCounters> Collector::readCpuCounters()
{
    std::unordered_map<std::string, CpuCounters> counters;
    const std::string stat = readFile("/proc/stat");
    for (const std::string& line : strings::split(stat, '\n')) {
        if (!line.starts_with("cpu"))
            continue;
        const std::vector<std::string> fields = strings::splitWhitespace(line);
        if (fields.size() < 5 || !fields[0].starts_with("cpu"))
            continue;

        CpuCounters cpu;
        // user, nice, system, idle, iowait, irq, softirq, steal. Guest time
        // is already counted in user and nice.
        for (size_t index = 1; index < std::min<size_t>(fields.size(), 9); ++index)
            cpu.total += toBytes(fields[index]);
        cpu.idle = toBytes(fields[4]);
        if (fields.size() > 5)
            cpu.idle += toBytes(fields[5]);
        counters.emplace(fields[0], cpu);
    }
    return counters;
}

void Collector::readMemory(uint64_t* total, uint64_t* used, double* percent)
{
    std::unordered_map<std::string, uint64_t> values;
    const std::string meminfo = readFile("/proc/meminfo");
    for (const std::string& line : strings::split(meminfo, '\n')) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        const std::string key(strings::trimmed(std::string_view(line).substr(0, colon)));
        const std::vector<std::string> fields
                = strings::splitWhitespace(std::string_view(line).substr(colon + 1));
        if (!fields.empty())
            values[key] = toBytes(fields.front()) * 1024;
    }
    const auto value = [&values](const std::string& key, uint64_t fallback = 0) {
        const auto it = values.find(key);
        return it == values.end() ? fallback : it->second;
    };

    *total = value("MemTotal");
    const uint64_t cache = value("Cached") + value("SReclaimable");
    const uint64_t fallback = value("MemFree") + value("Buffers") + cache
            - std::min(cache, value("Shmem"));
    const uint64_t available = std::min(*total, value("MemAvailable", fallback));
    *used = *total > available ? *total - available : 0;
    *percent = *total > 0 ? 100.0 * double(*used) / double(*total) : 0;
}

void Collector::readDisk(uint64_t* total, uint64_t* used, uint64_t* free, double* percent)
{
    *total = *used = *free = 0;
    *percent = 0;

    struct statvfs info;
    if (statvfs("/", &info) != 0)
        return;
    const uint64_t block = info.f_frsize;
    *total = uint64_t(info.f_blocks) * block;
    *free = uint64_t(info.f_bavail) * block;
    *used = *total - uint64_t(info.f_bfree) * block;
    *percent = *total > 0 ? 100.0 * double(*used) / double(*total) : 0;
}

Sample Collector::sample()
{
    Sample sample;
    sample.cpuName = m_cpuName;
    sample.cpuCores = m_cpuCores;

    const auto now = std::chrono::steady_clock::now();
    const double elapsed = m_haveTime
            ? std::chrono::duration<double>(now - m_previousTime).count()
            : 0;

    auto cpus = readCpuCounters();
    const auto totalCpu = cpus.find("cpu");
    if (totalCpu != cpus.end()) {
        const auto previous = m_previousCores.find("cpu");
        if (previous != m_previousCores.end() && totalCpu->second.total > previous->second.total) {
            const uint64_t total = totalCpu->second.total - previous->second.total;
            const uint64_t idle = totalCpu->second.idle >= previous->second.idle
                    ? totalCpu->second.idle - previous->second.idle
                    : 0;
            sample.cpuPercent = 100.0 * double(total - std::min(idle, total)) / double(total);
        }
    }
    sample.cpuPercent = std::clamp(sample.cpuPercent, 0.0, 100.0);

    // One bar per core, in the kernel's numbering. A core the kernel does not
    // list now keeps a zero bar.
    int coreCount = m_cpuCores;
    for (const auto& entry : cpus) {
        if (entry.first == "cpu")
            continue;
        if (const auto number = strings::toNumber<int>(std::string_view(entry.first).substr(3)))
            coreCount = std::max(coreCount, *number + 1);
    }
    sample.cores.assign(size_t(std::max(0, coreCount)), 0);
    for (const auto& [name, counters] : cpus) {
        if (name == "cpu")
            continue;
        const auto number = strings::toNumber<int>(std::string_view(name).substr(3));
        if (!number || *number < 0 || size_t(*number) >= sample.cores.size())
            continue;
        const auto previous = m_previousCores.find(name);
        if (previous == m_previousCores.end() || counters.total <= previous->second.total)
            continue;
        const uint64_t total = counters.total - previous->second.total;
        const uint64_t idle = counters.idle >= previous->second.idle ? counters.idle - previous->second.idle : 0;
        sample.cores[size_t(*number)] = 100.0 * double(total - std::min(idle, total)) / double(total);
    }
    sample.cpuCores = int(sample.cores.size());

    readMemory(&sample.memTotal, &sample.memUsed, &sample.memPercent);
    readDisk(&sample.diskTotal, &sample.diskUsed, &sample.diskFree, &sample.diskPercent);

    struct Interface
    {
        std::string name;
        uint64_t rx = 0;
        uint64_t tx = 0;
        bool up = false;
        bool physical = false;
        bool wireless = false;
    };

    std::vector<Interface> interfaces;
    std::unordered_map<std::string, NetCounters> counters;
    const std::string devices = readFile("/proc/net/dev");
    for (const std::string& line : strings::split(devices, '\n')) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        const std::string name(strings::trimmed(std::string_view(line).substr(0, colon)));
        if (name.empty() || name == "lo")
            continue;
        const std::vector<std::string> values
                = strings::splitWhitespace(std::string_view(line).substr(colon + 1));
        if (values.size() < 16)
            continue;

        Interface interface;
        interface.name = name;
        interface.rx = toBytes(values[0]);
        interface.tx = toBytes(values[8]);
        counters[name] = {interface.rx, interface.tx};

        const std::string directory = "/sys/class/net/" + name;
        const std::string state(strings::trimmed(readFile(directory + "/operstate")));
        interface.up = state == "up" || state == "unknown";
        std::error_code error;
        interface.physical = fs::exists(directory + "/device", error);
        error.clear();
        interface.wireless = fs::exists(directory + "/wireless", error);
        interfaces.push_back(std::move(interface));
    }

    const bool havePhysical = std::any_of(interfaces.begin(), interfaces.end(),
                                          [](const Interface& interface) {
                                              return interface.up && interface.physical;
                                          });
    for (const Interface& interface : interfaces) {
        if (!interface.up || (havePhysical && !interface.physical))
            continue;
        const auto previous = m_previousNet.find(interface.name);
        if (previous == m_previousNet.end() || elapsed <= 0)
            continue;
        sample.netDown += double(interface.rx >= previous->second.rx ? interface.rx - previous->second.rx : 0)
                / elapsed;
        sample.netUp += double(interface.tx >= previous->second.tx ? interface.tx - previous->second.tx : 0)
                / elapsed;
    }

    // The default route names the interface the bar's network icon follows.
    const std::string routes = readFile("/proc/net/route");
    int bestMetric = 0;
    for (const std::string& line : strings::split(routes, '\n')) {
        const std::vector<std::string> fields = strings::splitWhitespace(line);
        if (fields.size() < 8 || fields[0] == "Iface" || fields[1] != "00000000")
            continue;
        const int metric = strings::toNumber<int>(fields[6]).value_or(0);
        if (sample.netInterface.empty() || metric < bestMetric) {
            sample.netInterface = fields[0];
            bestMetric = metric;
        }
    }
    if (sample.netInterface.empty()) {
        for (const Interface& interface : interfaces) {
            if (interface.up) {
                sample.netInterface = interface.name;
                break;
            }
        }
    }
    if (!sample.netInterface.empty()) {
        std::error_code error;
        sample.netWireless = fs::exists("/sys/class/net/" + sample.netInterface + "/wireless", error);
    }

    sample.gpu = m_gpu.sample();

    m_previousCores = std::move(cpus);
    m_previousNet = std::move(counters);
    m_previousTime = now;
    m_haveTime = true;
    return sample;
}
