// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "collector.h"
#include "metric.h"

#include "base/settings.h"
#include "base/thread_pool.h"
#include "base/timer.h"
#include "ui/menu.h"

#include <array>
#include <memory>
#include <string>

namespace cutefish::base::dbus {
class Object;
}
namespace cutefish::ui {
class Application;
class StatusItem;
} // namespace cutefish::ui

class MetricBlockView;

enum class CpuDisplay {
    Total,
    Cores,
};

enum class RamDisplay {
    Percent,
    Amount,
};

class CuteStats
{
public:
    explicit CuteStats(cutefish::ui::Application& app);
    ~CuteStats();

    CuteStats(const CuteStats&) = delete;
    CuteStats& operator=(const CuteStats&) = delete;

    // False when another instance owns the bus name and was asked to open
    // its menu instead.
    bool start();

private:
    struct Entry
    {
        Metric metric = Metric::Cpu;
        bool enabled = true;
        size_t row = 0;
    };

    void loadSettings();
    void buildMenu();
    void refreshMenu();
    void createBlock();
    void updateBlock();
    void sample();
    void toggleMetric(Metric metric);
    void setCpuDisplay(CpuDisplay display);
    void setRamDisplay(RamDisplay display);
    void setInterval(int seconds);
    void openMenu();
    void closeMenu();
    int enabledCount() const;
    Entry* entryFor(Metric metric);
    const Entry* entryFor(Metric metric) const;

    std::string barValue(Metric metric) const;
    std::string menuValue(Metric metric) const;
    std::string tooltip(Metric metric) const;
    static std::string formatPercent(double percent);
    static std::string formatCompactRate(double bytesPerSecond);
    static std::string sizeText(uint64_t bytes);
    static std::string formatBytes(uint64_t bytes);
    static std::string formatRate(double bytesPerSecond);

    cutefish::ui::Application& m_app;
    cutefish::base::Settings m_settings;
    std::array<Entry, size_t(Metric::Count)> m_entries;
    std::unique_ptr<cutefish::ui::StatusItem> m_item;
    MetricBlockView* m_block = nullptr;
    cutefish::ui::Menu m_menu;
    cutefish::ui::Menu* m_cpuMenu = nullptr;
    cutefish::ui::Menu* m_ramMenu = nullptr;
    cutefish::ui::Menu* m_intervalMenu = nullptr;
    size_t m_cpuTotalRow = 0;
    size_t m_cpuCoresRow = 0;
    size_t m_ramPercentRow = 0;
    size_t m_ramAmountRow = 0;
    std::array<size_t, 3> m_intervalRows {};
    int m_interval = 1;
    CpuDisplay m_cpuDisplay = CpuDisplay::Total;
    RamDisplay m_ramDisplay = RamDisplay::Percent;
    cutefish::base::Timer m_timer;
    cutefish::base::Job m_job;
    std::shared_ptr<Collector> m_collector;
    Sample m_sample;
    std::unique_ptr<cutefish::base::dbus::Object> m_object;
};
