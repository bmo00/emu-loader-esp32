# Emu Loader ESP32

<p align="center"><img src="docs/images/logo.png" width="640" alt="Emu Loader ESP32"></p>

[English](README.md) · **Español** · [Página de inicio](https://bmo00.github.io/emu-loader-esp32/?lang=es)

Menú de arranque para placas ESP32 con VGA y ranura de tarjeta SD (Lilygo TTGO VGA32, ESPectrum,
ESPectrum+, Olimex ESP32-SBC-FabGL, RobGo-RG+; ver [Placas](docs/es/boards.md)) que
ejecuta los emuladores ESPectrum (ZX Spectrum), CPCESP (Amstrad CPC) y MSPX (MSX).

> **Proyecto independiente.** Emu Loader ESP32 no es un producto oficial: el autor de ESPectrum,
> CPCESP y MSPX no lo hace ni le da soporte. Los problemas con el loader, por favor, en las
> [issues de este repositorio](https://github.com/bmo00/emu-loader-esp32/issues), no a los
> emuladores.

Guardas las imágenes de los emuladores en la tarjeta SD y eliges una en el menú. El loader la flashea en la
placa, le devuelve la configuración que tenía la última vez y la arranca. Con el botón de reset, o al
encender la placa, vuelves al menú.

- **Sin sacar la tarjeta:** envía imágenes nuevas por WiFi desde un navegador, o descárgalas de GitHub.
- **Se maneja con** teclado (PS/2, el del ZX Spectrum o Bluetooth), joysticks DB9 y mandos Bluetooth.

<img src="docs/images/menu-cards.png" width="480" alt="Menú principal">

El menú tiene cuatro vistas y seis temas: ver [Apariencia](docs/es/menu.md#apariencia).

## Empezar
1. **Instala el loader** con el [instalador web](https://bmo00.github.io/emu-loader-esp32/install/) (Chrome,
   Edge u Opera en un ordenador, con un cable USB), después de hacer una copia de la placa; o con
   esptool: ver [Instalación](docs/es/installation.md).
2. **Pon una tarjeta SD** (FAT32), aunque esté vacía: el loader crea `loader.ini` y sus carpetas. Copia
   las imágenes de los emuladores en `/.loader/firmwares/espectrum`, `cpcesp` o `mspx`, o descárgalas por
   WiFi (W).
3. **Enciende la placa.** Prueba los modos de vídeo uno a uno: pulsa Enter cuando veas bien la
   imagen. Luego elige el idioma por su bandera, y un emulador, y pulsa Enter.

## Características
Todo lo que hace el loader, por temas. Cada título lleva a la página con los detalles.

### [Menú](docs/es/menu.md)
- Cuatro vistas (tarjetas, minimalista, lista, carrusel) y seis temas (Grafito, Noche, Grises, Spectrum, Amstrad,
  MSX).
- Cinco idiomas: español, inglés, portugués, italiano y francés, que se eligen por su bandera en el primer
  arranque.
- Una tarjeta por emulador, con su logo, cuántas versiones hay y los ordenadores que emula.
- Teclas numéricas: del 1 al 9 arrancan al momento el emulador de esa tarjeta.
- Autoarranque del emulador cargado, o de una versión fija, tras los segundos que elijas.
- Recuerda la última versión arrancada de cada emulador.
- Filtro por tipo: release, release candidate, prerelease, beta o alpha.
- Ayuda en la propia placa: teclas, botones de cada tipo de mando y qué significa cada marca.
- Cada pantalla nombra las teclas o los botones de lo último que has usado.
- Opciones por secciones, cada una con su explicación, y salvapantallas.

### [Emuladores y versiones](docs/es/sd-card.md#imágenes-de-los-emuladores)
- ESPectrum, CPCESP y MSPX, con tantas versiones de cada uno como quepan en la tarjeta.
- Hasta 16 emuladores más con una [línea en `loader.ini`](docs/es/extra-emulators.md): nombre, sistema, modelos,
  repositorio y logo. Hay nueve listos para copiar, como ESPeccy, C64, Apple II o PC/XT.
- Imágenes `.bin`, ficheros de actualización `.upg` y `.zip` con una o varias imágenes, sin descomprimirlos.
- Subcarpetas de hasta tres niveles, y las versiones en el orden en que se publicaron.
- Solo se escriben los sectores de la flash que cambian, y se comprueba el resultado. La versión que ya está
  en la placa arranca sin flashear.
- Si un emulador cambió su propio programa (con una ROM propia, por ejemplo), conserva ese cambio.

### [Reconocimiento de imágenes](docs/es/menu.md#huellas-y-origen)
- Cada imagen se conoce por su contenido (SHA-256), se llame como se llame, con una lista de más de 150.
- Muestra la versión real, su fecha, su tipo, dónde se publica (GitHub, Patreon, web) y si es el fichero
  oficial.
- Averigua qué necesita cada imagen: PSRAM, el teclado del ESPectrum+, Bluetooth, particiones antiguas.
- Lo que no puede arrancar en tu placa se marca y no se flashea.
- La lista de imágenes conocidas se actualiza sola por WiFi.

### [Configuración de los emuladores](docs/es/emulator-settings.md)
- Cada versión conserva su propia configuración: se guarda en la tarjeta al cambiar y se recupera al volver.
- Las copias se comprueban, y se guarda la anterior por si una se daña.
- Una versión nueva puede empezar con la configuración de la anterior.
- La configuración de una versión se borra con una tecla.

Lo que el loader puede dejar puesto en ESPectrum, CPCESP y MSPX antes de arrancarlos, en las versiones que
tienen cada opción:

- el modo de vídeo del menú, y la sincronización compuesta para SCART;
- la placa y su PSRAM, para que no tengan que preguntar;
- el adaptador DB9 o el ratón PS/2 que ha encontrado;
- los dispositivos Bluetooth, ya asignados (ESPectrum 1.5 y MSPX 0.1);
- sin mensaje de inicio;
- el botón de reset apagado, para placas que se reinician una y otra vez.

### [Placas](docs/es/boards.md)
- Reconoce por sí solo la Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL y RobGo-RG+.
- Un solo programa para placas con y sin PSRAM.
- Corrige el voltaje de la flash y la PSRAM cuando la tarjeta hace que la placa arranque a 1,8 V, lo que la
  dejaba sin PSRAM.
- Las salidas de audio se mantienen en silencio en el menú.

### [Vídeo](docs/es/menu.md#modos-de-vídeo)
- Diez modos: VGA a 60 y 50 Hz, y CRT a 15 kHz para televisores.
- Búsqueda automática en el primer arranque: pulsa Enter cuando veas bien la imagen.
- Un modo elegido en el menú vuelve atrás solo si no lo confirmas.
- Teclas al encender para elegir el modo a ciegas, y las teclas de arranque de cada emulador, en el menú.
- Posición de la imagen y sincronización compuesta para CRT.

### [Teclados, joysticks y ratones](docs/es/controllers.md)
- Teclado PS/2 y el del ZX Spectrum de las placas ESPectrum, los dos a la vez.
- Joysticks DB9 con un adaptador (ESPjoy, PowaJoy): Atari y Mega Drive de 3 o 6 botones, dos a la vez.
- Ratón PS/2, que se deja activado en el emulador.
- Teclados y ratones se pueden conectar y quitar con la placa encendida. Una marca muestra cada dispositivo
  encontrado.
- Todo el menú se maneja solo con un joystick o un mando, y hay un teclado en pantalla para la contraseña
  del WiFi.

### [Bluetooth](docs/es/controllers.md#bluetooth)
- Mandos de Xbox, DualShock, DualSense, Switch, Wii, Wii U, 8BitDo y otros, clásicos y BLE, más un teclado.
- Hasta 4 dispositivos emparejados, con su estado y su batería. El mando vibra y muestra su número.
- El mando 1 es siempre el mismo, enciendas el que enciendas primero.
- Se emparejan una vez para el loader y los emuladores que tienen Bluetooth, en los dos sentidos (placas con
  PSRAM).
- Se pueden emparejar ratones para ESPectrum 1.5.
- En el menú funciona también sin PSRAM.

### [WiFi](docs/es/wifi.md)
- Se conecta a tu red, también a las ocultas, o crea la suya donde no hay ninguna.
- Página web para el móvil y el ordenador en `http://esp32loader.local`, con un código QR para abrirla.
- **Imágenes:** subir (también arrastrándolas), descargar, renombrar, mover y borrar, también dentro de un zip.
- Las imágenes se reconocen antes de enviarlas y se comprueban en la tarjeta al llegar.
- **Arrancar desde la página:** iniciar una versión, o flashearla y seguir en el modo WiFi.
- **Logos:** cualquier imagen como logo de un emulador; la página la convierte.
- **Ajustes:** los del loader, por secciones.

### [Descargas en línea](docs/es/wifi.md#novedades)
- Busca versiones nuevas de los emuladores y del loader en GitHub y en los instaladores web oficiales.
- Se descargan directamente a la tarjeta, desde la página o desde la placa, una a una o todas las nuevas.
- Las descargas de GitHub se comprueban con su SHA-256.
- Cada versión dice si es nueva, si está en la tarjeta o instalada, y si sirve para tu placa.
- Versiones de prueba, solo si las pides.
- Con la tarjeta vacía, ofrece los últimos ESPectrum y CPCESP.

### [Tarjeta SD](docs/es/sd-card.md)
- Basta una tarjeta FAT32 vacía: el loader crea sus carpetas y `loader.ini`.
- [Explorador de toda la tarjeta](docs/es/wifi.md#tarjeta-sd) en la página web: subir, descargar, carpeta nueva,
  renombrar, mover y borrar.
- Junto a cada juego o programa, los emuladores que lo leen.
- Todos los ajustes están en [`loader.ini`](docs/es/loader-ini.md), un fichero de texto con comentarios que se
  puede editar en un ordenador.
- Se puede cambiar la velocidad de la tarjeta.

### [Explorador NVS](docs/es/wifi.md#explorador-nvs)
- Muestra la configuración que cada emulador guarda en la flash, y la copia de cada versión.
- Compara dos versiones y muestra solo lo que cambia.
- Los valores se pueden cambiar, añadir y borrar, y deshacer en el emulador cargado.

### [Diagnóstico](docs/es/wifi.md#diagnóstico)
- Panel en vivo con la memoria, la PSRAM, la carga de cada núcleo y la pila de las tareas, en el menú, en el
  modo WiFi y en la página web.
- Capturas de cualquier pantalla con Impr Pant o un botón del mando, para verlas y descargarlas en la página.
- Registro en la tarjeta, que se lee, se descarga o se borra desde la página.
- Si el loader falla, se reinicia y guarda dónde estaba, listo para un informe en GitHub.
- Ficheros de depuración en cada release, y `SHA256SUMS` para comprobar las descargas.

### [Instalar y actualizar](docs/es/installation.md)
- Instalador web por USB, en cinco idiomas, con copia y restauración de toda la placa.
- Actualizaciones por WiFi, desde GitHub o con un fichero, o con `update.bin` en la tarjeta.
- Un corte de luz durante la actualización no deja la placa sin loader, y una versión nueva que no arranca
  se descarta.
- Al terminar, el emulador que estaba cargado vuelve a su sitio con su configuración.

## Documentación
**Para usarlo**

| Página | Qué hay |
|---|---|
| [Instalación](docs/es/installation.md) | instalar, actualizar, volver atrás, los ficheros de una release |
| [Tarjeta SD](docs/es/sd-card.md) | qué va en la tarjeta, los tipos de imagen (`.bin`, `.zip`, `.upg`), qué puede arrancar, los ficheros que lee cada emulador |
| [Menú y modos de vídeo](docs/es/menu.md) | teclas, qué dice la pantalla, huellas, cómo se elige el modo de vídeo |
| [Teclados y mandos](docs/es/controllers.md) | teclados PS/2 y ZX, joysticks DB9, mandos y teclados Bluetooth |
| [Placas y GPIO](docs/es/boards.md) | las placas que reconoce, los pines que usa cada una |
| [Teclados de los emuladores](docs/es/keyboards.md) | qué hace cada tecla del PC en ESPectrum, CPCESP y MSPX |
| [Modo WiFi y página web](docs/es/wifi.md) | gestionar la tarjeta desde un navegador: imágenes, juegos, flashear, actualizaciones, versiones de GitHub |
| [Ajustes](docs/es/loader-ini.md) | todos los ajustes del loader: qué hacen, sus valores, dónde se cambian |
| [Emuladores extra](docs/es/extra-emulators.md) | otros emuladores para las mismas placas, con su línea para `loader.ini` y un logo |

**Para saber más**

| Página | Qué hay |
|---|---|
| [Configuración de los emuladores](docs/es/emulator-settings.md) | cómo se guarda la configuración de cada versión, y qué escribe en ella el loader |
| [Cómo funciona el loader](docs/es/technical.md) | mapa de la flash, flasheo, actualizaciones, huellas, emparejamientos Bluetooth, memoria, API web |
| [Compilar](docs/es/building.md) | compilar, parches, tests, releases, herramientas |
| [Cambios](CHANGELOG.md) | qué cambió en cada versión del loader (en inglés) |
| [Hoja de ruta](ROADMAP.md) | ideas para versiones posteriores (en inglés) |
| Historial de los emuladores: [ESPectrum](docs/changelogs/espectrum.md), [CPCESP](docs/changelogs/cpcesp.md), [MSPX](docs/changelogs/mspx.md) | las notas de cada versión que conoce el loader, de GitHub y Patreon (en inglés) |

## Limitaciones
- El programa de un emulador puede ocupar como mucho 1920 KB, y ESPectrum 1.0 rc1 y anteriores no
  pueden arrancar ([Qué puede arrancar](docs/es/sd-card.md#qué-puede-arrancar)).
- Los emuladores no pueden actualizarse desde sus propios menús: pon la imagen nueva en la tarjeta,
  desde la página web o desde GitHub.
- Actualizar el loader por WiFi hace que el emulador cargado se vuelva a flashear la próxima vez que
  se arranque.
- El WiFi solo funciona en redes de 2,4 GHz.
- El Bluetooth funciona en el menú, no en el modo WiFi (no hay memoria para los dos), y recuerda 4
  dispositivos; en los emuladores, solo en los que lo tienen (ESPectrum 1.5, MSPX 0.1) y en placas
  con PSRAM.

## Licencias
Este proyecto tiene licencia GNU General Public License versión 3 ([`LICENSE`](LICENSE)).

Software incluido en el firmware:

| Componente | Uso | Licencia |
|---|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf) 4.4.8 | framework; `bootloader_components/main` se basa en su bootloader | Apache 2.0 |
| [FabGL](https://github.com/fdivitto/FabGL) (commit 484eeac) | salida VGA, fuentes, teclado PS/2; parcheado con `patches/fabgl-*.patch` | GPL v3 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) 2.0.17 | lo necesita FabGL | LGPL 2.1 |
| [Bluepad32](https://github.com/ricardoquesada/bluepad32) 4.2.0 | mandos y teclados Bluetooth; parcheado con `patches/bluepad32-*.patch` | Apache 2.0 |
| [BTstack](https://github.com/bluekitchen/btstack) 1.6.2 (el que trae Bluepad32 4.2.0) | host Bluetooth; parcheado con `patches/btstack-*.patch` | licencia de BlueKitchen: libre para uso personal y no comercial |
| mbedTLS, lwIP, FatFs, wpa_supplicant, mDNS, esp_http_server (en ESP-IDF) | TLS, pila de red, sistema de ficheros de la tarjeta, WiFi, nombre `.local`, servidor web | Apache 2.0, BSD 3-clause, FatFs (estilo BSD), BSD, Apache 2.0, Apache 2.0 |
| tinfl / miniz (la copia del esptool de ESP-IDF) | inflado de las entradas zip | MIT |

BTstack solo se puede redistribuir para uso personal y sin fines comerciales (su
[licencia](https://github.com/bluekitchen/btstack/blob/master/LICENSE)); eso vale también para los
binarios de este proyecto, además de la GPL.

Código escrito a partir de otros proyectos:

| Origen | Qué | Licencia |
|---|---|---|
| [ESPectrum](https://github.com/EremusOne/ZX-ESPectrum-IDF) | detección de placa, lectura del teclado del ZX Spectrum (registro de desplazamiento y MCP23017), ajuste del reloj de la tarjeta SD | GPL v3 |
| Imágenes de CPCESP, ESPectrum y MSPX | tablas de modos de vídeo, espacios y claves NVS (leídos de las imágenes oficiales, `tools/video_modes.py`) | datos de las imágenes; las imágenes no se incluyen |

Las herramientas usadas para compilar, probar y hacer las capturas, con sus licencias, están en
[docs/es/building.md](docs/es/building.md#herramientas).

Gráficos: los logos de ESPectrum, CPCESP y MSPX los descarga de su web `tools/make_assets.js` al
compilar, y se usan con permiso de su autor; son suyos y en este repositorio solo aparecen en las
capturas de `docs/images`. Las banderas las dibuja el mismo script. La base de huellas de firmware
(`tools/firmware.db`) guarda resúmenes SHA-256 de las imágenes de los emuladores, no las imágenes.

## Agradecimientos
A Eremus, autor de ESPectrum, CPCESP y MSPX: este loader solo existe gracias a su trabajo. Y a todos
los que han ayudado a hacerlos, los mecenas, donantes, beta testers y la comunidad RetroESPMachine.

Las imágenes de los emuladores no se incluyen.
