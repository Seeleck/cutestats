# CuteStats

Native system indicators for the **new Cutefish** menu bar: CPU, GPU, RAM,
disk and network in one compact block, with a glass menu to enable or disable
each metric and choose how it is shown.

[Español](README.es.md)

CuteStats does not draw a separate floating window. The bar block is a
`cutefish_status_item_v1` from the Cutefish toolkit, and the menu is a
`ui::Menu` from the same toolkit. It therefore uses the same liquid glass,
highlight and behaviour as the rest of the bar.

## Features

- **One block**: the whole group is a single status item, with one highlight
  and one click target. A click anywhere on it opens the menu.
- **CPU**: total percentage, or one thin bar per core (the tooltip lists the
  exact per-core percentages).
- **RAM**: percentage, or used amount such as `4,2G/15G`.
- **Disk**: root filesystem usage with free space in the menu.
- **Network**: upload and download at the same time, `↑1,2K ↓3,4K`.
- **Refresh interval**: 1 s, 5 s or 10 s.
- **Menu**: checkboxes for every metric, format submenus, refresh interval
  and **Quit** at the bottom.
- **Icons**: the system icon theme is used when it has a fitting symbolic or
  device icon (`drive-harddisk`, `network-wired`, …). CPU, GPU and RAM fall
  back to bundled Cutefish-style glyphs.
- **Languages**: English (source), Spanish and French.
- **Single instance**: launching it again asks the running instance to open
  its menu instead of duplicating the block.
- **D-Bus control** for scripts.

## Requirements

- Cutefish with the new menu bar, exporting `cutefish_status_item_v1`.
- `cutefish-toolkit` and its development headers (`Cutefish::Toolkit` in
  CMake).
- CMake 3.16 or newer and a C++20 compiler.
- `gettext` only when rebuilding translations.

If `wayland-info` is installed:

```sh
wayland-info | grep cutefish_status_item
```

Without the protocol, CuteStats reports it and exits without creating a block.

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/cutestats
```

The build also compiles the catalogs into `build/locale/`. To use them when
running from the build directory:

```sh
CUTESTATS_LOCALEDIR="$PWD/build/locale" ./build/cutestats
```

If no catalog is found, the English source strings are shown. A user install
puts the catalogs in `~/.local/share/locale`, which CuteStats checks
automatically.

## Install

System-wide:

```sh
sudo cmake --install build --prefix /usr
```

This installs:

- `/usr/bin/cutestats`
- `/usr/share/applications/cutefish-cutestats.desktop`
- `/etc/xdg/autostart/cutefish-cutestats-autostart.desktop`
- `/usr/share/locale/<lang>/LC_MESSAGES/cutefish-cutestats.mo`

The autostart entry starts CuteStats with the session. The autostart directory
can be changed at configure time. A user install is also possible:

```sh
cmake -S . -B build-user -DCMAKE_BUILD_TYPE=Release \
    -DCUTESTATS_AUTOSTART_DIR="$HOME/.config/autostart"
cmake --build build-user -j"$(nproc)"
cmake --install build-user --prefix "$HOME/.local"
```

A user install expects `$HOME/.local/bin` to be in `PATH`, as it is in a
standard Cutefish session.

## Configuration

Preferences are stored in:

```
~/.config/cutefish/cutestats.conf
```

```ini
cpu=true
gpu=true
ram=true
disk=true
network=true
cpu_mode=total
ram_mode=percent
interval=1
```

`cpu_mode` is `total` or `cores`, `ram_mode` is `percent` or `amount`, and
`interval` is 1, 5 or 10. The menu writes these keys as you change the
options. At least one metric always stays enabled, so the block and its menu
remain reachable.

## D-Bus

The running instance exports `org.cutefish.CuteStats` at `/CuteStats`:

```sh
# Open or close the menu
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats toggleMenu

# Enable or disable a metric
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setMetricEnabled sb disk false

# CPU format: total or cores
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setCpuDisplay s cores

# RAM format: percent or amount
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setRamDisplay s amount

# Refresh interval: 1, 5 or 10
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setInterval i 5

# Quit and remove the block
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats quit
```

## Translations

The catalogs are in `po/`:

- `en.po` — English (the source language)
- `es.po` — Spanish
- `fr.po` — French

To update the template and merge it into every catalog:

```sh
cmake --build build --target update-translations
```

To validate all catalogs:

```sh
cmake --build build --target check-translations
```

To add a language:

```sh
msginit --no-translator -l xx -i po/cutefish-cutestats.pot -o po/xx.po
# add xx to po/LINGUAS
```

The desktop entries are translated from the same catalogs by
`msgfmt --desktop`; the templates only contain the English source keys.
See [CONTRIBUTING.md](CONTRIBUTING.md) for details.

## Implementation

- `src/app.cpp`: block lifecycle, menu, options, settings and D-Bus.
- `src/collector.cpp`: CPU and per-core counters from `/proc/stat`, memory,
  network and disk.
- `src/gpu_reader.cpp`: amdgpu `gpu_busy_percent`, NVML for NVIDIA and DRM
  `fdinfo` counters for other drivers.
- `src/metric_item.cpp`: the block, its segments, the per-core bars, icons and
  foreground colour following the bar.
- `src/i18n.cpp`: catalog lookup for system and user installs.
- `src/icons.cpp`: fallback glyphs derived from the Cutefish system monitor.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
