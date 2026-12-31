# Cómo funciona el loader

[README](../../README.es.md) · [Configuración de los emuladores](emulator-settings.md) · [Compilar](building.md) · [English](../en/technical.md)

Funcionamiento interno del loader, para quien desee conocerlo o modificarlo. Su uso se explica en las
demás páginas.

- [Visión general](#visión-general)
- [Partes del programa](#partes-del-programa)
- [Arranque y estados](#arranque-y-estados)
- [Mapa de la flash](#mapa-de-la-flash)
- [Menú y modo WiFi](#menú-y-modo-wifi)
- [Flashear un emulador](#flashear-un-emulador)
- [Actualizaciones del loader](#actualizaciones-del-loader)
- [Huellas](#huellas)
- [Emparejamientos Bluetooth](#emparejamientos-bluetooth)
- [Memoria](#memoria)
- [Tamaño de cada parte](#tamaño-de-cada-parte)
- [Tiempos y velocidades](#tiempos-y-velocidades)
- [Servidor FTP](#servidor-ftp)
- [Órdenes por el puerto serie](#órdenes-por-el-puerto-serie)
- [API web](#api-web)

## Visión general

```mermaid
flowchart TB
  web["Página web<br/>móvil u ordenador"]
  gh["GitHub y los instaladores web<br/>de los emuladores"]
  subgraph flash["Flash de la placa (4 MB)"]
    boot["bootloader"]
    ldr["loader<br/>menú y modo WiFi"]
    esp0["esp0<br/>el emulador cargado"]
    nvs["nvs<br/>su configuración"]
  end
  subgraph card["Tarjeta SD"]
    fw["/.loader/firmwares<br/>imágenes de cada emulador"]
    st["/.loader/settings<br/>NVS de cada versión"]
    ini["loader.ini"]
  end
  boot --> ldr
  boot --> esp0
  ldr -- "flashea la versión elegida" --> esp0
  ldr -- "guarda y restaura la configuración" --> nvs
  nvs <--> st
  fw --> ldr
  ini --> ldr
  web <-- "WiFi: ficheros, ajustes, arranque" --> ldr
  gh -- "versiones nuevas por HTTPS" --> ldr
```

El loader vive en su propia partición y nunca funciona a la vez que un emulador: flashea la versión
elegida en `esp0`, con la configuración que tenía esa versión (guardada en la tarjeta, una copia por
versión), y se reinicia en ella. Encender, el botón de reset o el reinicio del propio loader vuelven
al menú.

## Partes del programa

Un solo programa contiene el menú y el modo WiFi. Su código está en `main/`; las bibliotecas están en `components/`
(`tools/get_components.sh`).

| Carpeta de `main/` | Qué tiene |
|---|---|
| `main.cpp` | el arranque y el bucle del menú |
| `screen/` | lo que se dibuja: las pantallas del menú (`ui*.cpp`), temas, modos de vídeo, textos que se escriben |
| `card/` | la tarjeta y lo que hay en ella: imágenes, versiones, huellas, `loader.ini`, logos, ROM personalizadas |
| `flash/` | lo que va de la tarjeta a la flash y al revés: emuladores, su configuración, huecos, actualizaciones del loader |
| `board/` | el hardware: placas, teclados, joysticks, Bluetooth, reinicios y fallos |
| `common/` | lo que usan todas las demás: textos, idiomas, registro, memoria |
| `net/` | lo que solo usa el modo WiFi: página web, servidor FTP, versiones de GitHub |

```mermaid
flowchart TB
  subgraph hw["Placa"]
    vga["Salida VGA o CRT"]
    keys["PS/2, teclado ZX, DB9"]
    radio["Radio WiFi y Bluetooth"]
    sd["Tarjeta SD"]
    fl["Flash"]
  end
  subgraph libs["Bibliotecas"]
    fabgl["FabGL<br/>imagen, PS/2"]
    bp["Bluepad32 + BTstack<br/>mandos"]
    idf["ESP-IDF<br/>WiFi, lwIP, mbedTLS, HTTP, FAT, NVS"]
  end
  subgraph ui["Menú (main/)"]
    main["main<br/>arranque y bucle del menú"]
    screen["screen, ui, layout, info<br/>lo que se dibuja"]
    input["input, zxkeyboard, pad, bt<br/>teclas y mandos como uno"]
    catalog["catalog, fingerprint, versions<br/>lo que hay en la tarjeta"]
    swap["swap, flashsync, store, slots<br/>flashear un emulador, guardar su configuración"]
    config["config, sdcard, logger<br/>loader.ini, tarjeta, registro"]
  end
  subgraph net["Modo WiFi (main/net/)"]
    netmain["net_main, netui, wifi<br/>pantallas y conexión"]
    web["web, files, zipedit<br/>página y API"]
    ftp["ftp, ftpserver"]
    upd["updates, github, releases, offers<br/>versiones nuevas"]
  end
  main --> screen & input & catalog & swap & config
  main -- "W" --> netmain
  netmain --> web & ftp & upd
  web & ftp & upd --> catalog
  web -- "petición de arranque" --> swap
  screen --> fabgl --> vga
  input --> fabgl & bp
  fabgl --> keys
  bp --> radio
  netmain & upd --> idf --> radio
  catalog & config & swap --> sd
  swap --> fl
```

Las tareas, además de las de ESP-IDF, FabGL y Bluepad32 (`logMemory()` escribe en el registro la pila que le queda a
cada una, y el panel de diagnóstico del menú la muestra):

| Tarea | Pila | Qué hace |
|---|---:|---|
| `main` | 8192 | el arranque, el menú y las pantallas del modo WiFi |
| `httpd` | 6144 | el servidor web, una petición cada vez, en el núcleo 0 (el núcleo 1 genera la imagen) |
| `ftp` | 6144 | una por cada cliente FTP |
| `versions`, `github` | 9216 | HTTPS: la búsqueda de versiones y una descarga; solo mientras se ejecutan |
| `bt` | 6144 | Bluepad32 y BTstack, donde arranca el Bluetooth |
| `port0`, `port1`, `ps2watch` | 3072 | los puertos PS/2 y los dispositivos que se conectan después |
| `zxkeyb` | 2304 | el teclado de un ZX Spectrum, en el núcleo 1 |
| `capture` | 4096 | una captura de pantalla a la tarjeta |
| `flash` | 2560 | los accesos a la flash de las tareas con la pila en PSRAM (`main/common/bigstack.cpp`) |

## Arranque y estados

```mermaid
stateDiagram-v2
  state "Menú" as Menu
  state "Emulador" as Emulator
  [*] --> Bootloader: encendido, reset
  Bootloader --> Loader: siempre, salvo que el loader dejara un emulador por arrancar
  Bootloader --> Emulator: el arranque que pidió el loader
  Loader --> Menu
  Menu --> WiFi: W (un reinicio del loader, o ninguno con PSRAM y un chip de revisión 3)
  WiFi --> Menu: ESC, o la página pide flashear una versión
  Menu --> Emulator: Enter (flashea si es otra versión, restaura su configuración, reinicia)
  Emulator --> Bootloader: reset o encendido
```

Lo que hace el loader desde el encendido hasta que aparece el menú, en orden (`app_main`, `main/main.cpp`; el registro
tiene el tiempo de cada paso):

```mermaid
flowchart TB
  a["Tensión de la flash y altavoz<br/>(vddsdio, board)"] --> b{"¿Se pidió el<br/>modo WiFi?"}
  b -- "sí" --> n["La imagen como estaba, luego tarjeta, WiFi,<br/>página web, FTP (net_main)"]
  b -- no --> c["Imagen y teclado<br/>(mientras, se lista la tarjeta)"]
  c --> d["Se aplica loader.ini:<br/>modo de vídeo, idioma, tema"]
  d --> e{"¿Actualización del<br/>loader a medias?"}
  e -- "sí" --> u["Se copia a su partición y<br/>reinicia (Actualizaciones del loader)"]
  e -- no --> f["Se ofrecen los huecos, una vez,<br/>en una placa de 16 MB"]
  f --> g["Lectura de la tarjeta: emuladores, versiones,<br/>huellas guardadas en la tarjeta"]
  g --> h["update.bin en la tarjeta, o una versión que<br/>la página pidió flashear: se hace ahora"]
  h --> i["Arranca el Bluetooth, o su<br/>memoria vuelve al montón"]
  i --> j["Se dibuja el menú; arranque automático<br/>si hay una versión cargada"]
```

## Mapa de la flash

    dirección  partición        tamaño    contenido
    0x000000  +----------------+---------+
              | (reservado)    |    4 KB |
    0x001000  +----------------+---------+
              | bootloader     |   28 KB | abre el menú al encender, con el botón de reset o al reiniciar el loader
    0x008000  +----------------+---------+
              | tabla de part. |    4 KB |
    0x009000  +----------------+---------+
              | nvs            |  212 KB | configuración del emulador cargado
    0x03E000  +----------------+---------+
              | otadata        |    8 KB | programa que arranca tras otros reinicios
    0x040000  +----------------+---------+
              | esp0           | 1920 KB | partición del emulador
    0x220000  +----------------+---------+
              | loader         | 1856 KB | el menú y el modo WiFi (partición factory)
    0x3F0000  +----------------+---------+
              | ldrstate       |   16 KB | qué hay cargado en esp0
    0x3F4000  +----------------+---------+
              | ldrnvs         |   48 KB | lo que el loader guarda en la flash: emparejamientos Bluetooth, contraseñas WiFi y FTP
    0x400000  +----------------+---------+

`nvs`, `otadata` y `esp0` están donde los esperan las imágenes oficiales de los emuladores, así que
sus programas funcionan sin cambios; por eso también un emulador tiene 1920 KB y no más. Las imágenes
oficiales tienen una segunda partición (`esp1`) donde los emuladores se actualizan solos y ESPectrum flashea
sus ROMs personalizadas: aquí ese sitio es el loader, así que no pueden, y es el
loader quien [incluye las ROMs](#roms-personalizadas-de-espectrum). La tabla es `partitions.csv`.

Qué programa arranca el bootloader:

```mermaid
flowchart TD
  start(["Arranque del chip"]) --> v{"¿Flash a 1,8 V y es de 3,3 V?"}
  v -- sí --> fix["Pone 3,3 V (registros del RTC)"] --> m
  v -- no --> m{"Marca en la memoria del RTC"}
  m -- "el loader pidió el menú, o estaba en marcha" --> L["partición loader"]
  m -- "instalando un loader nuevo" --> c{"¿Más de 3 arranques?"}
  c -- sí --> L
  c -- no --> E["esp0: el loader nuevo, paso 2"]
  m -- ninguna --> p{"¿Encendido (también uno oculto) o botón de reset?"}
  p -- sí --> L
  p -- "no: reinicio del emulador" --> O["otadata: el emulador de esp0"]
```

El loader mantiene su marca mientras el menú o el modo WiFi están en marcha, así que un fallo ahí
(un bloqueo, un watchdog) vuelve a arrancar el loader, que escribe en su log por qué arrancó y dónde
fue el fallo (`main/board/fault.c`); la borra antes de arrancar un emulador.

Algo de la tarjeta que detenga el loader mientras arranca lo reiniciaría para siempre. Los arranques que no
llegan al menú ni al modo WiFi se cuentan en la memoria RTC (`main/board/starts.h`): tras tres seguidos, se
para con un mensaje y no lee de la tarjeta más que `update.bin`, que instala si está. La cuenta vuelve a
cero tras tres segundos en el menú, en cualquier reinicio que haga el propio loader y al encender. Con ella se guardan el modo de
vídeo y el idioma del último arranque que leyó `loader.ini`.

Una bajada de tensión (`rst:0xf` en el puerto serie) cuenta como un encendido: si la alimentación cae
al encender la placa, de otro modo arrancaría el emulador. Un reset del watchdog del RTC (`rst:0x10`)
puede ser dos cosas: un encendido en el que falló el primer intento de leer la flash, o ESPectrum
reiniciándose (F12, un cambio de máquina). El bootloader deja una marca en las últimas palabras de la
memoria lenta del RTC al arrancar un emulador; la marca se pierde sin corriente, así que sin ella se
abre el menú y con ella vuelve a arrancar el emulador. Ambos casos necesitan el bootloader de la
1.0.9, que solo se escribe al instalar por USB o al crear los [huecos de la flash](#placas-con-16-mb).

### Tablas de particiones de las imágenes oficiales
Cada imagen oficial lleva su propia tabla de particiones en 0x8000; el loader solo flashea su
programa (desde 0x40000) en `esp0`, y mantiene su propia tabla. Leídas de todas las imágenes de la
[lista de huellas](#huellas) (`tools/check_firmware.py` dice cuál tiene un fichero):

| Tabla | Imágenes | Particiones (dirección, tamaño) |
|---|---|---|
| A | ESPectrum 1.0 beta 1 a 1.0 rc3 | `nvs` 0x9000 20 KB · `otadata` 0xE000 8 KB · `48k` (programa) 0x10000 768 KB · `spiffs` 0xD0000 3264 KB |
| B | ESPectrum 1.0 | `otadata` 0xE000 8 KB · `48k` (programa) 0x10000 768 KB · `128k` (programa) 0xD0000 768 KB · `nvs` 0x190000 48 KB · `spiffs` 0x19C000 2448 KB |
| C | ESPectrum 1.1, 1.2; CPCESP 0.84, 0.84.1, 0.85.pr1 | `nvs` 0x9000 212 KB · `otadata` 0x3E000 8 KB · `esp0` a `esp3` (programas) 0x40000, 0x130000, 0x220000, 0x310000, 960 KB cada uno |
| D | ESPectrum 1.3, 1.3.2 | `nvs` 0x9000 212 KB · `otadata` 0x3E000 8 KB · `esp0` a `esp2` (programas) 0x40000, 0x180000, 0x2C0000, 1280 KB cada uno |
| E | ESPectrum desde la 1.4.11; CPCESP 0.85, desde la 0.85.pr2; MSPX | `nvs` 0x9000 212 KB · `otadata` 0x3E000 8 KB · `esp0`, `esp1` (programas) 0x40000, 0x220000, 1920 KB cada uno |

C, D y E tienen `nvs` y `otadata` donde los tiene el loader y empiezan su primer programa en
0x40000, así que cualquiera de sus programas cabe en `esp0` (1920 KB); solo cambia cuántas
particiones tenían para actualizarse solas.

A y B tienen una partición `spiffs` de 2,4 a 3,2 MB, que no cabe junto al loader, y su `nvs` en otro
sitio (20 KB en 0x9000, o 48 KB en 0x190000). Lo que cuenta es si el programa las usa, cosa que el
loader lee en la imagen con su huella (el texto `spiffs partition could not be found` de ESP-IDF):

| Imágenes | Programa | En el loader |
|---|---|---|
| ESPectrum 1.0 beta 1 a beta 5.3, 1.0 rc1 y rc1.1 (también las de la placa de Villena) | monta SPIFFS como almacenamiento interno (`/data/boot.cfg`); el `.bin` de 4 MB lo lleva | *particiones antiguas*: no se flashea |
| ESPectrum 1.0 rc2, rc3 y 1.0 | tiene la partición en su tabla pero lee la tarjeta SD; busca `nvs` por su nombre | se flashea en `esp0` como las demás |

Hasta que se lee una imagen de A o B se muestra como *particiones antiguas*. Las versiones de prueba
de ESPectrum que no están en GitHub no están en esta tabla (el loader lee la tabla de cada imagen de
todos modos).

### Placas con 16 MB
Los [huecos de la flash](menu.md#huecos-de-la-flash) son otra tabla de particiones, que escribe el propio loader
cuando el usuario lo acepta (`main/flash/expand.cpp`, `main/flash/slots.cpp`). La tabla de 4 MB no cambia nunca, y el programa
es el mismo para ambas.

    dirección  partición        tamaño    contenido
    0x009000   nvs, otadata     220 KB    como en 4 MB
    0x040000   slot0           1920 KB    \
    0x220000   slot1           1920 KB     |
    0x400000   slot2           1920 KB     | el loader, ESPectrum, CPCESP, MSPX
    0x5E0000   slot3           1920 KB     | y uno libre
    0x7C0000   slot4           1920 KB     |
    0x9A0000   slot5           1920 KB    /
    0xB80000   slot6           2240 KB    otros emuladores: entero, o como slot8 (1088 KB) y slot9 (1152 KB)
    0xDB0000   slot7           2304 KB    otros emuladores: entero, o como slot10 y slot11 (1152 KB cada uno)
    0xFF0000   ldrstate          16 KB    qué hay en cada hueco, y el registro de arranque
    0xFF4000   ldrnvs            48 KB    como en 4 MB

`slot12` (4544 KB) es `slot6` y `slot7` unidos. Las particiones que se solapan son formas distintas de dividir la misma
flash: al escribir una, las que comparten flash con ella dejan de contar.

- **Creación de los huecos.** Solo se ofrece si el chip declara 16 MB, la tabla es la de `partitions.csv` y la flash
  por encima de 4 MB no se lee igual que la de abajo. El principio de la flash se guarda en la tarjeta
  (`/.loader/flash-start.bin`), `ldrstate` y `ldrnvs` se copian al final, y después se escriben el bootloader y la
  tabla, que se leen de nuevo y se deshacen si falla la escritura. El bootloader nuevo también arranca la tabla
  anterior, por lo que solo un corte de alimentación durante una de esas dos escrituras requiere un cable USB. Para
  un chip de 8 MB hay una tabla preparada, que no se ofrece porque no se ha probado.
- **Registro de arranque** (`main/flash/bootrecord.h`): el hueco del loader, el de un loader nuevo en pruebas y el del
  emulador, en dos copias que se escriben por turnos. El bootloader lo lee en lugar de `otadata`.
- **Qué hueco** (`main/flash/slotstate.cpp`): una versión nueva se graba en un hueco libre, o sobre el de una versión
  sustituida, y la anterior se conserva hasta que se necesita su sitio. Los demás emuladores ocupan el menor de sus
  huecos en el que caben. Siempre queda un hueco para el siguiente loader.
- **Protección.** Los huecos son programas con un subtipo propio (0x40 + número) y no se llaman `esp0` ni `esp1`:
  un emulador que busca su segunda partición para actualizarse no la encuentra.

## Menú y modo WiFi
Son un solo programa (`main/` y `main/net/`). W lo reinicia con una marca en la memoria RTC que elige
el modo WiFi, así que el WiFi, el servidor web y HTTPS arrancan con toda la memoria; al salir, o con
cualquier reinicio, vuelve al menú. Solo funciona uno de los dos a la vez.

**Con PSRAM y un chip de revisión 3** no hay reinicio (`networkPage`, `main/net/net_main.cpp`): las pilas de las tareas
de red y Bluetooth van a la PSRAM (`main/common/bigstack.cpp`), lo que deja memoria interna para las dos radios. Los chips
anteriores tienen un fallo en la caché de la PSRAM que lo hace inseguro. El resto de esta sección es para las demás placas.

El reinicio es el único momento sin imagen. Justo antes, el que termina anota en la memoria RTC cómo está la pantalla
(modo de vídeo, posición, tema, idioma, placa: `Screen::keep`) y el siguiente arranca la imagen con eso, antes que el
teclado y la tarjeta (`Screen::resume`). La página del modo WiFi está desde el principio e indica en qué paso está:
tarjeta, WiFi, página web, FTP, red. El registro anota cuánto tiempo no hubo imagen. Tras encender la placa o tras un
fallo no hay nada anotado, y antes se leen los ajustes de la tarjeta.

## Flashear un emulador

```mermaid
sequenceDiagram
  participant M as Menú
  participant C as Tarjeta SD
  participant F as Flash
  M->>F: lee el NVS del emulador cargado
  M->>C: lo guarda (settings/<versión>/nvs.bin, comprobado, con copia anterior)
  C->>M: imagen de la versión nueva (.bin, .upg o dentro de un .zip)
  M->>F: escribe esp0, solo los sectores que cambian, y lo verifica
  C->>M: NVS guardado de esa versión (o vacío)
  M->>F: restaura el NVS y luego los ajustes del loader (vídeo, DB9, Bluetooth, editor NVS)
  M->>F: estado: qué está cargado, y otadata a esp0
  M->>M: reinicio de la CPU, al emulador
```
1. La partición NVS del emulador cargado se guarda en la tarjeta (se vuelve a leer y se compara,
   tamaño y CRC32; la copia anterior se conserva como `nvs.bin.prev`; una copia que no ha cambiado
   no se vuelve a escribir). Si el emulador cambió su propio programa, también se guarda
   (`app.bin`) y se usa en lugar del fichero de la tarjeta hasta que ese fichero cambie.
   Una copia que no cabe en la tarjeta no se empieza: el cambio de emulador se detiene ahí, sin escribir nada.
2. La imagen se lee una vez, de principio a fin (descomprimiéndola al mismo tiempo si está en un zip,
   con el código de inflado de miniz compilado en el loader: el de la ROM del ESP32 lee mal los datos
   de búferes en PSRAM en los chips de revisión 1), y solo se escriben los sectores de la flash que
   cambian. La tarjeta se lee en bloques de 4 KB (`main/card/cardfile.h`): stdio la lee sector a sector.
   Antes de modificar la flash se busca la imagen en el fichero; en un zip eso obliga a descomprimirlo
   casi entero, así que, una vez grabada y comprobada, su posición se guarda en
   `settings/<versión>/zip.image` mientras el zip no cambie.
3. Se restaura el NVS de la nueva versión, se añaden las
   [opciones que escribe el loader](emulator-settings.md), y el emulador se arranca con un reinicio
   de la CPU, después de parar el coprocesador del PS/2 del loader y liberar sus pines (el emulador
   encuentra el teclado como recién encendido). No con un reinicio de todo el chip, que vuelve a leer
   los pines de arranque: con la tarjeta SD insertada el GPIO12 puede estar en alto, la flash y la PSRAM
   reciben 1,8 V en vez de 3,3 V y la PSRAM no se encuentra (`VDDSDIO is not 3.3V` por el puerto serie).

El botón de reset reinicia todo el chip, por lo que puede ocurrir lo mismo. Cuando el loader arranca sin
PSRAM y con la flash a 1,8 V, y la flash es de 3,3 V (un ESP32-PICO-D4, o un id JEDEC con 0x40 de
segundo byte, `c84016`), pone 3,3 V en los registros del RTC y se reinicia: la PSRAM aparece, y los
emuladores que se arrancan después siguen con los 3,3 V (un reinicio de la CPU conserva esos
registros). No se escribe nada en los eFuses, y otras flash se dejan como están. El bootloader del instalador
hace lo mismo antes de arrancar nada, así que un emulador reiniciado con su propio reset (el F12 de
ESPectrum, que reinicia todo el chip) también tiene los 3,3 V; la comprobación del loader cubre las
placas instaladas con un bootloader anterior, que una actualización del loader no cambia.

#### ROMs personalizadas de ESPectrum
El programa de ESPectrum tiene un hueco para cada [ROM personalizada](emulator-settings.md#roms-personalizadas): una
marca de 8 letras (`ESPR_48K`, `ESPR_128`, `ESPR_TKX`) y, detrás, 16, 32 y 16 KB de 0xFF. Su posición cambia en
cada versión, por lo que no se anota en ningún sitio. Cuando hay ROMs elegidas, el paso 2 lee la imagen a través
de `RomPatch` (`main/card/customrom.cpp`), que busca las marcas según pasa la imagen, coloca cada ROM detrás de la suya
(el resto del hueco sigue a 0xFF) y vuelve a calcular la suma de control y el SHA-256 del final. También comprueba
el SHA-256 que traía la imagen: una imagen dañada sigue sin pasar la comprobación posterior. Si una marca está dos
veces, la imagen se flashea sin las ROMs.

Una ROM 128K de 16 KB se completa al elegirla, así que la copia de la tarjeta siempre tiene 32 KB (`.basic48`, a su
lado, indica que se completó). El loader no lleva dentro el BASIC 48 del Spectrum 128K: `findBasic48` lo busca en las
imágenes de ESPectrum de la tarjeta, por cómo empieza y por su CRC32. Hasta la 1.4.15 está tal cual; en la 1.5 está
comprimido (deflate) y es el del +2, que solo se diferencia en dos textos, que se reponen.

`ldrstate` guarda además un CRC32 de las ROMs flasheadas. Una versión que ya está en `esp0` arranca sin flashear
solo si coincide con el de las ROMs elegidas ahora. Sin ROMs, la imagen se flashea tal como está en la tarjeta.

Un fichero de actualización (`.upg`) es el programa solo, los mismos bytes que su `.bin` desde
0x40000 (comprobado con el `firmware.upg` de cada release de ESPectrum en GitHub): se flashea igual.

Un flasheo pedido desde la página web (`/.loader/boot.request`) lo hace el menú en su siguiente
arranque, con sus preguntas contestadas: se copia la configuración de la última versión cuando no hay;
una configuración dañada o un programa guardado dañado lo detienen, y se indica en la pantalla y en el log.

## Actualizaciones del loader

```mermaid
sequenceDiagram
  participant W as Modo WiFi (loader anterior)
  participant C as Tarjeta SD
  participant B as Bootloader
  participant N as Loader nuevo en esp0
  W->>C: update.bin (de la web o de GitHub), comprobado
  W->>C: configuración del emulador cargado, y su nombre (update.restore)
  W->>B: loader nuevo escrito en esp0, reinicio con la marca "actualización"
  B->>N: arranca esp0 (se cuentan los arranques)
  N->>N: paso 2, antes de leer la tarjeta: se copia a la partición loader y lo verifica
  N->>B: reinicio al modo WiFi
  B->>W: el loader nuevo, desde su partición
  W->>C: lee update.restore
  W->>W: vuelve a flashear el emulador registrado, con su configuración
```
Un programa en ejecución no puede sobrescribirse a sí mismo, por lo que un loader nuevo (`/.loader/update.bin`,
guardado por la página web o la descarga de GitHub, o copiado a mano) pasa por la partición del
emulador:

1. El modo WiFi (el menú, en placas sin PSRAM o con un `update.bin` copiado a mano) guarda la
   configuración del emulador cargado, registra cuál era (`/.loader/update.restore`), escribe el loader
   nuevo en `esp0` y lo arranca desde ahí.
2. El loader nuevo se copia a la partición `loader`, se comprueba y se reinicia. Vuelve al modo WiFi
   si la actualización vino de ahí (marca `/.loader/network.start`), que antes vuelve a grabar el
   emulador registrado, con su configuración (sin PSRAM lo hace el menú).

Si se interrumpe la alimentación durante el paso 2, el bootloader ve que `loader` no tiene un programa completo
y arranca la copia de `esp0`, que vuelve a hacer el paso 2. Solo se aceptan imágenes de este proyecto
(`emu-loader-esp32` en su descripción).

Una versión nueva que nunca llega al paso 2 (no arranca en esa placa) no provoca un bucle: la versión
anterior cuenta los intentos en `/.loader/update.tries` y, tras dos, borra `update.bin` y lo indica. Si
el fichero o la tarjeta no permiten borrarlo, se anota en `/.loader/update.skip` y no se vuelve a tener en cuenta; si
no se puede escribir la cuenta, no se instala nada. Un
bootloader instalado desde la 1.0.0 (solo lo escribe una instalación por USB) también vuelve a la
partición `loader` tras tres arranques de `esp0` que no han llegado a instalarla.

**Con [huecos](#placas-con-16-mb)** no se copia nada dos veces: el loader nuevo se escribe una sola vez, en un hueco
libre, y arranca desde ahí en pruebas. Cuando funciona, se anota en el registro de arranque y el hueco del anterior
queda libre. Tras tres arranques que no llegan a ese punto, el bootloader vuelve al anterior. Los emuladores se
quedan donde están. Las versiones hasta la 1.0.9 se rechazan, porque no conocen esta tabla.

## Huellas
El SHA-256 de cada imagen se calcula, con el acelerador SHA del ESP32, mientras el menú espera teclas
(primero la versión seleccionada), se guarda en `/.loader/cache/fingerprints.cache` y se busca en una
lista que lleva el loader, [`tools/firmware.db`](../../tools/firmware.db). Una imagen
recibida por WiFi se comprueba de inmediato.

| Columna | Significado |
|---|---|
| `sha256`, `emulator`, `version` | el fichero y qué es. Un `.bin` y su `.upg` tienen una línea cada uno |
| `source` | `official`: una copia confirmada (✓ verde). `known`: añadida, sin confirmar (✓ ámbar) |
| `origin` | dónde se publica: `github`, `patreon`, `web` (las webs de los emuladores) o `private` |
| `stage` | cómo la clasifica el loader: `alpha`, `beta`, `prerelease`, `rc` o `release` (vacío: se lee del nombre). El menú lo muestra y el filtro F lo usa, con independencia del nombre del fichero |
| `date` | cuándo se publicó, `yyyymmdd` (vacío si no se sabe): el menú la muestra tras la versión, `(dd-mm-aaaa)` |
| `needs` | qué necesita o tiene la imagen: `psram`, `zxplus` (lee el teclado de la ESPectrum+), `bluetooth`, `btslots`, `btscanboot`, `spiffs`, `db9`, `rstbutton`, unidos con `+`, o `none`. Vacío: sin leer |
| `layout` | `ok`, o `spiffs` si su tabla de particiones tiene una partición SPIFFS. Vacío: sin leer |

`needs` y `layout` los lee de las imágenes `tools/make_db.py needs <carpetas>`, igual que lo hace el
loader. De una imagen que la lista conoce, el loader los toma de la lista: sabe qué necesita la
imagen, y si se puede flashear, sin volver a abrir el fichero (un zip hay que descomprimirlo para
eso). Una imagen que la lista no conoce, o una línea sin esos datos, la lee el loader como se explica
abajo.

Tiene 241 huellas: 92 versiones de ESPectrum, 21 de CPCESP, 3 de MSPX, 86 imágenes de [emuladores
extra](extra-emulators.md) y la de [DrESPcast](extra-emulators.md#otras-imágenes). De ESPectrum tiene
cada imagen completa con el `.upg` de su aplicación cuando ESPectrum lo publica (desde la 1.2), y la
fecha en que se publicó cada una. Los ficheros de actualización de los posts de Patreon
(`firmware.upg`) se reconocen por su huella, se llamen como se llamen.

| Imágenes | Origen |
|---|---|
| las releases de ESPectrum y CPCESP en GitHub | `github` |
| los emuladores extra, en el repositorio de cada uno | `github` |
| ESPectrum 1.5, CPCESP 1.0, MSPX 0.1 alpha | `web` |
| las versiones de prueba y para mecenas de ESPectrum (de la 1.0rc2.pr1 a la 1.4.pr6.12, de la 1.0.4 a la 1.4.14), CPCESP 0.84, 0.90.pr3, pr4, pr8, pr9 y de la 1.0.rc1 a la rc3, MSPX 0.27.683 y 0.27.683.1 | `patreon` |
| las versiones de prueba de ESPectrum 1.5 y 1.5.1, y las de CPCESP sin post en Patreon (de la 0.85.pr1 a la 0.90.pr2, 0.90.pr5) | `private` |

Las imágenes de los emuladores extra figuran con las carpetas de su página. En una carpeta con otro
nombre también se reconocen, salvo que el menú tenga además la de esa página. Un nombre de versión sin
números (`#last` de NES) es el de una release que su autor reemplaza: una imagen con ese nombre y otro
contenido es desconocida, no distinta.

Las notas de cada versión de los emuladores principales (en inglés): [ESPectrum](../changelogs/espectrum.md),
[CPCESP](../changelogs/cpcesp.md), [MSPX](../changelogs/mspx.md).

`tools/make_db.py add <carpetas>` añade más, como `known`, con el `.upg` de cada `.bin` de ESPectrum
desde la 1.2 y lo que necesita cada una; después `tools/make_db.py` y compilar de nuevo.

### La lista en la tarjeta
La primera línea de la lista dice su formato y su revisión (`# emu-loader-esp32 firmware.db format 1
revision 2026121101`; fecha y número). `make_db.py add` y `needs` suben la revisión cuando cambian la
lista, `make_db.py revision` tras editarla a mano, y el CI falla si la lista cambió y la revisión no. El
loader lleva la de su compilación, y además:

- El instalador web publica la lista de `main` (`firmware.db`) y `firmware.json`, que dice su formato,
  revisión, líneas, tamaño y SHA-256 (`tools/pages_site.py`; Pages se ejecuta cuando cambia la lista,
  sin release del loader).
- Cada búsqueda de versiones del modo WiFi (con `db_update=1`, por defecto) pide primero
  `firmware.json` al instalador web de `update_repo`. Si su revisión es más nueva que la que se usa,
  descarga `firmware.db`, comprueba su tamaño, su SHA-256, su formato y cada línea, y la guarda como
  `/.loader/firmware.db`; después busca las versiones con ella. El paso se llama *Huellas* en la
  pantalla y en la página. Si la lista no es válida, se mantiene la anterior y el log indica el motivo.
- La página puede enviar una (*Loader → Actualizar → Lista de versiones conocidas*), comprobada igual.
  Dice la revisión en uso y si es la de la tarjeta.
- El menú y el modo WiFi usan la lista de la tarjeta solo mientras su revisión sea más nueva que la que
  lleva el loader: un loader nuevo trae la suya. Guardan solo sus líneas que la lista interna no tiene o
  tiene de otra forma (pocos KB), así que se conoce una versión publicada después del loader, y también
  una línea corregida (lo que necesita una imagen).

La misma lectura busca en la imagen textos que dicen qué necesita o qué tiene, también guardados:

| Texto en la imagen | Dice |
|---|---|
| `Failed to init external RAM!` | se detiene sin PSRAM (CPCESP siempre la necesita, como dice su autor, sin el texto: se sabe por el emulador) |
| `MCP23017` | lee el teclado de la ESPectrum+ |
| `Bluepad32` | tiene Bluetooth: se comparten con él los emparejamientos |
| `btGP1MAC` | asigna los mandos a posiciones como ESPectrum 1.5 |
| `spiffs partition could not be found` | monta una partición SPIFFS: *particiones antiguas* ([tablas](#tablas-de-particiones-de-las-imágenes-oficiales)) |
| `Kbd / DB9 adapter` | tiene el adaptador DB9 como segundo dispositivo PS/2 |
| `rst_button` | tiene la opción del botón de reset por hardware |
| `btScanBoot` | solo conecta sus mandos al arrancar con su «Escanear en inicio» activado (ESPectrum 1.5 pr4 a rc5, MSPX): el loader lo activa cuando le pasa un mando |

La tabla de particiones de una imagen (las antiguas con SPIFFS) se lee la primera vez que se muestra
su versión.

## Emparejamientos Bluetooth
El loader los guarda en su propia partición, `ldrnvs`, aparte de la configuración de los emuladores:
BTstack sus claves (espacio `BTstack`), Bluepad32 sus propiedades (`bp32`) y el loader su lista de
dispositivos (`loader`).

ESPectrum 1.5 usa el mismo Bluepad32 (4.2.0) y BTstack (1.6.2), y MSPX 0.1 el mismo código con las
mismas posiciones, así que sus registros son iguales (claves de enlace de 32 bytes, entradas LE de 60
bytes), y la placa tiene una sola dirección Bluetooth, así que la clave de un dispositivo sirve en
los dos lados. Eso es lo que usa el compartir (`main/board/btshare.cpp`), con cada imagen que tiene
Bluetooth (tabla de arriba); una imagen aún sin leer se trata como antes de buscar los textos:
ESPectrum los recibe, las demás no.

- **Al arrancar uno de esos emuladores**, los registros del espacio `BTstack` de su `nvs` pasan a ser
  los del loader. Donde tiene posiciones (`btGP1MAC`, `btGP2MAC`, `btKbdMAC`, `btMouseMAC`,
  direcciones como `00:1A:2B:3C:4D:5E`), las de joystick se quedan con los mandos por orden de
  emparejamiento (como los numera el loader), la de teclado con un teclado, la de ratón con un ratón
  (con su `Mouse`, u8, activado), y se liberan las de dispositivos que ya no
  están emparejados; los mandos Wii, que se emparejan con PIN y no dejan clave, ocupan su posición
  igualmente. Su Bluetooth (`BTMode`, u8 en su espacio) se enciende si estaba apagado y hay algo
  emparejado. Sus claves de identidad BLE (`SMIR`, `SMER`) se conservan; el loader solo escribe las
  suyas donde no hay.
- **ESPectrum 1.5.1** tiene sus posiciones y su interruptor en un sitio propio. Lo crea en su primer arranque, con
  lo que tenía la 1.5, y no vuelve a mirar las otras. El loader nunca lo crea; cuando existe, escribe en los dos y
  lee solo ese.
- **Cuando el loader arranca después de él**, sus registros pasan a ser los del emulador: los 4
  dispositivos más nuevos, con sus claves de identidad BLE, más los dispositivos sin clave: los de sus
  posiciones y los de la lista del loader que tampoco la tenían (uno con clave que ya no está se
  olvidó allí). Solo cuando la versión que hay en la
  flash es la que los recibió (`btshared` en el espacio `loader`); arrancar una imagen sin Bluetooth
  borra esa marca.

Un arranque con Bluetooth que acaba en un fallo (panic, watchdog, brownout) lo deja apagado en el
siguiente, para que un fallo suyo no impida arrancar el menú.

## Memoria
Un solo binario funciona en todas las placas, compilado con soporte de PSRAM (usada cuando la hay,
con el arreglo para los ESP32 anteriores a la revisión 3) y con el controlador Bluetooth.

| Caso | Uso de la memoria |
|---|---|
| Placas con PSRAM | casi todas las reservas se hacen en ella (`smallToPsram()` en `main/common/netmem.cpp`, una vez en marcha la imagen, el teclado y la tarjeta); los controladores de la tarjeta y del Bluetooth y las sesiones de FTP siguen en la RAM interna, y las de WiFi y lwIP cuando pueden |
| Donde el Bluetooth no arranca (apagado, modo WiFi) | los 56 KB reservados para su controlador y la memoria estática de sus bibliotecas, BTstack y Bluepad32, vuelven al heap |
| El menú, que nunca arranca el WiFi | la memoria estática del código de WiFi (lwIP, el driver de WiFi, mDNS, WPA, el certificado ficticio de TLS, 15 KB) va al heap (`main/linker.lf`, `main/common/netmem.cpp`) |

RAM estática libre en el menú: unos 38 KB con Bluetooth, 25 KB sin él (`tools/check_sizes.py` lo
dice en cada compilación). El framebuffer de 64 colores ocupa 77 KB (320x240) en los modos VGA y
78 KB (324x240) en los modos CRT: `center_x` / `center_y` mueven el área de imagen de FabGL sobre
los 384x288 puntos de la señal (`patches/fabgl-viewport-position.patch`), no el dibujo dentro de un
buffer más grande.

HTTPS necesita unos 60 KB de RAM interna sin PSRAM (el buffer de entrada de TLS de 16 KB, el
intercambio de claves, una pila de 10 KB), junto al framebuffer. Para dejarlos libres, el modo WiFi
tiene buffers pequeños (4 buffers de envío estáticos, y sin PSRAM una cola de envío de 4, 6 buffers
de recepción dinámicos y sin A-MPDU) y los reserva solo mientras se usan, dibuja los gráficos
directamente desde la flash, mantiene los buffers de TLS toda la conexión (para que una descarga
larga no fragmente la memoria; toda la memoria de TLS es PSRAM donde la hay, y sin ella el buffer de
entrada de 17 KB se guarda de una pieza desde el arranque del modo WiFi), libera los certificados del servidor inmediatamente después de comprobarlos y solo
compila las funciones de TLS que necesita GitHub; la página web se guarda comprimida.

Medido en una ESPectrum+ en un modo CRT (RAM interna libre; `logMemory()` lo escribe en el log con
la pila libre de cada tarea, y `tools/build_nopsram.sh` compila el loader con el chip de PSRAM no
encontrado, para medir en una placa que la tiene):

| | Con PSRAM | Sin PSRAM |
|---|---|---|
| Modo WiFi, en espera | 103 KB | 51 KB, y 17 KB guardados para TLS |
| Mínimo al buscar versiones (HTTPS) | 78 a 84 KB | 6 a 13 KB |
| Menú, Bluetooth apagado | | 121 KB |
| Menú, Bluetooth encendido | | 47 KB (el controlador tiene 56 KB propios y ocupa 45 KB más al arrancar) |

## Tamaño de cada parte

La imagen de la 1.1.0, medida en el mapa de enlazado de una compilación (`build/emu-loader-esp32.map`; sin los logotipos
de los emuladores extra, 4 KB). `tools/check_sizes.py` comprueba cada compilación con `tools/size_budget.json`: la imagen
puede ocupar 1.710.000 bytes de los 1.900.544 de su partición.

| Parte | KB | % |
|---|---:|---:|
| **El loader en sí** (`main/`, tabla siguiente) | 507 | 32 |
| Bluetooth: el controlador de ESP-IDF, BTstack y Bluepad32 | 304 | 19 |
| WiFi: controlador, radio y WPA | 257 | 16 |
| El resto de ESP-IDF: FreeRTOS, controladores, NVS, flash, bibliotecas de C y C++ | 198 | 12 |
| HTTPS: mbedTLS, el cliente HTTP y 40 certificados raíz (15 KB) | 146 | 9 |
| TCP/IP, el nombre en la red (mDNS) y el servidor HTTP | 99 | 6 |
| FabGL: imagen, PS/2 y fuentes | 37 | 3 |
| Tarjeta SD: FAT y su controlador | 39 | 2 |
| **Imagen** | **1604** | |

| Parte del loader | KB | Ficheros de `main/` |
|---|---:|---|
| Menú y pantallas | 79 | `ui*`, `screen`, `menu`, `layout`, `info`, `textinput`, `themes`, `charset`, `logos`, `video`, `capture`, `stats` |
| Arrancar un emulador: flash, configuración, huecos, ROM personalizadas, zip | 61 | `swap*`, `flashsync`, `slots`, `slotstate`, `expand`, `store`, `customrom`, `binfile`, `nvsread`, `nvsedit`, miniz |
| Servidor web y su API | 58 | `net/web*`, `net/files`, `net/zipedit` |
| Textos en cinco idiomas | 55 | `i18n`, `net/net_i18n` |
| Página del modo WiFi, comprimida | 44 | `net/page.html` |
| Arranque, ajustes, tarjeta, registro, fallos | 43 | `main`, `config`, `sdcard`, `logger`, `board`, `fault`, `faultlog`, `netmem`, `bigstack`, `smallrt`, `smallc` |
| Catálogo de la tarjeta y huellas (12 KB son la lista de imágenes conocidas) | 41 | `catalog`, `emulators`, `versions`, `fingerprint`, `sha256` |
| Pantallas del modo WiFi, WiFi, código QR | 35 | `net/net_main`, `net/netui`, `net/wifi`, `net/qrcodegen` |
| Versiones de GitHub y de los instaladores web | 29 | `net/updates`, `net/update`, `net/github`, `net/releases`, `net/offers`, `net/manifest`, `net/resume`, `net/ratelimit` |
| Teclados, joysticks y mandos Bluetooth | 26 | `input`, `zxkeyboard`, `pad`, `hid`, `bt`, `btshare` |
| Servidor FTP | 15 | `net/ftp`, `net/ftpserver` |
| Copia del bootloader, comprimida (para las placas con huecos) | 15 | `bootloader_components/` |
| Salvapantallas | 6 | `demo` |

Desde la 1.2.0 los textos ocupan 38 KB donde ocuparían 64: el programa los lleva empaquetados, con las parejas de bytes más usadas
en los cinco idiomas escritas como un solo byte (las representan los bytes que ningún texto usa, y una pareja puede
contener otras). `tools/pack_texts.py` los genera a partir de las tablas de `i18n.cpp` y `net_i18n.cpp`, que siguen como
están escritas. Un texto se expande cuando una pantalla lo pide, en 640 bytes de RAM estática que se usan una y otra vez:
dura lo suficiente para dibujarlo o copiarlo, y no se guarda en memoria ninguna tabla con todos los textos.

Memoria estática de la misma compilación (`idf_size.py` de ESP-IDF): 52 KB de RAM estática (límite de 57.000 bytes) y
102 KB de IRAM (límite de 108.500 bytes; 128 KB en total, donde vive el controlador Bluetooth). Lo que queda libre en cada
modo está en [Memoria](#memoria).

## Tiempos y velocidades

Medidos en las placas del autor con compilaciones de prueba de la 1.1.0 en diciembre de 2026, a mano o en el registro;
dependen de la tarjeta, de la red y de lo que haya conectado, y no se han vuelto a medir en cada compilación. El registro
del loader (`/loader.log`, o la página del modo WiFi) tiene el tiempo de cada paso, para medir cualquier placa:
`video mode ready in`, `emulators found in`, `card read in`, `image verified in`, `swap took`, `fingerprint ... KB/s`,
`ms without a picture`.

| Qué | Tiempo o velocidad | Dónde |
|---|---|---|
| Del encendido al menú | unos 2,1 s (2,9 s cuando responde un dispositivo PS/2) | ESPectrum+ |
| Del encendido al menú, sin PSRAM | unos 2,6 s | ESPectrum, sin arrancar el Bluetooth |
| Un emulador ya flasheado, desde Enter hasta que arranca | de 2,5 a 5 s (CPCESP: 3,6 s) | ESPectrum+ |
| Subida a la tarjeta desde la página web | unos 210 KB/s | ESPectrum+ |
| Descarga de GitHub (HTTPS) | de 100 a 125 KB/s | ESPectrum+ |
| Búsqueda de un clúster libre para un fichero nuevo | 3 s con 1 GB usado en clústeres de 4 KB; se evita escribiendo sobre una copia antigua | una tarjeta |
| Pruebas de PC (`tests/run.sh`) | menos de 20 s | un PC |

## Servidor FTP
`main/net/ftp.cpp` contiene la conversación con el cliente, en C++ estándar con sockets, de modo que
`tests/test_ftp.py` la prueba en el PC con un cliente real; `main/net/ftpserver.cpp`, la tarea y la memoria de la
placa.

- **Cada conexión tiene una tarea** que solo existe mientras dura: 6 KB de pila y un buffer de 4 KB durante cada
  transferencia, además de los buffers de sus sockets. En espera, solo el socket que escucha.
- **Dos conexiones con PSRAM, una sin ella.** Programas como FileZilla ven las carpetas por una y transfieren por
  otras. Una nueva sin sitio espera hasta 8 segundos a que haya otra inactiva desde hace un segundo, que se cierra;
  si todas están en uso, se rechaza (421).
- **Un fichero que se está recibiendo** no se puede escribir, renombrar ni borrar desde la otra conexión, ni tampoco
  su carpeta: FAT no lo impide.
- **La tarjeta se bloquea por cada trozo** de 4 KB y no durante toda la transferencia: la página web y la pantalla
  siguen funcionando.
- **Las subidas** van a `<nombre>.upload`. Se compara el CRC32 de lo recibido con el fichero leído de vuelta, MB a MB
  para que el cliente no se canse de esperar al final. Se distingue el final de los datos de una transferencia
  cancelada, y solo entonces sustituye al anterior.
- **Los listados se envían a medida que se leen**, sea cual sea el número de ficheros, con el tamaño y la fecha que
  acompañan a cada entrada de la carpeta: pedirlos fichero a fichero recorre la carpeta entera cada vez.
- **Sin PSRAM**, el FTP y el TLS de GitHub se turnan (`ftpHold()`).
- **Comandos**: USER, PASS, QUIT, SYST, FEAT, OPTS, NOOP, ABOR, TYPE, MODE, STRU, ALLO, PWD, CWD, CDUP, PASV, EPSV,
  LIST, NLST, MLSD, MLST, SIZE, MDTM, MFMT, REST (descargas), RETR, STOR, DELE, RMD, MKD, RNFR, RNTO. Sin modo
  activo (PORT), añadir (APPE) ni TLS.
- Con `log=1` cada transferencia escribe en el log su tamaño, duración y velocidad, y cada cliente el mínimo de
  memoria interna mientras estuvo conectado.

## Órdenes por el puerto serie
Lo que un ordenador puede pedir por el puerto USB, con `serial_control=1`: [Órdenes por el puerto
serie](serial.md). `main/common/serialcmd.cpp` convierte los bytes en órdenes, en C++ sin más, probado en el PC;
`main/board/serialctl.cpp` las ejecuta.

- **Sin tarea y sin driver.** `waitKeyOf`, donde todas las pantallas del menú esperan una tecla, mira el puerto cada
  50 ms y ejecuta ahí la orden, en la tarea de la pantalla: una orden ve el menú entre dos teclas, nunca a mitad de
  algo. Los bytes se leen directamente de los 128 del puerto; el driver de ESP-IDF ocupa 10 KB.
- **Una tecla de una orden** sale de `waitKeyOf` como una del teclado, pulsada y luego soltada.
- **El ruido no hace nada**: una línea que no empieza por la marca se descarta desde su primer byte.
- **En la placa ESPectrum** el GPIO 3 es el pin del puerto y la primera columna del teclado de membrana. El pin
  sigue siendo del teclado y el puerto lo lee a su lado. Una tecla de esa columna le parece bytes al puerto, y los
  bytes parecen teclas suyas: la tarea del teclado lee el puerto tras cada barrido, y solo mientras lo que llega es
  el principio de una orden, y 100 ms después, la columna se queda como estaba.
- **Arrancar** deja la misma petición que `/api/boot` y reinicia: el menú flashea y arranca la versión.

## API web
Lo que la página le pide a la placa. Los errores responden con JSON, `{"error": "<código>"}`.

**La placa**

| Petición | Uso |
|---|---|
| `GET /api/info` | versión, placa, PSRAM, red (nombre y señal, o la red propia), emulador cargado, capturas, idioma, espacio libre, emuladores (`extra`: no es uno de los tres de serie); `zx`: la placa tiene teclado ZX Spectrum |
| `GET /api/settings`, `POST /api/settings?<clave>=<valor>...` | los ajustes que cambia la página; responde con todos (`crt`: la imagen está en un modo CRT; sin él, `csync` es 0 y no se puede cambiar; `keys`: lo que arranca cada tecla numérica, que se cambia con `key_1` a `key_9` y puede quedar vacío; `key_presets`: el preset de cada una, que se cambia con `preset_1` a `preset_9`; `folders`: adónde van los juegos enviados, los de ESPectrum, CPCESP, MSPX y las ROM del Spectrum, que se cambian con `folder_spectrum`, `folder_cpc`, `folder_msx` y `folder_roms`; `video_modes`: los modos de vídeo, clave y nombre; `video_own`: el modo propio de cada emulador que puede tenerlo, vacío como el menú, que se cambia con `video_espectrum`, `video_cpcesp` y `video_mspx`) |
| `GET /api/roms` | las ROMs personalizadas de ESPectrum: nombre y tamaño de la de cada hueco, el tamaño que admite y si se le añadió el BASIC 48 (`joined`) |
| `POST /api/roms?slot=<48k\|128k\|tk>&op=<upload\|choose\|delete>&path=<ruta>` | la ROM de un hueco: el cuerpo, con su nombre en `path` (y `crc`, como en una subida), un fichero de la tarjeta, o ninguna |
| `GET /api/presets?emu=<emulador>[&v=<versión>]`, `POST /api/presets?emu=<emulador>` | los [presets](emulator-settings.md#presets) de un emulador: `text`, su fichero entero; `max`, lo que puede ocupar; `space`, el espacio donde esa versión guarda sus ajustes. El POST lleva el fichero como tiene que quedar (vacío: ninguno) y responde 422 si algo en él no es un preset |
| `GET /api/nvs[?from=flash\|<id>[&prev=1]]` | la configuración de los emuladores: de dónde se puede leer (la partición NVS de la versión cargada y la copia guardada de cada versión), o los ajustes de una de ellas por espacio y clave (de los blobs, solo el tamaño y el principio de su SHA-256) |
| `GET /api/nvs?from=flash&raw=1` | la partición NVS entera de la versión cargada, para una copia |
| `POST /api/nvs?op=begin\|put&from=<id>\|apply[&check=1]` | restaurar una copia: `begin` olvida lo que dejó una restauración cortada; `put` guarda aparte el `nvs.bin` de una versión, o `loader.ini` con `from=ini`; `apply` pone en su sitio lo que nombra su cuerpo, una línea cada uno, solo si está todo (`check=1` solo lo mira). La copia que había de una versión queda como la anterior, y los ajustes de la versión cargada van también a la flash |
| `GET /api/log`, `POST /api/log` | `/loader.old.log` y `/loader.log`; POST los borra |
| `GET /api/fault`, `POST /api/fault?op=clear` | el último fallo del loader (`/.loader/fault.txt`: versión, los 8 primeros bytes del SHA-256 de su ELF, menú o modo WiFi, motivo del reinicio, las direcciones, cuántos desde que se borró), o `null`; POST lo borra |
| `GET /api/known`, `POST /api/known[?op=builtin]` | la lista de imágenes conocidas en uso (revisión, líneas, si es la de la tarjeta); POST con un `firmware.db` como cuerpo la usa si es buena y más nueva, `op=builtin` vuelve a la lista del loader |
| `GET /api/shots[?name=<fichero>]`, `POST /api/shots?name=<fichero>` | capturas: la lista, una de ellas (BMP); POST la borra |
| `POST /api/system?mtime=<segundos>` | el cuerpo es `loader-<versión>.bin`; la placa se reinicia para instalarlo |

**Imágenes de los emuladores** (rutas relativas a `/.loader/firmwares`)

| Petición | Uso |
|---|---|
| `GET /api/list?emu=<emulador>` | los ficheros de un emulador y las entradas de cada zip, con lo que sabe el menú de cada imagen: `id` (como en `default` y `key_1`...), `v` versión, `stage`, `check`, `origin`, `upg`, `loaded`, `flashed`, `psram`, `hidden` (fuera del menú), `fit` (en esta placa: -1 sin comprobar, 0 sin problemas, 1 particiones antiguas, 2 necesita PSRAM, 3 no lee el teclado de la placa) |
| `GET /api/db` | la lista de huellas, `[sha256, emulador, versión, oficial, origen, stage]`, para que la página reconozca un fichero antes de enviarlo |
| `POST /api/upload?path=<ruta>&mtime=<segundos>&crc=<crc32>[&replace=1]` | el cuerpo es el fichero; se comprueba y se apunta su huella |
| `GET /api/download?path=<ruta>[&entry=<nombre>]` | el fichero, o una entrada de un zip |
| `POST /api/rename?path=<ruta>[&entry=<nombre>]` | renombrar o mover un fichero, o renombrar una entrada de un zip; la ruta nueva va en el cuerpo |
| `POST /api/delete?path=<ruta>[&entry=<nombre>]` | borrar un fichero, o una entrada de un zip |
| `POST /api/hide?id=<versión>&hide=<1\|0>` | dejar una versión fuera del menú de la placa, o volver a ponerla |
| `POST /api/boot?path=<ruta>[&entry=<nombre>]&then=boot\|flash[&slot=<n>]` | flashear una versión en el siguiente arranque del menú, y luego arrancarla (`boot`) o volver al modo WiFi (`flash`); responde con su `id` y su `version`. `id=<id>` en lugar de `path` para indicar la versión por su id; `preset`, el nombre de uno de sus [presets](emulator-settings.md#presets) para arrancarla con él; `slot`, el hueco de la flash |
| `GET /api/slots` | los huecos de la flash, `{n, name, size, use, id}`: `name` es el nombre que se muestra (6a es el 8); `use` es 0 libre, 1 sustituida, 2 grabada, 3 cargada, 4 el loader, 5 la reserva. Vacío en una placa sin huecos |
| `POST /api/slots?op=free&slot=<n>` | vacía un hueco; responde con la lista |

Un `POST` que un navegador envía desde una página de otro sitio (su `Origin` no es la dirección de la placa) se
rechaza con 403 y `origin`. Los programas que no envían `Origin` no se ven afectados.

También se rechaza cualquier petición, `GET` incluido, que llame a la placa (`Host`) como a una web: solo se responde a
una dirección, a un nombre sin puntos o a uno acabado en `.local`, `.lan`, `.home`, `.home.arpa`, `.internal`,
`.intranet`, `.private`, `.localdomain` o `.fritz.box`. Así se frena una página que haga que su propio nombre lleve a la
placa (DNS rebinding).

**Toda la tarjeta** (rutas desde su raíz; no se cambia nada dentro de `/.loader`: `readonly`)

| Petición | Uso |
|---|---|
| `GET /api/sd?op=list&dir=<carpeta>` | lo que tiene una carpeta (`name`, `dir`, `size`, `time`), en el orden de la tarjeta: la página lo ordena |
| `GET /api/sd?op=get&path=<ruta>` | un fichero |
| `POST /api/sd?op=upload&path=<ruta>&mtime=<segundos>&crc=<crc32>[&replace=1]` | el cuerpo es el fichero, de cualquier tipo |
| `POST /api/sd?op=mkdir\|delete\|rename&path=<ruta>` | una carpeta nueva; borrar un fichero o una carpeta con todo lo que tiene; renombrar o mover (la ruta nueva va en el cuerpo) |

**GitHub**

| Petición | Uso |
|---|---|
| `POST /api/github/scan[?start=1]` | busca versiones y responde con el resultado (`start`: al momento, sin esperarlo) |
| `GET /api/github/scan` | el último resultado, sin buscar, con sus pasos mientras busca |
| `POST /api/github/get?id=<n>[&tag=<tag>][&asset=<nombre>]` | descarga la versión `n` de la última búsqueda, si sigue siendo esa: guarda una imagen de emulador, o un loader nuevo que se instala tras un reinicio |
