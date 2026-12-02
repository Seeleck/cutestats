// SPDX-FileCopyrightText: 2026 CuteStats contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "i18n.h"

#include "base/i18n.h"
#include "base/paths.h"

#include <clocale>
#include <cstdlib>
#include <filesystem>
#include <libintl.h>
#include <string>
#include <vector>

#ifndef CUTESTATS_LOCALE_DIR
#define CUTESTATS_LOCALE_DIR "/usr/share/locale"
#endif

namespace {

namespace fs = std::filesystem;

void addLanguages(std::vector<std::string>* languages, const char* value)
{
    if (!value || !*value)
        return;

    const std::string text(value);
    size_t start = 0;
    while (start <= text.size()) {
        const size_t separator = text.find(':', start);
        std::string language = text.substr(start, separator == std::string::npos
                                                       ? std::string::npos
                                                       : separator - start);
        if (const size_t dot = language.find('.'); dot != std::string::npos)
            language.resize(dot);
        if (const size_t modifier = language.find('@'); modifier != std::string::npos)
            language.resize(modifier);
        if (!language.empty()) {
            languages->push_back(language);
            if (const size_t underscore = language.find('_'); underscore != std::string::npos)
                languages->push_back(language.substr(0, underscore));
        }
        if (separator == std::string::npos)
            break;
        start = separator + 1;
    }
}

std::vector<std::string> currentLanguages()
{
    std::vector<std::string> languages;
    addLanguages(&languages, std::getenv("LANGUAGE"));
    addLanguages(&languages, std::getenv("LC_ALL"));
    addLanguages(&languages, std::getenv("LC_MESSAGES"));
    addLanguages(&languages, std::getenv("LANG"));
    return languages;
}

bool hasCatalog(const std::string& directory, const std::vector<std::string>& languages)
{
    for (const std::string& language : languages) {
        std::error_code error;
        const std::string file = directory + '/' + language + "/LC_MESSAGES/cutefish-cutestats.mo";
        if (fs::is_regular_file(file, error))
            return true;
    }
    return false;
}

std::string localeDirectory()
{
    if (const char* directory = std::getenv("CUTESTATS_LOCALEDIR"); directory && *directory)
        return directory;

    const std::vector<std::string> languages = currentLanguages();
    const std::string user = cutefish::base::paths::dataHome() + "/locale";
    if (hasCatalog(user, languages))
        return user;

    const std::string installed = CUTESTATS_LOCALE_DIR;
    if (hasCatalog(installed, languages))
        return installed;

    // The toolkit binds its own domain here; this also catches an install
    // whose --prefix differs from the configure-time prefix.
    return "/usr/share/locale";
}

} // namespace

void setupI18n()
{
    std::setlocale(LC_MESSAGES, "");

    const std::string directory = localeDirectory();
    cutefish::i18n::setDomain("cutefish-cutestats");
    bindtextdomain("cutefish-cutestats", directory.c_str());
    bind_textdomain_codeset("cutefish-cutestats", "UTF-8");
}
