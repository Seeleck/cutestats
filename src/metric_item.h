// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "metric.h"

#include "ui/event.h"
#include "ui/geometry.h"
#include "ui/layout.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace cutefish::ui {
class Icon;
class Label;
class ThemeIcon;
} // namespace cutefish::ui

class CpuBarsView;

// One segment of the bar block: a system icon when the theme has a fitting
// one, or a bundled glyph, followed by the measurement. It is passive; the
// block around it handles the pointer.
class MetricItemView final : public cutefish::ui::Row
{
public:
    explicit MetricItemView(Metric metric);
    ~MetricItemView() override;

    void setValue(std::string value, std::string tooltip);
    const std::string& value() const { return m_value; }

    void setForeground(cutefish::ui::Color color);
    cutefish::ui::Color foreground() const { return m_foreground; }

    void setNetworkWireless(bool wireless);
    void setCpuCores(std::vector<double> cores, bool perCore);

private:
    void updateIcon();
    static std::string findThemeIcon(const std::vector<std::string>& names);

    Metric m_metric;
    std::string m_value;
    cutefish::ui::Color m_foreground {0, 0, 0, 255};
    bool m_wireless = false;
    std::vector<double> m_cores;

    cutefish::ui::ThemeIcon* m_themeIcon = nullptr;
    cutefish::ui::Icon* m_glyph = nullptr;
    cutefish::ui::Label* m_label = nullptr;
    CpuBarsView* m_cpuBars = nullptr;
};

// The whole bar item: every enabled metric in one surface, so the bar draws
// one highlight plate and a click anywhere opens the menu.
class MetricBlockView final : public cutefish::ui::Row
{
public:
    MetricBlockView();
    ~MetricBlockView() override;

    MetricItemView* metric(Metric metric) const;
    void setMetricVisible(Metric metric, bool visible);
    void setForeground(cutefish::ui::Color color);
    void setNetworkWireless(bool wireless);
    void setCpuCores(std::vector<double> cores, bool perCore);

    bool isHovered() const { return m_hovered; }

    std::function<void()> onClicked;
    std::function<void(bool)> onHoverChanged;

    bool acceptsPointer() const override { return true; }
    cutefish::ui::CursorShape cursorShape() const override { return cutefish::ui::CursorShape::Pointer; }

protected:
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    std::array<MetricItemView*, size_t(Metric::Count)> m_metrics {};
    bool m_hovered = false;
    bool m_pressed = false;
    cutefish::ui::MouseButton m_pressedButton = cutefish::ui::MouseButton::Left;
};
