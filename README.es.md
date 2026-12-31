# Emu Loader ESP32

<p align="center"><img src="docs/images/logo.png" width="640" alt="Emu Loader ESP32"></p>

[English](README.md) · **Español** · [Página de inicio](https://bmo00.github.io/emu-loader-esp32/?lang=es)

Menú de arranque para placas ESP32 con salida VGA y ranura de tarjeta SD: Lilygo TTGO VGA32, ESPectrum,
ESPectrum+, Olimex ESP32-SBC-FabGL y RobGo-RG+ (ver [Placas](docs/es/boards.md)). Ejecuta los emuladores
ESPectrum (ZX Spectrum), CPCESP (Amstrad CPC) y MSPX (MSX).

> **Proyecto independiente.** Emu Loader ESP32 no es un producto oficial: el autor de ESPectrum,
> CPCESP y MSPX no lo desarrolla ni le da soporte. Los problemas con el loader se notifican en las
> [issues de este repositorio](https://github.com/bmo00/emu-loader-esp32/issues), no en los
> emuladores.

Las imágenes de los emuladores se guardan en la tarjeta SD y se seleccionan en el menú. El loader flashea la
imagen elegida en la placa, restaura su última configuración y la inicia. El botón de reset, o encender de
nuevo la placa, vuelve al menú.

- **Gestión sin extraer la tarjeta:** las imágenes se envían por WiFi desde un navegador o se descargan de GitHub.
- **Dispositivos de entrada:** teclado (PS/2, ZX Spectrum o Bluetooth), joysticks DB9 y mandos Bluetooth.

<img src="docs/images/menu-cards.png" width="480" alt="Menú principal">

El menú dispone de cuatro vistas y seis temas: ver [Apariencia](docs/es/menu.md#apariencia).

## Puesta en marcha
1. **Instalar el loader** con el [instalador web](https://bmo00.github.io/emu-loader-esp32/install/) (Chrome,
   Edge u Opera en un ordenador, con un cable USB) o con esptool. Se recomienda hacer antes una copia de
   seguridad de la placa: ver [Instalación](docs/es/installation.md).
2. **Insertar una tarjeta SD** (FAT32), que puede estar vacía: el loader crea `loader.ini` y sus carpetas. Las
   imágenes de los emuladores se copian en `/.loader/firmwares/espectrum`, `cpcesp` o `mspx`, o se descargan
   por WiFi (tecla W).
3. **Encender la placa.** El loader prueba los modos de vídeo uno a uno; el modo se confirma con Enter cuando la
   imagen se ve correctamente. A continuación se seleccionan el idioma y el emulador.

## Características
Relación completa de las funciones del loader, por temas. Cada título enlaza con la página que las detalla.

### [Menú](docs/es/menu.md)
- Cuatro vistas (tarjetas, minimalista, lista y carrusel) y seis temas (Grafito, Noche, Grises, Spectrum,
  Amstrad y MSX).
- Cinco idiomas: español, inglés, portugués, italiano y francés. Se seleccionan por su bandera en el primer
  arranque.
- Una tarjeta por emulador, con su logo, el número de versiones y los ordenadores que emula.
- Teclas numéricas: del 1 al 9 inician directamente el emulador y la versión elegidos para cada una.
- Arranque automático del emulador cargado, o de una versión fija, tras un tiempo configurable.
- Se recuerda la última versión iniciada de cada emulador.
- Filtro por tipo: release, release candidate, prerelease, beta o alpha.
- Ayuda en pantalla: teclas, botones de cada tipo de mando y significado de las marcas.
- Las indicaciones de cada pantalla corresponden al último dispositivo utilizado (teclado, joystick o mando).
- Opciones agrupadas por secciones, con una descripción de cada una, y salvapantallas.
- Todas las opciones se pueden restablecer a sus valores por defecto, sin tocar las imágenes ni la configuración de los
  emuladores.

### [Emuladores y versiones](docs/es/sd-card.md#imágenes-de-los-emuladores)
- ESPectrum, CPCESP y MSPX. El número de versiones solo depende de la capacidad de la tarjeta.
- Hasta 32 emuladores adicionales, configurados con una [línea en `loader.ini`](docs/es/extra-emulators.md):
  nombre, sistema, modelos, repositorio y logo. Se incluyen más de veinte ejemplos listos para copiar, como ESPeccy,
  C64, Apple II o PC/XT.
- Imágenes `.bin`, ficheros de actualización `.upg` y ficheros `.zip` con una o varias imágenes, sin necesidad de
  descomprimirlos.
- Subcarpetas de hasta tres niveles y versiones ordenadas por fecha de publicación.
- Solo se escriben los sectores de la flash que difieren, y se verifica el resultado. La versión ya cargada en la
  placa se inicia sin flashear.
- En placas con 16 MB de flash, [varios emuladores grabados a la vez](docs/es/menu.md#huecos-de-la-flash): cambiar de uno
  a otro no obliga a flashear de nuevo.

### [Identificación de imágenes](docs/es/menu.md#huellas-y-origen)
- Cada imagen se identifica por su contenido (SHA-256), con independencia del nombre del fichero, mediante una
  lista de más de 180 versiones, incluidas las de emuladores extra.
- Se muestran la versión real, la fecha, el tipo, el origen (GitHub, Patreon o web) y si el fichero es el oficial.
- Se detectan los requisitos de cada imagen: PSRAM, teclado del ESPectrum+, Bluetooth y particiones antiguas.
- Las imágenes no compatibles con la placa se señalan y no se flashean.
- La lista de imágenes conocidas se actualiza por WiFi.

### [Configuración de los emuladores](docs/es/emulator-settings.md)
- Cada versión conserva su propia configuración, que se guarda en la tarjeta al cargar otra y se restaura al
  volver a utilizarla.
- Las copias se verifican, y se mantiene la anterior por si alguna resultara dañada.
- Una versión nueva puede heredar la configuración de la anterior.
- La configuración de una versión se puede borrar desde el menú.

**[Integraciones](docs/es/emulator-settings.md#integraciones)**: ajustes que el loader puede establecer en ESPectrum,
CPCESP y MSPX antes de iniciarlos, en las versiones que disponen de cada opción (no en los emuladores extra):

- modo de vídeo del menú y sincronización compuesta para SCART;
- modelo de placa y PSRAM;
- adaptador DB9 o ratón PS/2 detectado;
- dispositivos Bluetooth, ya asignados (ESPectrum 1.5 y MSPX 0.1);
- supresión del mensaje de inicio;
- desactivación del botón de reset, para placas que se reinician de forma continua.

### [Placas](docs/es/boards.md)
- Detección automática de Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL y RobGo-RG+.
- Un único programa para placas con y sin PSRAM.
- Corrección de la tensión de la flash y la PSRAM cuando la tarjeta provoca un arranque a 1,8 V, que impedía
  utilizar la PSRAM.
- Salidas de audio silenciadas en el menú.

### [Vídeo](docs/es/menu.md#modos-de-vídeo)
- Diez modos: VGA a 60 y 50 Hz, y CRT a 15 kHz para televisores.
- Búsqueda automática en el primer arranque, con confirmación del modo mediante Enter.
- Si un modo seleccionado en el menú no se confirma, se restablece el anterior.
- Selección del modo con teclas al encender la placa, sin necesidad de ver la imagen, y teclas de arranque de cada
  emulador disponibles en el menú.
- Ajuste de la posición de la imagen y sincronización compuesta para CRT.

### [Teclados, joysticks y ratones](docs/es/controllers.md)
- Teclado PS/2 y teclado ZX Spectrum de las placas ESPectrum y RobGo-RG+, utilizables a la vez.
- Joysticks DB9 mediante adaptador (ESPjoy, PowaJoy,
  PS2x2Pico-Joysticks): Atari y Mega Drive de 3 o 6 botones, hasta dos simultáneos.
- Ratón PS/2, que se activa en el emulador.
- Conexión y desconexión de teclados y ratones con la placa encendida, con una marca por cada dispositivo detectado.
- Manejo completo del menú con un joystick o un mando, incluido un teclado en pantalla para la contraseña del WiFi.

### [Bluetooth](docs/es/controllers.md#bluetooth)
- Mandos de Xbox, DualShock, DualSense, Switch, Wii, Wii U, 8BitDo y otros, clásicos y BLE, además de un teclado.
- Hasta 4 dispositivos emparejados, con indicación de estado y batería. Al conectarse, el mando vibra y muestra
  su número.
- La numeración de los mandos es fija, con independencia del orden en que se enciendan.
- Un único emparejamiento para el loader y los emuladores con Bluetooth, en ambos sentidos (placas con PSRAM).
- Emparejamiento de ratones para ESPectrum 1.5.
- En el menú, el Bluetooth también está disponible en placas sin PSRAM, si la tarjeta tiene pocos emuladores
  ([qué puede hacer cada placa](docs/es/boards.md#qué-puede-hacer-cada-placa)).

### [WiFi](docs/es/wifi.md)
- Conexión a la red local, incluidas las redes ocultas, o creación de una red propia si no hay ninguna disponible.
- Página web para móvil y ordenador en `http://esp32loader.local`, con un código QR de acceso.
- **Imágenes:** subir (también arrastrando los ficheros), descargar, renombrar, mover y borrar, incluso dentro de
  un zip.
- Identificación de las imágenes antes del envío y verificación en la tarjeta al recibirlas.
- **Inicio desde la página:** iniciar una versión, o flashearla sin salir del modo WiFi.
- **[ROMs personalizadas](docs/es/emulator-settings.md#roms-personalizadas) de ESPectrum**, 48K, 128K y TK, también desde
  el menú.
- **Logos:** cualquier imagen puede utilizarse como logo de un emulador; la página realiza la conversión.
- **Ajustes:** los del loader, agrupados por secciones.
- [Servidor FTP](docs/es/wifi.md#ftp), opcional, para los ficheros de la tarjeta desde programas como FileZilla.

### [Descargas en línea](docs/es/wifi.md#novedades)
- Búsqueda de versiones nuevas de los emuladores y del loader en GitHub y en los instaladores web oficiales.
- Descarga directa a la tarjeta, desde la página o desde la placa, de una versión o de todas las nuevas.
- Verificación de las descargas de GitHub mediante SHA-256.
- Indicación del estado de cada versión (nueva, en la tarjeta o instalada) y de su compatibilidad con la placa.
- Versiones de prueba, de forma opcional.
- Con la tarjeta vacía, se ofrecen las últimas versiones de ESPectrum y CPCESP.

### [Tarjeta SD](docs/es/sd-card.md)
- Solo se necesita una tarjeta FAT32 vacía: el loader crea sus carpetas y `loader.ini`.
- [Explorador de toda la tarjeta](docs/es/wifi.md#tarjeta-sd) en la página web: subir, descargar, crear carpetas,
  renombrar, mover y borrar.
- Indicación de los emuladores compatibles con cada juego o programa.
- Todos los ajustes se encuentran en [`loader.ini`](docs/es/loader-ini.md), un fichero de texto comentado que se
  puede editar en un ordenador.
- Velocidad de la tarjeta configurable.

### [Explorador NVS](docs/es/wifi.md#explorador-nvs)
- Consulta de la configuración que cada emulador guarda en la flash y de la copia de cada versión.
- Comparación de dos versiones, limitada a las diferencias.
- Edición de valores: modificar, añadir y borrar, con opción de deshacer en el emulador cargado.

### [Diagnóstico](docs/es/wifi.md#diagnóstico)
- Panel en tiempo real con la memoria, la PSRAM, la carga de cada núcleo y la pila de las tareas, en el menú, en
  el modo WiFi y en la página web.
- Capturas de cualquier pantalla con Impr Pant o un botón del mando, que se consultan y descargan en la página.
- Registro en la tarjeta, que se puede consultar, descargar o borrar desde la página.
- En caso de fallo, el loader se reinicia y guarda la información necesaria para un informe en GitHub.
- Ficheros de depuración en cada release y `SHA256SUMS` para verificar las descargas.

### [Instalación y actualización](docs/es/installation.md)
- Instalador web por USB, en cinco idiomas, con copia de seguridad y restauración de toda la placa.
- Actualización por WiFi, desde GitHub o con un fichero, o mediante `update.bin` en la tarjeta.
- Una interrupción de la alimentación durante la actualización no deja la placa sin loader, y una versión nueva que
  no arranca se descarta.
- Al finalizar, se restaura el emulador que estaba cargado, con su configuración.

## Documentación
**Guía de uso**

| Página | Contenido |
|---|---|
| [Instalación](docs/es/installation.md) | instalar, actualizar, restaurar una copia, los ficheros de una release |
| [Tarjeta SD](docs/es/sd-card.md) | contenido de la tarjeta, los tipos de imagen (`.bin`, `.zip`, `.upg`), qué puede arrancar, los ficheros que lee cada emulador |
| [Menú y modos de vídeo](docs/es/menu.md) | teclas, información en pantalla, huellas, selección del modo de vídeo |
| [Teclados y mandos](docs/es/controllers.md) | teclados PS/2 y ZX, joysticks DB9, mandos y teclados Bluetooth |
| [Placas y GPIO](docs/es/boards.md) | las placas que reconoce, los pines que usa cada una |
| [Teclados de los emuladores](docs/es/keyboards.md) | función de cada tecla del PC en ESPectrum, CPCESP y MSPX |
| [Modo WiFi y página web](docs/es/wifi.md) | gestionar la tarjeta desde un navegador: imágenes, juegos, flashear, actualizaciones, versiones de GitHub |
| [Ajustes](docs/es/loader-ini.md) | todos los ajustes del loader: qué hacen, sus valores, dónde se cambian |
| [Emuladores extra](docs/es/extra-emulators.md) | otros emuladores para las mismas placas, con su línea para `loader.ini` y un logo |

**Información adicional**

| Página | Contenido |
|---|---|
| [Configuración de los emuladores](docs/es/emulator-settings.md) | cómo se guarda la configuración de cada versión, y qué escribe en ella el loader |
| [Cómo funciona el loader](docs/es/technical.md) | mapa de la flash, flasheo, actualizaciones, huellas, emparejamientos Bluetooth, memoria, API web |
| [Compilar](docs/es/building.md) | compilar, parches, tests, herramientas |
| [Órdenes por el puerto serie](docs/es/serial.md) | el loader manejado desde un ordenador por el puerto USB, para pruebas automáticas |
| [Ciclo de vida de un cambio](docs/es/lifecycle.md) | todas las fases de una idea a una versión, los estados y los datos de un issue |
| [Releases](docs/es/releases.md) | cómo se prepara, se numera y se publica una versión |
| [Contribuir](CONTRIBUTING.md) | de un issue a una versión, ramas, commits y pull requests (en inglés) |
| [Cambios](CHANGELOG.md) | qué cambió en cada versión del loader (en inglés) |
| [Hoja de ruta](ROADMAP.md) | ideas para versiones posteriores (en inglés) |
| Historial de los emuladores: [ESPectrum](docs/changelogs/espectrum.md), [CPCESP](docs/changelogs/cpcesp.md), [MSPX](docs/changelogs/mspx.md) | las notas de cada versión que conoce el loader, de GitHub y Patreon (en inglés) |

## Limitaciones
- El programa de un emulador puede ocupar como máximo 1920 KB, y ESPectrum 1.0 rc1 y anteriores no
  pueden arrancar ([Qué puede arrancar](docs/es/boards.md#qué-puede-arrancar)).
- Los emuladores no pueden actualizarse desde sus propios menús: la imagen nueva se añade a la
  tarjeta desde la página web o desde GitHub.
- ESPectrum tampoco puede flashear una ROM personalizada desde su menú (_Problem flashing ROM. Code = 261_).
  Se hace desde el [menú del loader](docs/es/emulator-settings.md#roms-personalizadas).
  Ambas cosas necesitan una segunda copia del emulador en la flash, y
  [ese espacio lo ocupa el loader](docs/es/technical.md#mapa-de-la-flash).
- Actualizar el loader por WiFi hace que el emulador cargado se vuelva a flashear la próxima vez que
  se arranque.
- El WiFi solo funciona en redes de 2,4 GHz.
- El Bluetooth recuerda 4 dispositivos. Con el WiFi encendido solo funciona en placas con PSRAM y un ESP32 de revisión 3,
  como la ESPectrum+ ([qué puede hacer cada placa](docs/es/boards.md#qué-puede-hacer-cada-placa)).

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
[licencia](https://github.com/bluekitchen/btstack/blob/master/LICENSE)); esto se aplica también a los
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
