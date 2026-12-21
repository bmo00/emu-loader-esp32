# Teclados y mandos

[README](../../README.es.md) · [Instalación](installation.md) · [Tarjeta SD](sd-card.md) · [Menú](menu.md) · **Mandos** · [Placas](boards.md) · [Teclados](keyboards.md) · [WiFi y página web](wifi.md) · [Ajustes](loader-ini.md) · [English](../en/controllers.md)

| Qué | Dónde funciona | Necesita |
|---|---|---|
| Teclado PS/2 | menú y modo WiFi | el primer puerto PS/2 (en las ESPectrum, el [conector USB-A](#teclados-usb)) |
| Teclado ZX Spectrum | menú y modo WiFi | una placa ESPectrum o ESPectrum+ |
| Joysticks DB9 | menú y modo WiFi | un [adaptador DB9](#joysticks-db9) (de DB9 a PS/2): ESPjoy, PowaJoy |
| Mandos y teclado Bluetooth | menú, y los emuladores que tienen Bluetooth (ESPectrum 1.5, MSPX 0.1) | en el menú, nada; en los emuladores, una placa con PSRAM |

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

Un mando de Mega Drive sale al principio como una palanca. Cambia cuando pulsas un botón que solo tiene
ese mando: A, START, MODE, X, Y o Z.

### Conectar y desconectar
Puedes conectar y quitar dispositivos con la placa encendida:

| Dispositivo | Cuándo aparece | Cuándo desaparece |
|---|---|---|
| Ratón PS/2 | al conectarlo | a los pocos segundos de quitarlo |
| Teclado PS/2 conectado al encender | al encender | a los pocos segundos de quitarlo |
| Teclado PS/2 conectado después | al pulsar una tecla | se queda |
| Joystick con adaptador DB9 | al pulsar un botón | cuando un teclado o un ratón ocupa su puerto |
| Mando Bluetooth | al conectarse | al desconectarse |

## Botones de joysticks y mandos
En el menú y en el modo WiFi cada botón tiene su función. En las demás pantallas (opciones, preguntas,
listas, teclado en pantalla), A es sí y B es volver.

| Joystick DB9 (Mega Drive) | Mando Bluetooth | Menú | Modo WiFi | Otras pantallas |
|---|---|---|---|---|
| direcciones | cruceta o stick izquierdo | flechas | | flechas |
| A (disparo) | A (el botón de abajo) | arrancar | versiones (actualizar) | Enter: elegir, sí |
| B | B (el de la derecha) | modo de vídeo | volver al menú | ESC: volver, no |
| START | START | opciones | | opciones |
| MODE | SELECT | modo WiFi | redes | |
| Y | Y | Bluetooth | | (mando Bluetooth: ESC) |
| Z | X | filtro | | (mando Bluetooth: Enter) |
| C | CAPTURE | captura | captura | captura |

- La X de un mando de Mega Drive no hace nada a propósito: está encima de la A y era fácil arrancar un
  emulador sin querer.
- En algunos mandos, dos botones mandan lo mismo. Por ejemplo, la L de un 8BitDo M30 es su Z.

**Joysticks tipo Atari.** Tienen uno o dos botones de disparo, que el loader llama 1 y 2. Para las demás
funciones, mantén pulsado el 2 y mueve la palanca o pulsa el 1:

| Joystick Atari | Menú | Modo WiFi | Otras pantallas |
|---|---|---|---|
| disparo 1 | arrancar | versiones (actualizar) | Enter: elegir, sí |
| disparo 2 (solo) | opciones | volver al menú | ESC: volver, no |
| disparo 2 + arriba | modo WiFi | redes | |
| disparo 2 + abajo | modo de vídeo | | |
| disparo 2 + izquierda | filtro | | |
| disparo 2 + derecha | Bluetooth | | |
| disparo 2 + disparo 1 | captura de pantalla | captura de pantalla | captura de pantalla |

Las pantallas nombran los botones o las teclas de lo último que hayas usado: el joystick, el mando o el
teclado. La ayuda del menú tiene una sección con los botones de cada mando.

Con un joystick o un mando también se puede escribir la contraseña del WiFi, en un teclado en pantalla:
ver [Red](wifi.md#red).

## Teclado ZX Spectrum
El teclado integrado de las placas ESPectrum y ESPectrum+. Funciona a la vez que un teclado PS/2 en
su conector USB-A, y las pantallas nombran sus teclas (BREAK, EDIT, EXT):

| Teclas | Hace |
|---|---|
| CAPS SHIFT + 5 6 7 8 | flechas (se repiten mientras se mantienen) |
| ENTER, SPACE | Enter, espacio |
| CAPS SHIFT + SPACE (BREAK) | volver, cancelar |
| CAPS SHIFT + 0 (DELETE) | borrar un carácter; en el menú, borrar la configuración guardada |
| CAPS SHIFT + 1 (EDIT) | ayuda |
| CAPS SHIFT + SYMBOL SHIFT (EXTEND MODE) | mostrar u ocultar una contraseña |
| letras y números, CAPS SHIFT para mayúsculas | lo mismo |
| SYMBOL SHIFT + tecla | el símbolo rojo del 48K (`! @ # $ % & ' ( ) _ < > ; " = + - ^ : ? / * , .`) |

**MSPX no lee el teclado ZX Spectrum** en ninguna placa. Usa un teclado PS/2, o uno Bluetooth compartido
con él. El menú avisa si no hay ninguno.

Qué hace cada tecla del PC en cada emulador: [Teclados de los emuladores](keyboards.md).

## Teclados USB
Las placas solo entienden PS/2. El conector USB-A de las ESPectrum también lleva PS/2, no USB.

| Teclado | Qué necesita |
|---|---|
| PS/2 | nada; en las ESPectrum, un adaptador para el conector USB-A |
| USB que también habla PS/2 | nada en las ESPectrum; en las demás, un adaptador para el conector PS/2 |
| solo USB | un conversor de USB a PS/2, como el [USB2PS2](https://github.com/destroyer-dcf/usb2ps2) de Destroyer |

El USB2PS2 está hecho para ESPectrum y admite teclado y ratón USB. Su revisión 1.2 añade una botonera de
cassette.

## Joysticks DB9
Los joysticks DB9 (Atari, Mega Drive de 3 o 6 botones) se conectan con un adaptador que los convierte en
códigos PS/2. Admite dos joysticks a la vez. Sirve cualquier adaptador que mande los códigos de joystick
de ESPectrum (en los emuladores, la opción *Teclado / Adapt. DB9*):

| Adaptador | De | |
|---|---|---|
| [ESPjoy](https://antoniovillena.es/store/product/espjoy/) | placa de Antonio Villena; firmware [DB9_2_Keyboard](https://github.com/dacarsoft/DB9_2_Keyboard) de David Carrión | dos joysticks; su firmware también manda códigos de teclado USB si se conecta a un ordenador |
| [PowaJoy](https://github.com/hash6iron/PowaJoy) | Antonio Tamairón, para montar con un Arduino Pro Mini o Nano; firmware derivado de DB9_2_Keyboard | solo PS/2; añade un botón de reset (F11 en ESPectrum) |

| Placa | Dónde va el adaptador |
|---|---|
| Lilygo TTGO VGA32 y otras placas con dos puertos PS/2 | el segundo puerto (el del ratón); el teclado sigue en el primero. O el primer puerto solo |
| ESPectrum, ESPectrum+ | el puerto PS/2 (conector USB-A); el teclado es el del ZX Spectrum |

El loader detecta el adaptador al pulsar el primer botón.

**En los emuladores.** Con la opción *Activar adaptador DB9 o ratón en emuladores*, el loader deja el
adaptador ya seleccionado en el emulador que arranca (su opción *Segundo disp. PS/2*). Tiene que haberlo
detectado antes, y no cambia nada si allí habías elegido otra cosa que no fuera el ratón. Funciona en
ESPectrum, en CPCESP desde la 1.0.rc2 y en MSPX desde la 0.1.

## Ratón PS/2
| Placa | Dónde va el ratón |
|---|---|
| Lilygo TTGO VGA32 y otras placas con dos puertos PS/2 | el segundo puerto |
| ESPectrum, ESPectrum+ | el puerto PS/2 (conector USB-A); el teclado es el del ZX Spectrum |

El loader reconoce el ratón al arrancar. Con la misma opción que el adaptador DB9, también lo selecciona
y lo activa en el emulador:

| Emulador | Ratón |
|---|---|
| ESPectrum desde la 1.4 prerelease 2 | Kempston |
| CPCESP desde la 1.0.rc2 | AMX (el SYMBiFACE II se elige en sus opciones) |
| MSPX | no tiene |

En un puerto cabe un solo dispositivo: el adaptador DB9 o el ratón. Para usar ratón y joysticks a la vez,
uno de los dos tiene que ser Bluetooth: un ratón Bluetooth con ESPectrum 1.5, o mandos Bluetooth.

## Bluetooth
Se pueden usar dos mandos y un teclado. Valen los mandos de Xbox, DualShock, DualSense, Switch, Wii, Wii
U, 8BitDo y los demás que admite [Bluepad32](https://github.com/ricardoquesada/bluepad32), sean Bluetooth
clásico o BLE.

Su pantalla se abre con **B** en el menú, o con *Dispositivos Bluetooth* en las opciones:

<img src="../images/bluetooth.png" width="480" alt="Pantalla de Bluetooth">

**Para emparejar un dispositivo:**

1. Elige *Emparejar un dispositivo nuevo*.
2. Pon el mando o el teclado en modo de emparejamiento. Tienes 60 segundos, y mientras tanto puedes volver
   al menú.
3. El loader acepta y recuerda el primero que encuentra. Un mando vibra un momento y muestra su número en
   las luces.

| Fila | Enter |
|---|---|
| Bluetooth | encender o apagar; el menú se reinicia para aplicarlo |
| Compartir emparejamientos con emuladores | encender o apagar (más abajo) |
| Emparejar un dispositivo nuevo | empieza o para el emparejamiento |
| cada dispositivo emparejado (hasta 4), con su estado y batería | olvidarlo (pregunta antes) |

- **Conexión.** Un dispositivo emparejado se conecta solo al encenderlo. Los que no están emparejados se
  ignoran.
- **Número de mando.** El primero que emparejas es el mando 1 y el segundo el 2, sin importar cuál
  enciendas antes. Un tercero toma el número que esté libre.
- **Marca en el pie del menú.** Gris: Bluetooth encendido. Cian con un número: dispositivos conectados.
  Ámbar: emparejando.
- **Al arrancar un emulador**, el loader suelta los dispositivos para que los use el emulador.
- **Ratones.** Se emparejan aquí, pero solo los usan los emuladores (ESPectrum 1.5). Salen como *para los
  emuladores* y no se quedan conectados al loader.

### Compartidos con los emuladores
Con *Compartir emparejamientos con emuladores* basta con emparejar una vez. El emulador recibe los
dispositivos del loader al arrancar, y el loader recoge los que hayas emparejado en el emulador al volver.
Si olvidas uno en un lado, se olvida en el otro. Funciona con ESPectrum 1.5, MSPX 0.1 y otros emuladores
que usen el mismo software de Bluetooth.

En ESPectrum 1.5 y MSPX 0.1, además, el loader lo deja configurado:

- el mando 1 es el Joystick 1 y el mando 2 el Joystick 2;
- el Bluetooth del emulador se enciende si hay algo emparejado;
- *Escanear en inicio* se activa si hay un mando y el emulador tiene esa opción (ESPectrum de la 1.5 pr4 a
  la rc5, y MSPX);
- en ESPectrum 1.5, el ratón queda asignado y activado.

Cómo lo hace: [Emparejamientos Bluetooth](technical.md#emparejamientos-bluetooth).

### En placas sin PSRAM
En el menú el Bluetooth funciona igual, pero queda poca memoria. Por eso, para flashear una imagen que
está dentro de un `.zip`, el menú se reinicia un momento sin Bluetooth.

En los emuladores no se puede usar: todos los que tienen Bluetooth necesitan PSRAM para él, y el loader se
lo deja apagado.

### Si algo falla
Si el loader se cuelga al arrancar con Bluetooth, la vez siguiente lo deja apagado y avisa.

Las placas que reconoce el loader y sus pines: [Placas y GPIO](boards.md).
