// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "gpu_reader.h"

#include "base/file.h"
#include "base/strings.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <dirent.h>
#include <dlfcn.h>
#include <filesystem>
#include <map>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;
namespace strings = cutefish::base::strings;

namespace {

std::string readFile(const std::string& path)
{
    const auto contents = cutefish::base::file::read(path);
    return contents ? *contents : std::string();
}

bool isCardName(std::string_view name)
{
    if (!name.starts_with("card") || name.size() <= 4)
        return false;
    return std::all_of(name.begin() + 4, name.end(), [](char c) { return c >= '0' && c <= '9'; });
}

uint64_t delta(uint64_t current, uint64_t previous)
{
    return current >= previous ? current - previous : 0;
}

} // namespace

GpuReader::GpuReader()
{
    scanSysfs();
}

GpuReader::~GpuReader()
{
    if (m_nvmlReady && m_nvmlShutdown)
        m_nvmlShutdown();
    if (m_nvmlLibrary)
        dlclose(m_nvmlLibrary);
}

void GpuReader::scanSysfs()
{
    if (m_scanned)
        return;
    m_scanned = true;

    std::error_code error;
    const fs::path drm("/sys/class/drm");
    for (fs::directory_iterator it(drm, error), end; !error && it != end; it.increment(error)) {
        const std::string name = it->path().filename().string();
        if (!isCardName(name))
            continue;
        const std::string busy = it->path().string() + "/device/gpu_busy_percent";
        std::error_code fileError;
        if (fs::is_regular_file(busy, fileError))
            m_busyFiles.push_back(busy);
    }
    std::sort(m_busyFiles.begin(), m_busyFiles.end());
}

bool GpuReader::loadNvml()
{
    if (m_nvmlTried)
        return m_nvmlReady;
    m_nvmlTried = true;

    m_nvmlLibrary = dlopen("libnvidia-ml.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!m_nvmlLibrary)
        return false;

    const auto symbol = [this](const char* name) { return dlsym(m_nvmlLibrary, name); };
    auto init = reinterpret_cast<int (*)()>(symbol("nvmlInit_v2"));
    m_nvmlShutdown = reinterpret_cast<int (*)()>(symbol("nvmlShutdown"));
    m_nvmlDeviceGetCount = reinterpret_cast<int (*)(unsigned int*)>(symbol("nvmlDeviceGetCount_v2"));
    m_nvmlDeviceGetHandleByIndex
            = reinterpret_cast<int (*)(unsigned int, void**)>(symbol("nvmlDeviceGetHandleByIndex_v2"));
    m_nvmlDeviceGetUtilizationRates
            = reinterpret_cast<int (*)(void*, void*)>(symbol("nvmlDeviceGetUtilizationRates"));

    if (!init || !m_nvmlShutdown || !m_nvmlDeviceGetCount || !m_nvmlDeviceGetHandleByIndex
        || !m_nvmlDeviceGetUtilizationRates) {
        dlclose(m_nvmlLibrary);
        m_nvmlLibrary = nullptr;
        return false;
    }
    if (init() != 0) {
        m_nvmlShutdown = nullptr;
        dlclose(m_nvmlLibrary);
        m_nvmlLibrary = nullptr;
        return false;
    }
    m_nvmlReady = true;
    return true;
}

GpuReading GpuReader::sampleSysfs()
{
    GpuReading reading;
    for (const std::string& path : m_busyFiles) {
        const std::string text = readFile(path);
        if (text.empty())
            continue;
        const auto value = strings::toNumber<int>(text);
        if (!value)
            continue;
        reading.available = true;
        reading.percent = std::max(reading.percent, std::clamp(double(*value), 0.0, 100.0));
    }
    return reading;
}

GpuReading GpuReader::sampleNvml()
{
    GpuReading reading;
    if (!loadNvml())
        return reading;

    struct Utilization
    {
        unsigned int gpu;
        unsigned int memory;
    };

    unsigned int count = 0;
    if (m_nvmlDeviceGetCount(&count) != 0 || count == 0)
        return reading;
    reading.available = true;
    for (unsigned int index = 0; index < count; ++index) {
        void* device = nullptr;
        if (m_nvmlDeviceGetHandleByIndex(index, &device) != 0)
            continue;
        Utilization utilization {};
        if (m_nvmlDeviceGetUtilizationRates(device, &utilization) != 0)
            continue;
        reading.percent = std::max(reading.percent, std::clamp(double(utilization.gpu), 0.0, 100.0));
    }
    return reading;
}

namespace {

// One fdinfo, with the counters the kernel keeps for a DRM client.
struct Fdinfo
{
    std::string clientId;
    std::map<std::string, std::pair<uint64_t, uint64_t>> cycles;
    std::map<std::string, uint64_t> busy;
    std::map<std::string, int> capacities;
};

Fdinfo parseFdinfo(std::string_view contents)
{
    Fdinfo info;
    for (const std::string& line : strings::split(contents, '\n')) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        const std::string key = std::string(strings::trimmed(std::string_view(line).substr(0, colon)));
        const std::string_view rest = strings::trimmed(std::string_view(line).substr(colon + 1));
        const std::vector<std::string> values = strings::splitWhitespace(rest);
        if (key == "drm-client-id") {
            info.clientId = values.empty() ? std::string() : values.front();
        } else if (key.starts_with("drm-engine-capacity-")) {
            const std::string engine = key.substr(std::strlen("drm-engine-capacity-"));
            if (const auto value = strings::toNumber<int>(values.empty() ? std::string_view() : values.front()))
                info.capacities[engine] = std::max(1, *value);
        } else if (key.starts_with("drm-engine-")) {
            const std::string engine = key.substr(std::strlen("drm-engine-"));
            if (const auto value = strings::toNumber<uint64_t>(values.empty() ? std::string_view() : values.front()))
                info.busy[engine] = *value;
        } else if (key.starts_with("drm-total-cycles-")) {
            const std::string engine = key.substr(std::strlen("drm-total-cycles-"));
            if (const auto value = strings::toNumber<uint64_t>(values.empty() ? std::string_view() : values.front()))
                info.cycles[engine].second = *value;
        } else if (key.starts_with("drm-cycles-")) {
            const std::string engine = key.substr(std::strlen("drm-cycles-"));
            if (const auto value = strings::toNumber<uint64_t>(values.empty() ? std::string_view() : values.front()))
                info.cycles[engine].first = *value;
        }
    }
    return info;
}

} // namespace

GpuReading GpuReader::sampleFdinfo()
{
    const auto now = std::chrono::steady_clock::now();
    const double elapsed = m_havePrevious
            ? std::chrono::duration<double>(now - m_previousTime).count()
            : 0;

    std::unordered_map<std::string, Client> current;
    bool sawCounters = false;

    std::error_code error;
    for (fs::directory_iterator proc("/proc", error), end; !error && proc != end; proc.increment(error)) {
        const std::string pid = proc->path().filename().string();
        if (pid.empty() || !std::all_of(pid.begin(), pid.end(), [](char c) { return c >= '0' && c <= '9'; }))
            continue;

        const std::string fdDir = proc->path().string() + "/fd";
        DIR* descriptors = opendir(fdDir.c_str());
        if (!descriptors)
            continue;
        while (const dirent* entry = readdir(descriptors)) {
            if (entry->d_name[0] == '.')
                continue;
            char target[PATH_MAX];
            const ssize_t length = readlinkat(dirfd(descriptors), entry->d_name, target, sizeof(target));
            if (length <= 0 || size_t(length) == sizeof(target))
                continue;
            const std::string node(target, size_t(length));
            if (!node.starts_with("/dev/dri/"))
                continue;

            const std::string path = fdDir + '/' + entry->d_name;
            const Fdinfo info = parseFdinfo(readFile("/proc/" + pid + "/fdinfo/" + entry->d_name));
            if (info.busy.empty() && info.cycles.empty())
                continue;

            const std::string key = node + ':' + (info.clientId.empty() ? pid + ':' + entry->d_name : info.clientId);
            Client& client = current[key];
            for (const auto& [name, value] : info.busy) {
                Engine& engine = client.engines[name];
                engine.busyTime = std::max(engine.busyTime, value);
                engine.hasTime = true;
                sawCounters = true;
            }
            for (const auto& [name, value] : info.cycles) {
                Engine& engine = client.engines[name];
                engine.cycles = std::max(engine.cycles, value.first);
                engine.totalCycles = std::max(engine.totalCycles, value.second);
                engine.hasCycles = true;
                sawCounters = true;
            }
            for (const auto& [name, value] : info.capacities) {
                Engine& engine = client.engines[name];
                engine.capacity = std::max(engine.capacity, value);
            }
        }
        closedir(descriptors);
    }

    GpuReading reading;
    reading.available = sawCounters;
    if (sawCounters && elapsed > 0) {
        std::map<std::string, double> loads;
        for (const auto& [key, client] : current) {
            const auto previous = m_previousClients.find(key);
            if (previous == m_previousClients.end())
                continue;
            for (const auto& [name, engine] : client.engines) {
                const auto earlier = previous->second.engines.find(name);
                if (earlier == previous->second.engines.end())
                    continue;
                const Engine& before = earlier->second;
                double load = 0;
                if (engine.hasTime && before.hasTime) {
                    load = double(delta(engine.busyTime, before.busyTime)) / 1e9 / elapsed;
                } else if (engine.hasCycles && before.hasCycles && engine.totalCycles > before.totalCycles) {
                    load = double(delta(engine.cycles, before.cycles))
                            / double(engine.totalCycles - before.totalCycles);
                }
                if (load > 0)
                    loads[name] += load / std::max(1, engine.capacity);
            }
        }
        double busiest = 0;
        for (const auto& [name, load] : loads)
            busiest = std::max(busiest, load);
        reading.percent = std::clamp(100.0 * busiest, 0.0, 100.0);
    }

    m_previousClients = std::move(current);
    m_previousTime = now;
    m_havePrevious = true;
    return reading;
}

GpuReading GpuReader::sample()
{
    GpuReading reading = sampleSysfs();
    if (reading.available)
        return reading;
    reading = sampleNvml();
    if (reading.available)
        return reading;
    return sampleFdinfo();
}
