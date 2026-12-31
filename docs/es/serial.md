# Órdenes por el puerto serie

[README](../../README.es.md) · [Ajustes](loader-ini.md) · [Cómo funciona el loader](technical.md) · [Compilar](building.md) · [English](../en/serial.md)

El loader manejado desde un ordenador por el puerto USB de la placa, sin nadie delante: para pruebas automáticas
y para ver qué está haciendo. Un programa lista las versiones de la tarjeta, arranca una, pulsa teclas del menú, hace
una captura de pantalla y lee el log, los ajustes y cualquier fichero.

- [Activarlo](#activarlo)
- [Una orden y su respuesta](#una-orden-y-su-respuesta)
- [Órdenes](#órdenes)
- [Errores](#errores)
- [Desde la línea de órdenes](#desde-la-línea-de-órdenes)
- [Límites](#límites)

## Activarlo
Está apagado salvo que `loader.ini` tenga `serial_control=1`. También se cambia en la página web (Placa, Ajustes), y
vale desde el siguiente arranque. El puerto es el del log: 115200 baudios, 8 bits, sin paridad, un bit de parada.

Conviene dejarlo apagado en una placa que no se use así. En la placa **ESPectrum** el pin por el que escucha el
puerto es también una columna del teclado ZX Spectrum (Caps Shift, A, Q, 1, 0, P, Enter y Space): con el ajuste
activado, esa columna espera un momento mientras llega una orden. La ESPectrum+ y las demás placas no comparten el
pin.

## Una orden y su respuesta
Una orden es una línea de texto que empieza por `@emu` y un espacio, y termina con un fin de línea (`\n`, `\r` o
los dos):

    @emu <orden> [argumentos]

La respuesta son ninguna, una o muchas líneas de datos, y una última línea que dice cómo terminó:

    @emu: <una línea de lo que se pidió>
    @emu ok

o, cuando no se pudo hacer:

    @emu error <código>

Todas las líneas de una respuesta empiezan por `@emu`, y así un programa las distingue de las del log, que salen por
el mismo puerto. Lo que la placa recibe y no es una orden no hace nada: una línea que no empieza por `@emu `, tiene
más de 120 caracteres o lleva bytes de control se descarta entera. Conviene que el programa envíe una línea vacía
antes de cada orden, y que espere el final de una respuesta antes de la siguiente.

    @emu info
    @emu: version=1.2.0
    @emu: loaded=espectrum/ESPectrum.1.5
    @emu: uptime_ms=18230
    @emu: heap_free=96312
    @emu: heap_block=65536
    @emu: heap_least=90104
    @emu: psram_free=4169728
    @emu: board=ESPectrum+
    @emu: psram_kb=4096
    @emu: video=vga384_60
    @emu: language=es
    @emu ok

## Órdenes
El nombre de una orden puede ir en mayúsculas o en minúsculas.

| Orden | Qué hace | Líneas de la respuesta |
|---|---|---|
| `help` | las órdenes que hay | una, con todas |
| `info` | la placa y el loader ahora | `clave=valor`: `version` del loader, `loaded` (el id de la versión que está en la flash, vacío si no hay), `uptime_ms`, `heap_free`, `heap_block` y `heap_least` (bytes de RAM interna libres, su bloque mayor y su mínimo desde el arranque), `psram_free`, `board`, `psram_kb`, `video` y `language` (como en `loader.ini`) |
| `list` | las versiones de la tarjeta | una por cada una: su id, su versión, `loaded` o `-`, `hidden` o `-`, separados por tabuladores |
| `boot <id> [preset]` | flashea esa versión, si no es la cargada, y la arranca, como Enter en el menú; con el nombre de un [preset](emulator-settings.md#presets), con sus ajustes. La placa se reinicia justo después de la respuesta, y el loader no vuelve a estar hasta que el emulador reinicie hacia él | ninguna |
| `key <nombre>` | pulsa y suelta una tecla en la pantalla que está esperando: una letra o un dígito tal cual (`w`, `W`, `3`), o `up`, `down`, `left`, `right`, `enter`, `esc`, `space`, `tab`, `del`, `backspace`, `home`, `end`, `pageup`, `pagedown`, `print`, `f1` a `f12` | ninguna |
| `shot` | una captura de pantalla en `/.loader/screenshots/`, como Impr Pant; `ls .loader/screenshots` la muestra un momento después | ninguna |
| `log [bytes]` | el final de `/loader.log`, desde el principio de una línea: los últimos 8192 bytes, o los que se digan. Necesita `log=1` | las líneas del log |
| `settings` | `loader.ini` tal como está en la tarjeta, sin las líneas de las contraseñas | sus líneas |
| `nvs` | la configuración del emulador que está en la flash | una por ajuste: espacio de nombres, clave, tipo y valor, separados por tabuladores |
| `ls [carpeta]` | una carpeta de la tarjeta; sin ella, la raíz | una por entrada: su nombre y su tamaño en bytes, o `dir`, separados por un tabulador |
| `get <fichero>` | un fichero de la tarjeta. No `loader.ini`: `settings` lo da sin contraseñas | `size=<bytes>`, y luego el fichero en base64, 57 bytes por línea |
| `restart` | reinicia la placa hacia el menú | ninguna |

El id de una versión es el que da `list`, como `espectrum/ESPectrum.1.5`. Las rutas son relativas a la raíz de la
tarjeta, con `/` entre carpetas y sin `..`. El nombre de un preset y una ruta pueden llevar espacios: llegan hasta el
final de la línea.

## Errores

| Código | Significado |
|---|---|
| `command` | no existe esa orden |
| `arguments` | falta alguno |
| `key` | no hay ninguna tecla con ese nombre |
| `missing` | esa versión, fichero o carpeta no está (en `log`: no hay fichero de log) |
| `preset` | eso no puede ser el nombre de un preset |
| `path` | una ruta que no se permite |
| `write` | no se pudo escribir en la tarjeta |
| `read` | no se pudo leer el fichero o la configuración del emulador |
| `memory` | no hay memoria suficiente ahora |
| `menu` | la pantalla que está no puede responder a eso |

Un preset que no está en la tarjeta no es un error de `boot`: el menú lo dice en pantalla y en el log, y la versión
arranca con los ajustes que tenía.

## Desde la línea de órdenes
`tools/board_test.py serial` envía una orden y escribe su respuesta sin las marcas. Termina con 0 tras `ok`, con 1
tras un error (el código va a la salida de errores) y con 2 si la placa no responde. Necesita pyserial (véase
[Compilar](building.md)).

    tools/board_test.py serial --port /dev/ttyUSB0 info
    tools/board_test.py serial --port /dev/ttyUSB0 list
    tools/board_test.py serial --port /dev/ttyUSB0 key down
    tools/board_test.py serial --port /dev/ttyUSB0 boot espectrum/ESPectrum.1.5 128K
    tools/board_test.py serial --port /dev/ttyUSB0 get loader.log --out placa.log
    tools/board_test.py serial --port COM5 get .loader/screenshots/screen-0001.bmp

`get` escribe el fichero, aquí con su nombre o donde diga `--out`, y comprueba su tamaño. `--timeout` son los
segundos que espera sin que llegue nada de la placa (10). `tools/board_test.py monitor` muestra el log del mismo
puerto.

Abrir el puerto reinicia muchas placas (su chip USB lo hace con las líneas DTR y RTS): la herramienta lo abre con
las dos sueltas. Con otro programa, hay que desactivarlo en él.

## Límites
- Las órdenes se atienden **mientras una pantalla del menú espera una tecla**: la lista, las opciones, la ayuda,
  una pregunta. Mientras el loader flashea, descarga o busca, una orden espera a que termine.
- **No en el modo WiFi** ni en los emuladores: ahí la página web y su API hacen lo mismo y más
  ([API web](technical.md#api-web)). `key w` entra en el modo WiFi; desde entonces el puerto solo trae el log.
- Un aviso que se quita solo a los pocos segundos no lo retiene una orden: `shot` justo después de la tecla que lo
  provoca lo recoge.
- El puerto envía unos 11 KB por segundo, y `get` en base64 un tercio menos: una captura tarda unos 15 segundos.
