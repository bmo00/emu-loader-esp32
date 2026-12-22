# Emuladores extra

[README](../../README.es.md) · [Ajustes](loader-ini.md#emuladores-extra) · [WiFi y página web](wifi.md#emuladores) · **Emuladores extra** · [English](../en/extra-emulators.md)

Se pueden añadir al menú otros emuladores para las mismas placas con una línea en `loader.ini`
([cómo](loader-ini.md#emuladores-extra)). Los siguientes publican sus imágenes en GitHub, y su línea
permite al [modo WiFi](wifi.md#novedades) encontrar y descargar sus versiones. ESPeccy tiene logo
propio; los de los demás, que no tienen, se han dibujado para esta página. Se suben desde
la [página web](wifi.md#emuladores).

<img src="../images/extras-1.png" width="300" alt="Menú con emuladores extra"> <img src="../images/extras-2.png" width="300" alt="Menú con emuladores extra"> <img src="../images/extras-3.png" width="300" alt="Menú con emuladores extra"> <img src="../images/extras-4.png" width="300" alt="Menú con emuladores extra">

> Estos emuladores son proyectos de sus autores, sin relación con el loader: sus funciones, ficheros
> y problemas están en sus repositorios. Sus imágenes pasan `tools/check_firmware.py` (caben en la
> partición del emulador y no necesitan SPIFFS); aún no se han probado en una placa con el loader.
> Solo se ejecutan: el loader guarda y restaura su configuración, pero no escribe nada en ella.

## Añadir uno
1. **La línea**: se copia en `loader.ini`, como `extra_emulator1` a `extra_emulator16` (cada número
   una vez). El siguiente arranque crea su carpeta en `/.loader/firmwares`.
2. **Las imágenes**: en el modo WiFi, *Novedades* → *Buscar versiones*, y descargarlas (se
   guardan como `<nombre>.<versión>.bin`). También se puede descargar el fichero de la release y copiarlo
   en la carpeta con ese nombre, por ejemplo `/.loader/firmwares/coco/CoCo.0.24.0.bin`.
3. **El logo**: en el modo WiFi, *Emuladores* → el emulador → *Cambiar logo*, con la imagen de
   esta página. También con `tools/make_logo.py <logo.png> <carpeta> <tarjeta>`.

Necesitan un teclado PS/2, y todos menos ESPeccy una placa con PSRAM (ESP32-WROVER, como la TTGO
VGA32 v1.4): ESPeccy publica también una versión sin PSRAM (`.nopsram`). Los ficheros que leen se
guardan en la misma tarjeta.

Todas las líneas juntas:

```
extra_emulator1=especcy | ESPeccy | ZX Spectrum | 48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM) | SplinterGU/ESPeccy | complete_firmware.bin, complete_firmware_nopsram.bin:nopsram
extra_emulator2=coco | CoCo | Tandy CoCo | CoCo 2 · CoCo 3 | reyco2000/TTGO-VGA32-COCO | firmware.bin
extra_emulator3=appleii | Apple II | Apple II | II · II+ · IIe | reyco2000/ESP32-TTGO-VGA_AppleII_Emulator | firmware.bin
extra_emulator4=pcxt | PC/XT | IBM PC/XT | CGA · Hercules · EGA | lgpf/xpc-esp32 | firmware.bin
extra_emulator5=macplus | Mac Plus | Macintosh | | reyco2000/TTGOVGA32intosh | firmware.bin
extra_emulator6=mc1000 | MC-1000 | CCE MC-1000 | | ESP-WORKS/TTGO-VGA32-MC-1000 | firmware.bin
extra_emulator7=esp32-c64-fabgl2 | C64 | Commodore 64 | | Cx64/esp32-c64-fabgl2 |
extra_emulator8=classic99 | Classic99 | TI-99/4A | | reyco2000/esp32-classic99 |
extra_emulator9=amiga | Amiga 500 | Amiga | | Thaolia/VGA32-amiga | VGA32-amiga-kss-kickonly.bin
```

## Los emuladores

### ESPeccy

<img src="https://raw.githubusercontent.com/SplinterGU/ESPeccy/master/logos/ESPeccy.png" width="224" alt="ESPeccy">

| | |
|---|---|
| Sistema | ZX Spectrum (48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM)) |
| Proyecto | [SplinterGU/ESPeccy](https://github.com/SplinterGU/ESPeccy) |
| Licencia | GPL-3.0 |
| Qué lee | snapshots `.sna`, `.z80` y `.sp`, cintas `.tap` y `.tzx`, `.p` (ZX81), discos `.trd`, `.scl` y `.dsk` |
| Logo | [su propio logo](https://github.com/SplinterGU/ESPeccy/blob/master/logos/ESPeccy.png), en su repositorio |
| Ficheros | `complete_firmware.bin` y, sin PSRAM, `complete_firmware_nopsram.bin`, guardados como `ESPeccy.<etiqueta>.bin` y `ESPeccy.<etiqueta>.nopsram.bin` |

```
extra_emulator1=especcy | ESPeccy | ZX Spectrum | 48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM) | SplinterGU/ESPeccy | complete_firmware.bin, complete_firmware_nopsram.bin:nopsram
```

### CoCo

<img src="../extra-emulators/logos/coco.png" width="224" alt="CoCo">

| | |
|---|---|
| Sistema | Tandy CoCo (CoCo 2 · CoCo 3) |
| Proyecto | [reyco2000/TTGO-VGA32-COCO](https://github.com/reyco2000/TTGO-VGA32-COCO) |
| Licencia | GPL-3.0 |
| Qué lee | cartuchos `.ccc` y `.rom`, discos `.dsk` y `.vdk`, discos duros `.vhd` |
| Logo | [`coco.png`](../extra-emulators/logos/coco.png) |

```
extra_emulator2=coco | CoCo | Tandy CoCo | CoCo 2 · CoCo 3 | reyco2000/TTGO-VGA32-COCO | firmware.bin
```

### Apple II

<img src="../extra-emulators/logos/appleii.png" width="224" alt="Apple II">

| | |
|---|---|
| Sistema | Apple II (II · II+ · IIe) |
| Proyecto | [reyco2000/ESP32-TTGO-VGA_AppleII_Emulator](https://github.com/reyco2000/ESP32-TTGO-VGA_AppleII_Emulator) |
| Licencia | sin indicar |
| Qué lee | discos `.dsk`, `.do`, `.po` y `.nib`, disco duro |
| Logo | [`appleii.png`](../extra-emulators/logos/appleii.png) |

```
extra_emulator3=appleii | Apple II | Apple II | II · II+ · IIe | reyco2000/ESP32-TTGO-VGA_AppleII_Emulator | firmware.bin
```

### PC/XT

<img src="../extra-emulators/logos/pcxt.png" width="224" alt="PC/XT">

| | |
|---|---|
| Sistema | IBM PC/XT (CGA · Hercules · EGA) |
| Proyecto | [lgpf/xpc-esp32](https://github.com/lgpf/xpc-esp32) |
| Licencia | GPL-3.0 |
| Qué lee | MS-DOS; discos duros en `\HD`, disquetes en `\DISK`; ratón PS/2 |
| Logo | [`pcxt.png`](../extra-emulators/logos/pcxt.png) |

```
extra_emulator4=pcxt | PC/XT | IBM PC/XT | CGA · Hercules · EGA | lgpf/xpc-esp32 | firmware.bin
```

### Mac Plus

<img src="../extra-emulators/logos/macplus.png" width="224" alt="Mac Plus">

| | |
|---|---|
| Sistema | Macintosh |
| Proyecto | [reyco2000/TTGOVGA32intosh](https://github.com/reyco2000/TTGOVGA32intosh) |
| Licencia | MIT |
| Qué lee | su ROM (`vMAC.ROM`) y disco de sistema (`disk.img`) en la tarjeta, no incluidos; ratón PS/2 |
| Logo | [`macplus.png`](../extra-emulators/logos/macplus.png) |

```
extra_emulator5=macplus | Mac Plus | Macintosh | | reyco2000/TTGOVGA32intosh | firmware.bin
```

### MC-1000

<img src="../extra-emulators/logos/mc1000.png" width="224" alt="MC-1000">

| | |
|---|---|
| Sistema | CCE MC-1000 |
| Proyecto | [ESP-WORKS/TTGO-VGA32-MC-1000](https://github.com/ESP-WORKS/TTGO-VGA32-MC-1000) |
| Licencia | sin indicar |
| Qué lee | cintas `.cas` en `/MC-1000/CAS` |
| Logo | [`mc1000.png`](../extra-emulators/logos/mc1000.png) |

```
extra_emulator6=mc1000 | MC-1000 | CCE MC-1000 | | ESP-WORKS/TTGO-VGA32-MC-1000 | firmware.bin
```

### C64

<img src="../extra-emulators/logos/esp32-c64-fabgl2.png" width="224" alt="C64">

| | |
|---|---|
| Sistema | Commodore 64 |
| Proyecto | [Cx64/esp32-c64-fabgl2](https://github.com/Cx64/esp32-c64-fabgl2) |
| Licencia | GPL-3.0 |
| Qué lee | programas `.prg`, cintas `.t64`, discos `.d64` y `.d81`, cartuchos `.crt`, en `/c64`; ratón PS/2; teclado, ratón y mando Bluetooth (BLE), emparejados en su propio menú (F12) |
| Logo | [`esp32-c64-fabgl2.png`](../extra-emulators/logos/esp32-c64-fabgl2.png) |
| Ficheros | `esp32-c64-fabgl2-v<versión>-app.bin` y `-merged.bin`, el mismo emulador: es válido cualquiera. Su nombre cambia con cada versión, por lo que la carpeta debe llamarse `esp32-c64-fabgl2` |

```
extra_emulator7=esp32-c64-fabgl2 | C64 | Commodore 64 | | Cx64/esp32-c64-fabgl2 |
```

### Classic99

<img src="../extra-emulators/logos/classic99.png" width="224" alt="Classic99">

| | |
|---|---|
| Sistema | Texas Instruments TI-99/4A |
| Proyecto | [reyco2000/esp32-classic99](https://github.com/reyco2000/esp32-classic99) |
| Licencia | la de [Classic99](https://github.com/tursilion/classic99) (ver su repositorio) |
| Qué lee | sus ROM en `/ti99/rom` (`994AROM.BIN`, `994AGROM.BIN`; `DISK.BIN` para los discos), no incluidas; cartuchos en `/ti99/carts`, discos `.dsk` en `/ti99/disks` |
| Logo | [`classic99.png`](../extra-emulators/logos/classic99.png) |
| Ficheros | `Classic99-<versión>-standalone-app.bin`, `-standalone-merged.bin` y `-esp32-bootloader-sdcard.zip`, el mismo emulador: basta con el primero |

```
extra_emulator8=classic99 | Classic99 | TI-99/4A | | reyco2000/esp32-classic99 |
```

### Amiga 500

<img src="../extra-emulators/logos/amiga.png" width="224" alt="Amiga 500">

| | |
|---|---|
| Sistema | Commodore Amiga 500 |
| Proyecto | [Thaolia/VGA32-amiga](https://github.com/Thaolia/VGA32-amiga) |
| Licencia | MIT (su propio código) |
| Qué lee | discos `.adf` en la raíz de la tarjeta (`wb.adf` se inserta al arrancar; el botón de la TTGO VGA32 cambia de disco); ratón PS/2. Incluye un sustituto libre del Kickstart ([KickSlopStart](https://github.com/Thaolia/KickSlopStart)) |
| Logo | [`amiga.png`](../extra-emulators/logos/amiga.png) |
| Ficheros | `VGA32-amiga-kss-kickonly.bin`, guardado como `Amiga 500.<etiqueta>.bin` |

```
extra_emulator9=amiga | Amiga 500 | Amiga | | Thaolia/VGA32-amiga | VGA32-amiga-kss-kickonly.bin
```

## Otros
Cualquier otro emulador cuya imagen quepa en la partición (`tools/check_firmware.py` indica OK) se añade del mismo modo. Sin repositorio, ese campo se deja vacío y las imágenes se copian en su carpeta.
