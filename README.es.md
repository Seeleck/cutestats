# CuteStats

Indicadores nativos para la barra superior del **Cutefish nuevo**: CPU, GPU,
RAM, disco y red en un único bloque compacto, con un menú de cristal para
activar o desactivar cada dato y elegir cómo se muestra.

[English](README.md)

CuteStats no pinta una ventana flotante aparte: el bloque es un
`cutefish_status_item_v1` del toolkit de Cutefish, y el menú es un `ui::Menu`
del mismo toolkit. Por eso usa el mismo cristal líquido, el mismo resaltado y
el mismo comportamiento que el resto de la barra.

## Características

- **Un solo bloque**: todo el grupo es un único elemento de la barra, con un
  solo resaltado y un solo punto de pulsación. Un clic en cualquier parte abre
  el menú.
- **CPU**: porcentaje total o una barra fina por núcleo (el tooltip enumera
  los porcentajes exactos de cada uno).
- **RAM**: porcentaje o cantidad usada, por ejemplo `4,2G/15G`.
- **Disco**: uso del sistema de archivos raíz, con el espacio libre en el menú.
- **Red**: subida y bajada a la vez, `↑1,2K ↓3,4K`.
- **Intervalo**: 1 s, 5 s o 10 s.
- **Menú**: casillas para cada dato, submenús de formato, intervalo y
  **Salir** al final.
- **Iconos**: se usa el tema del sistema cuando tiene un icono adecuado
  (`drive-harddisk`, `network-wired`, etc.). Para CPU, GPU y RAM se usan
  glifos incluidos con el estilo de Cutefish si el tema no los tiene.
- **Idiomas**: inglés (origen), español y francés.
- **Instancia única**: al volver a lanzarla, la instancia en marcha abre su
  menú en vez de duplicar el bloque.
- **Control por D-Bus** para scripts.

## Requisitos

- Cutefish con la barra nueva, exportando `cutefish_status_item_v1`.
- `cutefish-toolkit` y sus cabeceras de desarrollo (`Cutefish::Toolkit` en
  CMake).
- CMake 3.16 o posterior y un compilador con C++20.
- `gettext` solo para regenerar las traducciones.

Si tienes `wayland-info` instalado:

```sh
wayland-info | grep cutefish_status_item
```

Sin el protocolo, CuteStats lo indica y termina sin crear el bloque.

## Compilar y ejecutar

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/cutestats
```

La compilación también genera los catálogos en `build/locale/`. Para usarlos
al ejecutar desde el directorio de compilación:

```sh
CUTESTATS_LOCALEDIR="$PWD/build/locale" ./build/cutestats
```

Si no se encuentra ningún catálogo, se muestran los textos ingleses de
origen. Una instalación de usuario deja los catálogos en
`~/.local/share/locale`, que CuteStats consulta automáticamente.

## Instalar

En el sistema:

```sh
sudo cmake --install build --prefix /usr
```

Esto instala:

- `/usr/bin/cutestats`
- `/usr/share/applications/cutefish-cutestats.desktop`
- `/etc/xdg/autostart/cutefish-cutestats-autostart.desktop`
- `/usr/share/locale/<idioma>/LC_MESSAGES/cutefish-cutestats.mo`

La entrada de autostart arranca CuteStats con la sesión. La ruta de autostart
se puede cambiar al configurar. También se puede hacer una instalación de
usuario:

```sh
cmake -S . -B build-user -DCMAKE_BUILD_TYPE=Release \
    -DCUTESTATS_AUTOSTART_DIR="$HOME/.config/autostart"
cmake --build build-user -j"$(nproc)"
cmake --install build-user --prefix "$HOME/.local"
```

La instalación de usuario espera que `$HOME/.local/bin` esté en `PATH`, como
ocurre en una sesión estándar de Cutefish.

## Configuración

Las preferencias se guardan en:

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

`cpu_mode` es `total` o `cores`, `ram_mode` es `percent` o `amount`, e
`interval` es 1, 5 o 10. El menú escribe estas claves al cambiar las opciones.
Siempre queda al menos una métrica activa para que el bloque y su menú sigan
siendo accesibles.

## D-Bus

La instancia en marcha exporta `org.cutefish.CuteStats` en `/CuteStats`:

```sh
# Abrir o cerrar el menú
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats toggleMenu

# Activar o desactivar una métrica
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setMetricEnabled sb disk false

# Formato de CPU: total o cores
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setCpuDisplay s cores

# Formato de RAM: percent o amount
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setRamDisplay s amount

# Intervalo: 1, 5 o 10
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats setInterval i 5

# Cerrar y retirar el bloque
busctl --user call org.cutefish.CuteStats /CuteStats org.cutefish.CuteStats quit
```

## Traducciones

Los catálogos están en `po/`:

- `en.po` — inglés (idioma de origen)
- `es.po` — español
- `fr.po` — francés

Para actualizar la plantilla y fusionarla con todos los catálogos:

```sh
cmake --build build --target update-translations
```

Para validar todos los catálogos:

```sh
cmake --build build --target check-translations
```

Para añadir un idioma:

```sh
msginit --no-translator -l xx -i po/cutefish-cutestats.pot -o po/xx.po
# añade xx a po/LINGUAS
```

Las entradas de escritorio se traducen de los mismos catálogos con
`msgfmt --desktop`; las plantillas solo contienen las claves inglesas de
origen. Consulta [CONTRIBUTING.md](CONTRIBUTING.md) para más detalles.

## Implementación

- `src/app.cpp`: bloque, menú, opciones, ajustes y D-Bus.
- `src/collector.cpp`: CPU y contadores por núcleo desde `/proc/stat`, memoria,
  red y disco.
- `src/gpu_reader.cpp`: `gpu_busy_percent` de amdgpu, NVML para NVIDIA y
  contadores `fdinfo` de DRM para el resto.
- `src/metric_item.cpp`: el bloque, sus segmentos, las barras por núcleo, los
  iconos y el color de primer plano de la barra.
- `src/i18n.cpp`: búsqueda de catálogos en instalaciones de sistema y usuario.
- `src/icons.cpp`: glifos de reserva derivados del monitor de sistema de
  Cutefish.

## Licencia

BSD-3-Clause. Consulta [LICENSE](LICENSE).
