// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "app.h"

#include "metric_item.h"

#include "base/dbus.h"
#include "base/i18n.h"
#include "base/locale.h"
#include "base/paths.h"
#include "ui/application.h"
#include "ui/status_item.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

using namespace cutefish;
namespace dbus = cutefish::base::dbus;
namespace i18n = cutefish::i18n;

namespace {

constexpr char kService[] = "org.cutefish.CuteStats";
constexpr char kPath[] = "/CuteStats";
constexpr std::array<int, 3> kIntervals {1, 5, 10};

std::string percentText(double percent)
{
    return base::Locale::system().toString(std::clamp(percent, 0.0, 100.0), 0) + "%";
}

std::string metricName(Metric metric)
{
    switch (metric) {
    case Metric::Cpu:
        return i18n::tr("CPU");
    case Metric::Gpu:
        return i18n::tr("GPU");
    case Metric::Ram:
        return i18n::tr("RAM");
    case Metric::Disk:
        return i18n::tr("Disk");
    case Metric::Network:
        return i18n::tr("Network");
    case Metric::Count:
        break;
    }
    return {};
}

bool validInterval(int seconds)
{
    return std::find(kIntervals.begin(), kIntervals.end(), seconds) != kIntervals.end();
}

// NBSP keeps the bar columns as wide from one value to the next; Skia trims
// an ordinary leading space.
std::string padLeft(std::string text, size_t width)
{
    if (text.size() >= width)
        return text;
    std::string result;
    result.reserve(text.size() + (width - text.size()) * 2);
    for (size_t index = text.size(); index < width; ++index)
        result += "\xC2\xA0";
    result += text;
    return result;
}

} // namespace

CuteStats::CuteStats(ui::Application& app)
    : m_app(app)
    , m_settings(base::paths::cutefishConfig("cutestats"))
    , m_collector(std::make_shared<Collector>())
{
    for (size_t index = 0; index < m_entries.size(); ++index)
        m_entries[index].metric = kMetricDefinitions[index].metric;
}

CuteStats::~CuteStats()
{
    m_job.cancel();
    m_timer.stop();
    m_menu.onClosed = nullptr;
    closeMenu();
    m_block = nullptr;
    m_item.reset();
    m_object.reset();
}

bool CuteStats::start()
{
    base::dbus::Connection* bus = m_app.sessionBus();
    if (bus && !bus->requestName(kService)) {
        dbus::Proxy running(bus, kService, kPath, kService);
        running.setTimeout(std::chrono::seconds(1));
        running.call("toggleMenu");
        return false;
    }

    loadSettings();
    buildMenu();
    createBlock();

    if (bus) {
        m_object = std::make_unique<dbus::Object>(bus, kPath, kService);
        m_object->addMethod("toggleMenu", [this] { openMenu(); });
        m_object->addMethod("setMetricEnabled", [this](std::string id, bool enabled) {
            for (size_t index = 0; index < m_entries.size(); ++index) {
                if (kMetricDefinitions[index].id != id)
                    continue;
                Entry& entry = m_entries[index];
                if (entry.enabled != enabled)
                    toggleMetric(entry.metric);
                break;
            }
        });
        m_object->addMethod("setCpuDisplay", [this](std::string mode) {
            setCpuDisplay(mode == "cores" ? CpuDisplay::Cores : CpuDisplay::Total);
        });
        m_object->addMethod("setRamDisplay", [this](std::string mode) {
            setRamDisplay(mode == "amount" ? RamDisplay::Amount : RamDisplay::Percent);
        });
        m_object->addMethod("setInterval", [this](int seconds) { setInterval(seconds); });
        m_object->addMethod("quit", [this] { m_app.quit(); });
        m_object->publish();
    }

    m_timer.setInterval(std::chrono::seconds(m_interval));
    m_timer.onTimeout = [this] { sample(); };
    m_timer.start();
    sample();
    return true;
}

void CuteStats::loadSettings()
{
    bool any = false;
    for (size_t index = 0; index < m_entries.size(); ++index) {
        Entry& entry = m_entries[index];
        entry.enabled = m_settings.boolValue(std::string(kMetricDefinitions[index].setting), true);
        any = any || entry.enabled;
    }
    // Without a way back to the menu, keeping one metric on is essential.
    if (!any) {
        m_entries.front().enabled = true;
        m_settings.setValue(std::string(kMetricDefinitions.front().setting), true);
        m_settings.sync();
    }

    m_cpuDisplay = m_settings.stringValue("cpu_mode", "total") == "cores" ? CpuDisplay::Cores
                                                                         : CpuDisplay::Total;
    m_ramDisplay = m_settings.stringValue("ram_mode", "percent") == "amount" ? RamDisplay::Amount
                                                                            : RamDisplay::Percent;
    m_interval = int(m_settings.intValue("interval", 1));
    if (!validInterval(m_interval))
        m_interval = 1;
}

void CuteStats::buildMenu()
{
    m_menu.clear();
    for (size_t index = 0; index < m_entries.size(); ++index) {
        Entry& entry = m_entries[index];
        entry.row = m_menu.addItem(metricName(entry.metric),
                                   [this, metric = entry.metric] { toggleMetric(metric); });
        m_menu.setItemChecked(entry.row, entry.enabled);
    }

    m_menu.addSeparator();
    m_cpuMenu = m_menu.addSubmenu(i18n::tr("CPU format"));
    m_cpuTotalRow = m_cpuMenu->addItem(i18n::tr("Total percentage"),
                                       [this] { setCpuDisplay(CpuDisplay::Total); });
    m_cpuCoresRow = m_cpuMenu->addItem(i18n::tr("Per core"),
                                       [this] { setCpuDisplay(CpuDisplay::Cores); });

    m_ramMenu = m_menu.addSubmenu(i18n::tr("RAM format"));
    m_ramPercentRow = m_ramMenu->addItem(i18n::tr("Percentage"),
                                         [this] { setRamDisplay(RamDisplay::Percent); });
    m_ramAmountRow = m_ramMenu->addItem(i18n::tr("Used amount"),
                                        [this] { setRamDisplay(RamDisplay::Amount); });

    m_intervalMenu = m_menu.addSubmenu(i18n::tr("Refresh every"));
    for (size_t index = 0; index < kIntervals.size(); ++index) {
        const int seconds = kIntervals[index];
        m_intervalRows[index] = m_intervalMenu->addItem(
                i18n::format(i18n::tr("{seconds} s"), {{"seconds", std::to_string(seconds)}}),
                [this, seconds] { setInterval(seconds); });
    }

    m_menu.addSeparator();
    const size_t quit = m_menu.addItem(i18n::tr("Quit"), [this] { m_app.quit(); });
    m_menu.setItemGlyph(quit, "cutestats-quit");
    m_menu.setMinimumWidth(280);
    m_menu.onAboutToShow = [this] { refreshMenu(); };
}

void CuteStats::refreshMenu()
{
    const int active = enabledCount();
    for (Entry& entry : m_entries) {
        m_menu.setItemChecked(entry.row, entry.enabled);
        m_menu.setItemShortcut(entry.row, menuValue(entry.metric));
        // The last visible metric cannot be turned off; otherwise the menu
        // itself would have no anchor left to open from.
        m_menu.setItemEnabled(entry.row, !(entry.enabled && active == 1));
    }

    m_cpuMenu->setItemChecked(m_cpuTotalRow, m_cpuDisplay == CpuDisplay::Total);
    m_cpuMenu->setItemChecked(m_cpuCoresRow, m_cpuDisplay == CpuDisplay::Cores);
    m_ramMenu->setItemChecked(m_ramPercentRow, m_ramDisplay == RamDisplay::Percent);
    m_ramMenu->setItemChecked(m_ramAmountRow, m_ramDisplay == RamDisplay::Amount);
    for (size_t index = 0; index < kIntervals.size(); ++index)
        m_intervalMenu->setItemChecked(m_intervalRows[index], m_interval == kIntervals[index]);

    if (m_menu.isOpen())
        m_menu.itemsChanged();
}

void CuteStats::createBlock()
{
    auto block = std::make_unique<MetricBlockView>();
    m_block = block.get();

    auto item = std::make_unique<ui::StatusItem>();
    item->setContentView(std::move(block));
    m_item = std::move(item);
    m_block->setForeground(m_item->foregroundColor());

    m_block->onClicked = [this] { openMenu(); };
    m_block->onHoverChanged = [this, itemPtr = m_item.get()](bool hovered) {
        if (hovered)
            itemPtr->setHighlighted(true);
        else if (!m_menu.isOpen())
            itemPtr->setHighlighted(false);
    };
    m_item->onAppearanceChanged = [this, itemPtr = m_item.get()] {
        if (m_block)
            m_block->setForeground(itemPtr->foregroundColor());
    };

    updateBlock();
    m_item->show();
}

void CuteStats::updateBlock()
{
    if (!m_block || !m_item)
        return;

    for (Entry& entry : m_entries)
        m_block->setMetricVisible(entry.metric, entry.enabled);
    m_block->setNetworkWireless(m_sample.netWireless);
    m_block->setCpuCores(m_sample.cores, m_cpuDisplay == CpuDisplay::Cores);
    for (Entry& entry : m_entries) {
        if (MetricItemView* view = m_block->metric(entry.metric))
            view->setValue(barValue(entry.metric), tooltip(entry.metric));
    }

    const double width = std::ceil(m_block->sizeHint().width);
    if (std::abs(width - m_item->width()) > 0.5)
        m_item->setWidth(width);
}

void CuteStats::sample()
{
    if (m_job.isPending())
        return;
    const std::shared_ptr<Collector> collector = m_collector;
    m_job = base::runInThread([collector] { return collector->sample(); },
                              [this](Sample sample) {
                                  m_sample = std::move(sample);
                                  updateBlock();
                              });
}

void CuteStats::toggleMetric(Metric metric)
{
    Entry* entry = entryFor(metric);
    if (!entry)
        return;
    if (entry->enabled && enabledCount() <= 1)
        return;

    entry->enabled = !entry->enabled;
    m_settings.setValue(std::string(kMetricDefinitions[metricIndex(metric)].setting), entry->enabled);
    m_settings.sync();

    updateBlock();
    refreshMenu();
}

void CuteStats::setCpuDisplay(CpuDisplay display)
{
    if (m_cpuDisplay == display)
        return;
    m_cpuDisplay = display;
    m_settings.setValue("cpu_mode", display == CpuDisplay::Cores ? "cores" : "total");
    m_settings.sync();
    updateBlock();
    refreshMenu();
}

void CuteStats::setRamDisplay(RamDisplay display)
{
    if (m_ramDisplay == display)
        return;
    m_ramDisplay = display;
    m_settings.setValue("ram_mode", display == RamDisplay::Amount ? "amount" : "percent");
    m_settings.sync();
    updateBlock();
    refreshMenu();
}

void CuteStats::setInterval(int seconds)
{
    if (!validInterval(seconds) || m_interval == seconds)
        return;
    m_interval = seconds;
    m_settings.setValue("interval", m_interval);
    m_settings.sync();
    m_timer.setInterval(std::chrono::seconds(m_interval));
    m_timer.start();
    sample();
    refreshMenu();
}

void CuteStats::openMenu()
{
    if (!m_item || !m_block)
        return;
    if (m_menu.isOpen()) {
        closeMenu();
        return;
    }

    m_item->setHighlighted(true);
    m_menu.onClosed = [this] {
        if (m_item)
            m_item->setHighlighted(m_block && m_block->isHovered());
    };
    m_menu.popupAt(&m_item->window(), {0, m_item->height() + 6});
    if (!m_menu.isOpen())
        m_item->setHighlighted(m_block->isHovered());
}

void CuteStats::closeMenu()
{
    if (m_menu.isOpen()) {
        m_menu.close();
        return;
    }
    if (m_item && m_block)
        m_item->setHighlighted(m_block->isHovered());
}

int CuteStats::enabledCount() const
{
    int count = 0;
    for (const Entry& entry : m_entries)
        count += entry.enabled ? 1 : 0;
    return count;
}

CuteStats::Entry* CuteStats::entryFor(Metric metric)
{
    for (Entry& entry : m_entries) {
        if (entry.metric == metric)
            return &entry;
    }
    return nullptr;
}

const CuteStats::Entry* CuteStats::entryFor(Metric metric) const
{
    for (const Entry& entry : m_entries) {
        if (entry.metric == metric)
            return &entry;
    }
    return nullptr;
}

std::string CuteStats::barValue(Metric metric) const
{
    switch (metric) {
    case Metric::Cpu:
        return formatPercent(m_sample.cpuPercent);
    case Metric::Gpu:
        return m_sample.gpu.available ? formatPercent(m_sample.gpu.percent) : "  --";
    case Metric::Ram:
        if (m_ramDisplay == RamDisplay::Amount)
            return sizeText(m_sample.memUsed) + "/" + sizeText(m_sample.memTotal);
        return formatPercent(m_sample.memPercent);
    case Metric::Disk:
        return formatPercent(m_sample.diskPercent);
    case Metric::Network:
        return "↑" + formatCompactRate(m_sample.netUp) + " ↓" + formatCompactRate(m_sample.netDown);
    case Metric::Count:
        break;
    }
    return {};
}

std::string CuteStats::menuValue(Metric metric) const
{
    switch (metric) {
    case Metric::Cpu: {
        const std::string cores = i18n::trn("{n} core", "{n} cores", m_sample.cpuCores);
        return i18n::format(i18n::tr("{percent} · {cores}"),
                             {{"percent", percentText(m_sample.cpuPercent)}, {"cores", cores}});
    }
    case Metric::Gpu:
        return m_sample.gpu.available ? percentText(m_sample.gpu.percent) : std::string(i18n::tr("no sensor"));
    case Metric::Ram:
        if (m_ramDisplay == RamDisplay::Amount) {
            return i18n::format(i18n::tr("{used} / {total}"),
                                {{"used", formatBytes(m_sample.memUsed)},
                                 {"total", formatBytes(m_sample.memTotal)}});
        }
        return i18n::format(i18n::tr("{percent} · {used} / {total}"),
                            {{"percent", percentText(m_sample.memPercent)},
                             {"used", formatBytes(m_sample.memUsed)},
                             {"total", formatBytes(m_sample.memTotal)}});
    case Metric::Disk:
        return i18n::format(i18n::tr("{percent} · {free} free"),
                            {{"percent", percentText(m_sample.diskPercent)},
                             {"free", formatBytes(m_sample.diskFree)}});
    case Metric::Network:
        return i18n::format(i18n::tr("↑ {up} ↓ {down}"),
                            {{"up", formatCompactRate(m_sample.netUp)},
                             {"down", formatCompactRate(m_sample.netDown)}});
    case Metric::Count:
        break;
    }
    return {};
}

std::string CuteStats::tooltip(Metric metric) const
{
    switch (metric) {
    case Metric::Cpu: {
        const std::string cores = i18n::trn("{n} core", "{n} cores", m_sample.cpuCores);
        std::string text = i18n::format(i18n::tr("{name} {percent} · {cores}"),
                                        {{"name", metricName(Metric::Cpu)},
                                         {"percent", percentText(m_sample.cpuPercent)},
                                         {"cores", cores}});
        if (m_cpuDisplay == CpuDisplay::Cores && !m_sample.cores.empty()) {
            text += "\n";
            text += i18n::tr("Cores:");
            text += ' ';
            for (size_t index = 0; index < m_sample.cores.size(); ++index) {
                if (index)
                    text += index % 8 == 0 ? "\n" : "  ";
                text += std::to_string(index + 1) + ":" + percentText(m_sample.cores[index]);
            }
        }
        return text;
    }
    case Metric::Gpu:
        return m_sample.gpu.available
                ? i18n::format(i18n::tr("{name} {percent}"),
                               {{"name", metricName(Metric::Gpu)},
                                {"percent", percentText(m_sample.gpu.percent)}})
                : i18n::format(i18n::tr("{name} no sensor"), {{"name", metricName(Metric::Gpu)}});
    case Metric::Ram:
        return i18n::format(i18n::tr("{name} {percent} · {used} of {total}"),
                            {{"name", metricName(Metric::Ram)},
                             {"percent", percentText(m_sample.memPercent)},
                             {"used", formatBytes(m_sample.memUsed)},
                             {"total", formatBytes(m_sample.memTotal)}});
    case Metric::Disk:
        return i18n::format(i18n::tr("{name} / {percent} · {free} free of {total}"),
                            {{"name", metricName(Metric::Disk)},
                             {"percent", percentText(m_sample.diskPercent)},
                             {"free", formatBytes(m_sample.diskFree)},
                             {"total", formatBytes(m_sample.diskTotal)}});
    case Metric::Network: {
        std::string text = i18n::format(i18n::tr("{name} ↑ {up} ↓ {down}"),
                                        {{"name", metricName(Metric::Network)},
                                         {"up", formatRate(m_sample.netUp)},
                                         {"down", formatRate(m_sample.netDown)}});
        if (!m_sample.netInterface.empty())
            text += "  (" + m_sample.netInterface + ")";
        return text;
    }
    case Metric::Count:
        break;
    }
    return {};
}

std::string CuteStats::formatPercent(double percent)
{
    return padLeft(percentText(percent), 4);
}

std::string CuteStats::formatCompactRate(double bytesPerSecond)
{
    double value = std::max(0.0, bytesPerSecond);
    const char* unit = "B";
    if (value >= 1024.0 * 1024.0 * 1024.0) {
        value /= 1024.0 * 1024.0 * 1024.0;
        unit = "G";
    } else if (value >= 1024.0 * 1024.0) {
        value /= 1024.0 * 1024.0;
        unit = "M";
    } else if (value >= 1024.0) {
        value /= 1024.0;
        unit = "K";
    }

    return padLeft(base::Locale::system().toString(value, value < 10 ? 1 : 0) + unit, 5);
}

std::string CuteStats::sizeText(uint64_t bytes)
{
    double value = double(bytes);
    const char* unit = "B";
    if (value >= 1024.0 * 1024.0 * 1024.0 * 1024.0) {
        value /= 1024.0 * 1024.0 * 1024.0 * 1024.0;
        unit = "T";
    } else if (value >= 1024.0 * 1024.0 * 1024.0) {
        value /= 1024.0 * 1024.0 * 1024.0;
        unit = "G";
    } else if (value >= 1024.0 * 1024.0) {
        value /= 1024.0 * 1024.0;
        unit = "M";
    } else if (value >= 1024.0) {
        value /= 1024.0;
        unit = "K";
    }

    return base::Locale::system().toString(value, value < 10 ? 1 : 0) + unit;
}

std::string CuteStats::formatBytes(uint64_t bytes)
{
    const int64_t value = int64_t(std::min<uint64_t>(bytes, uint64_t(INT64_MAX)));
    return base::Locale::system().formattedDataSize(value, 1, base::Locale::DataSizeFormat::Iec);
}

std::string CuteStats::formatRate(double bytesPerSecond)
{
    const double value = std::max(0.0, bytesPerSecond);
    return formatBytes(uint64_t(std::min(value, double(INT64_MAX)))) + "/s";
}
