# Modo WiFi y página web

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · **WiFi y página web** · [Ajustes](loader-ini.md) · [English](../en/wifi.md)

En el modo WiFi la placa ofrece una página web para gestionar la tarjeta desde un móvil o un ordenador,
sin sacarla: imágenes de los emuladores, juegos, actualizaciones y ajustes.

<img src="../images/wifi.png" width="480" alt="Pantalla del modo WiFi">

1. Pulsa **W** en el menú. La primera vez, elige tu red y escribe su contraseña ([Red](#red)).
2. Abre la página en un navegador de la misma red, de una de estas formas:
   - escanea con el móvil el código QR de la pantalla;
   - escribe **`http://esp32loader.local`**;
   - si ese nombre no funciona (pasa en algunos móviles Android y algunas redes), escribe la dirección que
     muestra la pantalla.
3. **ESC** en la placa vuelve al menú (también F12 y Ctrl+Alt+Supr).

Teclas en la placa: **N** redes, **U** versiones en GitHub, **X** panel de diagnóstico, **Impr Pant** captura de pantalla.

> **Seguridad.** La página no tiene contraseña: cualquiera en la misma red puede cambiar la tarjeta.
> Úsala en tu propia red, o en la red propia de la placa. La contraseña del WiFi se guarda en texto
> plano en `loader.ini`.

## La página
Está en el idioma del loader. Arriba, el estado de la placa: red, placa, emulador cargado y espacio
libre. Si la placa deja de responder (se está reiniciando, o está fuera de alcance), un aviso lo dice
y la página sigue intentándolo.

### Emuladores
<img src="../images/web.png" width="640" alt="Pestaña Emuladores">

Las imágenes de cada emulador, de la más nueva a la más antigua, cada una como la muestra el
[menú](menu.md#qué-dice-la-pantalla): versión, tipo, *cargada*, de dónde viene y su marca de huella.

**Logo**: el de la tarjeta del menú. *Cambiar logo* acepta cualquier imagen (PNG, JPG...): la página
le quita los márgenes transparentes, la ajusta a 92x28 puntos de los 64 colores del menú y la guarda
como `/.loader/logos/<carpeta>.img`. Va antes que el logo de serie, así que también cambia el de
ESPectrum, CPCESP o MSPX; *Quitar logo* vuelve al de serie. El menú lo muestra la próxima vez que
arranca. Sin logo, la tarjeta muestra el nombre del emulador.

**Para añadir imágenes**: *Subir ficheros*, o suéltalas en cualquier parte de la página, en la
carpeta elegida. Antes de enviar un fichero la página lo reconoce:

| El fichero es | Qué pasa |
|---|---|
| una imagen conocida | se envía enseguida, con su versión como nombre |
| una imagen de otro emulador | la página ofrece enviarla a su pestaña |
| desconocido | espera a *Subir de todos modos* u *Omitir* |

La placa comprueba cada fichero recibido: que es una imagen y que lo escrito en la tarjeta es
exactamente lo que se envió. Si ya hay un fichero con ese nombre, pregunta antes de reemplazarlo.

**En cada imagen**: *Descargar*, y en **⋯**:

| Acción | Qué hace |
|---|---|
| Arrancar | la placa sale del modo WiFi, flashea la versión si hace falta y la arranca, como Enter en el menú. La página deja de responder; reset y W la traen de vuelta |
| Flashear y seguir en WiFi | la placa la flashea y vuelve al modo WiFi, en un minuto más o menos. La página espera y la marca como cargada |
| Renombrar o mover | otro nombre, u otra carpeta |
| Borrar | pregunta antes. La configuración guardada de esa versión se queda en la tarjeta |

No hace falta estar junto a la placa mientras flashea: si la versión aún no tiene configuración,
recibe la de la última versión del mismo emulador.

**Los ficheros zip** se abren como una lista de las imágenes de dentro, que se pueden descargar,
renombrar, borrar o flashear una a una.

<img src="../images/web-zip.png" width="640" alt="Imágenes dentro de un zip">

### Tarjeta SD
<img src="../images/web-sd.png" width="640" alt="Explorador de la tarjeta SD">

Un explorador de toda la tarjeta, para juegos y programas:

- Haz clic en una carpeta para entrar; la ruta de arriba sirve para volver.
- *Subir ficheros aquí* (o suéltalos en la página) y *Carpeta nueva*.
- En cada fichero o carpeta, *Descargar* y en **⋯** *Renombrar o mover* y *Borrar* (una carpeta se
  borra con todo lo que tiene dentro; pregunta antes). Para mover, escribe una ruta desde la raíz de
  la tarjeta, como `Juegos/Spectrum/juego.tap`.
- Junto a cada fichero, los emuladores que lo leen; *Ficheros que lee cada emulador* abre
  [la tabla completa](sd-card.md#juegos-y-programas).

`/.loader`, donde el loader guarda sus ficheros, se puede ver pero no cambiar desde aquí: sus
imágenes se gestionan en *Emuladores*.

### Novedades
<img src="../images/web-versions.png" width="640" alt="Versiones en GitHub">

*Buscar versiones* mira si hay versiones nuevas del loader y de los emuladores, en GitHub y en los
instaladores web de los emuladores (ESPectrum desde la 1.5 y CPCESP desde la 1.0 se publican en ellos).
La pestaña muestra cuántas hay nuevas.

Cada versión sale como *nueva*, *en la tarjeta*, *instalada* o *anterior*, con un enlace a sus notas si
las tiene. *Descargar* la guarda en la carpeta de su emulador, y *Descargar las N nuevas* las baja todas.

- **Versiones sin probar o no compatibles.** Se pueden descargar igualmente, pero la página y la placa
  explican el motivo y preguntan antes. *Descargar las N nuevas* no las incluye.
  - *Sin probar*, en ámbar: el loader todavía no conoce esa versión, normalmente porque es muy nueva.
    Algo puede no funcionar.
  - *No compatible*, en rojo: necesita PSRAM y la placa no tiene, no lee el teclado de la ESPectrum+, o usa
    unas [particiones antiguas](sd-card.md#qué-puede-arrancar).
- Necesita una red con Internet (no la red propia de la placa). Las descargas van a unos 100 KB/s y
  se comprueban con el SHA-256 que da GitHub.
- Solo se encuentran las releases de GitHub y la versión de cada instalador web. Las versiones de
  prueba privadas o de Patreon se suben en *Emuladores*.
- Las versiones de prueba se ofrecen con *Ofrecer versiones de prueba de GitHub*; la búsqueda también
  puede hacerse sola al arrancar el modo WiFi. Las dos cosas están en [Ajustes](loader-ini.md#versiones-nuevas),
  con los repositorios y los instaladores web.

En la placa, **U** muestra la misma lista: Enter descarga una versión y R vuelve a buscar.

<img src="../images/versions.png" width="480" alt="Versiones en GitHub, en la placa">

### Loader
<img src="../images/web-loader.png" width="640" alt="Pestaña Loader">

#### Ajustes
Los [ajustes](loader-ini.md) que tienen *web* en la columna *Se cambia desde*. Se aplican al volver al
menú.

#### Diagnóstico
- **El último fallo**, si uno reinició el loader: dónde ocurrió, un botón para copiarlo, un enlace para
  abrir un informe en GitHub, los ficheros de depuración de esa versión y *Borrar*.
- **El [panel de diagnóstico](menu.md#panel-de-diagnóstico)**, actualizado cada segundo.
- **El log**, que se puede actualizar, descargar o borrar. Solo se escribe con la opción *Escribir el
  fichero de log* activada.
- **Las capturas** hechas con Impr Pant. Un clic amplía una, ↓ la descarga y ✕ la borra.

#### Explorador NVS
Enseña la configuración que guarda cada emulador (en una zona de la flash llamada NVS): la del emulador
cargado en la placa y la copia de cada versión que hay en la tarjeta. *Ver* la muestra y *Comparar* enseña
solo lo que cambia entre dos.

También permite cambiarla:

- Edita un valor en su sitio. Los números se comprueban según su tipo.
- ✕ borra una clave; pulsado otra vez, la conserva.
- La última fila añade una clave: espacio, clave, tipo (de `u8` a `i32`, o `str`) y valor.
- *Guardar* escribe todos los cambios a la vez y *Revertir* los descarta.

Cuándo se aplican los cambios:

| Configuración | Cuándo |
|---|---|
| la del emulador cargado | al momento. Antes se hace una copia, y *Deshacer el último cambio* la recupera |
| la copia de otra versión | al arrancar esa versión. Mientras tanto salen en ámbar, y ↶ quita uno |

Los datos binarios (blobs), como los emparejamientos Bluetooth, no se muestran ni se cambian: solo se ve
su tamaño y el principio de su SHA-256. Las copias anteriores tampoco se pueden cambiar.

#### Actualizar
Pulsa *Instalar* si se ha encontrado una versión nueva en GitHub, o elige el fichero
`loader-<versión>.bin` de una release.

La placa se reinicia dos veces y vuelve en un minuto más o menos. La pantalla y la página muestran los
pasos. **No la apagues mientras tanto**; si se va la corriente, se recupera en el siguiente arranque.

El emulador que estaba cargado se vuelve a grabar al final, con su configuración.

<img src="../images/web-nvs.png" width="640" alt="Dos copias de la configuración de ESPectrum comparadas">

<img src="../images/web-phone.png" width="300" alt="La página en un móvil">

## Red
La primera vez, y con **N**, la placa muestra las redes que hay alrededor:

- **Una red**: pulsa Enter y escribe su contraseña. Tab la muestra u oculta, y F2 cambia la distribución
  del teclado. Sin teclado, se escribe con un joystick o un mando en el teclado de la pantalla:

  | Botón | Acción |
  |---|---|
  | cruceta | moverse por el teclado |
  | A | escribir el carácter, o usar la tecla elegida |
  | B | borrar el último carácter; si no hay nada escrito, volver |
  | START | aceptar |
  | MODE | mostrar u ocultar la contraseña |

  Las teclas especiales son `ABC` (mayúsculas), `#+=` (símbolos), `<-` (borrar), `***` (mostrar u ocultar)
  y `OK`.

  <img src="../images/osk.png" width="480" alt="Teclado en pantalla">
- **Otra red (oculta)**: para redes ocultas; también se escribe el nombre.
- **Red propia (punto de acceso)**: para sitios sin WiFi. La placa crea `esp32loader-XXXX`, muestra
  su contraseña, y la página está en `http://192.168.4.1`.

<img src="../images/networks.png" width="480" alt="Lista de redes">

La elección se guarda en `loader.ini`. Solo se ven las redes de 2,4 GHz: el ESP32 no tiene radio de
5 GHz.

## Notas técnicas
- El nombre `esp32loader.local` se anuncia con mDNS; lo encuentran Windows 10 y posteriores, macOS,
  iOS y Linux con Avahi. `hostname` en `loader.ini` lo cambia.
- El menú y el modo WiFi son el mismo programa, reiniciado para que el WiFi tenga toda la memoria:
  ver [Menú y modo WiFi](technical.md#menú-y-modo-wifi) y [Memoria](technical.md#memoria).
- Cómo se instala una actualización del loader:
  [Actualizaciones del loader](technical.md#actualizaciones-del-loader).
- El modo WiFi no toca la configuración del emulador cargado.
- Qué le pide la página a la placa: [API web](technical.md#api-web).
