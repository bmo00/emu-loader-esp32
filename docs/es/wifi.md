# Modo WiFi y página web

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · **WiFi y página web** · [Ajustes](loader-ini.md) · [English](../en/wifi.md)

En el modo WiFi la placa ofrece una página web para gestionar la tarjeta desde un móvil o un ordenador,
sin extraerla: imágenes de los emuladores, juegos, actualizaciones y ajustes.

<img src="../images/wifi.png" width="480" alt="Pantalla del modo WiFi">

1. Pulsar **W** en el menú. La primera vez, seleccionar la red y escribir su contraseña ([Red](#red)).
   La pantalla muestra cada paso mientras se inicia.
2. Abrir la página en un navegador de la misma red, de una de estas formas:
   - escanear con el móvil el código QR de la pantalla;
   - escribir **`http://esp32loader.local`**;
   - si ese nombre no funciona (ocurre en algunos móviles Android y algunas redes), escribir la dirección
     que muestra la pantalla.
3. **ESC** en la placa vuelve al menú (también F12 y Ctrl+Alt+Supr).

**Con o sin reinicio.** En una placa con PSRAM y un ESP32 de revisión 3 ([cuáles](boards.md#qué-puede-hacer-cada-placa)),
W abre el WiFi como una pantalla más del menú: los mandos Bluetooth siguen conectados y no hay reinicio. ESC apaga el
WiFi. En las demás, W reinicia el loader en el modo WiFi, sin Bluetooth, y ESC lo reinicia de vuelta.

**WiFi siempre activo en el menú.** En esas mismas placas, la opción [*WiFi activo en el menú*](loader-ini.md#wifi)
inicia el WiFi, la página y, si está activado, el FTP detrás del menú, sin pulsar W. Requiere una red ya elegida. Una
marca en el pie lo indica, la tarjeta va más lenta mientras tanto, y se detiene antes de arrancar un emulador. Está
desactivada por defecto.

Teclas en la placa: **N** redes, **U** versiones en GitHub, **X** panel de diagnóstico, **Impr Pant** captura de pantalla.

> **Seguridad.** La página no tiene contraseña: cualquier usuario de la misma red puede modificar la
> tarjeta. Debe usarse en una red de confianza, o en la red propia de la placa. La contraseña del WiFi no
> está en la tarjeta: ver [Dónde se guarda la contraseña](#dónde-se-guarda-la-contraseña).

## La página
Está en el idioma del loader. Arriba, el estado de la placa: red, placa, emulador cargado y espacio
libre, con una barra de lo ocupado. Si la placa deja de responder (se está reiniciando, o está fuera de alcance), se muestra
un aviso y la página sigue intentando la conexión.

Tiene cuatro pestañas, cada una con sus apartados en una segunda fila:

| Pestaña | Apartados |
|---|---|
| [Emuladores](#emuladores) | Versiones, Ajustes, ROMs (ESPectrum) y Logo del emulador elegido |
| [Tarjeta SD](#tarjeta-sd) | Ficheros y Capturas |
| [Novedades](#novedades) | Versiones nuevas y Actualizar el loader |
| [Placa](#placa) | Ajustes, Números 1-9, Huecos (en las placas que los tienen), Copia y Diagnóstico |

### Emuladores
<img src="../images/web.png" width="640" alt="Pestaña Emuladores">

La lista de arriba elige el emulador, y los apartados de debajo tratan de ese.

#### Versiones
Las imágenes de cada emulador, de la más nueva a la más antigua, con los mismos datos que el
[menú](menu.md#información-en-pantalla): versión, tipo, *cargada* o *grabada*, origen y marca de huella.

Encima, la placa, su PSRAM y su teclado, y las versiones de ese emulador que
[no pueden arrancar en ella](boards.md#qué-puede-arrancar) o que arrancan con un aviso, con el motivo.

**Para añadir imágenes**: *Subir ficheros*, o arrastrarlas a cualquier parte de la página; se guardan
en la carpeta seleccionada. Antes de enviar un fichero, la página lo identifica:

| El fichero es | Resultado |
|---|---|
| una imagen conocida | se envía de inmediato, con su versión como nombre |
| una imagen de otro emulador | la página ofrece enviarla a su emulador |
| desconocido | espera a *Subir de todos modos* u *Omitir* |

La placa comprueba cada fichero recibido: que es una imagen y que lo escrito en la tarjeta es
exactamente lo que se envió. Si ya hay un fichero con ese nombre, solicita confirmación antes de reemplazarlo.

**En cada imagen**: *Descargar*, y en **⋯**:

| Acción | Función |
|---|---|
| Arrancar | la placa sale del modo WiFi, flashea la versión si hace falta y la arranca, como Enter en el menú. La página deja de responder; para recuperarla, reset y W |
| Flashear y seguir en WiFi | la placa la flashea y vuelve al modo WiFi, en aproximadamente un minuto. La página espera y la marca como cargada |
| Ocultar en el menú, Mostrar en el menú | la versión deja de salir en el menú de la placa, o vuelve a él; aquí se ve en gris. Ver [Ocultar versiones](menu.md#ocultar-versiones) |
| Renombrar o mover | otro nombre, u otra carpeta |
| Borrar | solicita confirmación. La configuración guardada de esa versión se conserva en la tarjeta |

En una placa con [huecos de la flash](menu.md#huecos-de-la-flash), ambas permiten además elegir el hueco. Con *Automático*
lo elige el loader.

No es necesario estar junto a la placa mientras flashea: si la versión aún no tiene configuración,
recibe la de la última versión del mismo emulador.

**Los ficheros zip** se abren como una lista de las imágenes que contienen, que se pueden descargar,
renombrar, borrar o flashear una a una.

<img src="../images/web-zip.png" width="640" alt="Imágenes dentro de un zip">

#### Explorador NVS
En ESPectrum, CPCESP y MSPX, el apartado *Ajustes* empieza con *Modo de vídeo*: [un modo
propio](emulator-settings.md#un-modo-de-vídeo-para-cada-emulador) para ese emulador, que se guarda en cuanto se elige,
o *Como el menú*.

*Presets* muestra los [presets](emulator-settings.md#presets) del emulador, con las versiones para las que es cada uno.
*Nuevo preset* abre uno para rellenar: su nombre, las versiones para las que es, el modelo de la máquina donde la página
lo conoce (ESPectrum y CPCESP) y sus ajustes, añadidos por nombre o tomados de los de una versión. *Cambiar*,
*Duplicar* y *Borrar* están junto a cada uno.

El apartado *Ajustes* muestra lo que guarda el emulador elegido (en una zona de la flash llamada NVS): su configuración en
la placa, si es el cargado, y la copia de cada una de sus versiones de la tarjeta. *Ver* la muestra y *Comparar* presenta
solo las diferencias entre dos.

También permite modificarla:

- Los valores se editan directamente en la tabla. Los números se comprueban según su tipo.
- ✕ borra una clave; al pulsarlo de nuevo, la conserva.
- La última fila añade una clave: espacio, clave, tipo (de `u8` a `i32`, o `str`) y valor.
- *Guardar* escribe todos los cambios a la vez y *Revertir* los descarta.

Cuándo se aplican los cambios:

| Configuración | Cuándo |
|---|---|
| la del emulador cargado | de inmediato. Antes se hace una copia, y *Deshacer el último cambio* la recupera |
| la copia de otra versión | al arrancar esa versión. Mientras tanto aparecen en ámbar, y ↶ descarta uno |

Los datos binarios (blobs), como los emparejamientos Bluetooth, no se muestran ni se cambian: solo se ve
su tamaño y el principio de su SHA-256. Las copias anteriores tampoco se pueden cambiar.

<img src="../images/web-nvs.png" width="640" alt="Dos copias de la configuración de ESPectrum comparadas">

#### ROMs personalizadas
Solo en ESPectrum, en el apartado *ROMs*: las [ROMs 48K, 128K y TK](emulator-settings.md#roms-personalizadas) con las que
se flashea. *Subir* envía un `.rom` desde el ordenador, *De la tarjeta* elige uno que ya está en ella, y *Quitar*
lo retira.

#### Logo
El de la tarjeta del menú. *Cambiar logo* acepta cualquier imagen (PNG, JPG...): la página
elimina los márgenes transparentes, la ajusta a 92x28 puntos de los 64 colores del menú y la guarda
como `/.loader/logos/<carpeta>.img`. Tiene prioridad sobre el logo de serie, por lo que también
sustituye al de ESPectrum, CPCESP o MSPX; *Quitar logo* recupera el de serie. El menú lo muestra la próxima vez que
arranca. Sin logo, la tarjeta muestra el nombre del emulador.

### Tarjeta SD
<img src="../images/web-sd.png" width="640" alt="Explorador de la tarjeta SD">

#### Ficheros
Un explorador de toda la tarjeta, para juegos y programas:

- Un clic en una carpeta la abre; la ruta superior permite volver.
- *Subir ficheros aquí* (o arrastrarlos a la página) y *Carpeta nueva*.
- En cada fichero o carpeta, *Descargar* y en **⋯** *Renombrar o mover* y *Borrar* (una carpeta se
  borra con todo su contenido, previa confirmación). Para mover, se escribe una ruta desde la raíz de la
  tarjeta, como `Juegos/Spectrum/juego.tap`.
- Junto a cada fichero, los emuladores que lo leen; *Ficheros que lee cada emulador* abre
  [la tabla completa](sd-card.md#juegos-y-programas).

`/.loader`, donde el loader guarda sus ficheros, se puede consultar pero no modificar desde aquí:
sus imágenes se gestionan en *Emuladores*.

##### Enviar juegos
<img src="../images/web-games.png" width="320" alt="Lista de juegos antes de enviarlos, cada uno con su carpeta">

*Enviar juegos*, o soltar los ficheros en la raíz de la tarjeta, pone cada uno en la carpeta del
emulador que lo lee. Está pensado para pocos ficheros pequeños: la tarjeta y el WiFi de la placa mueven
unos 200 KB por segundo, así que una colección entera se copia mejor con un lector de tarjetas.

- Primero sale una lista con cada fichero, su emulador y su carpeta. No se envía nada hasta pulsar
  *Enviar*, y solo va lo que está marcado.
- El emulador se elige por la extensión. Un `.sna` y un `.zip` se miran por dentro, porque los lee más
  de un emulador. Un `.dsk` se pregunta: la respuesta vale para los demás discos de la lista.
- Un `.rom` puede ser un cartucho de MSPX o de CPCESP, o una ROM del Spectrum. La página propone lo
  primero cuando tiene la cabecera de un cartucho de MSX. Una ROM del Spectrum solo se guarda en su
  carpeta: se elige después en [ROMs personalizadas](#roms-personalizadas) con *De la tarjeta*, o en la
  placa.
- Un fichero que no lee ningún emulador se indica y no se marca.
- Con más de 20 ficheros o 10 MB, la lista dice cuánto tardará más o menos.
- Si un fichero ya está, se pregunta: *Reemplazar* u *Omitir*, para ese o para todos.

Las carpetas son `SPECTRUM`, `CPC`, `MSX` y `SPECTRUM/ROMS`. Se cambian en *Carpetas*, en la misma
lista, y se guardan en [`loader.ini`](loader-ini.md#wifi). Los ficheros soltados dentro de una
carpeta se quedan en ella.

#### Capturas
Las hechas con Impr Pant en el menú. Un clic amplía una, ↓ la descarga y ✕ la borra.

### Novedades
<img src="../images/web-versions.png" width="640" alt="Versiones en GitHub">

#### Versiones nuevas
*Buscar versiones* comprueba si hay versiones nuevas del loader y de los emuladores, en GitHub y en los
instaladores web de los emuladores (ESPectrum desde la 1.5 y CPCESP desde la 1.0 se publican en ellos).
La pestaña muestra cuántas hay nuevas.

Cada versión aparece como *nueva*, *en la tarjeta*, *instalada* o *anterior*, con un enlace a sus notas si
las tiene. *Descargar* la guarda en la carpeta de su emulador, y *Descargar las N nuevas* las descarga todas.

- **Versiones sin probar o no compatibles.** Se pueden descargar, pero la página y la placa explican el
  motivo y solicitan confirmación. *Descargar las N nuevas* no las incluye.
  - *Sin probar*, en ámbar: el loader todavía no conoce esa versión, normalmente porque es muy reciente.
    Alguna función puede fallar.
  - *No compatible*, en rojo: necesita PSRAM y la placa no tiene, no lee el teclado de la ESPectrum+, o usa
    unas [particiones antiguas](boards.md#qué-puede-arrancar).
- Necesita una red con Internet (no la red propia de la placa). Las descargas alcanzan unos
  100 KB/s y se comprueban con el SHA-256 que da GitHub. Si una se corta, sigue sola por donde iba;
  tras varios intentos seguidos sin recibir casi nada, se abandona y hay que volver a pedirla.
- GitHub responde a 60 consultas por hora para todos los aparatos de una red juntos, y cada búsqueda gasta una
  por repositorio. Al agotarlas, la página y la placa dicen cuántos minutos faltan; mientras tanto solo se
  miran los instaladores web.
- Solo se encuentran las releases de GitHub y la versión de cada instalador web. Las versiones de
  prueba privadas o de Patreon se suben en *Emuladores*.
- Las versiones de prueba se ofrecen con *Incluir versiones de prueba*; la búsqueda también
  puede ser automática al arrancar el modo WiFi. Las dos cosas están en [Ajustes](loader-ini.md#versiones-nuevas),
  con los repositorios y los instaladores web.

Una versión de un emulador solo es *nueva* si es más moderna que la más moderna de ese emulador que hay en la
tarjeta: con la 1.1 en ella, la 1.0 es *anterior* y no cuenta. Si de un emulador no hay ninguna, solo es nueva la
última. Las anteriores se pueden seguir descargando una a una. Una versión nueva que ofrecen a la vez GitHub y
el instalador web cuenta una sola vez, y la otra sale como *repetida*.

En la placa, **U** busca y después muestra lo que la placa no tiene: un loader más moderno que el actual y las
versiones nuevas de los emuladores, y debajo las anteriores, indicadas como tales. Enter descarga una versión y R
vuelve a buscar. Con dos nuevas o más, *Actualizar todos* las descarga una detrás de otra: antes comprueba que
caben en la tarjeta, sigue si una falla y al final dice cuáles, y ESC lo para sin dejar a medias la que estaba
bajando. No incluye el loader, que necesita reiniciar, ni las versiones sin probar o no compatibles. No se borra
nada de lo que había en la tarjeta.

<img src="../images/versions.png" width="480" alt="Versiones en GitHub, en la placa">

#### Actualizar el loader
Pulsar *Instalar* si se ha encontrado una versión nueva en GitHub, o seleccionar el fichero
`loader-<versión>.bin` de una release.

La placa se reinicia dos veces y vuelve en aproximadamente un minuto. La pantalla y la página muestran
los pasos. **No debe apagarse durante el proceso**; si se interrumpe la alimentación, la actualización se
recupera en el siguiente arranque.

El emulador que estaba cargado se vuelve a grabar al final, con su configuración.

### Placa
<img src="../images/web-loader.png" width="640" alt="Pestaña Placa">

#### Ajustes
Los [ajustes](loader-ini.md) que tienen *web* en la columna *Se cambia desde*. Se aplican al volver al
menú.

#### Números 1-9
Lo que arranca cada [tecla numérica](menu.md#teclas-numéricas) del menú: un emulador y una de sus versiones de la
tarjeta, también las que están dentro de un zip. La primera opción de la lista deja el número sin nada: del 1 al 3
arrancan entonces ESPectrum, CPCESP y MSPX, y los demás nada. Una versión que ya no está en la
tarjeta sale en rojo. Cada cambio se guarda al momento en `loader.ini`.

Si la versión de un número tiene [presets](emulator-settings.md#presets), otra lista elige con cuál arranca. Al elegir
otra versión, el número se queda sin preset.

#### Huecos de la flash
Solo en las placas que [los tienen](menu.md#huecos-de-la-flash): qué hay en cada uno, con su
tamaño. *Arrancar* inicia su emulador y *Vaciar* libera el hueco.

#### Copia
<img src="../images/web-backup.png" width="640" alt="Una copia a punto de restaurarse">

*Descargar una copia* guarda un `.zip` con `loader.ini`, los ajustes de cada versión de cada emulador, incluidos los
de la versión cargada, y sus presets: para llevarlos a otra tarjeta, o para volver atrás después de probar cosas.

- **No incluye ninguna contraseña**: las del WiFi, de la red propia y del FTP se quedan fuera, también cuando están
  escritas en `loader.ini`. En otra placa hay que escribirlas de nuevo.
- Tampoco incluye imágenes, juegos, logos ni ROMs personalizadas.

*Restaurar una copia* lee un zip hecho aquí. La página lo comprueba entero antes y dice cuándo se hizo, en qué placa,
con qué loader y de qué versiones; un fichero cortado o cambiado se rechaza y no se envía nada. Después:

- Se sustituyen los ajustes de las versiones que contiene la copia, y la copia que había de cada una queda como la
  anterior. Los ajustes de las demás versiones no se tocan.
- La placa conserva su red y sus contraseñas.
- *Mantener la imagen de esta placa* deja como están su modo de vídeo, su centrado y su sincronismo compuesto. Viene
  marcada cuando la copia se hizo en otro modelo de placa: una copia de un CRT dejaría sin imagen un monitor VGA.
- No cambia nada hasta que todo está en la tarjeta. Las opciones de `loader.ini` se aplican cuando el menú arranca
  de nuevo.

#### Diagnóstico
- **El último fallo**, si alguno reinició el loader: dónde ocurrió, un botón para copiarlo, un enlace para
  abrir un informe en GitHub, los ficheros de depuración de esa versión y *Borrar*.
- **El [panel de diagnóstico](menu.md#panel-de-diagnóstico)**, actualizado cada segundo.
- **El log**, que se puede actualizar, descargar o borrar. Solo se escribe con la opción *Escribir el
  fichero de log* activada.

<img src="../images/web-phone.png" width="300" alt="La página en un móvil">

## FTP
La tarjeta también se puede usar desde un programa de FTP, como FileZilla o WinSCP, sin que la página web deje de
funcionar. Está **desactivado por defecto**: se activa en *Opciones* del menú, en los [ajustes](#ajustes) de la
página (empieza al momento, sin reiniciar) o con [`ftp=1`](loader-ini.md#ftp). La pantalla del modo WiFi muestra
su dirección.

| En el programa | Valor |
|---|---|
| Protocolo, cifrado | FTP, sin cifrar (sin TLS) |
| Servidor, puerto | `esp32loader.local` o la dirección de la pantalla, 21 |
| Usuario, contraseña | cualquiera (anónimo), salvo que se hayan puesto |
| Modo | pasivo (el habitual) |
| Conexiones simultáneas | 2 con PSRAM, 1 sin ella. No hace falta ajustarlas: cuando no caben más, una que no esté haciendo nada cede su sitio a la nueva |

- **Quién puede entrar.** Es anónimo hasta que se pone un usuario, una contraseña o ambos, en la sección *FTP* de
  las opciones (*Acceso al FTP*: *con usuario*) o en la página. Al volver a anónimo se borran. La contraseña se guarda
  en la flash de la placa y nunca se muestra.
- **Qué se puede modificar:** toda la tarjeta, salvo los ficheros del loader (`/.loader`), que son de solo
  lectura. En la carpeta de cada emulador (`/.loader/firmwares/<emulador>`) solo se admiten sus imágenes: `.bin`,
  `.upg` y `.zip`.
- **Las subidas** se comprueban en la tarjeta antes de sustituir el fichero anterior. Si una se corta, el anterior
  queda como estaba y hay que empezarla de nuevo; las descargas sí pueden continuar donde se quedaron.
- **En placas sin PSRAM** la memoria no permite el FTP y la búsqueda en GitHub a la vez. Una búsqueda desconecta al
  cliente que no esté transfiriendo nada, y espera si hay un fichero en camino.
- Un cliente que no hace nada durante dos minutos se desconecta. La mayoría de los programas vuelven a conectarse
  solos.

> **Seguridad.** El FTP no va cifrado: otros usuarios de la red pueden leer el usuario, la contraseña y los
> ficheros. Debe usarse solo en una red propia, con una contraseña que no se use en ningún otro sitio.

## Red
La primera vez, y con **N**, la placa muestra las redes disponibles:

- **Una red**: se pulsa Enter y se escribe su contraseña. Tab la muestra u oculta, y F2 cambia la distribución
  del teclado. Sin teclado, se escribe con un joystick o un mando en el teclado en pantalla:

  | Botón | Acción |
  |---|---|
  | cruceta | moverse por el teclado |
  | A | escribir el carácter, o usar la tecla seleccionada |
  | B | borrar el último carácter; si no hay nada escrito, volver |
  | START | aceptar |
  | MODE | mostrar u ocultar la contraseña |

  Las teclas especiales son `ABC` (mayúsculas), `#+=` (símbolos), `<-` (borrar), `***` (mostrar u ocultar)
  y `OK`.

  <img src="../images/osk.png" width="480" alt="Teclado en pantalla">
- **Otra red (oculta)**: para redes ocultas; también se escribe el nombre.
- **Red propia (punto de acceso)**: para lugares sin WiFi. La placa crea `esp32loader-XXXX`, muestra
  su contraseña, y la página está en `http://192.168.4.1`.

<img src="../images/networks.png" width="480" alt="Lista de redes">

La red elegida se guarda en `loader.ini`, sin su contraseña. Solo se ven las redes de 2,4 GHz: el ESP32 no tiene radio de
5 GHz.

### Dónde se guarda la contraseña
En la flash de la placa, en la partición del loader, y no en `loader.ini`. Lo mismo ocurre con la contraseña
de la red propia.

- **Para guardarla en `loader.ini`**, se quita el `;` de `;wifi_password=` (o de `;ap_password=`) y se escribe
  después del `=`. Se usa esa, y permanece en el fichero.
- **Hay que volver a escribirla** si la tarjeta se usa en otra placa, o tras una instalación que borre toda la
  flash.
- **No está cifrada.** Quien tenga la placa y un cable USB puede leer la flash, y una copia completa de la
  placa incluye la contraseña: no debe compartirse.
- **Al actualizar desde la 1.0.7 o anterior**, el primer arranque pasa las contraseñas de `loader.ini` a la
  flash.

## Notas técnicas
- El nombre `esp32loader.local` se anuncia con mDNS; lo encuentran Windows 10 y posteriores, macOS,
  iOS y Linux con Avahi. `hostname` en `loader.ini` lo cambia.
- El menú y el modo WiFi son el mismo programa, reiniciado para que el WiFi tenga toda la memoria:
  ver [Menú y modo WiFi](technical.md#menú-y-modo-wifi) y [Memoria](technical.md#memoria).
- Cómo se instala una actualización del loader:
  [Actualizaciones del loader](technical.md#actualizaciones-del-loader).
- El modo WiFi no modifica la configuración del emulador cargado.
- Peticiones de la página a la placa: [API web](technical.md#api-web).
