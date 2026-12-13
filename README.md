# PS2 Auto-CHT Offline (OPL Cheat Generator)

[🇪🇸 Español](#español-) | [🇺🇸 English](#english-)

---

## Español 🇪🇸

**PS2 Auto-CHT** es una herramienta homebrew nativa para PlayStation 2 diseñada para escanear tus juegos en formato ISO dentro de un pendrive USB (FAT32) y generar automáticamente sus archivos de trucos/widescreen (`.cht`) en la carpeta `mass:/CHT/` para usarlos directamente en **Open PS2 Loader (OPL)**, sin necesidad de sacar el USB ni usar una computadora.

### Características
* **100% Offline:** Incluye una base de datos comprimida con `zlib` con más de 3.600 juegos empaquetados dentro del propio `.elf`.
* **Detección automática:** Escanea `mass:/DVD/` y `mass:/CD/`, extrae el Game ID (ej. `SLUS_206.24`) y crea el archivo `.cht` correspondiente.
* **Soporte USB moderno:** Utiliza la pila de drivers BDM (`bdm`, `bdmfs_fatfs`, `usbd`, `usbmass_bd`).
* **Salida rápida:** Permite volver al menú de la consola presionando `X` o `START` al finalizar.

### Cómo usar (Usuarios)
1. Descargá el archivo `auto_cht.elf` desde la sección **Releases** de este repositorio.
2. Copialo en la carpeta `APPS/` de tu pendrive USB (formateado en FAT32).
3. Ejecutá `auto_cht.elf` en tu PS2 desde **wLaunchELF / uLaunchELF** o desde la pestaña **Apps** de **OPL**.
4. Esperá unos segundos a que escanee tus carpetas y presiona **X** o **START** para salir.
5. En **OPL**, entrá a las opciones del juego (`Triángulo`) -> **Cheat Settings** y activá **PS2RD Cheat Engine**.

### Compilación (Desarrolladores)
El proyecto fue desarrollado en **Linux** utilizando **Docker** y la imagen oficial de `ps2dev` (funciona igual en Windows/Mac con Docker Desktop):

```bash
# 1. Empaquetar los archivos .cht en cheats_db.h
python3 build_db.py

# 2. Compilar el ejecutable .elf
docker run --rm -v "\$PWD":/src -w /src ps2dev/ps2dev:latest sh -c 'export PATH="PS2SDK/bin:PATH" && apk add --no-cache make && make EE_INCS="-I\$PS2SDK/ee/include -IPS2SDK/common/include -I. -IPS2SDK/ports/include" EE_LDFLAGS="-LPS2SDK/ee/lib -LPS2SDK/ports/lib"'
```

### Transparencia y Créditos
* **Código fuente (Licencia MIT):** Escrito e iterado con la asistencia de Inteligencia Artificial para arquitectura PS2/MIPS.
* **Base de datos de trucos:** Empaquetada a partir del proyecto comunitario `PS2-Widescreen/OPL-Widescreen-Cheats` (mantenido por `@israpps` y colaboradores de la escena de PS2/PCSX2). Los códigos pertenecen a sus respectivos autores originales.

---

## English 🇺🇸

**PS2 Auto-CHT** is a native PlayStation 2 homebrew tool that scans your ISO games on a FAT32 USB drive and automatically generates their cheat/widescreen files (`.cht`) inside `mass:/CHT/` for **Open PS2 Loader (OPL)**—directly on the console, with no PC required.

### Features
* **100% Offline:** Embeds a `zlib`-compressed database of over 3,600 games directly inside the `.elf` binary.
* **Automatic ID Detection:** Scans `mass:/DVD/` and `mass:/CD/`, extracts the Game ID (e.g., `SLUS_206.24`), and exports the matching `.cht` file.
* **Modern USB Stack:** Built on top of PS2SDK's BDM drivers (`bdm`, `bdmfs_fatfs`, `usbd`, `usbmass_bd`).
* **Quick Exit:** Press `X` or `START` once finished to return to the console menu.

### How to Use (End Users)
1. Download `auto_cht.elf` from the **Releases** tab.
2. Place it inside the `APPS/` folder of your FAT32 USB drive.
3. Launch `auto_cht.elf` on your PS2 via **wLaunchELF / uLaunchELF** or **OPL's Apps tab**.
4. Wait a few seconds for the scan to complete, then press **X** or **START** to exit.
5. In **OPL**, open Game Settings (`Triangle`) -> **Cheat Settings** and enable **PS2RD Cheat Engine**.

### Building from Source
Developed on **Linux** using **Docker** and the official `ps2dev` toolchain (cross-platform via Docker):

```bash
# 1. Pack .cht files into cheats_db.h
python3 build_db.py

# 2. Compile the .elf binary
docker run --rm -v "\$PWD":/src -w /src ps2dev/ps2dev:latest sh -c 'export PATH="PS2SDK/bin:PATH" && apk add --no-cache make && make EE_INCS="-I\$PS2SDK/ee/include -IPS2SDK/common/include -I. -IPS2SDK/ports/include" EE_LDFLAGS="-LPS2SDK/ee/lib -LPS2SDK/ports/lib"'
```

### Transparency & Credits
* **Source Code (MIT License):** Written and debugged with the assistance of Artificial Intelligence for PS2/MIPS homebrew development.
* **Cheat Database:** Packaged from the community repository `PS2-Widescreen/OPL-Widescreen-Cheats` (maintained by `@israpps` and PS2/PCSX2 community contributors). All cheat codes belong to their respective original authors.
