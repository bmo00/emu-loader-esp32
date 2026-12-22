# Placas y GPIO

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Mandos](controllers.md) · **Placas** · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/boards.md)

## Placas reconocidas
El loader averigua al arrancar en qué placa está, en este orden, y muestra su nombre en el pie del
menú y en la página web:

| Placa | Cómo se reconoce |
|---|---|
| ESPectrum+ | su chip de teclado (MCP23017) responde en el bus I2C |
| RobGo-RG+ | la tarjeta responde en los pines de Olimex y la placa manda un reloj por GPIO 2 |
| Olimex ESP32-SBC-FabGL | la tarjeta responde en sus pines (MISO en GPIO 35) |
| ESPectrum (Antonio Villena), con o sin PSRAM | hay un teclado ZX Spectrum conectado |
| Lilygo TTGO VGA32 | la tarjeta responde en sus pines (MISO en GPIO 2) |

La RobGo-RG (sin +) no se distingue de las demás. Los valores leídos están en el log (línea `board`).

`ps2_port2=off` en `loader.ini` hace que el loader no use el segundo puerto PS/2.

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
| RobGo-RG | 2 | 25, mono | 26, 27 (sin confirmar) | |
| RobGo-RG+ | 35 | izquierdo 26, derecho 25 | 2, 27 | |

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
- En el menú del emulador se debe seleccionar el mismo GPIO.

### Diferencias en MSPX
- No conoce la RobGo-RG ni la RobGo-RG+.
- Su menú no permite elegir el GPIO de la entrada de audio ni el del botón de reset.
- No lee el [teclado ZX Spectrum](controllers.md#teclado-zx-spectrum).
