// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <array>
#include <cstddef>
#include <string_view>

enum class Metric {
    Cpu,
    Gpu,
    Ram,
    Disk,
    Network,
    Count,
};

struct MetricDefinition
{
    Metric metric;
    std::string_view id;
    std::string_view setting;
};

inline constexpr std::array<MetricDefinition, size_t(Metric::Count)> kMetricDefinitions {{
        {Metric::Cpu, "cpu", "cpu"},
        {Metric::Gpu, "gpu", "gpu"},
        {Metric::Ram, "ram", "ram"},
        {Metric::Disk, "disk", "disk"},
        {Metric::Network, "network", "network"},
}};

inline constexpr size_t metricIndex(Metric metric)
{
    return size_t(metric);
}
