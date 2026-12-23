# Tarjeta SD

[README](../../README.es.md) · [Instalación](installation.md) · **Tarjeta SD** · [Menú](menu.md) · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/sd-card.md)

La tarjeta guarda las imágenes de los emuladores, la configuración guardada de cada una y los juegos.
Debe estar en formato FAT32 (se puede usar una microSD con un adaptador). Sin tarjeta, el loader espera
y arranca en cuanto se inserta una.

<img src="../images/sd.png" width="480" alt="Insertar la tarjeta SD">

## Contenido de la tarjeta
Basta con una tarjeta vacía en FAT32: en el primer arranque el loader crea `loader.ini` y las carpetas.
Después, las imágenes de los emuladores se copian en su carpeta o se descargan en el [modo
WiFi](wifi.md).

    /
    |-- loader.ini                  ajustes del loader, se crea en el primer arranque
    |-- (juegos y programas, en cualquier carpeta)
    `-- .loader/
        |-- firmwares/
        |   |-- espectrum/          imágenes de ESPectrum
        |   |-- cpcesp/             imágenes de CPCESP
        |   `-- mspx/               imágenes de MSPX
        `-- logos/                  opcional: logos del menú, <carpeta>.img (modo WiFi o tools/make_logo.py)

Todo se puede hacer también sin extraer la tarjeta, desde la [página web](wifi.md) de la placa.

## Imágenes de los emuladores
Se copian en la carpeta de su emulador, tal como se descargan. Se pueden organizar en subcarpetas, por
ejemplo `Releases/` y `Prereleases/`, de hasta tres niveles.

Cualquier otra carpeta creada dentro de `firmwares` aparece en el menú como un emulador más: ver
[Emuladores extra](loader-ini.md#emuladores-extra).

| Fichero | Qué es |
|---|---|
| `.bin` | la imagen de un emulador, tal como la publica su autor |
| `.zip` | una o varias imágenes comprimidas. Cada `.bin` o `.upg` que contiene aparece como una versión. No es necesario descomprimirlo |
| `.upg` | un fichero de actualización de ESPectrum. Contiene el mismo programa que el `.bin` de esa versión y se instala igual, con independencia de la versión anterior. CPCESP y MSPX no los publican |

**Nombres largos y otras letras.** Un nombre puede ocupar hasta 248 bytes: una letra sin acento ocupa uno, una
acentuada dos y una japonesa tres. La pantalla muestra las letras de Europa occidental; otros signos aparecen
como el más parecido (`–` como `-`, `ł` como `l`) y otros alfabetos como `?`. Los ficheros funcionan igual.

**Nombres.** El loader lee la versión en el nombre del fichero: `<emulador><separador><versión>`. El
separador puede ser `-`, `_`, `.` o un espacio, sin distinguir mayúsculas de minúsculas. Los nombres
oficiales son válidos sin cambios:

    ESPectrum.1.5.rc2.1.bin    CPCESP 0.84.1 alpha.bin    CPCESP-1.0.bin    MSPX.0.27.683.alpha.bin

En los ficheros de actualización se usa la versión final del nombre o, si no incluye ninguna, la de la
carpeta:

| Nombre | Versión mostrada |
|---|---|
| `firmware-1.4pr2-1.4pr3.upg` | 1.4pr3, con *(upg)* |
| `ESPectrum.1.4.15.upg` | 1.4.15 |
| `Patreon/1.5.pr3/firmware.upg` | 1.5.pr3, por su carpeta |

Si el loader conoce el fichero por su [huella](menu.md#huellas-y-origen), muestra su versión real,
aunque el nombre indique otra. Si no conoce un fichero de actualización, solicita confirmación antes de
flashearlo. Para identificar cada fichero en un ordenador: `tools/check_firmware.py <ficheros>`.

**Orden.** Las versiones se ordenan de la más reciente a la más antigua, por la fecha en que se publicaron. Si el
loader no conoce la fecha de una, la coloca por su número. Con el mismo número, el orden es: release,
release candidate (`rc`), prerelease (`pr`, `pre`), beta y alpha.

- `1.0rc2.pr3` es una prerelease de la 1.0rc2, anterior a ella.
- `1.0rc2.pr3.1` es una corrección de `1.0rc2.pr3`.

**Selección.** El menú selecciona la última versión arrancada de cada emulador. Si aún no se ha arrancado
ninguna, la release más reciente que funcione en la placa.

## Qué puede arrancar
Cuando una versión no puede arrancar, o funciona con limitaciones, el menú lo indica junto a su nombre:

| Aviso | Significado |
|---|---|
| `particiones antiguas` (rojo) | no se flashea. Es ESPectrum 1.0 rc1 o anterior, que guarda sus ficheros en una partición de la flash que el loader no tiene ([detalles](technical.md#tablas-de-particiones-de-las-imágenes-oficiales)). 1.0 rc2, rc3 y 1.0 sí arrancan |
| `necesita PSRAM` (rojo) | no se flashea: la placa no tiene PSRAM y esa versión la necesita. Todas las de CPCESP la necesitan |
| `no compatible` (rojo) | no se puede usar: es una imagen dentro de un zip que el loader no puede leer (cifrado, ZIP64, o con una compresión que no es deflate) |
| `sin teclado ZX` (ámbar) | arranca, pero no lee el teclado de la ESPectrum+: se necesita uno PS/2 |

**Tamaño.** El programa de un emulador puede ocupar como máximo **1920 KB**. Si es mayor, el loader
muestra *Firmware demasiado grande* con los dos tamaños y no lo flashea. El fichero sí puede ser mayor,
porque las imágenes oficiales incluyen también un bootloader que no se flashea: el de ESPectrum 1.5.pr4
ocupa 2042 KB, y su programa 1786 KB.

## Juegos y programas
Se pueden guardar en cualquier carpeta de la tarjeta; cada emulador tiene su propio explorador de
ficheros. Formatos que lee cada uno:

| Emulador | Snapshots | Cintas | Discos | Otros |
|---|---|---|---|---|
| ESPectrum 1.4 | `.sna` `.z80` `.sp`, `.p` (ZX81) | `.tap` `.tzx` | `.trd` `.scl` | `.rom`, `.esp` (su propio estado) |
| ESPectrum 1.5 | lo mismo | lo mismo | también `.dsk` | también `.zip`, discos duros `.hdf` `.img`, música `.pt3` `.psg` `.vgm` `.vgz` y trucos `.pok` |
| CPCESP hasta la 0.90 | `.sna` | | `.dsk` | |
| CPCESP 1.0 | `.sna` | `.cdt` `.tzx` `.csw` | `.dsk` | `.zip` |
| MSPX | | | | cartuchos `.rom` (MegaROM, SCC); su BIOS de MSX en `/.mspx/rom/` ([qué fichero](emulator-settings.md#notas-por-emulador)) |

En ESPectrum 1.5:

- Los discos duros son para DivIDE y DivMMC, con sus ROM en `/.espectrum/rom`.
- La música se escucha en su propio reproductor, que también graba `.vgm`.
- En sus versiones de prueba, `.dsk` y `.zip` funcionan desde la 1.5.rc4, los discos duros desde la rc5,
  y la música y los trucos desde la rc6.

El [explorador](wifi.md#tarjeta-sd) de la página web muestra, junto a cada fichero, qué emuladores
lo leen.

## Qué escribe el loader
El loader escribe estos ficheros dentro de `/.loader`. No deben editarse. Si se borran, solo se pierde lo
que indica la tabla:

| Ruta | Contenido |
|---|---|
| `settings/<emulador>/<versión>/` | la [configuración guardada](emulator-settings.md) de cada versión |
| `roms/espectrum/<48k, 128k o tk>/` | las [ROMs personalizadas](emulator-settings.md#roms-personalizadas) elegidas para ESPectrum, una en cada carpeta; `roms/folder`, la última carpeta de la que se eligió una |
| `cache/` | los datos obtenidos de cada imagen (huella, requisitos); se genera de nuevo si falta |
| `screenshots/` | las capturas hechas con Impr Pant (`screen-0001.bmp`...) |
| `update.bin` | un loader nuevo pendiente de instalar |
| `update.tries` | número de intentos de instalación: se cancela tras dos |
| `update.restore` | el emulador cargado cuando empezó la actualización, que se vuelve a grabar al finalizar |
| `/loader.log` | mensajes, con *Fichero de log* activado (`/loader.old.log`: los anteriores) |
