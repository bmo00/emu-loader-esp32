# Menú y modos de vídeo

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · **Menú** · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/menu.md)

<img src="../images/menu-cards.png" width="480" alt="Menú principal">

1. Elige un emulador con las flechas izquierda y derecha.
2. Elige una versión con arriba y abajo.
3. Pulsa Enter.

El loader guarda la configuración del emulador anterior, flashea el elegido, le devuelve la
configuración que tenía y lo arranca. Para volver al menú, pulsa el botón de reset o apaga y enciende
la placa.

Cada emulador con al menos una imagen en la tarjeta SD tiene su tarjeta en el menú, con el sistema que
emula y cuántas versiones hay. Se ven tres a la vez; si hay más, se desplazan. Debajo, un recuadro
muestra la versión elegida. Hay otras formas de verlo: [Apariencia](#apariencia).

Si no hay ninguna imagen, el menú indica dónde copiarlas. También puedes subirlas por WiFi: pulsa W
para abrir el [modo WiFi](wifi.md).

<img src="../images/menu-empty.png" width="320" alt="Menú sin imágenes de emuladores">

**Arranque automático.** Si la placa ya tiene un emulador cargado, arranca solo a los pocos segundos.
La cuenta atrás se ve arriba a la derecha; cualquier tecla la para.

## Apariencia
La vista y el tema se eligen en Opciones, Apariencia. También en la página web y en `loader.ini`.

La tarjeta elegida va mostrando los ordenadores que emula (en todas las vistas menos la lista):

| Emulador | Ordenadores |
|---|---|
| ESPectrum | 48K, 128K, +2, +2A, +3, Pentagon, TK90X, TK95 y ZX81 (con su ROM) |
| CPCESP | CPC 464, 664 y 6128 |
| MSPX | MSX1 PAL y NTSC |

### Vistas
**Tarjetas** (la predeterminada): tres tarjetas una al lado de otra y la versión en un recuadro debajo.

<img src="../images/menu-cards.png" width="480" alt="Vista de tarjetas">

**Minimalista**: las tarjetas sin el título ni las teclas, más altas. Las teclas funcionan igual; F1
las muestra.

<img src="../images/menu-minimal.png" width="480" alt="Vista minimalista">

**Lista**: los emuladores en una columna y las versiones del elegido en una tabla.

<img src="../images/menu.png" width="480" alt="Vista de lista">

**Carrusel**: una tarjeta grande cada vez y tres versiones debajo.

<img src="../images/menu-carousel.png" width="480" alt="Vista de carrusel">

### Temas
Los colores de todas las pantallas: Grafito (el predeterminado), Noche, Grises, Spectrum, Amstrad y MSX.

<img src="../images/themes.png" width="640" alt="Los seis temas">

## Teclas
La ayuda de la placa también las muestra, junto con los botones de cada mando y el significado de las
marcas de la pantalla. Se abre con F1, con EDIT en el teclado ZX, o con un mando en Opciones > General >
Ayuda. Las flechas cambian de sección.

<img src="../images/help.png" width="480" alt="Ayuda, los botones de los mandos">

| Tecla | Acción |
|---|---|
| ← → | emulador |
| ↑ ↓ | versión (Re Pág / Av Pág: saltar 10 versiones; Inicio / Fin: la más nueva o la más antigua) |
| Enter | arrancar la versión |
| 1-9 | arrancar el emulador de esa tarjeta, sin pasar por Enter ([más abajo](#teclas-numéricas)) |
| número + letra a la vez | arrancar la versión con las [teclas de arranque del emulador](#teclas-de-arranque-de-los-emuladores) |
| Supr | borrar la configuración guardada de la versión (pregunta antes) |
| F | filtrar versiones: mostrar solo un tipo (release, release candidate, prerelease, beta, alpha) |
| V | [modos de vídeo](#modos-de-vídeo) |
| O | [opciones](#opciones) |
| W | [modo WiFi y página web](wifi.md) |
| B | [Bluetooth](controllers.md#bluetooth) |
| C | agradecimientos (demo) |
| X | [panel de diagnóstico](#panel-de-diagnóstico) |
| F1 | ayuda, con estas teclas |
| Impr Pant | captura de pantalla en `/.loader/screenshots/` (en cualquier pantalla; parpadea la esquina superior izquierda) |
| Ctrl+Alt+Supr, F12 | reiniciar el loader |

Los joysticks, los mandos y el teclado ZX Spectrum tienen sus propias teclas: ver
[Mandos](controllers.md).

### Teclas numéricas
El 1 arranca el emulador de la primera tarjeta, el 2 el de la segunda, y así hasta el 9. Cuentan
también los emuladores extra. Si ese emulador no es el que está en la placa, el loader lo flashea antes.

Arranca la primera de estas versiones que exista:

1. La de `default` en [loader.ini](loader-ini.md#arranque), si es de ese emulador.
2. La que está cargada en la placa.
3. La última que arrancaste de ese emulador o, si no has arrancado ninguna, su release más nueva.

Para arrancar otra versión, elígela con las flechas y pulsa Enter.

El emulador arranca al **soltar** la tecla, porque un número pulsado junto con una letra tiene [otro
uso](#teclas-de-arranque-de-los-emuladores). Los números pulsados al encender la placa eligen el [modo
de vídeo](#modos-de-vídeo), no un emulador.

### Panel de diagnóstico
Se abre y se cierra con X, también en el modo WiFi, y la página web tiene el mismo. Muestra:

- la memoria interna: libre, el bloque más grande y el mínimo al que ha llegado;
- la PSRAM;
- la carga de cada núcleo;
- las dos tareas con menos pila libre.

Los valores que van justos salen en ámbar o en rojo.

## Qué dice la pantalla
**De cada versión** se ve:

- su nombre, en verde si es la que está cargada en la placa;
- su tipo: Release, RC, Pre, Beta o Alpha;
- la fecha en que se publicó (`11/08/25`), si el loader la conoce.

**De la versión elegida**, además, su nombre completo, dos marcas ([de dónde viene y su
huella](#huellas-y-origen)) y alguno de estos textos:

| Texto | Significado |
|---|---|
| `11/31` | es la 11 de las 31 versiones |
| `4/9 (31)` | lo mismo con un filtro puesto: la 4 de las 9 que se ven, de 31 en total |
| `(upg)` | es un [fichero de actualización](sd-card.md#imágenes-de-los-emuladores) |
| `cargada` | ya está en la placa: arranca enseguida, sin flashear |
| `necesita PSRAM`, `particiones antiguas`, `sin teclado ZX` | no puede arrancar, o no funcionará del todo: ver [Qué puede arrancar](sd-card.md#qué-puede-arrancar) |

En la vista de lista estos datos están debajo de la tabla; en las de tarjetas y minimalista, en el
recuadro de la versión.

**En el pie** están la placa y el modo de vídeo a la izquierda. A la derecha, los teclados y joysticks
encontrados, la marca de Bluetooth y la versión del loader.

### Huellas y origen
El loader lleva una lista de las imágenes conocidas y las reconoce por su contenido (su huella
SHA-256), no por el nombre del fichero. Lo comprueba mientras el menú espera. De una imagen conocida
muestra la versión real, aunque el fichero se llame de otra forma, y una marca de dónde se publica:

| Marca | Publicada en |
|---|---|
| rama de git blanca | GitHub |
| P coral | Patreon |
| monitor cian con una R | las webs de los emuladores |
| sobre verde | privada |

Con la opción *Verificar firmwares*, una segunda marca dice si la imagen es la oficial:

| Marca | Significado |
|---|---|
| ✓ verde | verificada: el mismo fichero que el oficial |
| ✓ ámbar | conocida, sin confirmar todavía |
| ✗ roja | no está en la lista, o es distinta de la versión que dice su nombre (pregunta antes de arrancar) |
| ··· grises | aún sin mirar |

Qué hay en la lista y cómo ampliarla: [Huellas](technical.md#huellas).

## Primer arranque
Si la tarjeta no tiene `loader.ini`, el loader busca primero el [modo de vídeo](#modos-de-vídeo) y
después pregunta el idioma. Elige una bandera con las flechas y pulsa Enter. Si no pulsas nada en 10
segundos se queda el idioma marcado, que al principio es el español. Se puede cambiar después en las
opciones o en la página web.

<img src="../images/first-language.png" width="480" alt="Idioma del primer arranque">

## Opciones
<img src="../images/options.png" width="480" alt="Pantalla de opciones">

Se abren con O. A la izquierda están las secciones (General, Apariencia, Vídeo, Emuladores, Bluetooth y
Actualizaciones), a la derecha las opciones de la sección, y debajo la explicación de la opción elegida.

| Tecla | Acción |
|---|---|
| Arriba / Abajo | otra opción; al llegar al final, la sección siguiente |
| Tab, Av Pág | la sección siguiente |
| Izquierda / Derecha, Espacio | cambiar el valor |
| ESC | guardar y volver |

La lista completa de opciones y sus valores está en [Ajustes](loader-ini.md).

## Modos de vídeo
Hay tres formas de elegir el modo:

1. **Automática, la primera vez** (y siempre que `video=auto`). El loader muestra los modos uno tras
   otro, unos segundos cada uno, empezando por los más compatibles. Pulsa Enter cuando veas bien la
   imagen.
2. **Con V, en el menú.** Elige un modo de la lista y el loader lo prueba. Si lo ves bien, pulsa Enter
   antes de 10 segundos. Si no, vuelve solo al modo anterior.
3. **Al encender la placa, si no se ve nada.** Mantén pulsados un número y una letra de la tabla
   mientras enciendes. Con la V sola empieza la búsqueda automática del punto 1.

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

- **CRT** son los modos para televisores de 15 kHz. Si la imagen no queda centrada, muévela con *Imagen,
  posición horizontal (CRT)* y *vertical* en las opciones.
- Con la opción *Aplicar el modo de vídeo a los emuladores*, los emuladores arrancan en el mismo modo:
  ver [Configuración de los emuladores](emulator-settings.md#qué-escribe-el-loader-antes-de-arrancar).

### Teclas de arranque de los emuladores
Cada emulador tiene sus propias teclas para elegir el modo de vídeo al encender. Si lo arrancas desde el
loader no llega a verlas, así que se pulsan en el menú: **mantén pulsado el número y pulsa la letra**. La
versión elegida arranca enseguida en ese modo de vídeo.

| Emulador | Teclas |
|---|---|
| ESPectrum, MSPX | 1 VGA 60 Hz, 2 VGA 50 Hz, 3 CRT 15 kHz; con 1 o 2, Q es 4:3 (320x240) y W 16:9 (360x200) |
| CPCESP | las mismas que el loader (tabla de arriba) |

- Pulsa siempre el número primero: la W sola abre el modo WiFi.
- Solo valen para ese arranque. Si está activada *Aplicar el modo de vídeo a los emuladores*, el
  siguiente vuelve a usar el modo del menú.
- El 0+Z de ESPectrum (borrar su configuración) no funciona aquí: usa Supr en el menú.
