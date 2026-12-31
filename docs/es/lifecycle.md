# Ciclo de vida de un cambio

[README](../../README.es.md) · [Contribuir](../../CONTRIBUTING.md) · [Releases](releases.md) · [English](../en/lifecycle.md)

La vida completa de un cambio, desde la primera idea hasta lo que se hace después de publicar su versión, y cómo se
lleva el [proyecto en GitHub](https://github.com/users/bmo00/projects/2). Cómo se escribe el código está en
[Contribuir](../../CONTRIBUTING.md) (en inglés), y cómo se publica una versión en [Releases](releases.md).

## Las fases

```mermaid
flowchart TB
  idea["Idea o fallo<br/>un issue"] --> triage["Triaje<br/>sus datos"]
  triage --> eval{"Evaluación<br/>¿merece la pena?"}
  eval -- "no" --> out["Descartado<br/>not planned"]
  eval -- "más adelante" --> open["Abierto<br/>sin versión"]
  open --> eval
  eval -- "sí" --> plan["Planificación<br/>su milestone"]
  plan --> design["Diseño<br/>acordado en el issue"]
  design --> dev["Desarrollo<br/>una rama desde main"]
  dev --> boards["Pruebas en placas"]
  boards -- "algo falla" --> dev
  boards --> pr["Pull request<br/>Rebase and merge"]
  pr --> rel["Versión<br/>milestone cerrado"]
  rel --> after["Después de la versión"]
  after -- "fallos nuevos" --> idea
```

| Fase | Qué se hace | Termina cuando | Estado |
|---|---|---|---|
| Idea o fallo | Se abre un issue, con el formulario si es un fallo | Está en el proyecto | `Todo`, que se pone al añadirlo |
| Triaje | Comprobar que no está repetido y que se entiende; poner su tipo, su área y sus campos | Sus datos están completos | `Todo` o `Needs decision` |
| Evaluación | Sopesar el beneficio frente al esfuerzo, el riesgo, la memoria y el tamaño que ocupa, y lo que quitaría | Se acepta, se deja para más adelante o se descarta | `Needs decision` si queda algo abierto |
| Planificación | Elegir los issues de la siguiente versión y su [número](releases.md#su-número) | Tiene milestone | El mismo |
| Diseño | Acordar cómo va a funcionar y escribirlo en el issue; con vistas previas antes si cambia una pantalla | No queda nada por decidir | `Todo` |
| Desarrollo | Una rama desde `main`, el código, sus tests y su documentación | Pasan las comprobaciones en el PC | `In Progress` |
| Pruebas en placas | Todos los modos de vídeo que toca, con y sin PSRAM; resultados en el issue | Se cumplen todos los criterios de aceptación | `Testing` |
| Revisión y fusión | Pull request a `main` con `Closes #<issue>`, CI, *Rebase and merge* | Está fusionado | `Ready`, y después `Done` |
| Versión | Con el milestone cerrado, el pull request de la versión | Está publicada | Su propio issue, a `Done` |
| Después de la versión | Instalar lo publicado en las placas, cerrar el milestone, atender los fallos nuevos | Los issues nuevos pasan al triaje | Ninguno |

No se programa, ni se compila para una placa, ni se instala nada hasta que está acordado el diseño de todos los
issues de la versión. Lo que cambia la pantalla, la memoria o la red se prueba en todos los modos de vídeo, en una
placa con PSRAM y en otra sin ella.

## Los estados
El estado es el campo *Status* del proyecto, y nunca se repite en una etiqueta.

```mermaid
stateDiagram-v2
  [*] --> Todo
  Todo --> NeedsDecision: algo por decidir
  NeedsDecision --> Todo: decidido
  Todo --> InProgress: empieza el trabajo
  InProgress --> Testing: solo faltan pruebas
  Testing --> InProgress: falla una prueba
  Testing --> Ready: se cumplen los criterios
  Ready --> Done: fusionado
  NeedsDecision --> Done: descartado
  Todo --> Done: descartado
  NeedsDecision: Needs decision
  InProgress: In Progress
```

| Estado | Significa | Se sale cuando |
|---|---|---|
| `Todo` | Está todo decidido: se puede empezar | Empieza el trabajo, o surge una duda |
| `Needs decision` | Hay que decidir algo antes de seguir; el issue dice qué | Se decide y se escribe en el issue |
| `In Progress` | Alguien está trabajando en él | El código está hecho y pasan las comprobaciones en el PC |
| `Testing` | Solo faltan las pruebas en placas | Se cumplen todos los criterios de aceptación, o falla alguno |
| `Ready` | Probado: espera a que se fusione su pull request | Se fusiona |
| `Blocked` | Espera algo de fuera (una versión de un emulador, una placa, una respuesta); el issue dice qué | Eso llega: vuelve a donde estaba |
| `Done` | Cerrado: hecho, o descartado | Se reabre |

`Blocked` puede llegar en cualquier fase.

GitHub hace solo estos cambios:

- Un issue añadido al proyecto recibe `Todo`. Un issue nuevo se añade a mano, y también sus sub-issues si el
  padre está en el proyecto.
- Un issue que se cierra pasa a `Done`, lo cierre quien lo cierre: un pull request fusionado con `Closes #<issue>`,
  o a mano.
- Un issue que se pasa a `Done` se cierra.
- Un pull request que se fusiona pasa a `Done`, si está en el proyecto.
- Un issue al que se enlaza un pull request pasa a `In Progress`, también desde `Ready`: después de abrir el
  pull request, se vuelve a poner en `Ready` a mano.

Los demás se ponen a mano: `Needs decision`, `In Progress`, `Testing`, `Ready` y `Blocked`.

## Los datos de un issue
Un issue tiene que bastar para hacer el trabajo sin preguntar.

- **Título**, en inglés: el fallo o la mejora.
- **Descripción**, con estos apartados: *Summary*, *Current behaviour*, *Expected behaviour*, *Scope*, *Technical
  notes*, *Acceptance criteria*, *How to test* (modos de vídeo, con y sin PSRAM), *Related* y *Changelog*.
  *Changelog* es la línea que leerán los usuarios en `CHANGELOG.md`: `none` si no notan el cambio, `pending`
  mientras no está escrita.
- **Tipo**: Bug (algo funciona mal), Feature (algo nuevo, o un cambio en cómo funciona) o Task (documentación,
  herramientas, CI, tests, orden en el código). Decide el [número de la versión](releases.md#su-número).
- **Campos**:

  | Campo | Valores | Cómo elegirlo |
  |---|---|---|
  | Priority | Urgent, High, Medium, Low | El orden de trabajo: Urgent va antes que cualquier otra cosa |
  | Impact | High, Medium, Low | High: se pierden datos, no arranca, no se puede usar algo principal, o lo nota casi todo el mundo. Medium: molesta o mejora algo a parte de los usuarios. Low: un caso raro o un detalle |
  | Effort | High, Medium, Low | El trabajo y las pruebas que necesita, comparado con los otros issues |
  | Start date | una fecha | El día en que empieza el trabajo |
  | Target date | una fecha | El día en que se terminó, también cuando lo cierra un pull request |

- **Etiquetas**, solo para clasificar: `area/…` (la parte del loader; la documentación es `area/docs`) y
  `board/no-psram`. El tipo, la prioridad, el impacto y el estado nunca son etiquetas. `help wanted` y
  `good first issue` son para quien quiera ayudar, y `dependencies` y `javascript` las pone Dependabot.
- **Milestone**: la versión, con su número a secas (`1.2.0`), solo cuando está decidida. Dice en qué versión se
  publicó el cambio.
- **Issue padre y sub-issues**, para un trabajo en varias partes: cada parte la cierra su propio pull request.

## Triaje
Se hace al publicar una versión, antes de elegir la siguiente, y siempre que se acumulen issues. A cada issue abierto
sin versión se le pregunta:

1. ¿Está repetido, o ya hecho? Entonces se cierra con un enlace al otro.
2. ¿Se entiende y se puede probar? Si no, se pide lo que falta en un comentario.
3. ¿Son correctos su tipo, su área y sus campos?
4. ¿Merece la pena? El beneficio, frente al esfuerzo, el riesgo, la memoria y el tamaño del firmware que ocupa
   (la compilación tiene [límites](building.md#tests-y-ci)) y lo que quitaría.

Termina de una de estas tres formas:

| Resultado | Qué se hace |
|---|---|
| Una versión | Recibe su milestone y pasa al diseño |
| Abierto, sin versión | Espera a un triaje posterior. Un comentario dice por qué |
| Descartado | Se cierra como *not planned* |

## Issues descartados
Se cierran como *not planned*, con el motivo en un comentario, y su *Target date* es ese día. En el proyecto están
en `Done` como los que se hicieron; se distinguen con la búsqueda `reason:"not planned"`. Un issue descartado se
puede reabrir si algo cambia: vuelve al triaje.

## Casos especiales
- **Un fallo urgente en una versión publicada.** Su issue es Urgent y recibe el milestone de una versión de
  parche. Se corrige desde `main` y se publica solo; las funciones nuevas esperan en sus ramas, porque solo se
  publica desde `main`.
- **Un cambio que no llega a su versión.** Se pasa a otro milestone, para que este se pueda cerrar. Nunca se
  publica a medias.
- **Un cambio añadido a una versión ya empezada.** Solo mientras la versión no esté publicada: su issue entra en
  el milestone, se repiten las pruebas en placas de lo que toca, y el número de la versión cambia si es una
  Feature.
- **Un pull request de fuera.** También necesita un issue: se le abre uno si llega sin él. Sigue las mismas fases,
  y las pruebas en placas las hace, antes de fusionarlo, quien las tenga.
- **Un fallo de seguridad.** No se comunica en un issue público. Se usa *Report a vulnerability*, en la
  [pestaña *Security*](https://github.com/bmo00/emu-loader-esp32/security) del repositorio: el aviso es privado.
  Su issue se abre cuando se publica la corrección.
- **El issue de una versión** (*Release x.y.z*, una Task, con `none` como changelog) está en el proyecto pero fuera
  del milestone, que tiene que estar cerrado antes de publicar. Lo cierra el pull request de la versión.
