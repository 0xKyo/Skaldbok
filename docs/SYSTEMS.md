# Sistemas de juego

Skaldbok nació para Dragonbane, pero el programa no está atado a él: cada **sistema de juego** (Dragonbane, DC20, …) es una carpeta de datos
más, si hace falta, un módulo de código con sus reglas y su hoja de personaje. Una instalación juega **un sistema a la vez**: el que dice
`system` en `settings.yaml` (por defecto `dragonbane`). Todo lo demás (servidor web, campañas, sesiones, enlaces de jugadores, mensajes,
pantalla del máster, homebrew, aventuras) es común y no sabe de reglas.

## Qué es de cada sistema

| Qué | Dónde |
|---|---|
| Datos: reglas, textos, Core y packs que vienen con él | `data/systems/<id>/` |
| Las categorías de cartas y el índice de la Referencia | `data/systems/<id>/system.yaml` |
| Reglas de la hoja (qué se puede editar, validar, describir cambios) | `src/systems/<ruleset>/rules.*` (un `gm::Ruleset`) |
| Hoja y creador en el servidor web | `src/systems/<ruleset>/web_*.cpp` (un `gm::web::SheetModule`) |
| Hoja y creador en la página | `web/client/src/systems/<ruleset>/` |

Lo que no tiene sistema propio funciona igual: un personaje de un sistema sin hoja se lista y su jugador ve quién es (la hoja genérica,
`UnsupportedSheet.vue`), pero no se edita.

Los PDF originales van aparte, en `References/<id>/<idioma>/` (no se suben al repositorio).

## La carpeta del sistema

```
data/systems/<id>/
  system.yaml          id, nombre, ruleset, categorías
  rules.yaml, attributes.yaml, lookups.yaml, ...   (lo que lea su ruleset)
  i18n/<lang>/...      las palabras del programa y de las reglas en cada idioma
  packs/core/          su Core (obligatorio: sin Core no es un sistema)
  packs/<otro>/        packs que vienen con el sistema
```

Una carpeta sin `system.yaml` pero con `packs/core` se toma como Dragonbane (la carpeta de datos vieja).

### `system.yaml`

```yaml
id: dc20
name: DC20
ruleset: dc20          # qué reglas, hoja y creador del programa usa (puede ser el de otro sistema)
categories:            # en el orden en que un pack las carga
  - {key: skill,    file: skills,    title: Skills,    loader: card}
  - {key: ancestry, file: ancestries, title: Ancestries, loader: card}
  - {key: class,    file: classes,   title: Classes,   loader: card}
  - {key: spell,    file: spells,    title: Spells,    loader: card, intro: Magic}
  - {key: monster,  file: creatures, title: Creatures, loader: creature}
reference: [ancestries, classes, spells, skills]
```

* **key**: cómo se llama una carta de la categoría en las claves (`core/ancestry/elf`) y en los archivos guardados.
* **file**: su archivo en un pack (`ancestries.yaml`) y la palabra con que un `see` de las reglas nombra la categoría entera.
* **title**: el título en inglés; se traduce con `data/i18n/<lang>/strings.yaml` (palabras del programa, comunes) o con el `i18n/<lang>/strings.yaml` del sistema.
* **loader**: cómo se lee. Los lectores de Dragonbane (`spell`, `ability`, `skill`, `kin`, `profession`, `weapon`, `armor`, `gear`,
  `table`, `creature`) solo sirven para la categoría que tiene esa misma clave. Para cualquier otra, `card`: un nombre, `subtitle`,
  `description`, `fields` (lista de `{name, value}`), y el resto de claves como datos (escalares en `props`, listas en `lists`), que la
  página muestra como ficha genérica.
* **intro**: título de la página de Reglas que muestra solo la introducción del archivo (opcional).
* **reference**: qué categorías son páginas de la Referencia y en qué orden. Sin la lista: todas menos tablas y criaturas.

Entran hasta 32 categorías por sistema. Las de Dragonbane conservan siempre su número interno; las nuevas toman los siguientes.

### Packs

Cada pack dice en su `manifest.yaml` para qué sistema es (`system: dc20`; sin la clave, Dragonbane). Un pack de otro sistema no se carga:
aparece en la lista de packs con el error *made for another game system (X)*. Las aventuras de otro sistema tampoco se listan. El homebrew del
usuario de un sistema que no es el de por defecto se guarda en su propio pack (`<nombre>-<sistema>`), así no se mezcla con el de Dragonbane.

## El código del sistema

Sin código propio, un sistema ya carga su contenido, se ve en la Referencia, el máster lo usa en la pantalla y en encuentros, y sus personajes
se crean en blanco (solo el núcleo: nombre, jugador, notas) y se leen con la hoja genérica. Para tener hoja de verdad hacen falta tres piezas,
cada una registrada en un solo lugar.

### 1. Reglas: `gm::Ruleset` (`src/game/ruleset.h`)

En `src/systems/<ruleset>/rules.{h,cpp}`, en `gm_core` (no puede incluir nada de `src/ui` ni de `src/web`):

* `id()`: el nombre del ruleset.
* `playerMayEdit(key)` / `gmMayEdit(key)`: qué claves de la hoja (fuera del núcleo) cambia el jugador y cuáles solo el máster.
* `validate(key, value)`: el valor es válido o el error en inglés.
* `migrate(set)`: sube un cambio escrito en un formato viejo al actual (puede no hacer nada).
* `mergedObject(key)`: claves que son un objeto y se mezclan campo a campo al editar (en Dragonbane: `attributes`, `coins`).
* `describe(key, before, after)`: la línea del registro de cambios.
* `blankSheet()`: la hoja de un personaje nuevo, sin núcleo.
* `issues(doc, attrName)`: lo que la hoja tiene fuera de reglas (para el visto bueno del máster).
* `newShift()`: las claves que se reinician al empezar un turno de la campaña.

Registrarlo en `src/systems/registry.cpp` (`rulesetById`) y agregar los `.cpp` a `gm_core` en `CMakeLists.txt`.

El archivo del personaje sigue siendo plano: el núcleo (`docs/CHARACTERS.md` › Núcleo) lo maneja el programa; todo lo demás es del
ruleset. El servidor guarda `system` en cada personaje y campaña nueva.

### 2. Servidor web: `gm::web::SheetModule` (`src/web/web_systems.h`)

En `src/systems/<ruleset>/web_module.{h,cpp}`, en `gm_web`:

* `id()`, `sheetView(c, content, shown, asGm)` y `summary(c, content, shown)`: lo que la página recibe de la hoja y de la lista del máster.
* `keepSet` / `upkeep`: limpieza después de cada edición (opcional).
* `hasCreator()`, `creationCatalog`, `creationRandom`, `creationPreview`, `create`: el creador de personajes (opcional; sin él, *New* crea uno en blanco).

Registrarlo en `src/systems/web_registry.cpp` (`sheetModuleFor`).

### 3. Página: `web/client/src/systems/`

En `web/client/src/systems/<ruleset>/` van su `SheetView.vue` y, si tiene, su `CharacterCreator.vue`. Se registran en
`web/client/src/systems/index.js` (`sheetFor`, `creatorFor`, `describeCharacter`). Las props que reciben son las mismas que las de
Dragonbane: mirar `systems/dragonbane/` como ejemplo.

## Cambiar de sistema

Se juega **un sistema a la vez**, y se cambia en cualquier momento:

* **Página del máster**: el selector de sistema de la cabecera (aparece cuando hay más de uno instalado). `PUT /api/gm/system` con `{id}`
  lo guarda en `settings.yaml`, el servidor vuelve a leer todo para ese sistema (Core, packs, palabras) y la página se recarga. `GET
  /api/gm/systems` da la lista (`{systems: [{id, name, ruleset, sheet, creator, active}], active}`).
* **App de escritorio**: el desplegable *Game system* de Settings. Las dos se siguen entre sí: lo que cambia una lo ve la otra en un segundo.
* **Jugadores**: su página nota el cambio (`running` en `GET /api/me`) y se recarga sola.

**Las campañas no son de ningún sistema**: una campaña sigue ahí con cualquiera, y puede tener personajes de los dos. Un personaje es de su
sistema (`system` en su archivo). Mientras corre otro, el personaje **espera**: sigue en sus campañas, en la lista del máster (con el nombre
de su sistema) y su jugador puede entrar, pero la página le dice que la mesa está jugando otro sistema (`asleep: true`, `systemName`,
`running`) y su hoja no se calcula ni se puede cambiar (409). Al volver a su sistema está exactamente como estaba.

Las **aventuras** tampoco son de ningún sistema (`docs/ADVENTURES.md`): cada sistema da a sus PNJ y monstruos sus propias fichas.

Las palabras del programa en cada idioma son comunes (`data/i18n/<idioma>/strings.yaml`); un sistema solo agrega o cambia las suyas.

## DC20

`data/systems/dc20/` lo escribe `tools/dc20/build.py` a partir del libro (DC20 RPG 0.10 Beta, solo en inglés; ver `tools/README.md`): sus
reglas en siete capítulos de la pestaña Reglas, y en su Core las cartas de hechizos, maniobras, estados, talentos, ancestrías, clases,
habilidades, oficios, idiomas, rasgos de ancestría y rasgos de clase por nivel. Todas son cartas genéricas (`loader: card`); las clases
llevan además los números de su tabla (PV, PE, PM, maniobras y hechizos conocidos) y su lista de hechizos, y los rasgos su costo y lo que
cambian (PV, velocidad, atributo, pericia).

### Monstruos

* **Starter Pack**: si está `References/dc20/en/DC20_Monster_Starter_Pack.pdf`, `build.py` agrega con `tools/dc20/starter.py` el capítulo
  *Monsters* de Reglas (armado de monstruos, rasgos y maniobras, dificultad, encuentros, consejos, legendarios) y su fuente al Core.
* **Cartas** (`creature`, archivo `monsters.yaml`, título *Monsters*): las escribe `tools/dc20/monsters.py` desde
  `tools/dc20/monsters/*.yaml`. Los 5 del Starter Pack van al Core; el resto (≈300, niveles 1 a 10, extrapolados con las tablas del
  pack) al pack **Bestiary** (`packs/bestiary/`, fuente `bestiary`). Cada carta lleva sus `fields` para la vista genérica, un cuerpo con
  rasgos, acciones, mejoras, reacciones, legendarias y tácticas, y en `props`/`lists` los números para la vista propia
  (`web/client/src/systems/dc20/MonsterBlock.vue`, elegida por `cardViewFor(ruleset, kind)`).
* **Arte**: cada carta tiene `art` (prompt de ComfyUI en el estilo acuarela del bestiario) e `image: images/monsters/<id>.png`, que solo se
  muestra si el archivo existe (servido por `/cards/<pack>/creature/<id>/image`). `data/systems/dc20/art/` tiene `prompts.txt` (uno por
  línea), `prompts.csv` (id, archivo donde guardar la imagen, nombre, prompt), `negative.txt` y `style.txt`.
* **Crear más**: el skill `crear-monstruo` (`.claude/skills/crear-monstruo/SKILL.md`) explica el formato, las tablas por nivel y lo que
  revisa `python tools/dc20/monsters.py --check`.

Sus personajes tienen ficha y creador propios:

* **Reglas** (`src/systems/dc20/rules.cpp`): las claves de la ficha, qué valores acepta cada una, y lo que se revisa (límites de atributo y
  de maestría, puntos de habilidad, oficio, idioma y ancestría gastados). Lo que un jugador cambia fuera de las reglas queda marcado para el DJ.
* **Números** (`sheet.cpp`): Maestría de Combate, atributo Primo, PV (tabla de clase + Poder + rasgos), DP y DA con armadura y escudo, sus
  umbrales Pesado y Brutal, salvaciones, chequeos, CD de salvación, iniciativa, umbral de muerte, velocidad, salto, Puntos de Descanso y Coraje.
* **Creación** (`creation.cpp`): los diez pasos del libro: clase, 1 o 2 ancestrías y sus rasgos (5 puntos), atributos (arreglo estándar,
  compra de puntos o tirada), habilidades, oficios e idiomas (con sus conversiones), maniobras y hechizos de la lista de la clase, equipo
  según su entrenamiento, nombre. El servidor revisa la elección y arma la ficha; también tira un personaje al azar válido.
* **Web** (`web_module.cpp`, `web/client/src/systems/dc20/`): la hoja (recursos con estado Ensangrentado y Puerta de la Muerte, descanso
  largo, defensas, estados con acumulaciones, habilidades con maestría, rasgos, maniobras, hechizos, equipo) y el creador por pasos, que
  termina mostrando la ficha que va a salir. El libro no trae tablas de nombres: el nombre lo escribe el DJ.

## Lo que todavía es de Dragonbane

Partes del programa que siguen pensadas para Dragonbane y que un segundo sistema tendrá que generalizar cuando las necesite:

* Los estados de los encuentros (`kConditions`) y sus reglas de iniciativa.
* Los grupos de categorías del editor de homebrew (`HomebrewView.vue`).
* Los objetos diminutos del inventario (`web_views.cpp`, solo si el ruleset es `dragonbane`).
* El `enum Kind` conserva los nombres de las categorías de Dragonbane para su código.
* El editor de personajes de la app de escritorio es solo de Dragonbane.
