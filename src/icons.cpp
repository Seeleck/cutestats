// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// The fallback glyphs come from the Cutefish system monitor
// (https://github.com/cutefishos/system-monitor), BSD-3-Clause,
// Copyright 2026 Reion Wong. They are used when the icon theme has no
// matching system icon.

#include "icons.h"

#include "ui/icon.h"

void registerBundledIcons()
{
    cutefish::ui::Icon::registerGlyph(
            "cutestats-cpu",
            R"(<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 16 16" fill="none"><g stroke="currentColor" stroke-linecap="round" stroke-linejoin="round"><rect x="3.5" y="3.5" width="9" height="9" rx="2"/><rect x="6.5" y="6.5" width="3" height="3" rx="0.5"/><path d="M6.5 1.5v2M9.5 1.5v2M6.5 12.5v2M9.5 12.5v2M1.5 6.5h2M1.5 9.5h2M12.5 6.5h2M12.5 9.5h2"/></g></svg>)");

    cutefish::ui::Icon::registerGlyph(
            "cutestats-gpu",
            R"(<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 16 16" fill="none"><g stroke="currentColor" stroke-linecap="round" stroke-linejoin="round"><path d="M1.5 2.5h1a1 1 0 0 1 1 1v11"/><path d="M3.5 4.5H13a1.5 1.5 0 0 1 1.5 1.5v4a1.5 1.5 0 0 1-1.5 1.5H3.5"/><circle cx="10" cy="8" r="2"/><path d="M6.5 11.5v2h4v-2"/></g></svg>)");

    cutefish::ui::Icon::registerGlyph(
            "cutestats-memory",
            R"(<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 16 16" fill="none"><g stroke="currentColor" stroke-linecap="round" stroke-linejoin="round"><rect x="1.5" y="3.5" width="13" height="7" rx="1.5"/><path d="M3.5 10.5v2M6.5 10.5v2M9.5 10.5v2M12.5 10.5v2"/></g><g fill="currentColor"><rect x="4" y="6" width="2" height="2"/><rect x="7" y="6" width="2" height="2"/><rect x="10" y="6" width="2" height="2"/></g></svg>)");

    cutefish::ui::Icon::registerGlyph(
            "cutestats-disk",
            R"(<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 16 16" fill="none"><g stroke="currentColor" stroke-linecap="round" stroke-linejoin="round"><rect x="1.5" y="2.5" width="13" height="11" rx="2"/><path d="M1.5 9.5h13M4.5 11.5h3"/></g><circle cx="11.5" cy="11.5" r="1" fill="currentColor"/></svg>)");

    cutefish::ui::Icon::registerGlyph(
            "cutestats-network",
            R"(<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 16 16" fill="none"><g stroke="currentColor" stroke-linecap="round" stroke-linejoin="round"><circle cx="8" cy="8" r="6.5"/><ellipse cx="8" cy="8" rx="2.5" ry="6.5"/><path d="M1.5 8h13"/></g></svg>)");

    cutefish::ui::Icon::registerGlyph(
            "cutestats-quit",
            R"(<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 16 16" fill="none"><g stroke="currentColor" stroke-linecap="round" stroke-linejoin="round"><path d="M5.31 1.5h5.38l3.81 3.81v5.38l-3.81 3.81H5.31L1.5 10.69V5.31Z"/><path d="M5.75 5.75l4.5 4.5M10.25 5.75l-4.5 4.5"/></g></svg>)");
}
