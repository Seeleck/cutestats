// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// Binds the cutefish-cutestats gettext domain. Catalogs come from
// $CUTESTATS_LOCALEDIR, then ~/.local/share/locale for a user install, then
// the locale directory chosen at build time.
void setupI18n();
