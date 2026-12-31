# Menú y modos de vídeo

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · **Menú** · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/menu.md)

<img src="../images/menu-cards.png" width="480" alt="Menú principal">

1. Seleccionar un emulador con las flechas izquierda y derecha.
2. Seleccionar una versión con arriba y abajo (en la vista de lista, [de otro modo](#vistas)).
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

**Lista**: los emuladores en una columna y las versiones del seleccionado en una tabla. ← y → cambian de
columna; ↑ y ↓ se mueven dentro de ella. La columna activa tiene su selección resaltada.

<img src="../images/menu.png" width="480" alt="Vista de lista">

**Carrusel**: una tarjeta grande cada vez y tres versiones debajo.

<img src="../images/menu-carousel.png" width="480" alt="Vista de carrusel">

### Temas
Los colores de todas las pantallas: Grafito (el predeterminado), Noche, Grises, Spectrum, Amstrad y MSX.

<img src="../images/themes.png" width="640" alt="Los seis temas">

## Teclas
El menú muestra las cuatro más usadas: Enter, O, W y F1 (con un mando, [sus botones](controllers.md#botones-de-joysticks-y-mandos)).
Las demás funcionan aunque no aparezcan en pantalla, y lo que abren también está en las [opciones](#opciones).

La ayuda de la placa también las incluye, junto con los botones de cada mando y el significado de las
marcas de la pantalla. Se abre con F1, con EDIT en el teclado ZX, o con un mando en Opciones > General >
Ayuda. Las flechas cambian de sección.

<img src="../images/help.png" width="480" alt="Ayuda, los botones de los mandos">

| Tecla | Acción |
|---|---|
| ← → | emulador (en la [vista de lista](#vistas), pasar de los emuladores a las versiones y al revés) |
| ↑ ↓ | versión (Re Pág / Av Pág: avanzar o retroceder 10 versiones; Inicio / Fin: la más reciente o la más antigua). En la vista de lista, moverse por la columna activa |
| Enter | arrancar la versión |
| 1-9 | arrancar el emulador y la versión de ese número, sin pulsar Enter ([más abajo](#teclas-numéricas)) |
| N | [elegir lo que arranca cada número](#teclas-numéricas) |
| P, Mayús+Enter | arrancar la versión con uno de sus [presets](emulator-settings.md#presets) |
| número + letra a la vez | arrancar la versión con las [teclas de arranque del emulador](#teclas-de-arranque-de-los-emuladores) |
| Supr | borrar la configuración guardada de la versión (solicita confirmación) |
| F | filtrar versiones: mostrar solo un tipo (release, release candidate, prerelease, beta, alpha) |
| V | [modos de vídeo](#modos-de-vídeo) |
| O | [opciones](#opciones) |
| W | [modo WiFi y página web](wifi.md) |
| B | [Bluetooth](controllers.md#bluetooth) |
| R | [ROMs personalizadas](emulator-settings.md#roms-personalizadas) de ESPectrum |
| S | [huecos de la flash](#huecos-de-la-flash), en las placas que los tienen |
| I | [información de la placa](#información-de-la-placa) |
| X | mostrar u ocultar el [panel de diagnóstico](#panel-de-diagnóstico) |
| C | agradecimientos |
| F1 | ayuda, con estas teclas |
| Impr Pant | captura de pantalla en `/.loader/screenshots/` (en cualquier pantalla; la esquina superior izquierda parpadea al realizarla) |
| Ctrl+Alt+Supr, F12 | reiniciar el loader |

Los joysticks, los mandos y el teclado ZX Spectrum tienen sus propias teclas: ver
[Mandos](controllers.md).

### Teclas numéricas
Cada número del 1 al 9 puede tener su propio emulador y versión: el 1 para ESPectrum 1.5, el 2 para ESPectrum 1.4.12,
el 3 para CPCESP 1.0... Se eligen en la placa con N, o en Opciones > General > *Números 1-9*, y en la [página
web](wifi.md#números-1-9). Se guardan en [loader.ini](loader-ini.md#arranque).

<img src="../images/numbers.png" width="480" alt="Lo que arranca cada número">

- Enter elige el emulador y su versión, Supr deja el número sin nada y un número selecciona su línea.
- Se ofrecen todas las versiones de la tarjeta, sea cual sea el filtro del menú, y el número arranca la suya aunque el
  filtro la oculte.
- Si la versión ya no está en la tarjeta, su línea sale en rojo y el número no arranca nada: lo avisa.

Si no se ha elegido nada, el 1 arranca ESPectrum, el 2 CPCESP y el 3 MSPX, si están en la tarjeta, y del 4 al 9 no
hacen nada. De ese emulador, arranca la primera de estas versiones que exista:

1. La de `default` en [loader.ini](loader-ini.md#arranque), si es de ese emulador.
2. La que está cargada en la placa.
3. La última que se arrancó de ese emulador o, si no se ha arrancado ninguna, su release más reciente.

Si la versión no está en la placa, el loader la flashea antes. Para arrancar otra, se selecciona con las flechas y se
pulsa Enter.

El emulador arranca al **soltar** la tecla, porque un número pulsado junto con una letra tiene [otro
uso](#teclas-de-arranque-de-los-emuladores). Los números pulsados al encender la placa eligen el [modo
de vídeo](#modos-de-vídeo), no un emulador.

### Presets
Un [preset](emulator-settings.md#presets) es una lista corta de ajustes con nombre, hecha en la [página
web](wifi.md#emuladores): el modelo de la máquina, su ROM...

- **P**, o **Mayús+Enter**, sobre una versión muestra los presets que puede usar; Enter la arranca con el elegido y Esc
  vuelve atrás. En el teclado del ZX Spectrum, se usa P.
- Una [tecla numérica](#teclas-numéricas) puede llevar un preset junto a su versión: se elige en la página web. Si ese
  preset ya no existe, el número no arranca nada y lo indica.
- Si no hay presets para esa versión, el menú dice dónde se hacen.

Lo que escribe el preset se queda en los ajustes de la versión, como si se hubiera cambiado dentro del emulador.

### Ocultar versiones
Una versión que no se usa se puede quitar del menú sin borrarla:

- **H** oculta la versión seleccionada.
- **Mayús+H** muestra también las ocultas, en gris y con la palabra `oculta`; ahí, H vuelve a mostrar la seleccionada.
  Con Mayús+H otra vez dejan de verse.
- En la [página web](wifi.md#versiones), *Ocultar en el menú* y *Mostrar en el menú*, en **⋯** de cada versión.

Con alguna oculta, el número de versiones sale en ámbar, como con un filtro: `4/9 (31)`. Un emulador con todas sus
versiones ocultas desaparece del menú, y vuelve con Mayús+H. Si no queda ninguno, el menú lo indica.

Una versión oculta solo deja de salir en las listas: sigue arrancando sola si es la cargada o la de `default`, y con
la [tecla de número](#teclas-numéricas) que la tenga. Su fichero y su configuración siguen en la tarjeta. La lista se
guarda en `/.loader/hidden.txt`.

### Panel de diagnóstico
Se muestra y se oculta con X, también en el modo WiFi, o en Opciones > Sistema > *Panel de diagnóstico*. También está
disponible en la página web. Muestra:

- la memoria interna: libre, el bloque más grande y el mínimo registrado;
- la PSRAM;
- la carga de cada núcleo;
- las dos tareas con menos pila libre.

Los valores próximos al límite se muestran en ámbar o en rojo.

### Información de la placa
La tecla I, u Opciones > Sistema, muestra en una sola pantalla lo que el loader sabe de la placa:

<img src="../images/info.png" width="480" alt="Pantalla de información de la placa">

- **Placa**: nombre, chip y revisión, flash (tamaño e identificador), teclado y modo de vídeo.
- **Memoria**: RAM libre, el mínimo al que ha llegado y la PSRAM.
- **Tarjeta SD**: fabricante, modelo y fecha (los que indica la tarjeta), tamaño, espacio ocupado y libre, formato, velocidad y pin, y cuántos emuladores y versiones contiene.
- **Red**: red WiFi, IP, señal y canal. Solo con el WiFi activo en el menú, que requiere PSRAM.
- **Entradas**: lo que hay en cada puerto PS/2 y los joysticks DB9. El adaptador DB9 aparece al pulsar un botón.
- **Bluetooth**: los dispositivos emparejados; en verde los conectados, con su batería.

Se cierra con cualquier tecla.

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
| `4/9 (31)` | lo mismo, en ámbar, con un filtro activo o [versiones ocultas](#ocultar-versiones): la 4 de las 9 mostradas, de 31 en total |
| `oculta` | está [oculta](#ocultar-versiones), y se ve porque se pidieron todas con Mayús+H |
| `(upg)` | es un [fichero de actualización](sd-card.md#imágenes-de-los-emuladores) |
| `cargada` | ya está en la placa: arranca de inmediato, sin flashear |
| `grabada` | está en otro de los [huecos de la flash](#huecos-de-la-flash): arranca sin flashear, tras cambiar la configuración |
| `necesita PSRAM`, `particiones antiguas`, `sin teclado ZX` | no puede arrancar, o funcionará con limitaciones: ver [Qué puede arrancar](boards.md#qué-puede-arrancar) |

En las vistas de tarjetas, minimalista y carrusel acompañan a la versión. La de lista solo tiene, debajo de la
tabla, el número de la versión y lo que le impide funcionar; un nombre que no cabe se desplaza en su fila, que
es verde si la versión está cargada y cian si está grabada.

**En el pie** están la placa y el modo de vídeo a la izquierda. A la derecha, el espacio libre de la
tarjeta, con un icono que se vacía según se llena la tarjeta (ámbar con menos del 10 % libre, rojo con menos de 50 MB),
los teclados y joysticks detectados, la marca de Bluetooth y la versión del loader.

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

### Si el loader no puede arrancar
Tras fallar tres veces seguidas mientras lee la tarjeta, el loader deja de reiniciarse y lo indica. Conviene revisar la
tarjeta en un ordenador (primero, lo último que se copió) o poner en ella otra versión del loader como
`.loader/update.bin`: se instala en el siguiente arranque. Cualquier tecla lo intenta otra vez. Si no hay imagen,
hay que mantener pulsadas las [teclas de un modo de vídeo](#modos-de-vídeo) al encender la placa.

## Opciones
<img src="../images/options.png" width="480" alt="Pantalla de opciones">

Se abren con O. A la izquierda están las secciones (General, Apariencia, Vídeo, Integraciones, Bluetooth,
WiFi y FTP, Actualizaciones y Sistema), a la derecha las opciones de la sección, y debajo la explicación de la opción seleccionada.

| Tecla | Acción |
|---|---|
| Arriba / Abajo | otra sección, u otra opción de la sección |
| Derecha, Izquierda | de las secciones a las opciones, y de vuelta |
| Enter, Espacio (disparo en un joystick) | cambiar la opción; en una sección, ir a sus opciones |
| Tab, Av Pág / Re Pág | la sección siguiente, la anterior |
| ESC | guardar y volver |

*Imagen, horizontal* y *vertical* (modos CRT) mueven la imagen con las cuatro flechas: Enter la acepta
y ESC la deja como estaba. Estas dos y *Sincronismo compuesto* salen en gris en los modos VGA, que no las usan.

*Integraciones* reúne lo que el loader [configura en ESPectrum, CPCESP y MSPX](emulator-settings.md#integraciones)
antes de arrancarlos, en grupos: Vídeo, Audio, Mandos y ratón, Placa y arranque, y ROMs. La lista se desplaza con
las flechas. No se aplica a los emuladores extra.

*Sistema* tiene la [información de la placa](#información-de-la-placa), el [panel de diagnóstico](#panel-de-diagnóstico),
los agradecimientos, *Restablecer las opciones* y, en las placas que los tienen, los [huecos de la
flash](#huecos-de-la-flash). Las [ROMs personalizadas](emulator-settings.md#roms-personalizadas) están en Integraciones.

<img src="../images/options-system.png" width="480" alt="Pantalla de opciones, la sección Sistema">

*Restablecer las opciones* devuelve todas las opciones del loader a su valor por defecto, tras una confirmación:

- El loader se reinicia como en el [primer arranque](#primer-arranque): escribe un `loader.ini` nuevo, busca el modo de
  vídeo y pregunta el idioma.
- Se conservan las imágenes, los [emuladores extra](extra-emulators.md), la configuración de los emuladores, los logos,
  las ROMs personalizadas, las capturas, los huecos de la flash y los mandos Bluetooth emparejados.
- Se pierde lo demás de `loader.ini`: también la red WiFi, el servidor FTP y los comentarios escritos a mano.
  Las contraseñas del WiFi y del FTP se borran de la flash.
- La búsqueda muestra también modos VGA. Con un CRT hay que mantener pulsadas las [teclas de su
  modo](#modos-de-vídeo) cuando el loader se reinicia, por ejemplo 1+E.

La lista completa de opciones y sus valores está en [Ajustes](loader-ini.md).

## Huecos de la flash
La ESPectrum+, con 16 MB de flash, puede tener **hasta 7 emuladores cargados a la vez**. Cambiar de uno a otro
no obliga a flashear de nuevo: solo se guarda y se restaura la configuración. Las demás placas, con 4 MB, mantienen
uno, como siempre ([qué puede hacer cada placa](boards.md#qué-puede-hacer-cada-placa)).

**Para qué sirven.** Un hueco es una parte de la flash donde permanece un emulador. Por ejemplo, con ESPectrum, CPCESP,
MSPX y CoCo cada uno en el suyo, pasar de uno a otro lleva unos segundos, sin borrar ni escribir el programa cada
vez. Las imágenes y la configuración siguen en la tarjeta: los huecos solo evitan volver a flashear.

**La primera vez.** El loader pregunta si se utiliza el resto de la flash. No se necesita cable USB, y se
conservan la configuración, las contraseñas WiFi y los dispositivos emparejados.

- **La placa no debe apagarse mientras se prepara la flash.** Si se interrumpe la alimentación en ese
  momento, puede ser necesario [instalar de nuevo por USB](installation.md).
- La pregunta se hace una sola vez. Con el arranque automático activado, 20 segundos sin respuesta
  equivalen a *no*.
- Se puede hacer más adelante con S, o en Opciones > Sistema > *Huecos de la flash*.
- Después, las versiones del loader hasta la 1.0.9 no se pueden instalar desde la placa: solo [por
  USB](installation.md#actualizar).

**A partir de entonces** no hay que elegir nada: Enter arranca una versión como siempre, y el loader le
busca un hueco. Seis huecos de 1920 KB son para el loader, ESPectrum, CPCESP y MSPX, con uno libre para la
siguiente versión del loader. Otros dos, mayores, son para los [emuladores adicionales](extra-emulators.md): cada uno
se divide en dos para los pequeños, o se une al otro para un programa de hasta 4544 KB. Se muestran como 6 y 7;
divididos, 6a y 6b, 7a y 7b; y unidos, 6+7.

Si una versión nueva necesita el sitio de otros emuladores, el loader indica cuáles son y pregunta antes.
Su configuración se conserva en la tarjeta.

<img src="../images/slots.png" width="480" alt="Pantalla de los huecos de la flash">

La pantalla de los huecos se abre con S, o en Opciones > Sistema > *Huecos de la flash*. Cada hueco muestra su emulador, su
versión, su tamaño y uno de estos textos:

| Texto | Significado |
|---|---|
| `cargada` | el emulador que arranca ahora |
| `grabada` | otro emulador, listo para arrancar |
| `anterior` | una versión sustituida por otra del mismo emulador: todavía puede arrancar, y su hueco es el primero que se reutiliza |
| `libre` | vacío |
| `reserva` | vacío, y donde se grabará la próxima versión del loader. No es siempre el mismo: después queda libre el que tenía el loader. Si una versión nueva de un emulador lo ocupa antes, la reserva pasa a otro |
| `loader` | el propio loader. Cambia de hueco con cada actualización |

**Administrarlos** es opcional. Enter muestra lo que se puede hacer con el hueco seleccionado:

- **Arrancar su emulador**, sin pasar por el menú.
- **Grabar en él la versión seleccionada en el menú**, para elegir su sitio en lugar de dejarlo al loader.
- **Vaciarlo**, para hacer sitio: cualquiera menos el del loader. No borra ni la imagen ni la configuración de la
  tarjeta, y la del emulador cargado se guarda antes en ella.

El loader reserva siempre un hueco para sus propias actualizaciones.

La [página web](wifi.md#huecos-de-la-flash) también muestra los huecos. El reparto está en [Cómo funciona el
loader](technical.md#placas-con-16-mb).

## Modos de vídeo
El modo se puede seleccionar de tres formas:

1. **Automática, la primera vez** (y siempre que `video=auto`). El loader muestra los modos uno tras
   otro, unos segundos cada uno, primero el típico de un monitor VGA, de una
   tele CRT y de un conversor HDMI, y luego el resto. Se pulsa Enter cuando la imagen se
   ve correctamente. Tras tres vueltas completas sin que se pulse nada, el loader sigue, con el arranque automático
   incluido, en el primero (VGA 400x300 a 60 Hz). Como nadie lo ha elegido, no se guarda (en las opciones aparece
   *auto*), no se pone en los emuladores y la búsqueda se repite la próxima vez que se encienda la placa. Con Enter
   sobre él en la lista de modos se queda guardado.
2. **Con V en el menú, o en Opciones > Vídeo > *Modo de vídeo*.** Se selecciona un modo de la lista y el loader lo prueba. Si la imagen es
   correcta, se pulsa Enter antes de 10 segundos; en caso contrario, vuelve automáticamente al modo
   anterior. Si no se puede guardar `loader.ini`, el modo no se prueba y el menú lo avisa.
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
  ver [Integraciones](emulator-settings.md#integraciones).
- Izquierda y Derecha en la lista cambian para quién es el modo: el menú, o ESPectrum, CPCESP o MSPX, que pueden
  tener cada uno [su propio modo](emulator-settings.md#un-modo-de-vídeo-para-cada-emulador). Ese se guarda con Enter
  y no se prueba.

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
