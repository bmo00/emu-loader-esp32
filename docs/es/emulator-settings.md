# Configuración de los emuladores

[README](../../README.es.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Ajustes](loader-ini.md) · [Cómo funciona el loader](technical.md) · [English](../en/emulator-settings.md)

Cada emulador guarda en la placa su propia configuración: modelo, vídeo, joysticks... El loader conserva la
de cada versión por separado y puede ajustar algunas opciones automáticamente.

## Integraciones
Lo que el loader configura en ESPectrum, CPCESP y MSPX antes de arrancarlos, para que no haya que hacerlo en el
menú de cada uno. Están en la sección *Integraciones* de las [opciones](menu.md#opciones), excepto la
de Bluetooth, que está en la sección *Bluetooth*, y cada una se puede desactivar.

| Integración | Qué recibe el emulador | Emuladores |
|---|---|---|
| [Mismo vídeo en los emuladores](#vídeo) | el modo de vídeo del menú, y el sincronismo compuesto | los tres; el sincronismo, ESPectrum 1.5 y CPCESP 1.0 |
| [Entrada de audio](#entrada-de-audio) | el GPIO de la entrada de cintas y, si se elige, activada desde el arranque | ESPectrum desde la 1.4.pr6, CPCESP desde la 1.0.rc1 |
| [Detectar la placa](#placa) | la placa y su PSRAM; en la ESPectrum+, también la entrada de cintas, el botón de reset y el chip AY | ESPectrum desde la 1.4.pr6, CPCESP desde la 1.0.rc1, MSPX |
| [Configurar DB9 y ratón](#adaptador-db9-y-ratón) | el adaptador DB9 o el ratón PS/2 que ha encontrado el loader | ESPectrum desde la 1.4, CPCESP desde la 1.0.rc2, MSPX |
| [Compartir mandos Bluetooth](#bluetooth) | los mandos, teclados y ratones emparejados | ESPectrum 1.5, MSPX |
| [Quitar el mensaje de inicio](#mensaje-de-inicio) | el mensaje, como ya mostrado | ESPectrum desde la 1.2, CPCESP, MSPX |
| [Arrancar sin botón de reset](#botón-de-reset) | ningún botón de reset, una sola vez | ESPectrum desde la 1.4.11, CPCESP desde la 1.0.rc1, MSPX |
| [ROMs personalizadas](#roms-personalizadas) | hasta tres ROMs, al flashearlo | ESPectrum |

- **Los [emuladores extra](extra-emulators.md) no tienen integraciones.** El loader no configura nada en ellos
  automáticamente: solo guarda y restaura sus ajustes. El vídeo, la placa o los mandos se eligen en el menú de cada uno.
- **Son ajustes del emulador, no pines.** Excepto las ROMs, el loader escribe las mismas opciones que se cambian en el
  menú del emulador. Solo dos contienen un número de GPIO: la entrada de cintas y el botón de reset.

En los apartados siguientes, entre paréntesis, el nombre que tiene cada dato en la configuración del emulador.

### Vídeo
Con *Mismo vídeo en los emuladores*, el emulador arranca en el modo de vídeo del menú
(`videomode`). La equivalencia está en [esta tabla](#modo-de-vídeo-escrito-para-cada-modo-del-menú).

Si el menú está en un modo CRT, ESPectrum desde la 1.5 y CPCESP desde la 1.0 reciben también su
[sincronismo compuesto](loader-ini.md#sincronismo-compuesto) (`csync`).

#### Un modo de vídeo para cada emulador
ESPectrum, CPCESP y MSPX pueden tener cada uno su modo, por ejemplo uno en un monitor VGA y otro en un televisor CRT.
Un emulador con modo propio arranca siempre en él, sea cual sea el del menú y con *Mismo vídeo en los emuladores*
activado o no. Los demás siguen como se explica arriba.

- **En la placa**: en la lista de modos de vídeo (V), Izquierda y Derecha cambian para quién es el modo: el menú,
  ESPectrum, CPCESP o MSPX. En un emulador, Enter guarda el modo, que queda en verde, y *Como el menú* se lo quita.
- **En la página web**: *Modo de vídeo*, en la pestaña *Emuladores*, apartado *Ajustes*.
- **En `loader.ini`**: `video_espectrum`, `video_cpcesp` y `video_mspx`, con los valores de `video`; vacío, como el
  menú.

<img src="../images/video-own.png" width="480" alt="Modo de vídeo de un emulador">

El menú no cambia su imagen para esto, así que **el modo de un emulador no se prueba antes**. Con un modo que la
pantalla no muestre, el emulador arranca en negro: se reinicia la placa y se vuelve a cambiar el modo en el loader.

El sincronismo compuesto se le pasa al emulador solo cuando su modo es CRT. Un emulador que vuelve a *Como el menú*
conserva el último modo escrito en su configuración hasta que lo cambie el loader o su propio menú.

### Entrada de audio
Para cargar cintas desde un reproductor o un móvil. Son dos opciones:

- **Entrada de audio** (`audio_in`): el GPIO al que está conectado el [circuito](boards.md#circuito-de-entrada-de-audio)
  (`AudioInGPIO`). En la TTGO VGA32 y la Olimex se elige entre 34, 39, 26 y 27. En una placa con toma propia no hay
  nada que elegir: 3 en la ESPectrum, 36 en la ESPectrum+ y 34 en la RobGo-RG+. Con *no*, el emulador conserva el suyo.
- **Activar al arrancar** (`audio_on`): el emulador escucha la entrada desde el principio (`AudioInMode`). Sin
  marcar, el loader no cambia ese ajuste: se activa y se desactiva con Mayús+F2 dentro del emulador.

Después se escribe `LOAD ""` (o `RUN"` en CPCESP) y se pone en marcha el reproductor.

- **Con una cinta insertada** en el emulador, la entrada de audio no se usa.
- **Probada** con una cinta real en una ESPectrum+, con ESPectrum 1.5. El circuito de las otras placas no se ha
  probado.
- **Solo funciona al 100 % de velocidad**: mientras está activada no hay turbo.
- **En una placa ESPectrum**, mientras está activada no funciona una columna del teclado en ESPectrum ni en CPCESP, porque comparte
  el GPIO 3. Es mejor activarla solo para cargar.
- **GPIO 26 y 27** son el segundo puerto PS/2: al elegir uno, el loader deja de usar ese puerto desde el siguiente
  arranque.
- El loader no escribe un GPIO que el emulador ya use para su botón de reset o su segundo dispositivo PS/2.

`AudioInMode` se escribe como lo guarda cada versión: el texto `true` (ESPectrum de la 1.4.pr6 a la 1.5.pr3) o el número 1
(ESPectrum desde la 1.5.pr4, CPCESP). MSPX no lee la entrada de audio.

### Placa
Con *Detectar la placa* (`board_sync`), el emulador recibe la placa en la que se ejecuta y no necesita
preguntarla. Según ella elige los [pines](boards.md#referencia-de-gpio) que usa: tarjeta, sonido, segundo puerto
PS/2 y teclado de la placa. Los de vídeo son los mismos en todas. Sin esta opción, algunas versiones pueden arrancar
con la imagen desincronizada o sin teclado.

| Dato | Qué se escribe | En qué versiones |
|---|---|---|
| Placa (`Board`) | 0 TTGO VGA32, 1 Olimex, 2 ESPectrum sin PSRAM, 3 ESPectrum con PSRAM, 4 ESPectrum+ | ESPectrum desde la 1.4.pr6, CPCESP desde la 1.0.rc1, MSPX |
| PSRAM en KB (`psram_size`) | la que tiene la placa | ESPectrum desde la 1.4.pr6.11, MSPX |

- En una ESPectrum o ESPectrum+ el loader siempre escribe la placa. En las demás, solo si el emulador
  todavía no tiene ninguna elegida, o tiene una con la tarjeta en otro pin (los ajustes de una ESPectrum+ en
  una TTGO VGA32).
- La RobGo-RG+ no se escribe: la detecta o la pregunta el emulador.
- Una Olimex sin nada en su segundo puerto PS/2 también podría ser una RobGo-RG+. ESPectrum desde la 1.5.rc6 y CPCESP
  preguntan entonces la placa en su primer arranque; en las demás versiones se escribe la Olimex.
- Una RobGo-RG se toma por una TTGO VGA32 y se escribe como tal. Para elegirla en el emulador, hay que desactivar
  *Detectar la placa* y borrar la configuración de esa versión (Supr en el menú): la vuelve a preguntar.
- Una ESPectrum+ se escribe como 3 si esa versión no lee su teclado.

Junto con la placa, escribe los mismos valores que el propio emulador asignaría para ella:

| Placa | Valores |
|---|---|
| ESPectrum, ESPectrum+ | su único puerto PS/2 queda abierto para un teclado o un adaptador DB9 (`PS2Dev2` 1). El teclado de la placa no depende de este valor, sino de `Board` |
| ESPectrum+ | botón de reset en el GPIO 34 (`rst_button`; en CPCESP es fijo y no tiene ajuste), entrada de cintas en el 36 (`AudioInGPIO`) y, en ESPectrum 1.5 y CPCESP, su chip AY (`ayConfig` 1) |
| las demás | 0 en todos, en ESPectrum desde la 1.5.rc6 y en CPCESP |

### Adaptador DB9 y ratón
Con *Configurar DB9 y ratón*, si el loader ha encontrado uno de los dos, lo selecciona
como *Segundo disp. PS/2* del emulador (`PS2Dev2`: 1 adaptador, 2 ratón). Solo cambia ese ajuste si estaba en
*Ninguno* o en el otro de los dos.

Con un ratón, también activa el del emulador si estaba desactivado: Kempston en ESPectrum desde la 1.4.pr2
(`Mouse` 1) y AMX en CPCESP (`mouse` 1). MSPX no tiene ratón.

Funciona en ESPectrum, CPCESP desde la 1.0.rc2 y MSPX desde la 0.1.

### Botón de reset
*Arrancar sin botón de reset* es para una placa que **se reinicia una y otra vez** dentro de un
emulador. Ocurre cuando el emulador tiene el botón asignado a un pin sin conexión, que lee como
pulsado de forma permanente.

La opción arranca el siguiente emulador sin botón (`rst_button` 0) y después se desactiva automáticamente.
Funciona en ESPectrum desde la 1.4.11, CPCESP desde la 1.0.rc1 y MSPX.

En CPCESP no tiene efecto en la ESPectrum+, la RobGo-RG ni la RobGo-RG+: su botón es fijo y está siempre activo.

### Mensaje de inicio
Los emuladores muestran al arrancar su logo, un enlace a Patreon y una cuenta atrás de unos segundos, hasta
que se ha mostrado una vez. Con *Quitar el mensaje de inicio* (`start_msg_off`) se omite.

El loader escribe `StartMsg` tal como lo guarda cada versión: el texto `false` (ESPectrum de la 1.2 a la
1.5.pr3, CPCESP) o el número 0 (ESPectrum desde la 1.5.pr4, MSPX). ESPectrum lo tiene desde la 1.2. CPCESP y
MSPX deben haber arrancado antes una vez.

### Bluetooth
Con *Compartir mandos Bluetooth*, ESPectrum 1.5 y MSPX 0.1 reciben los dispositivos
emparejados y los tienen ya asignados: ver [Compartidos con los
emuladores](controllers.md#compartidos-con-los-emuladores). Los detalles, en [Emparejamientos
Bluetooth](technical.md#emparejamientos-bluetooth).

En una placa sin PSRAM el loader apaga siempre el Bluetooth del emulador, porque ninguno puede usarlo sin
ella.

## ROMs personalizadas
ESPectrum puede usar una ROM del usuario en lugar de las de sus máquinas. Su propia opción de flashear una ROM
no funciona con el loader (_Problem flashing ROM. Code = 261_), porque necesita una [segunda partición de
programa](technical.md#mapa-de-la-flash) que aquí no existe. En su lugar, el loader incluye las ROMs al flashear
ESPectrum.

<img src="../images/custom-roms.png" width="480" alt="Pantalla de ROMs personalizadas">

1. Pulse R en el menú, o abra *ROMs personalizadas* en la sección Integraciones de las opciones.
2. Elija un hueco y pulse Enter: el explorador muestra las carpetas y los ficheros `.rom` de la tarjeta. Supr, o
   *(ninguna)* en el explorador, quita la ROM. La [página web](wifi.md#roms-personalizadas) permite lo mismo, y además
   enviar una ROM desde el ordenador.
3. Arranque ESPectrum desde el menú. Se vuelve a flashear, solo la parte que cambia, si las ROMs no son las que
   ya tiene.
4. En ESPectrum, elija la ROM *Custom*.

| Hueco | Tamaño de la ROM | Versiones de ESPectrum |
|---|---|---|
| 48K | hasta 16 KB | desde la 1.0.4 |
| 128K | 32 KB, o 16 KB | desde la 1.0.4 |
| TK | hasta 16 KB | desde la 1.3 |

- Las ROMs son las mismas para todas las versiones. Una que no tenga el hueco de una ROM arranca sin ella, y el
  loader lo indica al flashear esa versión.
- El loader guarda su propia copia: el fichero original se puede mover o borrar.
- La imagen de ESPectrum de la tarjeta no cambia, ni su marca de huella.
- Una ROM 128K de 16 KB es solo la primera mitad, el menú y el editor. El loader la completa con el BASIC 48 del
  Spectrum 128K, igual que ESPectrum, y la pantalla muestra entonces *16 KB + BASIC 48*. Ese BASIC lo toma de
  cualquier imagen de ESPectrum de la tarjeta, desde la 1.0, al elegir la ROM, y tarda unos segundos.
- Un nombre que no cabe en su fila se muestra con `~` en lugar de la parte central. En la fila seleccionada se
  desplaza, para mostrarlo entero.
- Una ROM que use TR-DOS al arrancar, como la GLUK en el hueco 128K, puede dejar la pantalla en negro en ESPectrum
  1.5 si *Interfaz de disco* está en *DivIDE sin firmware (+3e)*, porque TR-DOS no responde en ese caso. Para esa
  ROM debe ponerse en *Desactivada*.

<img src="../images/custom-roms-explorer.png" width="480" alt="Explorador de la tarjeta para una ROM personalizada">

## Presets
Un preset es una lista corta de ajustes con nombre: «128K en español», «6128», «48K con scanlines»... No es una copia
entera de la configuración: solo se escriben los valores que nombra, sobre los ajustes de la versión que se arranca con
él.

- **Se hacen en la página web**, pestaña *Emuladores*, parte *Ajustes*, de dos maneras que se pueden mezclar: eligiendo
  el **modelo** de la máquina (ESPectrum: el modelo y su ROM; CPCESP: 464, 664 o 6128), y **tomando ajustes** de los de
  una versión, marcando los que entran. Cualquier otro ajuste se puede añadir por su nombre. *Cambiar* abre uno de
  nuevo, también para darle otro nombre; *Duplicar* hace una copia, que puede ser para otras versiones; *Borrar* lo
  quita.
- **Para las versiones de una línea**: las que coinciden en sus dos primeros números. Un preset hecho para la 1.5 sirve
  para 1.5.rc1, 1.5.rc2 y 1.5, y no se ofrece a la 1.4 ni a la 1.6, donde los ajustes pueden tener otros nombres o
  valores. Una copia llevada a otra línea se escribe donde esa línea guarda sus ajustes.
- **Se usan en el menú** con [P o Mayús+Enter](menu.md#presets), o con una [tecla numérica](menu.md#teclas-numéricas)
  que tenga uno.
- **Se queda aplicado.** Después de arrancar con un preset, los ajustes de esa versión conservan lo que escribió.
- **Lo que el loader escribe antes de arrancar** (modo de vídeo, adaptador DB9, Bluetooth) va por encima del preset.

Se guardan en `/.loader/presets/<emulador>.txt`, y la [copia](wifi.md#copia) los incluye.

Tres cosas evitan que un preset deje la configuración en mal estado:

- Un ajuste que la versión ya tiene con otro tipo de valor (un número donde el preset trae un texto) se deja como está,
  y el registro lo indica.
- La copia de los ajustes hecha antes de flashear sigue ahí: también se conserva la anterior, y Suprimir en el menú
  empieza con la configuración vacía.
- Un preset cuyo fichero tiene una línea que no es un ajuste no se usa, y el menú lo indica.

El emulador tiene que conocer el modelo que nombra un preset: una versión antigua puede no tener uno que sí tiene otra
más nueva.

## Guardada para cada versión
- **Se guarda y se restaura automáticamente.** Antes de flashear otra versión, el loader copia la configuración a la
  tarjeta, en `/.loader/settings/<emulador>/<versión>/`. Al volver a arrancar esa versión, la recupera.
- **Una versión nueva puede heredar la anterior.** El loader ofrece copiar la configuración de la última
  versión usada de ese emulador si es más antigua y sus dos primeros números coinciden: de la 1.5.rc5 a
  la 1.5.rc6, pero no al revés ni de la 1.4 a la 1.5. Tampoco se ofrece a CPCESP 1.0 la configuración de sus
  versiones de prueba.
- **Para borrarla**, se pulsa Supr en el menú (*Borrar configuración*) sobre esa versión.
- **Si una copia se daña**, se usa la anterior, que siempre se conserva. Si ninguna es válida, el
  loader solicita confirmación antes de arrancar con la configuración vacía.

## Referencia
### Dónde guarda su configuración cada emulador
La configuración está en la partición NVS de la flash, en un espacio del emulador:

| Emulador | Versiones | Espacio |
|---|---|---|
| ESPectrum | de la 1.1 a la 1.4.x | `storage` |
| ESPectrum | 1.5 | `espectrum` |
| CPCESP | de la 0.84.1 a la 0.90.pr4 | `storage` |
| CPCESP | 0.90.pr5 y posteriores | `cpcesp` |
| MSPX | todas | `espectrum` |

### Modo de vídeo escrito para cada modo del menú
`videomode` es un entero de 8 bits sin signo:

| Modo del menú | CPCESP desde la 1.0.rc2 | CPCESP de la 0.84.1 a la 1.0.rc1 | CPCESP de la 0.90.pr4 a la pr8 | ESPectrum, MSPX |
|---|---|---|---|---|
| 0 VGA 384x288 60Hz | 0 | 0 | 0 | 0 |
| 1 VGA 400x300 60Hz | 1 | 1 | 1 | 0 |
| 2 VGA 720x288 60Hz | 2 | 2 | 0 | 0 |
| 3 VGA 384x288 50Hz | 3 | 3 | 3 | 1 |
| 4 VGA 400x300 50Hz | 4 | 4 | 4 | 1 |
| 5 VGA 720x288 50Hz | 5 | 5 | 3 | 1 |
| 6 CRT 384x288 50Hz | 6 | 6 | sin cambiar | 2 |
| 7 CRT 384x288 50Hz | 7 | 7 | sin cambiar | 2 |
| 8 CRT 768x288 50Hz | 8 | 8 | sin cambiar | 2 |
| 9 VGA 720x576 50Hz | 9 | 5 | 3 | 1 |

- **ESPectrum y MSPX**: 0 es VGA a 60 Hz; 1, VGA a la frecuencia de la máquina emulada (50 Hz, o 60 Hz en
  las NTSC); 2, CRT a 15 kHz. La resolución es otra opción suya que el loader no cambia (`asp169` en
  ESPectrum: 4:3 320x240 o 16:9 360x200).
- **CPCESP de la 0.90.pr4 a la pr8** solo muestra 384x288 y 400x300 en VGA. Los modos anchos pasan a 384x288
  y los CRT no se cambian.
- **CPCESP 0.84** tiene otra tabla de modos y no se modifica.

### Notas por emulador
- **ESPectrum antes de la 1.4.11** a veces arranca en VGA aunque esté seleccionado el modo CRT. En ese caso, se
  pulsa 3+Q varias veces en el teclado PS/2 mientras arranca. El menú lo avisa antes de arrancar una de estas
  versiones en CRT. El motivo: puede detectar un teclado ZX que no existe y leer en él la combinación 1+Q,
  que guarda el modo VGA.
- **CPCESP** ignora toda su configuración, incluido el modo de vídeo, si le falta el modelo de CPC (`arch`).
  Cuando falta, el loader también lo escribe, siempre que escriba algún otro ajuste: el último modelo usado en CPCESP,
  o `6128`.
- **CPCESP 1.0** arranca con su modelo preferido, que es el 464 mientras no se elija otro en su menú. Empieza con la
  configuración limpia: no se le ofrece la de sus versiones de prueba.
- **ESPectrum 1.5** empieza con la configuración limpia: no se le ofrece la de las versiones 1.4.
- **MSPX** lleva una BIOS libre (C-BIOS 0.29). Para usar una BIOS de MSX (BIOS + BASIC, 32 KB), se copia
  en `/.mspx/rom/` con el nombre que corresponda:

  | Versión de MSPX | BIOS | ROM de extensión (opcional, 16 KB) |
  |---|---|---|
  | desde la 0.1, PAL | `msx1p.rom` | `msx1p_extra.rom` |
  | desde la 0.1, NTSC | `msx1n.rom` | `msx1n_extra.rom` |
  | 0.27.683 | `msx.rom` | |

### Teclas pulsadas al encender, en los emuladores
Eligen el modo de vídeo del propio emulador, cuando no hay imagen:

| Emulador | Número | Letra |
|---|---|---|
| CPCESP | resolución: 1 384x288, 2 400x300, 3 720/768 de ancho (4+W: 720x576) | Q VGA 60 Hz, W VGA 50 Hz, E CRT |
| ESPectrum | 1 VGA 60 Hz, 2 VGA 50 Hz, 3 CRT | Q 4:3, W 16:9 |
| MSPX | 1 VGA 60 Hz, 2 VGA 50 Hz (60 Hz en NTSC; desde la 0.27.683.1), 3 CRT (desde la 0.1); 320x240 | Q |

ESPectrum, CPCESP 1.0 y MSPX 0.1 también borran toda su configuración con 0+Z.
