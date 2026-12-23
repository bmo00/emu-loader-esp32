# Menú y modos de vídeo

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · **Menú** · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/menu.md)

<img src="../images/menu-cards.png" width="480" alt="Menú principal">

1. Seleccionar un emulador con las flechas izquierda y derecha.
2. Seleccionar una versión con arriba y abajo.
3. Pulsar Enter.

El loader guarda la configuración del emulador anterior, flashea el seleccionado, restaura la
configuración que tenía y lo arranca. Para volver al menú, se pulsa el botón de reset o se apaga y
enciende la placa.

Cada emulador con al menos una imagen en la tarjeta SD tiene su tarjeta en el menú, con el sistema que
emula y cuántas versiones hay. Se muestran tres a la vez; si hay más, se desplazan. Debajo, un
recuadro muestra la versión seleccionada. Hay otras vistas disponibles: [Apariencia](#apariencia).

Si no hay ninguna imagen, el menú indica dónde copiarlas. También se pueden subir por WiFi: la tecla
W abre el [modo WiFi](wifi.md).

<img src="../images/menu-empty.png" width="320" alt="Menú sin imágenes de emuladores">

**Arranque automático.** Si la placa ya tiene un emulador cargado, lo arranca automáticamente a los
pocos segundos. La cuenta atrás se muestra arriba a la derecha; cualquier tecla la detiene.

## Apariencia
La vista y el tema se seleccionan en Opciones, Apariencia, en la página web o en `loader.ini`.

La tarjeta seleccionada muestra uno tras otro los ordenadores que emula (en todas las vistas menos la lista):

| Emulador | Ordenadores |
|---|---|
| ESPectrum | 48K, 128K, +2, +2A, +3, Pentagon, TK90X, TK95 y ZX81 (con su ROM) |
| CPCESP | CPC 464, 664 y 6128 |
| MSPX | MSX1 PAL y NTSC |

### Vistas
**Tarjetas** (la predeterminada): tres tarjetas en horizontal y la versión en un recuadro debajo.

<img src="../images/menu-cards.png" width="480" alt="Vista de tarjetas">

**Minimalista**: las tarjetas sin el título ni las teclas, más altas. Las teclas funcionan igual; F1
las muestra.

<img src="../images/menu-minimal.png" width="480" alt="Vista minimalista">

**Lista**: los emuladores en una columna y las versiones del seleccionado en una tabla.

<img src="../images/menu.png" width="480" alt="Vista de lista">

**Carrusel**: una tarjeta grande cada vez y tres versiones debajo.

<img src="../images/menu-carousel.png" width="480" alt="Vista de carrusel">

### Temas
Los colores de todas las pantallas: Grafito (el predeterminado), Noche, Grises, Spectrum, Amstrad y MSX.

<img src="../images/themes.png" width="640" alt="Los seis temas">

## Teclas
La ayuda de la placa también las incluye, junto con los botones de cada mando y el significado de las
marcas de la pantalla. Se abre con F1, con EDIT en el teclado ZX, o con un mando en Opciones > General >
Ayuda. Las flechas cambian de sección.

<img src="../images/help.png" width="480" alt="Ayuda, los botones de los mandos">

| Tecla | Acción |
|---|---|
| ← → | emulador |
| ↑ ↓ | versión (Re Pág / Av Pág: avanzar o retroceder 10 versiones; Inicio / Fin: la más reciente o la más antigua) |
| Enter | arrancar la versión |
| 1-9 | arrancar el emulador de esa tarjeta, sin pulsar Enter ([más abajo](#teclas-numéricas)) |
| número + letra a la vez | arrancar la versión con las [teclas de arranque del emulador](#teclas-de-arranque-de-los-emuladores) |
| Supr | borrar la configuración guardada de la versión (solicita confirmación) |
| F | filtrar versiones: mostrar solo un tipo (release, release candidate, prerelease, beta, alpha) |
| V | [modos de vídeo](#modos-de-vídeo) |
| O | [opciones](#opciones) |
| W | [modo WiFi y página web](wifi.md) |
| B | [Bluetooth](controllers.md#bluetooth) |
| R | [ROMs personalizadas](emulator-settings.md#roms-personalizadas), en ESPectrum |
| C | agradecimientos (demo) |
| X | [panel de diagnóstico](#panel-de-diagnóstico) |
| F1 | ayuda, con estas teclas |
| Impr Pant | captura de pantalla en `/.loader/screenshots/` (en cualquier pantalla; la esquina superior izquierda parpadea al realizarla) |
| Ctrl+Alt+Supr, F12 | reiniciar el loader |

Los joysticks, los mandos y el teclado ZX Spectrum tienen sus propias teclas: ver
[Mandos](controllers.md).

### Teclas numéricas
El 1 arranca el emulador de la primera tarjeta, el 2 el de la segunda, y así hasta el 9, incluidos los
emuladores extra. Si ese emulador no es el cargado en la placa, el loader lo flashea antes.

Arranca la primera de estas versiones que exista:

1. La de `default` en [loader.ini](loader-ini.md#arranque), si es de ese emulador.
2. La que está cargada en la placa.
3. La última que se arrancó de ese emulador o, si no se ha arrancado ninguna, su release más reciente.

Para arrancar otra versión, se selecciona con las flechas y se pulsa Enter.

El emulador arranca al **soltar** la tecla, porque un número pulsado junto con una letra tiene [otro
uso](#teclas-de-arranque-de-los-emuladores). Los números pulsados al encender la placa eligen el [modo
de vídeo](#modos-de-vídeo), no un emulador.

### Panel de diagnóstico
Se abre y se cierra con X, también en el modo WiFi, y también está disponible en la página web. Muestra:

- la memoria interna: libre, el bloque más grande y el mínimo registrado;
- la PSRAM;
- la carga de cada núcleo;
- las dos tareas con menos pila libre.

Los valores próximos al límite se muestran en ámbar o en rojo.

## Información en pantalla
**De cada versión** se muestra:

- su nombre, en verde si es la cargada en la placa;
- su tipo: Release, RC, Pre, Beta o Alpha;
- la fecha en que se publicó (`11/08/25`), si el loader la conoce.

**De la versión seleccionada**, además, su nombre completo (si no cabe, se desplaza), dos marcas ([de dónde viene y su
huella](#huellas-y-origen)) y alguno de estos textos:

| Texto | Significado |
|---|---|
| `11/31` | es la 11 de las 31 versiones |
| `4/9 (31)` | lo mismo con un filtro activo: la 4 de las 9 mostradas, de 31 en total |
| `(upg)` | es un [fichero de actualización](sd-card.md#imágenes-de-los-emuladores) |
| `cargada` | ya está en la placa: arranca de inmediato, sin flashear |
| `necesita PSRAM`, `particiones antiguas`, `sin teclado ZX` | no puede arrancar, o funcionará con limitaciones: ver [Qué puede arrancar](sd-card.md#qué-puede-arrancar) |

En la vista de lista estos datos están debajo de la tabla; en las de tarjetas y minimalista, en el
recuadro de la versión.

**En el pie** están la placa y el modo de vídeo a la izquierda. A la derecha, los teclados y joysticks
encontrados, la marca de Bluetooth y la versión del loader.

### Huellas y origen
El loader lleva una lista de las imágenes conocidas y las reconoce por su contenido (su huella
SHA-256), no por el nombre del fichero. La comprobación se realiza mientras el menú está en espera. De una imagen conocida
muestra la versión real, aunque el fichero se llame de otra forma, y una marca de dónde se publica:

| Marca | Publicada en |
|---|---|
| rama de git blanca | GitHub |
| P coral | Patreon |
| monitor cian con una R | las webs de los emuladores |
| sobre verde | privada |

Con la opción *Comprobar si son oficiales*, una segunda marca indica si la imagen es la oficial:

| Marca | Significado |
|---|---|
| ✓ verde | verificada: el mismo fichero que el oficial |
| ✓ ámbar | conocida, sin confirmar todavía |
| ✗ roja | no está en la lista, o es distinta de la versión que indica su nombre (solicita confirmación antes de arrancar) |
| ··· grises | pendiente de comprobar |

Contenido de la lista y cómo ampliarla: [Huellas](technical.md#huellas).

## Primer arranque
Si la tarjeta no tiene `loader.ini`, el loader busca primero el [modo de vídeo](#modos-de-vídeo) y
después solicita el idioma: se selecciona una bandera con las flechas y se pulsa Enter. Si no se pulsa
ninguna tecla en 10 segundos, se aplica el idioma marcado, inicialmente el español. Se puede cambiar
más adelante en las opciones o en la página web.

<img src="../images/first-language.png" width="480" alt="Idioma del primer arranque">

## Opciones
<img src="../images/options.png" width="480" alt="Pantalla de opciones">

Se abren con O. A la izquierda están las secciones (General, Apariencia, Vídeo, Emuladores, Bluetooth,
FTP y Actualizaciones), a la derecha las opciones de la sección, y debajo la explicación de la opción seleccionada.

| Tecla | Acción |
|---|---|
| Arriba / Abajo | otra sección, u otra opción de la sección |
| Derecha, Izquierda | de las secciones a las opciones, y de vuelta |
| Enter, Espacio (disparo en un joystick) | cambiar la opción; en una sección, ir a sus opciones |
| Tab, Av Pág / Re Pág | la sección siguiente, la anterior |
| ESC | guardar y volver |

*Imagen, horizontal* y *vertical* (modos CRT) mueven la imagen con las cuatro flechas: Enter la acepta
y ESC la deja como estaba.

La lista completa de opciones y sus valores está en [Ajustes](loader-ini.md).

## Modos de vídeo
El modo se puede seleccionar de tres formas:

1. **Automática, la primera vez** (y siempre que `video=auto`). El loader muestra los modos uno tras
   otro, unos segundos cada uno, empezando por los más compatibles. Se pulsa Enter cuando la imagen se
   ve correctamente.
2. **Con V, en el menú.** Se selecciona un modo de la lista y el loader lo prueba. Si la imagen es
   correcta, se pulsa Enter antes de 10 segundos; en caso contrario, vuelve automáticamente al modo
   anterior.
3. **Al encender la placa, si no hay imagen.** Se mantienen pulsados un número y una letra de la
   tabla durante el encendido. La V sola inicia la búsqueda automática del punto 1.

<img src="../images/video-modes.png" width="480" alt="Lista de modos de vídeo">

| # | Teclas | Modo | Horizontal | Vertical |
|---|---|---|---|---|
| 0 | 1+Q | VGA 384x288 60Hz | 35,4 kHz | 59,1 Hz |
| 1 | 2+Q | VGA 400x300 60Hz | 37,9 kHz | 60,3 Hz |
| 2 | 3+Q | VGA 720x288 60Hz | 35,8 kHz | 60,0 Hz |
| 3 | 1+W | VGA 384x288 50Hz | 31,3 kHz | 50,1 Hz |
| 4 | 2+W | VGA 400x300 50Hz | 31,3 kHz | 50,1 Hz |
| 5 | 3+W | VGA 720x288 50Hz | 31,3 kHz | 50,1 Hz |
| 6 | 1+E | CRT 384x288 50Hz | 15,6 kHz | 50,1 Hz |
| 7 | 2+E | CRT 384x288 50Hz (igual que el 6) | 15,6 kHz | 50,1 Hz |
| 8 | 3+E | CRT 768x288 50Hz | 15,6 kHz | 50,1 Hz |
| 9 | 4+W | VGA 720x576 50Hz | 31,3 kHz | 50,1 Hz |

Son los modos de CPCESP 1.0, con los mismos números, teclas y tiempos.

- **CRT** son los modos para televisores de 15 kHz. Si la imagen no queda centrada, se ajusta con
  *Imagen, horizontal (CRT)* y *vertical* en las opciones.
- Con la opción *Mismo vídeo en los emuladores*, los emuladores arrancan en el mismo modo:
  ver [Configuración de los emuladores](emulator-settings.md#qué-escribe-el-loader-antes-de-arrancar).

### Teclas de arranque de los emuladores
Cada emulador tiene sus propias teclas para elegir el modo de vídeo al encender. Al arrancarlo desde
el loader no llega a detectarlas, por lo que se pulsan en el menú: **mantener pulsado el número y pulsar la
letra**. La versión seleccionada arranca de inmediato en ese modo de vídeo.

| Emulador | Teclas |
|---|---|
| ESPectrum, MSPX | 1 VGA 60 Hz, 2 VGA 50 Hz, 3 CRT 15 kHz; con 1 o 2, Q es 4:3 (320x240) y W 16:9 (360x200) |
| CPCESP | las mismas que el loader (tabla de arriba) |

- El número se pulsa siempre primero: la W sola abre el modo WiFi.
- Solo se aplican a ese arranque. Si está activada *Mismo vídeo en los emuladores*, el
  siguiente vuelve a usar el modo del menú.
- El 0+Z de ESPectrum (borrar su configuración) no funciona aquí; en su lugar se usa Supr en el menú.
