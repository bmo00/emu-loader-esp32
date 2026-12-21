# Ajustes

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · [Mandos](controllers.md) · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · **Ajustes** · [English](../en/loader-ini.md)

Los ajustes del loader se guardan en `/loader.ini`, en la raíz de la tarjeta. El loader crea el fichero en
el primer arranque y escribe en él lo que cambias desde las pantallas. También puedes editarlo en un
ordenador: los comentarios se conservan.

La columna *Se cambia desde* dice dónde se puede cambiar cada ajuste, además de en el fichero:

- **O**: las [opciones](menu.md#opciones) del menú.
- **B**: la [pantalla de Bluetooth](controllers.md#bluetooth).
- **web**: la pestaña *Loader* de la [página web](wifi.md#loader).
- Otra letra: esa tecla del menú.

En los ajustes que solo valen 0 o 1, 1 es activado y 0 desactivado.

## Arranque
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Arranque automático | `autoboot` | segundos antes de arrancar la versión cargada; 0 espera una tecla | 3 | O, web |
| Versión del arranque automático | `default` | `espectrum`, `espectrum/1.4.11`, `cpcesp/CPCESP 0.84.1 alpha`...; vacío: la cargada | vacío | |
| Idioma | `language` | `en`, `es`, `pt`, `it`, `fr`; se pregunta en el [primer arranque](menu.md#primer-arranque) | `en` | O, web |
| Tema | `theme` | los colores de las pantallas: `grafito` (negro y cian), `noche` (azul oscuro y magenta), `grises` (solo grises), `spectrum`, `amstrad`, `msx` | `grafito` | O, web |
| Salvapantallas | `screensaver` | minutos sin tocar una tecla antes de que el logo se mueva sobre fondo negro; 0 nunca | 5 | O, web |
| Versiones mostradas | `filter` | `all`, `release`, `rc`, `prerelease`, `beta`, `alpha` | `all` | F |
| Verificar firmwares | `verify` | 1 muestra la [marca de huella](menu.md#huellas-y-origen) de cada imagen | 1 | O, web |
| Escribir el fichero de log | `log` | 1 escribe `/loader.log` (también el modo WiFi) | 0 | O, web |
| Velocidad de la tarjeta | `sd_khz` | reloj de la tarjeta en kHz, de 400 a 40000 (19000 es lo que usa ESPectrum) | 19000 | |

## Vídeo
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| [Modo de vídeo](menu.md#modos-de-vídeo) | `video` | `auto`, `vga384_60`, `vga400_60`, `vga720_60`, `vga384_50`, `vga400_50`, `vga720_50`, `crt384`, `crt384_2e`, `crt768`, `vga720x576_50`, o su número | `auto` | V |
| Segundos por modo (búsqueda de vídeo) | `scan_seconds` | de 2 a 10 | 3 | O, web |
| Imagen, posición horizontal / vertical (CRT) | `center_x`, `center_y` | de -16 a 16 | 0 | O |
| Aplicar el modo de vídeo a los emuladores | `video_sync` | 1 arranca el emulador en el modo del menú | 1 | O, web |
| Sincronismo compuesto en los modos CRT | `csync` | 1 para los [cables de euroconector](#sincronismo-compuesto) que lo necesitan | 0 | O, web |

### Sincronismo compuesto
Algunos cables de euroconector solo usan la patilla de HSync, o mezclan HSync y VSync con una puerta XNOR.
Con `csync=1`, en los modos CRT, los dos pulsos salen juntos por la patilla de HSync (H xor V, activo a
nivel bajo) y la de VSync se queda fija a 1, como hace ESPectrum.

Si también está activado `video_sync`, el loader pone lo mismo en ESPectrum desde la 1.5 y en CPCESP desde
la 1.0.

## Mandos
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Activar adaptador DB9 o ratón en emuladores | `joystick_sync` | 1 deja seleccionado en el emulador el [adaptador DB9](controllers.md#joysticks-db9) o el [ratón PS/2](controllers.md#ratón-ps2) que haya encontrado el loader | 1 | O, web |
| Desactivar el botón de reset (una vez) | `reset_button_off` | 1 desactiva el [botón de reset](emulator-settings.md#botón-de-reset) del siguiente emulador que arranques. Después vuelve solo a 0 | 0 | O, web |
| Indicar la placa a los emuladores | `board_sync` | 1 dice a los emuladores [en qué placa están](emulator-settings.md#placa) y cuánta PSRAM tiene | 1 | O, web |
| Emuladores sin mensaje de inicio | `start_msg_off` | 1 quita el [mensaje de inicio](emulator-settings.md#mensaje-de-inicio) de los emuladores; 0 lo deja como esté. Necesita `board_sync=1` | 0 | O, web |
| Segundo puerto PS/2 | `ps2_port2` | `auto` lo escucha donde la placa lo tiene libre; `off` lo deja en paz | `auto` | |
| Bluetooth | `bluetooth` | 1 lo enciende en el menú | 1 | B, web |
| Compartir emparejamientos con emuladores | `bluetooth_share` | 1 [comparte los dispositivos emparejados](controllers.md#compartidos-con-los-emuladores) con los emuladores que tienen Bluetooth. En placas sin PSRAM no se aplica | 1 | B, web |

## WiFi
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Red | `wifi_ssid`, `wifi_password` | la red a la que conectarse; el valor es todo lo que hay después de `=` | vacío | N en el modo WiFi |
| Tipo de red | `wifi_mode` | `station` se conecta a `wifi_ssid`; `ap` crea la red propia de la placa | `station` | N en el modo WiFi |
| Contraseña de la red propia | `ap_password` | de 8 a 63 caracteres; si está vacía se inventa una | vacío | |
| Nombre en la red | `hostname` | la página está en `http://<hostname>.local` | `esp32loader` | |
| Distribución del teclado al escribir | `keyboard` | `us`, `uk`, `es`, `it`, `fr`, `de`, `be`, `no`; vacío: según el idioma | vacío | F2 al escribir |

## Versiones nuevas
| Ajuste | En `loader.ini` | Valores | Por defecto | Se cambia desde |
|---|---|---|---|---|
| Buscar una versión nueva del loader al entrar en el modo WiFi | `loader_offer` | 1 mira solo si hay un loader nuevo, que es rápido. Si lo hay, la placa y la página lo ofrecen: ENTER lo instala, ESC lo deja | 1 | O, web |
| Buscar también versiones nuevas de los emuladores al entrar en el modo WiFi | `update_check` | 1 lo busca todo al entrar; 0 solo cuando lo pides (U, o *Buscar versiones* en la web) | 0 | O, web |
| Actualizar la lista de versiones conocidas (huellas) con cada búsqueda | `db_update` | 1 descarga la [lista de imágenes conocidas](technical.md#la-lista-en-la-tarjeta) si hay una más nueva; 0 usa solo la que lleva el loader | 1 | O, web |
| Incluir versiones de prueba | `update_channel` | `release`: solo versiones finales; `prerelease`: también las de prueba, del loader y de los emuladores | `release` | O, web |
| Repositorio del loader | `update_repo` | `propietario/repo` en GitHub | `bmo00/emu-loader-esp32` | |
| Repositorios de los emuladores | `repo_espectrum`, `repo_cpcesp`, `repo_mspx` | `propietario/repo`; vacío: ninguno | `EremusOne/ESPectrum`, `EremusOne/CPCESP_alpha`, vacío | |
| Instaladores web de los emuladores | `web_espectrum`, `web_cpcesp`, `web_mspx` | la dirección del `manifest.json` del instalador web oficial de cada emulador; vacío: no se busca en él | las oficiales, más abajo | |

**Instaladores web.** ESPectrum, CPCESP y MSPX se publican también en su propia web, con un instalador que
graba la placa desde el navegador. El loader lee allí qué versión hay y ofrece descargar su imagen, que
guarda como `<emulador>.<versión>.bin`. Estos instaladores no dan un SHA-256 para comprobar la descarga; la
[huella](menu.md#huellas-y-origen) dice si la imagen es la oficial.

Las direcciones son siempre las oficiales. Si el fichero tiene otra, el loader la corrige al arrancar:

    web_espectrum=https://retroespmachine.com/firmware/espectrum/manifest.json
    web_cpcesp=https://retroespmachine.com/firmware/cpcesp/manifest.json
    web_mspx=https://retroespmachine.com/firmware/mspx/manifest.json

## Emuladores extra
Cualquier otra carpeta de `/.loader/firmwares` aparece en el menú con su nombre. Para darle nombre,
sistema y un sitio donde buscar versiones, añade una línea a `loader.ini`. Caben 16, de `extra_emulator1` a
`extra_emulator16`:

    extra_emulator1=<carpeta> | <nombre> | <sistema> | <modelos> | <propietario/repo> | <ficheros> | <instalador web>

| Campo | Qué es |
|---|---|
| `carpeta` | su carpeta en `/.loader/firmwares` (letras, números, `-` y `_`); el único obligatorio |
| `nombre`, `sistema` | se muestran en su tarjeta del menú; el nombre en lugar de un logo |
| `modelos` | los ordenadores que emula, que se desplazan en su tarjeta cuando está elegido |
| `propietario/repo` | el repositorio de GitHub de sus releases, para el [modo WiFi](wifi.md) (sus 5 últimas releases) |
| `ficheros` | qué ficheros de cada release se ofrecen, separados por comas. Vacío: los `.bin` y `.zip` cuyo nombre empieza por el del emulador o el de su carpeta y lleva la versión |
| `instalador web` | la dirección del `manifest.json` de su instalador web, como `web_espectrum` |

Cada fichero se guarda como `<nombre>.<etiqueta>.bin`, donde la etiqueta de la release es la versión. Si un
emulador publica varios, añade `:<sufijo>` para distinguirlos: se guardan como
`<nombre>.<etiqueta>.<sufijo>.bin`.

Por ejemplo, un emulador que publica `firmware.bin` y `firmware_lite.bin` en cada release:

    extra_emulator1=miemu | MiEmu | ZX Spectrum | 48K · 128K | propietario/miemu | firmware.bin, firmware_lite.bin:lite

El loader [guarda y restaura](emulator-settings.md) la configuración de los emuladores extra como la de
los demás, pero no escribe nada en ella: ni el modo de vídeo, ni el adaptador DB9, ni el Bluetooth. Las
imágenes que no pueden funcionar en la placa se marcan igual que las demás.

**Logo.** Sin logo, la tarjeta muestra el nombre. Se puede añadir desde la [página web](wifi.md#emuladores)
(*Cambiar logo*, cualquier imagen) o con `tools/make_logo.py <imagen.png> <carpeta> <tarjeta>`; se guarda
como `/.loader/logos/<carpeta>.img`.

[Emuladores extra](extra-emulators.md) recoge emuladores para estas placas con su línea y un logo.

[`tools/loader.ini.example`](../../tools/loader.ini.example) es el fichero con todas las opciones y un
comentario en cada una (en inglés).
