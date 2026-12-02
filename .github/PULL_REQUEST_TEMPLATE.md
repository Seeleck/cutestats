## What does this change?

A short description of the change and the problem it solves.

## How was it tested?

- [ ] Built with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`
- [ ] Ran `cmake --build build -j"$(nproc)"`
- [ ] Tried the affected metric, option or menu entry in a Cutefish session
- [ ] `cmake --build build --target check-translations` passes

## Translations

- [ ] User-visible strings are in English and wrapped with `tr()` / `trn()`
- [ ] `po/cutefish-cutestats.pot` is up to date (`update-translations`)
- [ ] `po/es.po` and `po/fr.po` still pass `msgfmt --check`
