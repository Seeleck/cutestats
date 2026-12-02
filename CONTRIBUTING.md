# Contributing to CuteStats

Thanks for taking the time to improve CuteStats.

## Build

CuteStats is a C++20 application built with the Cutefish toolkit.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/cutestats
```

The build needs the new Cutefish compositor with `cutefish_status_item_v1`
and the development files of `cutefish-toolkit` (`Cutefish::Toolkit` in
CMake). Translating the desktop files and catalogs additionally needs
`gettext` (`xgettext`, `msgmerge`, `msgfmt`).

## Code

- Keep changes consistent with the surrounding code: 4 spaces, C++20, the
  Cutefish toolkit, and the existing file layout.
- User-visible source strings are English. Wrap them in
  `cutefish::i18n::tr`, use `trn` for plurals, and `format` for `{name}`
  placeholders.
- Run the translation checks before opening a pull request:

  ```sh
  cmake --build build --target check-translations
  ```

## Translations

The catalogs live in `po/`. English is the source language; Spanish and
French are included.

1. Extract new strings from the sources and desktop files:

   ```sh
   cmake --build build --target update-translations
   ```

   This rewrites `po/cutefish-cutestats.pot` and merges it into every
   `po/*.po`.

2. Edit the `msgstr` fields in `po/es.po`, `po/fr.po`, or a new catalog.

3. To add a language, create `po/xx.po` from the template and add `xx` to
   `po/LINGUAS`:

   ```sh
   msginit --no-translator -l xx -i po/cutefish-cutestats.pot -o po/xx.po
   ```

4. Validate everything:

   ```sh
   cmake --build build --target check-translations
   ```

The desktop entries are translated from the same catalogs by
`msgfmt --desktop`; do not add localized keys to the templates by hand.

## Pull requests

- Keep each pull request focused.
- Describe how it was tested and, for UI changes, include a screenshot if
  possible.
- Do not commit the `build/` directory.
