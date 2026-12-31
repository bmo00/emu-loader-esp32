# Ajustes

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · **Ajustes** · [English](../en/loader-ini.md)

Los ajustes del loader se guardan en `/loader.ini`, en la raíz de la tarjeta. El loader crea el fichero en
el primer arranque y escribe en él los cambios realizados desde las pantallas. También se puede
editar en un ordenador: los comentarios se conservan.

Es un texto en UTF-8; el fin de línea puede ser el de Windows, el de Linux o el de un Mac antiguo. Un fichero
en UTF-16 (el *Unicode* de algunos editores) no se usa ni se modifica: el loader arranca con los ajustes por
defecto y el menú lo indica. Hay que guardarlo de nuevo en UTF-8. Tampoco se usa ni se modifica uno de más de 1 MB.
Mientras siga así, el modo WiFi no se abre.

Si el fichero tiene el atributo de solo lectura, el loader lo respeta: los cambios hechos en la placa solo duran
hasta que se reinicia, y el menú lo avisa.

*Restablecer las opciones*, en [Opciones > Sistema](menu.md#opciones), lo escribe de nuevo con los valores por
defecto y solo conserva los emuladores extra.

La columna *Se cambia desde* indica dónde se puede cambiar cada ajuste, además de en el fichero:

- **O**: las [opciones](menu.md#opciones) del menú.
- **web**: la pestaña *Placa* de la [página web](wifi.md#placa).
- Otra letra: esa tecla del menú.

En los ajustes que solo admiten 0 o 1, 1 es activado y 0 desactivado; también valen `yes`/`no`, `on`/`off` y
`true`/`false`. Un valor que no es válido se ignora. Las mayúsculas no importan.

Los nombres de redes y usuarios y las contraseñas pueden llevar cualquier carácter, incluidos `;`, `#` y los espacios,
así que su valor es todo lo que hay después de `=`: `wifi_ssid= MiRed` empieza por un espacio, y así es como los
escribe el loader. Con un espacio **antes** del `=`, como en `wifi_ssid = MiRed`, los espacios que rodean el valor no
forman parte de él.

## Arranque
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Arranque automático | `autoboot` | segundos antes de arrancar la versión cargada; 0 espera una tecla | 3 | O, web |
| Versión del arranque automático | `default` | `espectrum`, `espectrum/1.4.11`, `cpcesp/CPCESP 0.84.1 alpha`...; vacío: la cargada | vacío | |
| [Teclas numéricas](menu.md#teclas-numéricas) | `key_1` a `key_9` | lo que arranca cada número en el menú, escrito como en `default`; vacío: 1 ESPectrum, 2 CPCESP, 3 MSPX y nada los demás | vacío | N, O, web |
| [Preset de una tecla numérica](emulator-settings.md#presets) | `preset_1` a `preset_9` | el nombre del preset con el que ese número arranca su versión; vacío: ninguno | vacío | web |
| Idioma | `language` | `en`, `es`, `pt`, `it`, `fr`; se pregunta en el [primer arranque](menu.md#primer-arranque). Vacío: como un primer arranque | `en` | O, web |
| Tema | `theme` | los colores de las pantallas: `grafito` (negro y cian), `noche` (azul oscuro y magenta), `grises` (solo grises), `spectrum`, `amstrad`, `msx` | `grafito` | O, web |
| Salvapantallas | `screensaver` | minutos sin actividad antes de que el logo se mueva sobre fondo negro; 0 nunca | 5 | O, web |
| Versiones mostradas | `filter` | `all`, `release`, `rc`, `prerelease`, `beta`, `alpha` | `all` | F, O |
| Fichero de log | `log` | 1 escribe `/loader.log` (también el modo WiFi) | 0 | O, web |
| [Órdenes por el puerto serie](serial.md) | `serial_control` | 1 atiende las órdenes que envía un ordenador por el puerto USB de la placa, desde el siguiente arranque. En la placa ESPectrum el puerto comparte un pin con el teclado: apagado salvo que se use | 0 | web |
| Velocidad de la tarjeta | `sd_khz` | reloj de la tarjeta en kHz, de 400 a 40000 (ESPectrum usa 19000) | 19000 | |

## Vídeo
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| [Modo de vídeo](menu.md#modos-de-vídeo) | `video` | `auto`, `vga384_60`, `vga400_60`, `vga720_60`, `vga384_50`, `vga400_50`, `vga720_50`, `crt384`, `crt384_2e`, `crt768`, `vga720x576_50`, o su número | `auto` | V, O |
| Segundos por modo (búsqueda) | `scan_seconds` | de 2 a 10 | 4 | O, web |
| Imagen, horizontal / vertical (CRT) | `center_x`, `center_y` | de -16 a 16 | 0 | O |
| Sincronismo compuesto en los modos CRT | `csync` | 1 para los [cables de euroconector](#sincronismo-compuesto) que lo necesitan | 0 | O, web |

### Sincronismo compuesto
Algunos cables de euroconector solo usan la patilla de HSync, o mezclan HSync y VSync con una puerta XNOR.
Con `csync=1`, en los modos CRT, los dos pulsos salen juntos por la patilla de HSync (H xor V, activo a
nivel bajo) y la de VSync permanece fija a 1, igual que en ESPectrum.

En los modos VGA, incluido el de 720x576, no tiene uso: no se aplica, y las opciones y la página web lo muestran
desactivado y en gris. El valor de `csync` se conserva para cuando se vuelva a un modo CRT.

Si también está activado `video_sync`, el loader aplica el mismo valor en ESPectrum desde la 1.5 y en CPCESP desde
la 1.0.

## Integraciones
Lo que el loader configura en ESPectrum, CPCESP y MSPX antes de arrancarlos, explicado en
[Integraciones](emulator-settings.md#integraciones). No se aplica a los [emuladores extra](#emuladores-extra).

| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Mismo vídeo en los emuladores | `video_sync` | 1 arranca el emulador en el modo del menú | 1 | O, web |
| [Modo de vídeo de un emulador](emulator-settings.md#un-modo-de-vídeo-para-cada-emulador) | `video_espectrum`, `video_cpcesp`, `video_mspx` | un modo, como en `video`: el emulador arranca siempre en él. Vacío: como el menú | vacío | V, web |
| Entrada de audio | `audio_in` | GPIO de la [entrada de cintas](emulator-settings.md#entrada-de-audio): 0 (ninguno), 34, 39, 26 o 27. No se usa en las placas con toma propia | 0 | O, web |
| Activar al arrancar | `audio_on` | 1 activa la entrada de audio desde el arranque del emulador; 0 no lo modifica | 0 | O, web |
| Detectar la placa | `board_sync` | 1 indica a los emuladores [en qué placa se ejecutan](emulator-settings.md#placa) y cuánta PSRAM tiene; en la ESPectrum+, también la entrada de cintas, el botón de reset y el chip AY | 1 | O, web |
| Configurar DB9 y ratón | `joystick_sync` | 1 selecciona en el emulador el [adaptador DB9](controllers.md#joysticks-db9) o el [ratón PS/2](controllers.md#ratón-ps2) que haya encontrado el loader | 1 | O, web |
| Quitar el mensaje de inicio | `start_msg_off` | 1 quita el [mensaje de inicio](emulator-settings.md#mensaje-de-inicio) de los emuladores; 0 no lo modifica. Necesita `board_sync=1` | 0 | O, web |
| Arrancar sin botón de reset | `reset_button_off` | 1 desactiva el [botón de reset](emulator-settings.md#botón-de-reset) del siguiente emulador que se arranque. Después vuelve automáticamente a 0 | 0 | O, web |

Las [ROMs personalizadas](emulator-settings.md#roms-personalizadas) de ESPectrum también son una integración, pero no
están en `loader.ini`: el loader las guarda en la tarjeta.

## Mandos
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Segundo puerto PS/2 | `ps2_port2` | `auto` lo escucha donde la placa lo tiene libre; `off` no lo usa | `auto` | |
| Bluetooth | `bluetooth` | 1 lo activa en el menú | 1 | O, web |
| Compartir mandos Bluetooth | `bluetooth_share` | 1 [comparte los dispositivos emparejados](controllers.md#compartidos-con-los-emuladores) con los emuladores que tienen Bluetooth. Necesita `bluetooth=1` y una placa con PSRAM | 1 | O, web |

## WiFi
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Red | `wifi_ssid` | la red a la que conectarse; el valor es todo lo que hay después de `=` | vacío | N en el modo WiFi |
| Contraseña de la red | `wifi_password` | comentada: se [guarda en la flash](wifi.md#dónde-se-guarda-la-contraseña). Si se escribe aquí, se usa esta | la de la flash | N en el modo WiFi |
| Tipo de red | `wifi_mode` | `station` se conecta a `wifi_ssid`; `ap` crea la red propia de la placa | `station` | N en el modo WiFi |
| Contraseña de la red propia | `ap_password` | de 8 a 63 caracteres. Comentada: se genera una y se [guarda en la flash](wifi.md#dónde-se-guarda-la-contraseña) | la de la flash | |
| Nombre en la red | `hostname` | la página está en `http://<hostname>.local` | `esp32loader` | |
| WiFi activo en el menú | `wifi_start` | 1 inicia la página y el servidor FTP [detrás del menú](wifi.md). Requiere PSRAM y un chip de revisión 3 | 0 | O, web |
| Distribución del teclado al escribir | `keyboard` | `us`, `uk`, `es`, `it`, `fr`, `de`, `be`, `no`; vacío: según el idioma | vacío | F2 al escribir |
| Carpetas de [Enviar juegos](wifi.md#enviar-juegos) | `folder_spectrum`, `folder_cpc`, `folder_msx`, `folder_roms` | una carpeta de la tarjeta, como `Juegos/MSX`; vacío: `SPECTRUM`, `CPC`, `MSX` y `SPECTRUM/ROMS` | vacío | web |

## FTP
El [servidor FTP](wifi.md#ftp) del modo WiFi.

| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Servidor FTP en el modo WiFi | `ftp` | 1 lo activa | 0 | O, web |
| Usuario | `ftp_user` | hasta 63 caracteres; vacío: cualquiera | vacío | O, web |
| Contraseña | `ftp_password` | comentada: la que se escribe en las opciones o en la página se guarda en la flash de la placa, como la [del WiFi](wifi.md#dónde-se-guarda-la-contraseña). Si se escribe aquí, se usa esta. Sin ninguna, no se pide | la de la flash | O, web |

## Versiones nuevas
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Buscar loader nuevo | `loader_offer` | 1 comprueba solo si hay un loader nuevo, una búsqueda rápida. Si lo hay, la placa y la página lo ofrecen: ENTER lo instala, ESC lo pospone | 1 | O, web |
| Buscar emuladores nuevos | `update_check` | 1 los busca todos al entrar; 0 solo cuando se solicita (U, o *Buscar versiones* en la web) | 0 | O, web |
| Actualizar lista de versiones | `db_update` | 1 descarga la [lista de imágenes conocidas](technical.md#la-lista-en-la-tarjeta) si hay una más reciente; 0 usa solo la incluida en el loader | 1 | O, web |
| Incluir versiones de prueba | `update_channel` | `release`: solo versiones finales; `prerelease`: también las de prueba, del loader y de los emuladores | `release` | O, web |
| Comprobar si son oficiales | `verify` | 1 muestra la [marca de huella](menu.md#huellas-y-origen) de cada imagen | 1 | O, web |
| Repositorio del loader | `update_repo` | `propietario/repo` en GitHub | `bmo00/emu-loader-esp32` | |
| Repositorios de los emuladores | `repo_espectrum`, `repo_cpcesp`, `repo_mspx` | `propietario/repo`; vacío: ninguno | `EremusOne/ESPectrum`, `EremusOne/CPCESP`, vacío | |
| Instaladores web de los emuladores | `web_espectrum`, `web_cpcesp`, `web_mspx` | la dirección del `manifest.json` del instalador web oficial de cada emulador; vacío: no se busca en él | las oficiales, más abajo | |

**Instaladores web.** ESPectrum, CPCESP y MSPX se publican también en su propia web, con un instalador que
graba la placa desde el navegador. El loader consulta en ella la versión publicada y ofrece descargar su imagen, que
guarda como `<emulador>.<versión>.bin`. Estos instaladores no publican un SHA-256 para comprobar la descarga: el
loader comprueba que la imagen ha llegado entera, con su propia suma de control, y la
[huella](menu.md#huellas-y-origen) indica si la imagen es la oficial.

Las direcciones son siempre las oficiales. Si el fichero tiene otra, el loader la corrige al arrancar:

    web_espectrum=https://retroespmachine.com/firmware/espectrum/manifest.json
    web_cpcesp=https://retroespmachine.com/firmware/cpcesp/manifest.json
    web_mspx=https://retroespmachine.com/firmware/mspx/manifest.json

## Emuladores extra
Cualquier otra carpeta de `/.loader/firmwares` aparece en el menú con su nombre. Para darle nombre,
sistema y un origen donde buscar versiones, se añade una línea a `loader.ini`. Se admiten 32, de `extra_emulator1` a
`extra_emulator32`:

    extra_emulator1=<carpeta> | <nombre> | <sistema> | <modelos> | <propietario/repo> | <ficheros> | <instalador web>

| Campo | Contenido |
|---|---|
| `carpeta` | su carpeta en `/.loader/firmwares` (letras, números, `-` y `_`); el único obligatorio |
| `nombre`, `sistema` | se muestran en su tarjeta del menú; el nombre en lugar de un logo |
| `modelos` | los ordenadores que emula, que se desplazan en su tarjeta cuando está seleccionado |
| `propietario/repo` | el repositorio de GitHub de sus releases, para el [modo WiFi](wifi.md) (sus 5 últimas releases) |
| `ficheros` | qué ficheros de cada release se ofrecen, separados por comas. Vacío: los `.bin` y `.zip` cuyo nombre empieza por el del emulador o el de su carpeta y lleva la versión |
| `instalador web` | la dirección del `manifest.json` de su instalador web, como `web_espectrum` |

Cada fichero se guarda como `<nombre>.<etiqueta>.bin`, donde la etiqueta de la release es la versión. Si un
emulador publica varios, se añade `:<sufijo>` para distinguirlos: se guardan como
`<nombre>.<etiqueta>.<sufijo>.bin`.

Por ejemplo, un emulador que publica `firmware.bin` y `firmware_lite.bin` en cada release:

    extra_emulator1=miemu | MiEmu | ZX Spectrum | 48K · 128K | propietario/miemu | firmware.bin, firmware_lite.bin:lite

El loader [guarda y restaura](emulator-settings.md) la configuración de los emuladores extra como la de
los demás, pero no tienen [integraciones](#integraciones): no escribe en ella el modo de vídeo, la placa, el adaptador DB9 ni el Bluetooth. Las
imágenes que no pueden funcionar en la placa se marcan igual que las demás.

**Logo.** Sin logo, la tarjeta muestra el nombre. Se puede añadir desde la [página web](wifi.md#logo)
(*Cambiar logo*, cualquier imagen) o con `tools/make_logo.py <imagen.png> <carpeta> <tarjeta>`; se guarda
como `/.loader/logos/<carpeta>.img`.

[Emuladores extra](extra-emulators.md) recoge emuladores para estas placas con su línea y un logo.

[`tools/loader.ini.example`](../../tools/loader.ini.example) es el fichero con todas las opciones y un
comentario en cada una (en inglés).
