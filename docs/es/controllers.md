# Teclados y mandos

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · **Mandos** · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/controllers.md)

| Dispositivo | Dónde funciona | Requisitos |
|---|---|---|
| Teclado PS/2 | menú y modo WiFi | el primer puerto PS/2 (en las ESPectrum, el [conector USB-A](#teclados-usb)) |
| Teclado ZX Spectrum | menú y modo WiFi | una placa ESPectrum, ESPectrum+ o RobGo-RG+ |
| Joysticks DB9 | menú y modo WiFi | un [adaptador DB9](#joysticks-db9) (de DB9 a PS/2): ESPjoy, PowaJoy, PS2x2Pico-Joysticks |
| Mandos y teclado Bluetooth | menú, y los emuladores que tienen Bluetooth (ESPectrum 1.5, MSPX 0.1) | en el menú, ninguno; en los emuladores, una placa con PSRAM |

### Marcas en la pantalla
El pie del menú muestra una marca por cada dispositivo encontrado:

| Marca | Dispositivo |
|---|---|
| teclado con marco gris | teclado PS/2 |
| teclado gris con el arco iris | teclado del ZX Spectrum |
| teclado con marco azul | teclado Bluetooth conectado |
| ratón gris | ratón PS/2 |
| palanca | joystick con adaptador DB9 |
| mando de Mega Drive | mando de Mega Drive con adaptador DB9 |
| mando azul | mando Bluetooth |

Un mando de Mega Drive aparece inicialmente como una palanca. Cambia al pulsar un botón exclusivo de ese
mando: A, START, MODE, X, Y o Z.

### Conectar y desconectar
Los dispositivos se pueden conectar y desconectar con la placa encendida:

| Dispositivo | Cuándo aparece | Cuándo desaparece |
|---|---|---|
| Ratón PS/2 | al conectarlo | a los pocos segundos de desconectarlo |
| Teclado PS/2 conectado al encender | al encender | a los pocos segundos de desconectarlo |
| Teclado PS/2 conectado después | al pulsar una tecla | permanece visible |
| Joystick con adaptador DB9 | al pulsar un botón | cuando un teclado o un ratón ocupa su puerto |
| Mando Bluetooth | al conectarse | al desconectarse |

## Botones de joysticks y mandos
En el menú y en el modo WiFi cada botón tiene su función. En las demás pantallas (opciones, preguntas,
listas, teclado en pantalla), A es sí y B es volver.

| Joystick DB9 (Mega Drive) | Mando Bluetooth | Menú | Modo WiFi | Otras pantallas |
|---|---|---|---|---|
| direcciones | cruceta o stick izquierdo | flechas | | flechas |
| A (disparo) | A | arrancar | versiones (actualizar) | Enter: elegir, sí |
| B | B | | volver al menú | ESC: volver, no |
| START | START | opciones | | opciones |
| MODE | SELECT | modo WiFi | redes | |
| Y | Y | Bluetooth | | (mando Bluetooth: ESC) |
| Z | X | filtro | | (mando Bluetooth: Enter) |
| C | CAPTURE | captura | captura | captura |

### Mandos Bluetooth por marca
Las pantallas nombran los botones como están impresos en el mando que se está usando. Los nombres de la tabla anterior
son los de un mando que el loader no reconoce.

| Función en el menú | Xbox | Nintendo, 8BitDo | PlayStation 3 | PlayStation 4 | PlayStation 5 |
|---|---|---|---|---|---|
| arrancar (aceptar, en las demás pantallas) | A | A | ✕ | ✕ | ✕ |
| volver, en las demás pantallas | B | B | ○ | ○ | ○ |
| opciones | ≡ | + | START | OPTIONS (≡) | Options (≡) |
| modo WiFi | Vista (dos ventanas) | - | SELECT | SHARE | Crear (tres rayas) |
| Bluetooth | Y | Y | △ | △ | △ |
| filtro | X | X | □ | □ | □ |
| captura de pantalla | SHARE | CAPTURE | | | MUTE |

- En los mandos de Nintendo cuenta la letra, no el sitio: A, a la derecha, arranca, y B, abajo, vuelve. En los demás
  arranca el botón de abajo.
- Los mandos 8BitDo, y otros, pueden presentarse como de otra marca según el modo en que se encienden. Los nombres son
  entonces los de esa marca.
- Dentro de los emuladores no cambia nada: cada uno tiene sus propios botones.

### Notas
- La B no hace nada en el menú, para que al volver una vez de más no se abra nada.
- La X de un mando de Mega Drive no hace nada a propósito: está encima de la A y era fácil arrancar un
  emulador por error.
- En algunos mandos, dos botones envían el mismo código. Por ejemplo, la L de un 8BitDo M30 es su Z.
- El 8BitDo 64 funciona con su interruptor en **D**. En **S** se empareja, pero sus botones no responden.

**Joysticks tipo Atari.** Tienen uno o dos botones de disparo, que el loader denomina 1 y 2. Para las
demás funciones, se mantiene pulsado el 2 y se mueve la palanca o se pulsa el 1:

| Joystick Atari | Menú | Modo WiFi | Otras pantallas |
|---|---|---|---|
| disparo 1 | arrancar | versiones (actualizar) | Enter: elegir, sí |
| disparo 2 (solo) | opciones | volver al menú | ESC: volver, no |
| disparo 2 + arriba | modo WiFi | redes | |
| disparo 2 + abajo | modo de vídeo | | |
| disparo 2 + izquierda | filtro | | |
| disparo 2 + derecha | Bluetooth | | |
| disparo 2 + disparo 1 | captura de pantalla | captura de pantalla | captura de pantalla |

Las pantallas muestran los botones o las teclas del último dispositivo utilizado: joystick, mando o
teclado. La ayuda del menú tiene una sección con los botones de cada mando.

Con un joystick o un mando también se pueden escribir la contraseña del WiFi y el usuario y la contraseña del
[servidor FTP](wifi.md#ftp), en un teclado en pantalla. Un teclado Bluetooth los escribe como uno de EE. UU. Ver
[Red](wifi.md#red).

## Teclado ZX Spectrum
El de la RobGo-RG+ funciona de otra forma, con dos páginas: ver [RobGo-RG+](boards.md#robgo-rg).

El teclado integrado de las placas ESPectrum y ESPectrum+. Funciona a la vez que un teclado PS/2 en
su conector USB-A, y las pantallas muestran sus teclas (BREAK, EDIT, EXT):

| Teclas | Función |
|---|---|
| CAPS SHIFT + 5 6 7 8 | flechas (se repiten mientras se mantienen) |
| ENTER, SPACE | Enter, espacio |
| CAPS SHIFT + SPACE (BREAK) | volver, cancelar |
| CAPS SHIFT + 0 (DELETE) | borrar un carácter; en el menú, borrar la configuración guardada |
| CAPS SHIFT + 1 (EDIT) | ayuda |
| CAPS SHIFT + SYMBOL SHIFT (EXTEND MODE) | mostrar u ocultar una contraseña |
| letras y números, CAPS SHIFT para mayúsculas | lo mismo |
| SYMBOL SHIFT + tecla | el símbolo rojo del 48K (`! @ # $ % & ' ( ) _ < > ; " = + - ^ : ? / * , .`) |

**MSPX no lee el teclado ZX Spectrum** en ninguna placa. Requiere un teclado PS/2, o uno Bluetooth
compartido con él. El menú avisa si no hay ninguno.

Función de cada tecla del PC en cada emulador: [Teclados de los emuladores](keyboards.md).

## Teclados USB
Las placas solo admiten PS/2. El conector USB-A de las ESPectrum también es PS/2, no USB.

| Teclado | Requisitos |
|---|---|
| PS/2 | ninguno; en las ESPectrum, un adaptador para el conector USB-A |
| USB compatible con PS/2 | ninguno en las ESPectrum; en las demás, un adaptador para el conector PS/2 |
| solo USB | un conversor de USB a PS/2, como el [USB2PS2](https://github.com/destroyer-dcf/usb2ps2) de Destroyer, o el [PS2x2Pico-Joysticks](#joysticks-db9) |

El USB2PS2 está diseñado para ESPectrum y admite teclado y ratón USB. Su firmware 1.2, que también usa
la [placa 2.0](https://destroyer.me/usb2ps2-rev-2.0), añade una botonera de casete, que necesita ESPectrum 1.4.pr6.12 o posterior.

## Joysticks DB9
Los joysticks DB9 (Atari, Mega Drive de 3 o 6 botones) se conectan con un adaptador que los convierte en
códigos PS/2. Admite dos joysticks a la vez. Es válido cualquier adaptador que envíe los códigos de joystick
de ESPectrum (en los emuladores, la opción *Teclado / Adapt. DB9*):

| Adaptador | De | |
|---|---|---|
| [ESPjoy](https://antoniovillena.es/store/product/espjoy/) | placa de Antonio Villena; firmware [DB9_2_Keyboard](https://github.com/dacarsoft/DB9_2_Keyboard) de David Carrión | dos joysticks; su firmware también envía códigos de teclado USB si se conecta a un ordenador |
| [PowaJoy](https://github.com/hash6iron/PowaJoy) | Antonio Tamairón, para montar con un Arduino Pro Mini o Nano; firmware derivado de DB9_2_Keyboard | solo PS/2; añade un botón de reset (F11 en ESPectrum) |
| [PS2x2Pico-Joysticks](https://github.com/leorrr/ps2x2pico-JoySticks/tree/ESPectrumSpecialKeyCodes) | Leo Croms, para montar con una RP2040 Zero; en fase beta | dos joysticks DB9, y además teclado, ratón y mandos USB (también de Xbox 360). Para conectar varios dispositivos USB se necesita un hub |

El PS2x2Pico-Joysticks no se ha probado con el loader: según su código, envía los mismos códigos de joystick.

**Mandos inalámbricos por DB9.** El [8BitDo Retro Receiver](https://www.8bitdo.com/retro-receiver-genesis-mega-drive/) para Mega Drive recibe mandos Bluetooth
y se conecta a uno de estos adaptadores como un mando de Mega Drive. Sirve también en los emuladores sin Bluetooth y en las
placas sin PSRAM. No se ha probado con el loader.

| Placa | Conexión del adaptador |
|---|---|
| Lilygo TTGO VGA32 y otras placas con dos puertos PS/2 | el segundo puerto (el del ratón); el teclado permanece en el primero. También solo en el primer puerto |
| ESPectrum, ESPectrum+ | el puerto PS/2 (conector USB-A); el teclado es el del ZX Spectrum |

El loader detecta el adaptador al pulsar el primer botón.

**En los emuladores.** Con la opción *Configurar DB9 y ratón*, el loader deja el
adaptador ya seleccionado en el emulador que arranca (su opción *Segundo disp. PS/2*). Debe
haberlo detectado antes, y no cambia nada si en el emulador hay seleccionado otro dispositivo distinto del
ratón. Funciona en
ESPectrum, en CPCESP desde la 1.0.rc2 y en MSPX desde la 0.1.

## Ratón PS/2
| Placa | Conexión del ratón |
|---|---|
| Lilygo TTGO VGA32 y otras placas con dos puertos PS/2 | el segundo puerto |
| ESPectrum, ESPectrum+ | el puerto PS/2 (conector USB-A); el teclado es el del ZX Spectrum |

El loader reconoce el ratón al arrancar. Con la misma opción que el adaptador DB9, también lo selecciona
y lo activa en el emulador:

| Emulador | Ratón |
|---|---|
| ESPectrum desde la 1.4 prerelease 2 | Kempston |
| CPCESP desde la 1.0.rc2 | AMX (el SYMBiFACE II se selecciona en sus opciones) |
| MSPX | no tiene |

Cada puerto admite un solo dispositivo: el adaptador DB9 o el ratón. Para usar ratón y joysticks a la vez,
uno de los dos debe ser Bluetooth: un ratón Bluetooth con ESPectrum 1.5, o mandos Bluetooth.

## Bluetooth
Se pueden usar dos mandos y un teclado. Son compatibles los mandos de Xbox, DualShock, DualSense, Switch, Wii, Wii
U, 8BitDo y los demás que admite [Bluepad32](https://github.com/ricardoquesada/bluepad32), sean Bluetooth
clásico o BLE.

En la sección *Bluetooth* de las [opciones](menu.md#opciones) se puede desactivar (el loader se reinicia para
aplicarlo, y antes pide confirmación) y [compartir con los emuladores](#compartidos-con-los-emuladores).

Los dispositivos tienen su propia pantalla, que se abre con **B** en el menú, o con *Dispositivos Bluetooth* en esa
sección:

<img src="../images/bluetooth.png" width="480" alt="Pantalla de dispositivos Bluetooth">

**Para emparejar un dispositivo:**

1. Seleccionar *Emparejar un dispositivo nuevo*.
2. Activar el modo de emparejamiento en el mando o el teclado antes de 60 segundos. Mientras tanto se
   puede volver al menú.
3. El loader acepta y recuerda el primero que encuentra. Un mando vibra brevemente y muestra su número en
   las luces.

| Fila | Enter |
|---|---|
| Emparejar un dispositivo nuevo | inicia o detiene el emparejamiento |
| cada dispositivo emparejado (hasta 4), con su estado y batería | olvidarlo (solicita confirmación) |

- **Conexión.** Un dispositivo emparejado se conecta automáticamente al encenderlo. Los que no están emparejados se
  ignoran.
- **Número de mando.** El primero emparejado es el mando 1 y el segundo el 2, con independencia de
  cuál se encienda antes. Un tercero recibe el número que esté libre.
- **Marca en el pie del menú.** Gris: Bluetooth encendido. Cian con un número: dispositivos conectados.
  Ámbar: emparejando.
- **Al arrancar un emulador**, el loader libera los dispositivos para que los use el emulador.
- **Ratones.** Se emparejan aquí, pero solo los usan los emuladores (ESPectrum 1.5). Aparecen como *para
  los emuladores* y no permanecen conectados al loader.

### Compartidos con los emuladores
Con *Compartir mandos Bluetooth* (en las opciones, en Bluetooth) basta con emparejar una vez. El emulador recibe los
dispositivos del loader al arrancar, y al volver el loader incorpora los emparejados en el emulador.
Si se olvida uno en un lado, se olvida también en el otro. Funciona con ESPectrum 1.5, MSPX 0.1 y otros emuladores
que usen el mismo software de Bluetooth.

En ESPectrum 1.5 y MSPX 0.1, además, el loader deja configurado lo siguiente:

- el mando 1 es el Joystick 1 y el mando 2 el Joystick 2;
- el Bluetooth del emulador se enciende si hay algún dispositivo emparejado;
- *Escanear en inicio* se activa si hay un mando y el emulador tiene esa opción (ESPectrum de la 1.5 pr4 a
  la rc5, y MSPX);
- en ESPectrum 1.5, el ratón queda asignado y activado.

Funcionamiento interno: [Emparejamientos Bluetooth](technical.md#emparejamientos-bluetooth).

### En placas sin PSRAM
En el menú el Bluetooth funciona igual si hay memoria para él, unos 64 KB, lo que depende de cuántos emuladores
tenga la tarjeta. Si no, el menú arranca sin Bluetooth. Para flashear una imagen
contenida en un `.zip`, el menú se reinicia temporalmente sin Bluetooth.

En los emuladores no se puede usar: todos los que tienen Bluetooth necesitan PSRAM para usarlo, y el
loader lo deja desactivado.

### En caso de fallo
Si el loader se bloquea al arrancar con Bluetooth, en el siguiente arranque lo deja desactivado y muestra
un aviso.

Las placas que reconoce el loader y sus pines: [Placas y GPIO](boards.md).
