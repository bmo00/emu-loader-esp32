# Releases

[README](../../README.es.md) · [Contribuir](../../CONTRIBUTING.md) · [Ciclo de vida](lifecycle.md) · [Compilar](building.md) · [English](../en/releases.md)

Para quien prepare y publique una versión. Cómo se hace cada cambio está en [Contribuir](../../CONTRIBUTING.md) (en inglés), y sus fases antes de la versión en
[Ciclo de vida de un cambio](lifecycle.md).

## El camino de una versión

```mermaid
flowchart TB
  plan["Elegir los issues<br/>del milestone"] --> branch["Una rama desde main<br/>por cada issue"]
  branch --> board["Probar en las placas<br/>resultado en el issue"]
  board -- "algo falla" --> branch
  board --> pr["Pull request a main<br/>CI, Rebase and merge"]
  pr -- "quedan issues abiertos" --> branch
  pr -- "milestone cerrado" --> rel["Pull request de la versión<br/>release/x.y.z"]
  rel -- "fusionado" --> pub["Release, etiqueta<br/>e instalador web"]
  pub --> inst["Instalar lo publicado<br/>en las placas"]
```

Mientras la versión no esté publicada se le puede añadir un issue. Se repiten las pruebas en placa de lo que toque y se
vuelve a mirar el número.

## Su número
Lo decide el cambio mayor del milestone, según el tipo de sus issues:

```mermaid
flowchart TB
  q1{"¿Rompe ajustes o tarjetas<br/>que ya se usan?"} -- "sí" --> major["Major<br/>1.2.0 a 2.0.0"]
  q1 -- "no" --> q2{"¿Hay alguna Feature?"}
  q2 -- "sí" --> minor["Minor<br/>1.1.4 a 1.2.0"]
  q2 -- "no, solo Bug y Task" --> patch["Patch<br/>1.1.3 a 1.1.4"]
```

Solo se publica desde `main`, así que las funciones nuevas esperan en su rama mientras se prepara un patch.

## Antes de prepararla
- Todos los issues del milestone están cerrados: `gh issue list --milestone x.y.z --state open` no muestra ninguno. Lo
  que no vaya a llegar se pasa a otro milestone.
- La compilación se prueba en placas reales en todos los modos de vídeo, porque cada uno deja una memoria distinta (la
  1.1.1 solo fallaba en VGA sin PSRAM), en una placa con PSRAM y en una sin ella:

      tools/board_test.py modes --host <dirección> --save modes.md

  Da todas las señales, una tras otra: apaga antes un televisor de 15 kHz, porque los modos VGA no son para él.

## El pull request de la versión
Fusionarlo publica la versión. Sale de una rama `release/x.y.z` y lleva:

1. El número en `version.txt`.
2. La sección de [`CHANGELOG.md`](../../CHANGELOG.md) con su fecha, que sale de los issues del milestone:

       tools/make_changelog.py 1.2.0 --write

   Cada issue tiene un apartado *Changelog* con la línea que leen los usuarios (`none` lo deja fuera). El script los
   agrupa por el tipo del issue, enlaza cada uno y se para si alguno está abierto o no tiene su línea. Lee el
   resultado antes del pull request.
3. En la descripción, las dos tablas de `tools/board_test.py modes`, con todos los modos en *ok*. El CI no tiene placa y
   no puede comprobarlo.

Su propio issue, *Release x.y.z*, queda fuera del milestone, que tiene que estar cerrado antes. El CI avisa de que al
fusionar se publica, y falla si falta la sección o su fecha, o si la versión ya está publicada. Espera a que acabe todo
el CI antes de fusionar: su compilador no es el de todos los PC.

## Qué se publica
Lo hace `.github/workflows/release.yml` cuando el cambio de `version.txt` llega a `main`.

- La etiqueta es `v<versión>` y la descripción es la sección del changelog (`tools/release_notes.py`).
- Los tests y la compilación van a la vez, sin la caché del compilador; solo el último job puede escribir en el
  repositorio, y publica con la CLI de GitHub.
- Los ficheros salen de `tools/package_release.sh`, que también se puede ejecutar a mano tras compilar: las imágenes,
  `SHA256SUMS` y `debug-<versión>.zip` (el ELF y el fichero map, para descifrar las direcciones de un fallo en
  `loader.log`).
- Después de una release (que no sea borrador) se vuelve a publicar el instalador web (`tools/pages_site.py`).

Después se instala la versión en las placas como lo haría un usuario, y se cierra el milestone.

## A mano
Actions -> Release -> Run workflow, desde una rama, una etiqueta o un commit:

- Versiones de prueba: `1.2.0-beta1` se publica como prerelease, con la sección de 1.2.0.
- Borradores.
- Rehacer una release, con la opción `replace` (`tools/remove_release.py`).

La entrada opcional `version` da nombre a la ejecución y debe coincidir con `version.txt`. Si la release falla después de
fusionar, el arreglo va en otro pull request y la release se lanza a mano desde `main`.
