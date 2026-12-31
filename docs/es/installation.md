# Instalación

[README](../../README.es.md) · **Instalación** · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/installation.md)

Se necesitan la placa, un cable USB y una tarjeta SD en FAT32.

> **Extraer la tarjeta microSD de la placa antes de conectarla al ordenador**, con cualquiera de los
> métodos. Con la tarjeta insertada, la copia, la instalación o la restauración pueden fallar, o terminar
> sin errores sin haber escrito nada. Se vuelve a insertar una vez instalado el loader.
>
> El motivo: en la TTGO VGA32 y placas similares, la tarjeta pone a nivel alto el GPIO 12, que decide la
> tensión de la flash al arrancar, y la flash puede recibir 1,8 V en lugar de 3,3 V.

## Instalador web
Es el método más sencillo: el **[instalador web](https://bmo00.github.io/emu-loader-esp32/install/)** funciona
con Chrome, Edge u Opera en un ordenador (Firefox, Safari y los navegadores móviles no admiten Web Serial).

<img src="../images/installer.png" width="640" alt="Instalador web">

1. **Versión**: por defecto, la última publicada; se puede elegir entre las tres últimas.
2. **Conexión**: marcar *La tarjeta microSD está fuera de la placa*, pulsar **Conectar** y seleccionar el
   puerto de la placa.
   - Si no aparece, falta el driver de su chip USB:
     [CH340](https://www.wch-ic.com/downloads/CH341SER_ZIP.html) (TTGO VGA32 y la mayoría) o
     [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers).
   - Si la placa deja de responder, o el cable es largo o de baja calidad, reducir la **velocidad del puerto**
     de 460800 a 230400 o 115200.
3. **Hacer copia** (recomendado): descarga la flash completa como fichero, en aproximadamente 2 minutos.
4. **Instalar**: borra la flash y escribe el loader, en aproximadamente un minuto; la placa se reinicia
   automáticamente.
5. Preparar la tarjeta (paso 3 de [Con esptool](#con-esptool)) y encender la placa.

**Restaurar una copia...** escribe en la placa una copia realizada previamente y recupera su contenido
anterior.

## Con esptool
[esptool](https://github.com/espressif/esptool) en un ordenador, y los ficheros de las
[releases](https://github.com/bmo00/emu-loader-esp32/releases); `<versión>` es el número de la
release.

1. **Hacer una copia de la placa**, para poder recuperar su contenido:

       esptool.py --chip esp32 read_flash 0 0x400000 backup.bin

   En una placa con 16 MB y [huecos de la flash](menu.md#huecos-de-la-flash), `0x1000000` en lugar de `0x400000`.

2. **Flashear el loader**. Este paso borra toda la flash:

       esptool.py --chip esp32 erase_flash
       esptool.py --chip esp32 --baud 460800 write_flash 0x0 loader-full-<versión>.bin

3. **Insertar una tarjeta SD**, aunque esté vacía: el loader crea `loader.ini` y sus carpetas. Las
   imágenes de los emuladores se copian en sus carpetas o se descargan en el modo WiFi (ver
   [Tarjeta SD](sd-card.md)).
4. **Encender la placa** con la tarjeta insertada. La primera vez muestra los modos de vídeo uno tras
   otro: pulsar Enter cuando la imagen se vea correctamente (ver [Modos de vídeo](menu.md#modos-de-vídeo)).
   Después pregunta el idioma ([Primer arranque](menu.md#primer-arranque)).

Para recuperar el contenido original de la placa: `esptool.py --chip esp32 write_flash 0x0 backup.bin`, o
**Restaurar una copia...** en el instalador web.

## Actualizar
La versión en uso está en el pie del menú, a la derecha.

| Cómo | |
|---|---|
| Sin cable | desde la página web de la placa o desde GitHub: ver [Actualizar el loader](wifi.md#actualizar-el-loader). La configuración guardada y la tarjeta no cambian |
| Por USB | el [instalador web](https://bmo00.github.io/emu-loader-esp32/install/) (borra toda la flash, también los emparejamientos Bluetooth; la tarjeta debe extraerse antes de la placa), o `esptool.py --chip esp32 --baud 460800 write_flash 0x220000 loader-<versión>.bin` |

En una placa con [huecos de la flash](menu.md#huecos-de-la-flash), por USB solo deben usarse el instalador web o
`loader-full-<versión>.bin`: el loader ya no está siempre en `0x220000`. La placa vuelve a tener un solo emulador, y el
loader ofrece de nuevo los huecos.

## Ficheros de una release
| Fichero | Dirección | Uso |
|---|---|---|
| `loader-full-<versión>.bin` | `0x0` | primera instalación, después de `erase_flash` |
| `loader-<versión>.bin` | `0x220000` | actualizaciones, por WiFi o por USB |
| `bootloader.bin` | `0x1000` | solo cuando una release indique que cambia el bootloader |
| `loader.ini.example` | | el fichero de ajustes del loader con todas las opciones explicadas (en inglés) |

Distribución de la flash: [Mapa de la flash](technical.md#mapa-de-la-flash).
