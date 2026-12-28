# Emuladores extra

[README](../../README.es.md) · [Ajustes](loader-ini.md#emuladores-extra) · [WiFi y página web](wifi.md#emuladores) · **Emuladores extra** · [English](../en/extra-emulators.md)

Además de ESPectrum, CPCESP y MSPX, se pueden añadir al menú otros emuladores para las mismas placas con
una línea en `loader.ini` ([cómo](loader-ini.md#emuladores-extra)), hasta 32. Esta página tiene una
ficha de cada uno de los que se sabe que caben, los que no se pueden usar y otros candidatos.

<img src="../images/extras-1.png" width="300" alt="Menú con emuladores extra"> <img src="../images/extras-2.png" width="300" alt="Menú con emuladores extra">

> Son proyectos de sus autores, sin relación con el loader: sus funciones, ficheros y problemas están en
> sus repositorios, de donde sale lo que se dice aquí. Solo se arrancan, sin
> [integraciones](emulator-settings.md#integraciones): el loader guarda y recupera sus ajustes, pero no
> configura nada en ellos. No todos se han probado en todas las placas.

## Resumen

| Emulador | Sistema | Ficheros que requiere | MISO de la microSD | Licencia |
|---|---|---|---|---|
| [ESPeccy](https://github.com/SplinterGU/ESPeccy) | ZX Spectrum 48K, 128K, +2A, Pentagon, TK90X, TK95; ZX81 con la ROM de la Interface 2 | ninguno | 2 y 35 | GPL-3.0 |
| [CoCo](https://github.com/reyco2000/TTGO-VGA32-COCO) | Tandy Color Computer 2 y 3 | ROMs | 2 | GPL-3.0 |
| [Apple II](https://github.com/reyco2000/TTGO-VGA32-AppleII-Emu) | Apple ][+ y //e enhanced | ROMs para //e | 2 | MIT |
| [PC/XT](https://github.com/lgpf/xpc-esp32) | PC con un 8088 y de 256 a 704 KB | un disco de sistema | según chip | GPL-3.0 |
| [Mac Plus](https://github.com/reyco2000/TTGO-VGA32_Macintosh) | Macintosh Plus con 1 MB | ROM y disco | 2 | MIT |
| [MC-1000](https://github.com/ESP-WORKS/TTGO-VGA32-MC-1000) | CCE MC-1000, ordenador brasileño con Z80 | ROM | 2 y 35 | MIT |
| [C64](https://github.com/Cx64/esp32-c64-fabgl2) | Commodore 64 PAL | ninguno | 2 | GPL-3.0 |
| [Classic99](https://github.com/reyco2000/TTGO-VGA32-TI994A-EMULATOR) | Texas Instruments TI-99/4A con 32 KB | ROMs | según chip | la de Classic99, restrictiva |
| [Amiga 500](https://github.com/Thaolia/VGA32-amiga) | Commodore Amiga 500 (OCS) | ninguno | 2 | MIT |
| [NES](https://github.com/foky26/Anemoia_TTGO_VGA) | Nintendo Entertainment System | ninguno | 2 | GPL-3.0 |
| [Master System](https://github.com/foky26/SMS_TTGO_VGA) | Sega Master System y Game Gear | ninguno | 2 | GPL-3.0 |
| [Atari 800](https://github.com/reyco2000/TTGO-VGA32-ATARI-800) | Atari 800 y 800XL | ROM | 2 | GPL-3.0 |
| [Vectrex](https://github.com/rpsubc8/ESP32TinyVectrex) | Vectrex | ninguno | — | WTFPL |
| [Doom](https://github.com/fg1998/DOOM-for-ESP32-VGA) | el juego de PC | WAD | 2 y 35 | GPL-3.0 |
| [MSX](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) | MSX1 | ROM | 2 o 35 | partes MIT y de fMSX |
| [MSX2](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) | MSX2 y MSX2+ | ROMs o C-BIOS | 2 o 35 | núcleos MIT y FabGL |
| [Mark III](https://github.com/KureIchiro/ESP32-FabGL-SMSEmulator) | Sega Mark III, Master System y SG-1000 | ninguno | 2 o 35 | partes MIT y de fMSX |
| [Mega Drive](https://github.com/KureIchiro/ESP32-FabGL-MDEmulator) | Sega Mega Drive | ninguno | 2 o 35 | GPL-3.0 |
| [PC Engine](https://github.com/KureIchiro/ESP32-FabGL-PCEEmulator) | NEC PC Engine, solo HuCard | ninguno | 2 o 35 | GPL-3.0 |
| [PC-88](https://github.com/KureIchiro/ESP32-FabGL-88SREmulator) | NEC PC-8801mkIISR | ROMs | 2 o 35 | núcleos MIT y FabGL |
| [Sharp X1](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) | Sharp X1 (CZ-800C) | ROMs | 2 o 35 | núcleos MIT y FabGL |
| [X1turbo](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) | Sharp X1turbo | ROMs | 2 o 35 | núcleos MIT y FabGL |
| [MZ-2500](https://github.com/KureIchiro/ESP32-FabGL-MZ25Emulator) | Sharp MZ-2500 (SuperMZ) | ROM | 2 o 35 | núcleos MIT y FabGL |

## Añadir uno
1. **La línea**: copiar la de su ficha en `loader.ini`; cada número, del 1 al 32, una sola vez. El
   siguiente arranque crea su carpeta en `/.loader/firmwares`.
2. **Las imágenes**: en el modo WiFi, *Novedades* → *Buscar versiones*. Las de los que no llevan
   repositorio en su línea se copian a mano en su carpeta como `<nombre>.<versión>.bin`, por ejemplo
   `/.loader/firmwares/coco/CoCo.0.24.0.bin`.
3. **El logo**: en el modo WiFi, *Emuladores* → el emulador → *Cambiar logo*, con la imagen de su ficha
   ([todos](../extra-emulators/logos)). Se han dibujado para esta página; ESPeccy tiene el suyo.

## Placas y GPIO
Todos usan los pines comunes de estas placas ([tabla completa](boards.md)): VGA en 21, 22 (rojo), 18, 19
(verde), 4, 5 (azul), 23 y 15 (sincronismo); teclado PS/2 en 33 y 32; ratón PS/2 en 26 y 27; audio en 25;
microSD en 14 (CLK), 12 (MOSI) y 13 (CS).

- **MISO de la microSD**: es lo que cambia entre placas, **2** en la TTGO VGA32, ESPectrum y RobGo-RG y
  **35** en la ESPectrum+, Olimex y RobGo-RG+. Un emulador que solo lee el 2 arranca en las otras, pero no
  encuentra sus ficheros.
- **Teclado PS/2**: lo necesitan todos; solo ESPeccy lee el teclado ZX, el de la ESPectrum.
- **PSRAM**: la necesitan todos menos NES, Vectrex y la imagen `nopsram` de ESPeccy.
- **Vídeo**: VGA; solo ESPeccy tiene modos CRT.

## Fichas

<details>
<summary><b>ESPeccy</b> · ZX Spectrum 48K, 128K, +2A, Pentagon, TK90X, TK95; ZX81 con la ROM de la Interface 2</summary>

<img src="https://raw.githubusercontent.com/SplinterGU/ESPeccy/master/logos/ESPeccy.png" width="184" alt="ESPeccy">

| | |
|---|---|
| Emula | ZX Spectrum 48K, 128K, +2A, Pentagon, TK90X, TK95; ZX81 con la ROM de la Interface 2 |
| Características | sonido AY, altavoz, Covox y Fuller, ratón Kempston, joysticks, carga y grabación de cintas reales, ROMs personalizadas, VGA y CRT de 15 kHz, menú en español, inglés y portugués. Lee el teclado ZX de la ESPectrum |
| Formatos | `.sna` `.z80` `.sp` `.p` `.tap` `.tzx` `.trd` `.scl` |
| MISO de la microSD | prueba el 2 y el 35: todas las placas |
| En la tarjeta | nada que preparar: los ficheros, en cualquier carpeta |
| Imágenes | `complete_firmware.bin`, y `complete_firmware_nopsram.bin` para placas sin PSRAM |
| Proyecto | [SplinterGU/ESPeccy](https://github.com/SplinterGU/ESPeccy) |
| Licencia | GPL-3.0 |

```
extra_emulator1=especcy | ESPeccy | ZX Spectrum | 48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM) | SplinterGU/ESPeccy | complete_firmware.bin, complete_firmware_nopsram.bin:nopsram
```

</details>

<details>
<summary><b>CoCo</b> · Tandy Color Computer 2 y 3</summary>

<img src="../extra-emulators/logos/coco.png" width="184" alt="CoCo">

| | |
|---|---|
| Emula | Tandy Color Computer 2 y 3 |
| Características | disquetes (WD1793), dos discos duros de hasta 512 MB, cartuchos, cartucho Speech/Sound, DriveWire, teclados de EE. UU. y Latinoamérica, ratón como joystick |
| Formatos | cartuchos `.ccc` `.rom`, disquetes `.dsk` `.vdk`, discos duros `.vhd` |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | **CoCo 2**: `/roms/bas13.rom` y `/roms/extbas11.rom` (8 KB cada una). **CoCo 3**: `/roms/coco3.rom` (32 KB). **Los dos**: `/roms/disk11.rom` (8 KB), sin la que no arranca. Cartuchos en `/carts` |
| Imágenes | `firmware.bin` |
| Proyecto | [reyco2000/TTGO-VGA32-COCO](https://github.com/reyco2000/TTGO-VGA32-COCO) |
| Licencia | GPL-3.0 |

```
extra_emulator2=coco | CoCo | Tandy CoCo | CoCo 2 · CoCo 3 | reyco2000/TTGO-VGA32-COCO | firmware.bin
```

</details>

<details>
<summary><b>Apple II</b> · Apple ][+ y //e enhanced</summary>

<img src="../extra-emulators/logos/appleii.png" width="184" alt="Apple II">

| | |
|---|---|
| Emula | Apple ][+ y //e enhanced |
| Características | dos unidades Disk II, disco duro ProDOS de hasta 32 MB, Super Serial Card, WiFi, teclados de EE. UU., Latinoamérica y ABNT2, ratón como joystick |
| Formatos | `.dsk` `.do` `.po` `.nib` `.hdv` `.2mg` (no `.woz`) |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | **][+**: nada. **//e**: `/roms/apple2e_enhanced.rom` (16 KB) y `/roms/apple2e_enhanced_video.rom` (4 KB). Tarjeta serie: `/roms/ssc.rom` (2 KB) |
| Imágenes | `firmware.bin` |
| Proyecto | [reyco2000/TTGO-VGA32-AppleII-Emu](https://github.com/reyco2000/TTGO-VGA32-AppleII-Emu) |
| Licencia | MIT; las ROMs que incluye son de terceros |

```
extra_emulator3=appleii | Apple II | Apple II | II · II+ · IIe | reyco2000/TTGO-VGA32-AppleII-Emu | firmware.bin
```

</details>

<details>
<summary><b>PC/XT</b> · PC con un 8088 y de 256 a 704 KB</summary>

<img src="../extra-emulators/logos/pcxt.png" width="184" alt="PC/XT">

| | |
|---|---|
| Emula | PC con un 8088 y de 256 a 704 KB |
| Características | CGA, Hercules y EGA, altavoz y AdLib, ratón PS/2 o serie, funciona con MS-DOS y Windows 3.0; ajustes con Ctrl+Alt+Arriba. Su autor pide una fuente de 5 V y 2 A |
| Formatos | discos duros `.img`, disquetes `.img` `.ima` `.dsk` `.vfd` `.flp` |
| MISO de la microSD | según el chip: 2 con un ESP32-PICO-D4 (TTGO VGA32 v1.4), 35 con un ESP32-D0WDQ5 |
| En la tarjeta | discos duros en `/HD`, disquetes en `/DISK`. No necesita ROM |
| Imágenes | `firmware.bin` |
| Proyecto | [lgpf/xpc-esp32](https://github.com/lgpf/xpc-esp32) |
| Licencia | GPL-3.0 |

```
extra_emulator4=pcxt | PC/XT | IBM PC/XT | CGA · Hercules · EGA | lgpf/xpc-esp32 | firmware.bin
```

</details>

<details>
<summary><b>Mac Plus</b> · Macintosh Plus con 1 MB</summary>

<img src="../extra-emulators/logos/macplus.png" width="184" alt="Mac Plus">

| | |
|---|---|
| Emula | Macintosh Plus con 1 MB |
| Características | 512×342 centrado en 640×480, teclado y ratón, los dos necesarios |
| Formatos | una imagen de disco con System 6 (HFS) |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | en la raíz: `vMAC.ROM` (ROM v3 del Mac Plus, 128 KB) y `disk.img` |
| Imágenes | `firmware.bin` |
| Proyecto | [reyco2000/TTGO-VGA32_Macintosh](https://github.com/reyco2000/TTGO-VGA32_Macintosh) |
| Licencia | MIT |

```
extra_emulator5=macplus | Mac Plus | Macintosh | | reyco2000/TTGO-VGA32_Macintosh | firmware.bin
```

</details>

<details>
<summary><b>MC-1000</b> · CCE MC-1000, ordenador brasileño con Z80</summary>

<img src="../extra-emulators/logos/mc1000.png" width="184" alt="MC-1000">

| | |
|---|---|
| Emula | CCE MC-1000, ordenador brasileño con Z80 |
| Características | vídeo MC6847, sonido AY, teclados de EE. UU. y ABNT2, joysticks en el teclado, menú con F1 |
| Formatos | `.cas` `.bin` `.txt` `.bas` |
| MISO de la microSD | prueba el 2 y el 35: todas las placas |
| En la tarjeta | `/MC-1000/ROMS/MC-1000.ROM` (16 KB). El resto en `/MC-1000/CAS`, `/MC-1000/BIN` y `/MC-1000/TXT` |
| Imágenes | `firmware.bin` |
| Proyecto | [ESP-WORKS/TTGO-VGA32-MC-1000](https://github.com/ESP-WORKS/TTGO-VGA32-MC-1000) |
| Licencia | MIT (su propio código), con partes de terceros |

```
extra_emulator6=mc1000 | MC-1000 | CCE MC-1000 | | ESP-WORKS/TTGO-VGA32-MC-1000 | firmware.bin
```

</details>

<details>
<summary><b>C64</b> · Commodore 64 PAL</summary>

<img src="../extra-emulators/logos/esp32-c64-fabgl2.png" width="184" alt="C64">

| | |
|---|---|
| Emula | Commodore 64 PAL |
| Características | SID 6581 y 8580, cuatro huecos para guardar, capturas, gestor de ficheros por WiFi, teclado, ratón y mando Bluetooth LE, 14 distribuciones de teclado, menú con F12. Sin cargadores rápidos |
| Formatos | `.prg` `.t64` `.d64` `.d81` `.crt` |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | los ficheros, en `/c64` |
| Imágenes | la imagen de la aplicación de cada versión |
| Proyecto | [Cx64/esp32-c64-fabgl2](https://github.com/Cx64/esp32-c64-fabgl2) |
| Licencia | GPL-3.0 |

```
extra_emulator7=esp32-c64-fabgl2 | C64 | Commodore 64 | | Cx64/esp32-c64-fabgl2 |
```

</details>

<details>
<summary><b>Classic99</b> · Texas Instruments TI-99/4A con 32 KB</summary>

<img src="../extra-emulators/logos/classic99.png" width="184" alt="Classic99">

| | |
|---|---|
| Emula | Texas Instruments TI-99/4A con 32 KB |
| Características | vídeo TMS9918A, sonido TMS9919, sintetizador de voz, tres unidades de disco, seis distribuciones de teclado, menú con F12 |
| Formatos | cartuchos `.BIN` (acabados en C, D, G, 8 o 9), discos `.dsk` de 90, 180 y 360 KB |
| MISO de la microSD | según el chip: 2 con un ESP32-PICO-D4 (TTGO VGA32 v1.4), 35 con un ESP32-D0WDQ5 |
| En la tarjeta | `/ti99/rom/994AROM.BIN` (8 KB) y `/ti99/rom/994AGROM.BIN` (24 KB); `DISK.BIN` para los discos y `SPCHROM.BIN` para la voz. Cartuchos en `/ti99/carts`, discos en `/ti99/disks` |
| Imágenes | la imagen de la aplicación de cada versión |
| Proyecto | [reyco2000/TTGO-VGA32-TI994A-EMULATOR](https://github.com/reyco2000/TTGO-VGA32-TI994A-EMULATOR) |
| Licencia | la de Classic99, restrictiva |

```
extra_emulator8=classic99 | Classic99 | TI-99/4A | | reyco2000/TTGO-VGA32-TI994A-EMULATOR |
```

</details>

<details>
<summary><b>Amiga 500</b> · Commodore Amiga 500 (OCS)</summary>

<img src="../extra-emulators/logos/amiga.png" width="184" alt="Amiga 500">

| | |
|---|---|
| Emula | Commodore Amiga 500 (OCS) |
| Características | incluye un Kickstart libre ([KickSlopStart](https://github.com/Thaolia/KickSlopStart)), ratón; el botón de la TTGO VGA32 (GPIO 36) cambia de disco |
| Formatos | `.adf` de 880 KB |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | los discos, en la raíz; `wb.adf` se inserta al arrancar. Tarjeta en FAT16 o FAT32 |
| Imágenes | `VGA32-amiga-kss-kickonly.bin` |
| Proyecto | [Thaolia/VGA32-amiga](https://github.com/Thaolia/VGA32-amiga) |
| Licencia | MIT (su propio código) |

```
extra_emulator9=amiga | Amiga 500 | Amiga | | Thaolia/VGA32-amiga | VGA32-amiga-kss-kickonly.bin
```

</details>

<details>
<summary><b>NES</b> · Nintendo Entertainment System</summary>

<img src="../extra-emulators/logos/nes.png" width="184" alt="NES">

| | |
|---|---|
| Emula | Nintendo Entertainment System |
| Características | teclas Z, X, Intro y Espacio, Esc para reiniciar |
| Formatos | `.nes` |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | los juegos, en la raíz |
| Imágenes | `firmwareNES.bin` |
| Proyecto | [foky26/Anemoia_TTGO_VGA](https://github.com/foky26/Anemoia_TTGO_VGA) |
| Licencia | GPL-3.0 |

```
extra_emulator10=nes | NES | Nintendo NES | | foky26/Anemoia_TTGO_VGA | firmwareNES.bin
```

</details>

<details>
<summary><b>Master System</b> · Sega Master System y Game Gear</summary>

<img src="../extra-emulators/logos/sms.png" width="184" alt="Master System">

| | |
|---|---|
| Emula | Sega Master System y Game Gear |
| Características | teclas Z, X, Intro y Espacio, Esc para reiniciar |
| Formatos | `.sms` `.gg` |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | los juegos, en la raíz |
| Imágenes | `firmwareSMS.bin` |
| Proyecto | [foky26/SMS_TTGO_VGA](https://github.com/foky26/SMS_TTGO_VGA) |
| Licencia | GPL-3.0 |

```
extra_emulator11=sms | Master System | Sega 8 bits | Master System · Game Gear | foky26/SMS_TTGO_VGA | firmwareSMS.bin
```

</details>

<details>
<summary><b>Atari 800</b> · Atari 800 y 800XL</summary>

<img src="../extra-emulators/logos/ttgo-vga32-atari800.png" width="184" alt="Atari 800">

| | |
|---|---|
| Emula | Atari 800 y 800XL |
| Características | NTSC y PAL, teclados de EE. UU., Latinoamérica, Italia y ABNT2, ratón como joystick |
| Formatos | `.atr` `.xex` `.rom` `.car` |
| MISO de la microSD | solo el 2: TTGO VGA32, ESPectrum, RobGo-RG |
| En la tarjeta | `/atari/roms/ATARIXL.ROM` (16 KB); opcionales `ATARIBAS.ROM` (8 KB), `ATARIOSB.ROM` y `ATARIOSA.ROM` (10 KB). El resto en `/atari` |
| Imágenes | la imagen de la aplicación de cada versión |
| Proyecto | [reyco2000/TTGO-VGA32-ATARI-800](https://github.com/reyco2000/TTGO-VGA32-ATARI-800) |
| Licencia | GPL-3.0 |

```
extra_emulator12=ttgo-vga32-atari800 | Atari 800 | Atari 8 bits | | reyco2000/TTGO-VGA32-ATARI-800 |
```

</details>

<details>
<summary><b>Vectrex</b> · Vectrex</summary>

<img src="../extra-emulators/logos/vectrex.png" width="184" alt="Vectrex">

| | |
|---|---|
| Emula | Vectrex |
| Características | 1024×768 en blanco y negro, a la mitad de velocidad (unos 19 fotogramas), sin sonido; no necesita PSRAM |
| Formatos | solo los juegos de demostración que lleva el programa |
| MISO de la microSD | no usa la tarjeta |
| En la tarjeta | nada |
| Imágenes | `ESP32/precompile/TinyVectrex.ino-0x10000.bin`, en el repositorio, copiada a mano |
| Proyecto | [rpsubc8/ESP32TinyVectrex](https://github.com/rpsubc8/ESP32TinyVectrex) |
| Licencia | WTFPL |

```
extra_emulator13=vectrex | Vectrex | Vectrex | | |
```

</details>

<details>
<summary><b>Doom</b> · el juego de PC</summary>

<img src="../extra-emulators/logos/doom.png" width="184" alt="Doom">

| | |
|---|---|
| Emula | el juego de PC |
| Características | Doom, Doom II y Freedoom, sonido por los GPIO 25 y 26 |
| Formatos | `.wad` |
| MISO de la microSD | prueba el 2 y el 35: todas las placas |
| En la tarjeta | uno en la raíz: `doom1.wad`, `doom.wad`, `doom2.wad`, `freedoom1.wad` o `freedoom2.wad` |
| Imágenes | ninguna publicada: se compila con PlatformIO |
| Proyecto | [fg1998/DOOM-for-ESP32-VGA](https://github.com/fg1998/DOOM-for-ESP32-VGA) |
| Licencia | GPL-3.0 |

```
extra_emulator14=doom | Doom | PC | Doom · Doom II · Freedoom | | |
```

</details>

### Los de KureIchiro
Nueve emuladores con la misma base. Lo que tienen en común:

- **Imágenes**: en `Emulators-PSRAM-enabled.zip` de las [versiones de su lanzador](https://github.com/KureIchiro/ESP32-FabGL-EmuLauncher/releases), copiadas
  a mano. Las de `Emulators-PSRAM-disabled.zip` son alrededor de un 20 % más rápidas, pero necesitan un chip de
  revisión 3: no funcionan en la TTGO VGA32 con revisión 1. El registro del loader indica la revisión (`chip rev`).
- **MISO de la microSD**: se elige en su menú de arranque, *SD*; cada uno lo recuerda.
- **Mandos**: con un conversor serie de su autor en el GPIO 39 (y el 34 para el segundo).

<details>
<summary><b>MSX</b> · MSX1</summary>

<img src="../extra-emulators/logos/msx.png" width="184" alt="MSX">

| | |
|---|---|
| Emula | MSX1 |
| Características | sonido FM-PAC opcional |
| Formatos | `.rom` `.dsk` |
| En la tarjeta | `/MSX1/MSX.ROM` (32 KB; C-BIOS no vale); opcionales `DISK.ROM` y `FMPAC.ROM`. Juegos en `/MSX1/ROM` y `/MSX1/DISK` |
| Proyecto | [KureIchiro/ESP32-FabGL-MSX2Emulator](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) |
| Licencia | partes MIT y de fMSX; condiciones en su código |

```
extra_emulator15=msx | MSX | MSX | MSX1 | | |
```

</details>

<details>
<summary><b>MSX2</b> · MSX2 y MSX2+</summary>

<img src="../extra-emulators/logos/msx2.png" width="184" alt="MSX2">

| | |
|---|---|
| Emula | MSX2 y MSX2+ |
| Características | FM-PAC, ratón; el mapper va en el nombre de la ROM: `(K)`, `(KS)`, `(A8)`, `(A16)`, `(R)` |
| Formatos | `.rom` `.dsk` |
| En la tarjeta | en `/MSX2`: `MSX2P.ROM` y `MSX2PEXT.ROM`, o `MSX2.ROM` y `MSX2EXT.ROM`, o C-BIOS; opcionales `DISK.ROM`, `FMPAC.ROM`, `KANJI.ROM`. Juegos en `/MSX2/ROM` y `/MSX2/DISK` |
| Proyecto | [KureIchiro/ESP32-FabGL-MSX2Emulator](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) |
| Licencia | núcleos MIT y FabGL (GPL-3.0); condiciones en su código |

```
extra_emulator16=msx2 | MSX2 | MSX | MSX2 · MSX2+ | | |
```

</details>

<details>
<summary><b>Mark III</b> · Sega Mark III, Master System y SG-1000</summary>

<img src="../extra-emulators/logos/markiii.png" width="184" alt="Mark III">

| | |
|---|---|
| Emula | Sega Mark III, Master System y SG-1000 |
| Características | unidad de sonido FM |
| Formatos | `.sms` `.sg` |
| En la tarjeta | juegos en `/SMS/ROM` |
| Proyecto | [KureIchiro/ESP32-FabGL-SMSEmulator](https://github.com/KureIchiro/ESP32-FabGL-SMSEmulator) |
| Licencia | partes MIT y de fMSX; condiciones en su código |

```
extra_emulator17=markiii | Mark III | Sega 8 bits | Mark III · Master System · SG-1000 | | |
```

</details>

<details>
<summary><b>Mega Drive</b> · Sega Mega Drive</summary>

<img src="../extra-emulators/logos/megadrive.png" width="184" alt="Mega Drive">

| | |
|---|---|
| Emula | Sega Mega Drive |
| Características | dos mandos de tres botones, juegos de hasta 3,5 MB |
| Formatos | `.md` `.gen` `.bin` `.smd` |
| En la tarjeta | juegos en `/MD/ROM` |
| Proyecto | [KureIchiro/ESP32-FabGL-MDEmulator](https://github.com/KureIchiro/ESP32-FabGL-MDEmulator) |
| Licencia | GPL-3.0 |

```
extra_emulator18=megadrive | Mega Drive | Sega Mega Drive | | | |
```

</details>

<details>
<summary><b>PC Engine</b> · NEC PC Engine, solo HuCard</summary>

<img src="../extra-emulators/logos/pcengine.png" width="184" alt="PC Engine">

| | |
|---|---|
| Emula | NEC PC Engine, solo HuCard |
| Características | dos mandos, juegos de hasta 4 MB |
| Formatos | `.pce` |
| En la tarjeta | juegos en `/PCE/ROM` |
| Proyecto | [KureIchiro/ESP32-FabGL-PCEEmulator](https://github.com/KureIchiro/ESP32-FabGL-PCEEmulator) |
| Licencia | GPL-3.0 |

```
extra_emulator19=pcengine | PC Engine | NEC PC Engine | | | |
```

</details>

<details>
<summary><b>PC-88</b> · NEC PC-8801mkIISR</summary>

<img src="../extra-emulators/logos/pc88.png" width="184" alt="PC-88">

| | |
|---|---|
| Emula | NEC PC-8801mkIISR |
| Características | 640×400 a 55 Hz, sonido FM (OPNA) |
| Formatos | `.d88` |
| En la tarjeta | en `/PC88`: `N88.ROM`; `DISK.ROM` para los discos; opcionales `N88_0.ROM` a `N88_3.ROM`, `N80.ROM`, `KANJI1.ROM` |
| Proyecto | [KureIchiro/ESP32-FabGL-88SREmulator](https://github.com/KureIchiro/ESP32-FabGL-88SREmulator) |
| Licencia | núcleos MIT y FabGL (GPL-3.0); condiciones en su código |

```
extra_emulator20=pc88 | PC-88 | NEC PC-8801 | PC-8801mkIISR | | |
```

</details>

<details>
<summary><b>Sharp X1</b> · Sharp X1 (CZ-800C)</summary>

<img src="../extra-emulators/logos/x1.png" width="184" alt="Sharp X1">

| | |
|---|---|
| Emula | Sharp X1 (CZ-800C) |
| Características | tarjeta de sonido FM (YM2151), ratón |
| Formatos | `.d88` `.2d` `.fd` |
| En la tarjeta | en `/X1`: `IPL.ROM` (4 KB) y `FONT.ROM` (2 KB) |
| Proyecto | [KureIchiro/ESP32-FabGL-X1Emulator](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) |
| Licencia | núcleos MIT y FabGL (GPL-3.0); condiciones en su código |

```
extra_emulator21=x1 | Sharp X1 | Sharp X1 | | | |
```

</details>

<details>
<summary><b>X1turbo</b> · Sharp X1turbo</summary>

<img src="../extra-emulators/logos/x1turbo.png" width="184" alt="X1turbo">

| | |
|---|---|
| Emula | Sharp X1turbo |
| Características | las del X1 |
| Formatos | `.d88` `.2d` `.fd` |
| En la tarjeta | en `/X1/BIOS`: `IPLROM.X1T` (32 KB) y `FNT0808.X1`; opcionales `FNT0816.X1` y `FNT1616.X1` |
| Proyecto | [KureIchiro/ESP32-FabGL-X1Emulator](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) |
| Licencia | núcleos MIT y FabGL (GPL-3.0); condiciones en su código |

```
extra_emulator22=x1turbo | X1turbo | Sharp X1 | X1turbo | | |
```

</details>

<details>
<summary><b>MZ-2500</b> · Sharp MZ-2500 (SuperMZ)</summary>

<img src="../extra-emulators/logos/mz2500.png" width="184" alt="MZ-2500">

| | |
|---|---|
| Emula | Sharp MZ-2500 (SuperMZ) |
| Características | 640×400 con 16 colores, dos mandos, ratón |
| Formatos | `.d88` |
| En la tarjeta | en `/MZ25`: `IPL.ROM` (32 KB); opcionales `KANJI.ROM`, `DICT.ROM`, `PHONE.ROM` |
| Proyecto | [KureIchiro/ESP32-FabGL-MZ25Emulator](https://github.com/KureIchiro/ESP32-FabGL-MZ25Emulator) |
| Licencia | núcleos MIT y FabGL (GPL-3.0); condiciones en su código |

```
extra_emulator23=mz2500 | MZ-2500 | Sharp MZ | MZ-2500 | | |
```

</details>

<details>
<summary><b>Todas las líneas juntas</b></summary>

```
extra_emulator1=especcy | ESPeccy | ZX Spectrum | 48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM) | SplinterGU/ESPeccy | complete_firmware.bin, complete_firmware_nopsram.bin:nopsram
extra_emulator2=coco | CoCo | Tandy CoCo | CoCo 2 · CoCo 3 | reyco2000/TTGO-VGA32-COCO | firmware.bin
extra_emulator3=appleii | Apple II | Apple II | II · II+ · IIe | reyco2000/TTGO-VGA32-AppleII-Emu | firmware.bin
extra_emulator4=pcxt | PC/XT | IBM PC/XT | CGA · Hercules · EGA | lgpf/xpc-esp32 | firmware.bin
extra_emulator5=macplus | Mac Plus | Macintosh | | reyco2000/TTGO-VGA32_Macintosh | firmware.bin
extra_emulator6=mc1000 | MC-1000 | CCE MC-1000 | | ESP-WORKS/TTGO-VGA32-MC-1000 | firmware.bin
extra_emulator7=esp32-c64-fabgl2 | C64 | Commodore 64 | | Cx64/esp32-c64-fabgl2 |
extra_emulator8=classic99 | Classic99 | TI-99/4A | | reyco2000/TTGO-VGA32-TI994A-EMULATOR |
extra_emulator9=amiga | Amiga 500 | Amiga | | Thaolia/VGA32-amiga | VGA32-amiga-kss-kickonly.bin
extra_emulator10=nes | NES | Nintendo NES | | foky26/Anemoia_TTGO_VGA | firmwareNES.bin
extra_emulator11=sms | Master System | Sega 8 bits | Master System · Game Gear | foky26/SMS_TTGO_VGA | firmwareSMS.bin
extra_emulator12=ttgo-vga32-atari800 | Atari 800 | Atari 8 bits | | reyco2000/TTGO-VGA32-ATARI-800 |
extra_emulator13=vectrex | Vectrex | Vectrex | | |
extra_emulator14=doom | Doom | PC | Doom · Doom II · Freedoom | | |
extra_emulator15=msx | MSX | MSX | MSX1 | | |
extra_emulator16=msx2 | MSX2 | MSX | MSX2 · MSX2+ | | |
extra_emulator17=markiii | Mark III | Sega 8 bits | Mark III · Master System · SG-1000 | | |
extra_emulator18=megadrive | Mega Drive | Sega Mega Drive | | | |
extra_emulator19=pcengine | PC Engine | NEC PC Engine | | | |
extra_emulator20=pc88 | PC-88 | NEC PC-8801 | PC-8801mkIISR | | |
extra_emulator21=x1 | Sharp X1 | Sharp X1 | | | |
extra_emulator22=x1turbo | X1turbo | Sharp X1 | X1turbo | | |
extra_emulator23=mz2500 | MZ-2500 | Sharp MZ | MZ-2500 | | |
```

</details>

## Otras imágenes
No son emuladores, pero el loader las arranca y las reconoce igual.

**DrESPcast**: la broma de RetroESPMachine del 28 de diciembre de 2026. No emula ninguna consola ni
pide PSRAM. La imagen se copia como `/.loader/firmwares/drespcast/DrESPcast.1.bin`.

<img src="../extra-emulators/logos/drespcast.png" width="184" alt="DrESPcast">

```
extra_emulator24=drespcast | DrESPcast | Inocentada | | | |
```

## No soportados

| Proyecto | Emula | Licencia | Motivo |
|---|---|---|---|
| [foky26/Retro-Gamer](https://github.com/foky26/Retro-Gamer) | varias consolas | GPL-3.0 | 2006 KB: no cabe en un hueco de 1920 KB. Cabe en los grandes de una placa de 16 MB, pero solo lee la tarjeta por MISO 2 |
| [UfkuAcik/Retro-Gamer](https://github.com/UfkuAcik/Retro-Gamer) | varias consolas | GPL-2.0 | 3010 KB: solo cabe en el hueco doble de una placa de 16 MB; hecho para la Olimex, de 4 MB |
| [foky26/msxemul](https://github.com/foky26/msxemul) | MSX | GPL-3.0 | necesita una partición SPIFFS de 1,4 MB |
| [bastetfurry/ESPPC](https://github.com/bastetfurry/ESPPC) | PC | GPL-3.0 | necesita una partición SPIFFS de 2,2 MB |
| [ESP-WORKS/TTGO-VGA32-ORIC](https://github.com/ESP-WORKS/TTGO-VGA32-ORIC) | Oric | — | copia las cintas a una partición FFat propia |
| [leomanes/TTGO-VGA32-MSX2-Turbo](https://github.com/leomanes/TTGO-VGA32-MSX2-Turbo) | MSX2 | — | dos programas, cada uno en su partición |
| [Stan6314](https://github.com/Stan6314) | PMD-85, PMI-80, SAPI-1, ZX81 | GPL-3.0 | las cintas van en SPIFFS, y no hay imagen compilada |
| [KureIchiro/ESP32-FabGL-EmuLauncher](https://github.com/KureIchiro/ESP32-FabGL-EmuLauncher) | lanzador | — | es un lanzador, no un emulador; sus emuladores se añaden uno a uno |

retro-go, esp-box-emu, esplay y los emuladores para la Cardputer son para otro hardware (pantalla, botones y sonido de cada aparato).

## Candidatos
Sin probar todavía. Con una imagen publicada que cabe:

| Proyecto | Emula | Licencia | Notas |
|---|---|---|---|
| [ESP-WORKS/TTGO-VGA32-APPLE2](https://github.com/ESP-WORKS/TTGO-VGA32-APPLE2) | Apple II | — | 469 KB; lee la tarjeta por MISO 2 y 35; `.dsk` `.nib` |
| [rpsubc8/ESP32TinyElkulator](https://github.com/rpsubc8/ESP32TinyElkulator) | Acorn Electron | WTFPL | 785 y 1105 KB; solo sus juegos de demostración, no lee la tarjeta |
| [rpsubc8/ESP32TinyFairChild](https://github.com/rpsubc8/ESP32TinyFairChild) | Fairchild Channel F | WTFPL | 274 KB; solo sus juegos de demostración, no lee la tarjeta |
| [rpsubc8/ESP32TinyChip8](https://github.com/rpsubc8/ESP32TinyChip8) | CHIP-8 | WTFPL | 263 KB; solo sus juegos de demostración, no lee la tarjeta |
| [rpsubc8/ESP32TinyUzebox](https://github.com/rpsubc8/ESP32TinyUzebox) | Uzebox | WTFPL | 316 KB; solo sus juegos de demostración, no lee la tarjeta |
| [rpsubc8/ESP32TinyZXSpectrum](https://github.com/rpsubc8/ESP32TinyZXSpectrum) | ZX Spectrum | WTFPL | de 1,2 a 1,5 MB; solo sus juegos de demostración, no lee la tarjeta |

<details>
<summary><b>Sin imagen publicada</b>: antes hay que compilarlos</summary>

| Proyecto | Emula | Licencia |
|---|---|---|
| [ESP-WORKS/Gameboy_TTGO_VGA32](https://github.com/ESP-WORKS/Gameboy_TTGO_VGA32) | Game Boy | GPL-3.0 |
| [ESP-WORKS/NES_TTGO_VGA32](https://github.com/ESP-WORKS/NES_TTGO_VGA32) | NES | — |
| [ESP-WORKS/TTGO-VGA32-ZX81](https://github.com/ESP-WORKS/TTGO-VGA32-ZX81) | ZX81 | — |
| [ESP-WORKS/TTGO-VGA32-C64](https://github.com/ESP-WORKS/TTGO-VGA32-C64) | Commodore 64 | — |
| [rpsubc8/esp32gameboy](https://github.com/rpsubc8/esp32gameboy) | Game Boy | WTFPL |
| [rpsubc8/ESP32TinyNesMaster](https://github.com/rpsubc8/ESP32TinyNesMaster) | NES | WTFPL |
| [rpsubc8/ESP32TinyC64](https://github.com/rpsubc8/ESP32TinyC64) | Commodore 64 | WTFPL |
| [rpsubc8/ESP32TinyCPC](https://github.com/rpsubc8/ESP32TinyCPC) | Amstrad CPC | WTFPL |
| [rpsubc8/ESP32TinyFake86](https://github.com/rpsubc8/ESP32TinyFake86) | PC/XT | WTFPL |
| [rpsubc8/ESP32TinyMame](https://github.com/rpsubc8/ESP32TinyMame) | MAME | — |
| [RafaGS/ESP32TinyCMAX](https://github.com/RafaGS/ESP32TinyCMAX) | Commodore MAX Machine | — |
| [joe4CZ/ESPCW](https://github.com/joe4CZ/ESPCW) | Amstrad PCW | GPL-3.0 |
| [OulanB/OricVGA32](https://github.com/OulanB/OricVGA32) | Oric | GPL-3.0 |
| [xuodor/ttgo-vga32-spc1000](https://github.com/xuodor/ttgo-vga32-spc1000) | Samsung SPC-1000 | MIT |
| [reyco2000/TTGO-VGA32-ZAXXON](https://github.com/reyco2000/TTGO-VGA32-ZAXXON) | Zaxxon | — |
| [Zille9/KC87_SBC](https://github.com/Zille9/KC87_SBC) | Robotron KC87 | — |
| [Zille9/KC85_4_SBC](https://github.com/Zille9/KC85_4_SBC) | KC85/4 | — |
| [basara767676/PC8801FabGL](https://github.com/basara767676/PC8801FabGL) | NEC PC-8801 | GPL-3.0 |
| [basara767676/PC8001FabGL](https://github.com/basara767676/PC8001FabGL) | NEC PC-8001 | GPL-3.0 |
| [bellTanTan/n80FabGL](https://github.com/bellTanTan/n80FabGL) | NEC PC-8001 | GPL-3.0 |
| [tomm/one-headed-dog](https://github.com/tomm/one-headed-dog) | Cerberus 2100 | MIT |

</details>

Una licencia — indica que el repositorio no la declara. Cualquier otro emulador cuya imagen quepa
(`tools/check_firmware.py` indica OK) se añade del mismo modo.
