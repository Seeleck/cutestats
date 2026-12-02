// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "app.h"
#include "i18n.h"
#include "icons.h"

#include "base/i18n.h"
#include "ui/application.h"
#include "ui/status_item.h"

#include <cstdio>

int main(int argc, char** argv)
{
    cutefish::ui::Application app(argc, argv);
    app.setApplicationId("cutefish-cutestats");
    setupI18n();

    registerBundledIcons();

    if (!cutefish::ui::StatusItem::isSupported()) {
        std::fprintf(stderr, "%s\n",
                     cutefish::i18n::tr("The compositor does not offer cutefish_status_item_v1.\n"
                                        "Cutefish with the new menu bar is required."));
        return 1;
    }

    CuteStats stats(app);
    if (!stats.start())
        return 0;
    return app.run();
}
