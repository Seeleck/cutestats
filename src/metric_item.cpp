// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "metric_item.h"

#include "ui/icon.h"
#include "ui/label.h"
#include "ui/painter.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace cutefish;

namespace {

std::string fallbackGlyph(Metric metric)
{
    switch (metric) {
    case Metric::Cpu:
        return "cutestats-cpu";
    case Metric::Gpu:
        return "cutestats-gpu";
    case Metric::Ram:
        return "cutestats-memory";
    case Metric::Disk:
        return "cutestats-disk";
    case Metric::Network:
        return "cutestats-network";
    case Metric::Count:
        break;
    }
    return "cutestats-cpu";
}

std::vector<std::string> themeCandidates(Metric metric, bool wireless)
{
    switch (metric) {
    case Metric::Cpu:
        return {"cpu-symbolic", "cpu", "processor-symbolic", "processor"};
    case Metric::Gpu:
        return {"gpu-symbolic", "gpu", "video-card-symbolic", "video-card"};
    case Metric::Ram:
        return {"memory-symbolic", "memory", "ram-symbolic", "ram"};
    case Metric::Disk:
        return {"drive-harddisk-symbolic", "drive-harddisk", "drive-harddisk-solidstate-symbolic",
                "drive-harddisk-solidstate"};
    case Metric::Network:
        return wireless ? std::vector<std::string> {"network-wireless-symbolic", "network-wireless",
                                                     "network-wireless-connected-symbolic",
                                                     "network-wireless-connected",
                                                     "network-transmit-receive-symbolic"}
                        : std::vector<std::string> {"network-wired-symbolic", "network-wired",
                                                     "network-transmit-receive-symbolic"};
    case Metric::Count:
        break;
    }
    return {};
}

} // namespace

// One thin bar per core: the CPU segment's value when per-core mode is chosen.
class CpuBarsView final : public ui::View
{
public:
    CpuBarsView()
    {
        setLayoutHints({.preferredHeight = 16});
    }

    void setValues(std::vector<double> values, ui::Color color)
    {
        m_values = std::move(values);
        m_color = color;
        requestLayout();
        requestPaint();
    }

    void setColor(ui::Color color)
    {
        if (color == m_color)
            return;
        m_color = color;
        requestPaint();
    }

    ui::SizeF sizeHint() const override
    {
        const int count = std::max(1, int(m_values.size()));
        return {double(count * 3 - 1), 16};
    }

protected:
    void paint(ui::Painter& painter) override
    {
        if (m_values.empty())
            return;
        const int count = int(m_values.size());
        const double total = count * 3 - 1;
        const double start = std::round((geometry().width - total) / 2);
        const double maxBar = std::max(1.0, geometry().height - 2);
        for (int index = 0; index < count; ++index) {
            const double x = start + index * 3;
            const double percent = std::clamp(m_values[size_t(index)], 0.0, 100.0) / 100.0;
            const double height = std::max(1.0, std::round(maxBar * percent));
            painter.fillRoundedRect({x, 1, 2, maxBar}, 1, m_color.withAlpha(0.18));
            painter.fillRoundedRect({x, geometry().height - 1 - height, 2, height}, 1, m_color);
        }
    }

private:
    std::vector<double> m_values;
    ui::Color m_color {0, 0, 0, 255};
};

MetricItemView::MetricItemView(Metric metric)
    : m_metric(metric)
{
    setSpacing(5);
    setMargins({});

    m_themeIcon = addChild<ui::ThemeIcon>(std::string(), 16);
    m_themeIcon->setLayoutHints({.preferredWidth = 16, .preferredHeight = 16});
    m_themeIcon->setVisible(false);

    m_glyph = addChild<ui::Icon>(fallbackGlyph(metric), 16);
    m_glyph->setLayoutHints({.preferredWidth = 16, .preferredHeight = 16});

    m_label = addChild<ui::Label>(std::string());
    m_label->setFontSize(13);
    m_label->setWeight(400);
    m_label->setFontFeatures({{"tnum", 1}});
    m_label->setColor(ui::ColorRecipe(m_foreground));

    if (m_metric == Metric::Cpu) {
        m_cpuBars = addChild<CpuBarsView>();
        m_cpuBars->setVisible(false);
    }

    updateIcon();
}

MetricItemView::~MetricItemView() = default;

std::string MetricItemView::findThemeIcon(const std::vector<std::string>& names)
{
    for (const std::string& name : names) {
        if (!ui::themeIconPath(name, 16, 1).empty())
            return name;
    }
    return {};
}

void MetricItemView::updateIcon()
{
    const std::string themeName = findThemeIcon(themeCandidates(m_metric, m_wireless));
    if (!themeName.empty()) {
        m_themeIcon->setIconName(themeName);
        m_themeIcon->setColor(ui::ColorRecipe(m_foreground));
        m_themeIcon->setVisible(true);
        m_glyph->setVisible(false);
    } else {
        m_glyph->setIconName(fallbackGlyph(m_metric));
        m_glyph->setColor(ui::ColorRecipe(m_foreground));
        m_glyph->setVisible(true);
        m_themeIcon->setVisible(false);
    }
    requestLayout();
}

void MetricItemView::setValue(std::string value, std::string tooltip)
{
    if (m_value != value) {
        m_value = std::move(value);
        m_label->setText(m_value);
        requestLayout();
    }
    setToolTip(std::move(tooltip));
}

void MetricItemView::setForeground(ui::Color color)
{
    if (color == m_foreground)
        return;
    m_foreground = color;
    m_label->setColor(ui::ColorRecipe(color));
    m_themeIcon->setColor(ui::ColorRecipe(color));
    m_glyph->setColor(ui::ColorRecipe(color));
    if (m_cpuBars)
        m_cpuBars->setColor(color);
    requestPaint();
}

void MetricItemView::setNetworkWireless(bool wireless)
{
    if (wireless == m_wireless)
        return;
    m_wireless = wireless;
    updateIcon();
}

void MetricItemView::setCpuCores(std::vector<double> cores, bool perCore)
{
    if (!m_cpuBars)
        return;
    m_cores = std::move(cores);
    m_cpuBars->setValues(m_cores, m_foreground);
    m_cpuBars->setVisible(perCore);
    m_label->setVisible(!perCore);
    requestLayout();
}

MetricBlockView::MetricBlockView()
{
    setSpacing(14);
    setMargins({6, 0, 6, 0});
    for (size_t index = 0; index < m_metrics.size(); ++index)
        m_metrics[index] = addChild<MetricItemView>(kMetricDefinitions[index].metric);
}

MetricBlockView::~MetricBlockView() = default;

MetricItemView* MetricBlockView::metric(Metric metric) const
{
    const size_t index = metricIndex(metric);
    return index < m_metrics.size() ? m_metrics[index] : nullptr;
}

void MetricBlockView::setMetricVisible(Metric metric, bool visible)
{
    if (MetricItemView* item = this->metric(metric)) {
        item->setVisible(visible);
        requestLayout();
    }
}

void MetricBlockView::setForeground(ui::Color color)
{
    for (MetricItemView* item : m_metrics) {
        if (item)
            item->setForeground(color);
    }
    requestPaint();
}

void MetricBlockView::setNetworkWireless(bool wireless)
{
    if (MetricItemView* item = metric(Metric::Network))
        item->setNetworkWireless(wireless);
}

void MetricBlockView::setCpuCores(std::vector<double> cores, bool perCore)
{
    if (MetricItemView* item = metric(Metric::Cpu))
        item->setCpuCores(std::move(cores), perCore);
}

void MetricBlockView::pointerEnter()
{
    m_hovered = true;
    if (onHoverChanged)
        onHoverChanged(true);
}

void MetricBlockView::pointerLeave()
{
    m_hovered = false;
    if (onHoverChanged)
        onHoverChanged(false);
}

void MetricBlockView::pointerPress(const ui::PointerEvent& event)
{
    if (event.button != ui::MouseButton::Left && event.button != ui::MouseButton::Right)
        return;
    m_pressed = true;
    m_pressedButton = event.button;
}

void MetricBlockView::pointerRelease(const ui::PointerEvent& event)
{
    const bool pressed = m_pressed && event.button == m_pressedButton;
    m_pressed = false;
    if (!pressed || !localRect().contains(event.position))
        return;
    if (onClicked)
        onClicked();
}
