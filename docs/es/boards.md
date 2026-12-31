# Placas y GPIO

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Mandos](controllers.md) · **Placas** · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/boards.md)

## Placas reconocidas
El loader averigua al arrancar en qué placa está, en este orden, y muestra su nombre en el pie del
menú y en la página web:

| Placa | Cómo se reconoce |
|---|---|
| ESPectrum+ | su chip de teclado (MCP23017) responde en el bus I2C |
| RobGo-RG+ | la tarjeta responde en los pines de Olimex y un dispositivo contesta en su segundo puerto PS/2 (reloj en GPIO 2) |
| Olimex ESP32-SBC-FabGL | la tarjeta responde en sus pines (MISO en GPIO 35) |
| ESPectrum (Antonio Villena), con o sin PSRAM | hay un teclado ZX Spectrum conectado |
| Lilygo TTGO VGA32 | la tarjeta responde en sus pines (MISO en GPIO 2) |

La RobGo-RG (sin +) no se distingue de las demás. Los valores leídos están en el log (línea `board`).

Una RobGo-RG+ sin nada conectado en su segundo puerto PS/2 se toma por una Olimex, que tiene ese puerto en otros
pines. Si su teclado no responde en el loader, conviene poner `ps2_port2=off`. Para el emulador, ver
[Placa](emulator-settings.md#placa).

`ps2_port2=off` en `loader.ini` hace que el loader no use el segundo puerto PS/2.

## Compatibilidad
### Qué puede hacer cada placa
| | ESPectrum+ | ESPectrum | Lilygo TTGO VGA32 | Olimex ESP32-SBC-FabGL | [RobGo-RG+](#robgo-rg) |
|---|:---:|:---:|:---:|:---:|:---:|
| **Flash** | 16 MB | 4 MB | 4 MB | 4 MB | 4 MB |
| **PSRAM** | ✅ | según la unidad | 8 MB en la v1.4; las anteriores, no | 8 MB | ✅ |
| **Vídeo** | VGA y HDMI | VGA | VGA | VGA | VGA y compuesto |
| **[Emuladores cargados a la vez](menu.md#huecos-de-la-flash)** | hasta 7 | 1 | 1 | 1 | 1 |
| **[Bluetooth](controllers.md#bluetooth)** | ✅ | solo en el menú principal | solo en el menú principal | solo en el menú principal | solo en el menú principal |
| **[Teclado ZX](controllers.md#teclado-zx-spectrum)** | ✅ | ✅ | ❌ | ❌ | ✅ |
| **Sonido** | estéreo | mono | mono | mono | estéreo |
| **Dónde se consigue** | [grupo de Telegram](https://t.me/RETROESPMachine) | ya no se fabrica | [LilyGO](https://www.lilygo.cc/products/fabgl-vga32) y otras tiendas | [Olimex](https://www.olimex.com/Products/Retro-Computers/ESP32-SBC-FabGL/open-source-hardware) y otras tiendas | [grupo de Telegram](https://t.me/RETROESPMachine) |

- **Al comprar una Lilygo**, tiene que ser la v1.4. Las anteriores no tienen PSRAM, y sin ella no funcionan ESPectrum desde
  la 1.5.pr4, CPCESP ni MSPX.
- **Emuladores cargados a la vez.** Quedan grabados en la flash y arrancan sin volver a flashear. En la ESPectrum+ caben
  ESPectrum, CPCESP, MSPX y hasta cuatro [emuladores extra](extra-emulators.md) pequeños, o menos si son grandes.
- **Bluetooth.** Para usarlo también con el WiFi encendido hacen falta PSRAM y un ESP32 de revisión 3, que se ven en la
  [pantalla de información](menu.md#información-de-la-placa) (tecla I). Una unidad de otra placa que los tenga también lo
  admite. Sin ellos, el Bluetooth se apaga al entrar en el WiFi y vuelve al salir.
- **ESPectrum sin PSRAM.** Con muchos emuladores en la tarjeta, el menú arranca sin Bluetooth.
- **Otros dispositivos de entrada.** Todas las placas admiten mandos y teclados Bluetooth, teclado y ratón PS/2, y mandos DB9
  con [adaptador](controllers.md#joysticks-db9). La RobGo-RG+ tiene además [su propio conector de joystick](#robgo-rg).
- **Puertos PS/2.** La Lilygo, la Olimex y la RobGo-RG+ tienen dos: el teclado en uno, y el ratón o el
  adaptador en el otro. En la ESPectrum y la ESPectrum+ se usa uno solo, para un dispositivo a la vez. La ESPectrum tiene
  dos conectores USB-A, pero los pines del segundo puerto los ocupa su teclado ZX.

### Emuladores y placas
| Emulador | Placa sin PSRAM | Placa con PSRAM | Teclado de la ESPectrum | Teclado de la ESPectrum+ |
|---|---|---|---|---|
| ESPectrum hasta la 1.0 rc1 | no | no | | |
| ESPectrum de la 1.0 rc2 a la 1.5.pr3 | sí | sí | sí | no |
| ESPectrum desde la 1.5.pr4 | no | sí | sí | sí |
| CPCESP de la 0.84 a la 0.90 | no | sí | sí | no |
| CPCESP desde la 1.0.rc1 | no | sí | sí | sí |
| MSPX | no | sí | no | no |
| [Emuladores extra](extra-emulators.md) | solo ESPeccy | sí | según su autor | según su autor |

- Donde el teclado de la placa no se lee, se necesita uno PS/2.
- De los emuladores extra, el loader solo conoce lo que indica su imagen: puede no avisar de que uno necesita PSRAM.
- La [página web](wifi.md#emuladores) indica, para cada emulador, qué versiones de la tarjeta no funcionan en la placa.
- Lo que el loader configura en cada emulador es aparte: ver [Integraciones](emulator-settings.md#integraciones).

### Qué puede arrancar
Cuando una versión no puede arrancar, o funciona con limitaciones, el menú lo indica junto a su nombre:

| Aviso | Significado |
|---|---|
| `particiones antiguas` (rojo) | no se flashea. Es ESPectrum 1.0 rc1 o anterior, que guarda sus ficheros en una partición de la flash que el loader no tiene ([detalles](technical.md#tablas-de-particiones-de-las-imágenes-oficiales)). 1.0 rc2, rc3 y 1.0 sí arrancan |
| `necesita PSRAM` (rojo) | no se flashea: la placa no tiene PSRAM y esa versión la necesita. Todas las de CPCESP la necesitan |
| `no compatible` (rojo) | no se puede usar: es una imagen dentro de un zip que el loader no puede leer (cifrado, ZIP64, o con una compresión que no es deflate) |
| `sin teclado ZX` (ámbar) | arranca, pero no lee el teclado de la ESPectrum+: se necesita uno PS/2 |

**Tamaño.** El programa de un emulador puede ocupar como máximo **1920 KB** (hasta 4544 KB los emuladores
adicionales en una placa con [huecos de la flash](menu.md#huecos-de-la-flash)). Si es mayor, el loader
muestra *Firmware demasiado grande* con los dos tamaños y no lo flashea. El fichero sí puede ser mayor,
porque las imágenes oficiales incluyen también un bootloader que no se flashea: el de ESPectrum 1.5.pr4
ocupa 2042 KB, y su programa 1786 KB.

## Referencia de GPIO
Los pines de cada placa tal como los usan ESPectrum 1.5, CPCESP 1.0 y MSPX 0.1. El mapa depende de la
placa, no del emulador; lo que le falta a MSPX está [más abajo](#diferencias-en-mspx).

**Iguales en todas las placas**

| Función | GPIO | Uso |
|---|---|---|
| VGA rojo (bit alto, bajo) | 22, 21 | salida |
| VGA verde (bit alto, bajo) | 19, 18 | salida |
| VGA azul (bit alto, bajo) | 5, 4 | salida |
| VGA HSync, VSync | 23, 15 | salida |
| microSD MOSI, CLK, CS | 12, 14, 13 | salida |
| PS/2 puerto 1, reloj y datos | 33, 32 | entrada y salida |

**microSD, audio y teclado**

| Placa | microSD MISO (entrada) | Audio (salida) | PS/2 puerto 2, reloj y datos (entrada y salida) | Teclado de la placa |
|---|---|---|---|---|
| Lilygo TTGO VGA32 | 2 | 25, mono | 26, 27 | |
| Olimex ESP32-SBC-FabGL | 35 | 25, mono | 26, 27 | |
| ESPectrum, con o sin PSRAM | 2 | 25, mono | | membrana ZX |
| ESPectrum+ | 35 | izquierdo 26, derecho 25 | | MCP23017 |
| RobGo-RG | 2 | 25, mono | 26, 27 | |
| RobGo-RG+ | 35 | izquierdo 26, derecho 25 | 2, 27 | TK o ZX, convertido a PS/2 |

| Teclado de la placa | Señal | GPIO | Uso |
|---|---|---|---|
| Membrana ZX | reloj, carga y datos de las filas | 0, 26, 27 | salida |
| Membrana ZX | columnas | 3, 34, 35, 36, 39 | entrada |
| MCP23017 (I2C, dirección 0x20) | SDA | 27 | entrada y salida |
| MCP23017 (I2C, dirección 0x20) | SCL | 0 | salida |

**Entrada de audio (EAR) y botón de reset** (entradas). Donde hay varios, el GPIO se elige en el menú
del emulador.

| Placa | EAR | Botón de reset |
|---|---|---|
| Lilygo TTGO VGA32 | 26, 27, 34 o 39 | 34, 36 (botón de la placa) o 39 |
| Olimex ESP32-SBC-FabGL | 26, 27, 34 o 39 | 34 o 39 |
| ESPectrum sin PSRAM | 3, 16, 17, 32 o 33 | no tiene (sin confirmar en ESPectrum 1.5) |
| ESPectrum con PSRAM | 3, 32 o 33 | no tiene (sin confirmar en ESPectrum 1.5) |
| ESPectrum+ | 36, fijo | 34, fijo |
| RobGo-RG, RobGo-RG+ | 34, fijo | 36, fijo |

**El botón de la ESPectrum+, la RobGo-RG y la RobGo-RG+.** En el emulador, una pulsación corta es un reset o una pausa, y una
larga reinicia la placa.

Algunos se comparten: 26 y 27 con el segundo puerto PS/2, 32 y 33 con el primero, y 3 con la membrana
ZX.

### Solo entrada y pines de arranque
- **Solo entrada**: los GPIO 34, 35, 36 y 39 del ESP32 no pueden ser salidas ni tienen resistencias
  internas de pull-up o pull-down. Los demás pines de estas tablas pueden ser entrada o salida.
- **Pines de arranque**: el ESP32 lee los GPIO 0, 2, 5, 12 y 15 al encender para decidir cómo arranca.
  Un circuito conectado a ellos que fuerce su nivel puede impedir que la placa arranque o se pueda flashear.

### Lilygo TTGO VGA32
Según su [esquema](https://github.com/LilyGO/FabGL/blob/master/Schematic/vga32_v1.4.pdf):

| GPIO | Qué es |
|---|---|
| 36 | botón K1, con pull-up de 10 kΩ |
| 35 | tensión de la batería, con un divisor de 100 kΩ / 100 kΩ |
| 34, 39 | pines 5 y 6 del conector J2 |

| Pin de J2 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Señal | 12 | 14 | 13 | 2 | 34 | 39 | GND | 3,3 V |

Los pines 1 a 4 son los de la tarjeta microSD: no están libres.

### Olimex ESP32-SBC-FabGL
Según su [esquema](https://github.com/OLIMEX/ESP32-SBC-FabGL/blob/main/HARDWARE/Hardware-revision-B/ESP32-SBC-FabGL_Rev_B.pdf) (revisión B):

| GPIO | Qué es |
|---|---|
| 36 | interrupción del expansor de E/S (CH32V003): no está libre para un botón de reset |
| 34, 39 | pines 6 y 8 del conector Access Bus |
| 0, 2 | pines 7 y 5 del conector Access Bus; los dos son pines de arranque |
| 12, 13, 14, 35 | la tarjeta microSD, compartida con el expansor de E/S |
| 4, 5, 15, 18, 19, 21, 22, 23 | VGA, también en el conector LCD |

| Pin de Access Bus | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Señal | 5 V | 3,3 V | GND | EN (reset del ESP32) | 2 | 34 | 0 | 39 |

### RobGo-RG+
Placa de Miguel Roberto Soares, desarrollada con Rodolfo Guerra para las cajas del TK90X, el TK95 y el ZX Spectrum. Según
su manual (2025-2026):

| Conexión | Qué es |
|---|---|
| Teclado | los conectores del teclado original del TK o del ZX Spectrum (40 teclas). Un microcontrolador lo convierte a PS/2 |
| *Keyboard Page* | botón que cambia la página del teclado. El LED es amarillo en la página 1 y verde en la 2 |
| *Joystick* | joystick DB9 en modo Sinclair 1 (teclas 6 a 0), o dos con un adaptador externo (también 1 a 5) |
| USB externo e interno | PS/2, no USB: teclado, ratón y otros. Un jumper (*USB_Int/Ext*) elige cuál se usa |
| *VGA/RGB* | un jumper (*VGA-5V*) da 5 V en el pin 9, útil para el euroconector |
| *Video* | vídeo compuesto PAL o NTSC, a elegir con jumpers |
| *MIC*, *EAR* | salida de audio y entrada de cintas (GPIO 34), sin circuito adicional |
| Altavoces | dos salidas amplificadas en la placa. Cuatro jumpers eligen mono o estéreo |
| *Magic Button* | botón del emulador (GPIO 36): reset, NMI |
| Alimentación | de 7 a 24 V, 1,5 A o más, con el positivo en el centro |

**El teclado en el loader.** Las letras y los números están en la página 1. Las flechas y las teclas especiales, en la 2:

| Tecla en la página 2 | Q, A, O, P | E | D | 1 | C | G |
|---|---|---|---|---|---|---|
| Equivale a | ↑ ↓ ← → | ESC | Supr | F1 | Impr Pant | F12 |

Enter funciona en las dos páginas. Con el botón *Keyboard Page* pulsado, una tecla actúa como en la otra página.

**El joystick en el loader.** Envía las teclas 6 a 0: no mueve el menú, y del 6 al 9
[arrancan un emulador](menu.md#teclas-numéricas) si hay tantos.

**Instalar por USB.** La placa no tiene conversor USB: necesita un programador de ESP32 en sus pines *ESP32-Prog* o, con el
de su autor, en el USB externo. Para programar por el USB externo, los jumpers *External Programming* van en 1-2 y la
placa **no debe estar conectada a su alimentación**; después vuelven a 2-3.

| Pin de *ESP32-Prog* | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|
| Señal | GPIO 0 | EN | GND | GPIO 3 (RX) | GPIO 1 (TX) | 3,3 V |

### Circuito de entrada de audio
Para cargar cintas desde un reproductor o un móvil, la TTGO VGA32 y la Olimex necesitan un pequeño
circuito entre el jack y un GPIO de entrada:

![Circuito de entrada de audio](../images/audio-input.svg)

| Circuito | TTGO VGA32 (J2) | Olimex (Access Bus) |
|---|---|---|
| 3,3 V | pin 8 | pin 2 |
| GND | pin 7 | pin 3 |
| GPIO 34 | pin 5 | pin 6 |
| GPIO 39 (en vez del 34) | pin 6 | pin 8 |

- Las dos resistencias dejan el GPIO a la mitad de 3,3 V y el diodo Zener limita los picos: su banda va
  hacia el GPIO.
- Los condensadores son cerámicos de 100 nF (marcados 104).
- La alimentación se toma del pin de 3,3 V, nunca del de 5 V (pin 1 del Access Bus).
- El mismo GPIO se elige en la opción [Entrada de audio](emulator-settings.md#entrada-de-audio) del loader, o en el
  menú del emulador.

En vez de montarlo se puede usar una **ESPear**, de jose.gal, una placa pequeña con un circuito equivalente. Su autor publica
los ficheros para fabricarla:

| ESPear | Placa | Audio | Botón de reset |
|---|---|---|---|
| [V3](https://jose.gal/ESPear-V3-&-ESPear-Micro/) | Lilygo TTGO VGA32 | GPIO 34 | GPIO 39 |
| [Micro](https://jose.gal/ESPear-V3-&-ESPear-Micro/) | Lilygo TTGO VGA32, con la entrada por su propio jack | GPIO 34 | no tiene |
| [para Olimex V3](https://jose.gal/ESPear-for-Olimex-V3/) | Olimex ESP32-SBC-FabGL | GPIO 34 | GPIO 39 |

### Diferencias en MSPX
- No conoce la RobGo-RG ni la RobGo-RG+.
- Su menú no permite elegir el GPIO de la entrada de audio ni el del botón de reset.
- No lee el [teclado ZX Spectrum](controllers.md#teclado-zx-spectrum).
