# Packs de contenido (homebrew)

Todo el contenido del juego —reglas, criaturas, hechizos, aptitudes, habilidades, razas, profesiones, equipo y tablas— vive en
**packs**. El contenido de los libros es un solo pack incorporado, **Core** (`data/systems/dragonbane/packs/core`): un pack como cualquier otro, con solo las criaturas,
hechizos, razas... (cada archivo tiene únicamente elementos de su categoría). Lo que no es un elemento de una categoría —las reglas
genéricas con sus tablas y la aventura (`rules.yaml`) y el `"intro"` de cada página— está aparte, en `data/systems/dragonbane/`, y se muestra en el
mismo lugar de la app. Cuando una categoría crece demasiado puede pasar a su propio YAML. Core se abre primero y el homebrew se suma a él:
nunca lo reemplaza (salvo una regla con `replaces`, ver `rules.yaml`). Cada entrada mantiene su **fuente**: lo de los libros aparece
como *Rulebook / Bestiary / Adventure*; lo de un pack de homebrew como *Homebrew · <nombre>*. El id `core` está reservado.

Un pack es una **carpeta** (o un **.zip** de esa carpeta) con:

```
mi-pack/
  manifest.yaml        opcional: sin él, el id es el nombre de la carpeta (para importar el pack, hace falta)
  rules.yaml           un archivo YAML por tipo; todos opcionales (las homerules van aquí)
  world.yaml           reglas como las de rules.yaml (mismo formato, bajo la clave `world:`), para el mundo del juego: en Core, el capítulo World (viajes, PNJ, NPC Creator)
  actions.yaml         grupos de acciones (Actions, Free Actions, Movement…) y sus acciones; otro pack puede sumar acciones a un grupo o traer los suyos
  <cualquier>.yaml     con una lista `entities:` en su primer nivel: datos sueltos que la vista muestra como tablas (ver Entidades)
  creatures.yaml
  spells.yaml
  abilities.yaml
  skills.yaml
  kin.yaml
  professions.yaml
  equipment.yaml       las armas (`weapons:`), las armaduras (`armor:`) y los objetos (`gear:`), cada uno en su lista (un pack puede seguir usando
                       `weapons.yaml`, `armor.yaml` y `gear.yaml`, uno por tipo: se cargan igual)
  tables.yaml
  images/              arte de las criaturas (.png .jpg .gif .bmp)
```

Para importarlo: el engranaje › **General Settings › Content packs › Import a pack folder… / Import a .zip…** (o `skaldbok --import <carpeta o .zip>`;
también sirve copiar la carpeta a la de packs del usuario, `%APPDATA%\skaldbok\gm\packs\` en Windows: la app la toma sola). Se puede apagar sin
borrarlo (la casilla de su fila) y se puede quitar con *Remove*. Importar otra vez un pack con el mismo `id` lo **actualiza**. Un ejemplo completo está en [`docs/examples/frostmarch-tales/`](examples/frostmarch-tales).

Para comprobar un pack antes de repartirlo, desde una terminal:

```
pack_check mi-pack            # o mi-pack.zip
pack_check mi-pack --strict   # los avisos también cuentan como fallo
```

`pack_check` usa el mismo código que la app: si dice OK, la app lo importa. Nada se instala.

Un pack ya instalado se puede editar con la app abierta: al guardar un `.yaml` o cambiar una imagen en la carpeta del pack
(la de packs del usuario), la app lo relee sola en un segundo. Si el archivo quedó mal escrito, avisa cuál y el pack se
omite hasta que lo arregles; al guardar de nuevo se vuelve a leer.

## Reglas generales de los archivos

* **YAML** en UTF-8. JSON es YAML válido, así que podés escribir los archivos como JSON si preferís: la app los lee igual.
  Comentarios: `#` en YAML; `//` y `/* */` también si el contenido está en JSON. La app acepta el BOM que agregan algunos editores de Windows.
* Cada archivo es una mapping de nivel superior con una clave igual al nombre del archivo (`spells:`, `creatures:`…) y una lista de entradas debajo.
  También puede ser directamente una lista `[ … ]` (JSON).
* Los textos largos pueden escribirse como **lista de párrafos**:
  ```yaml
  description:
    - Primer párrafo.
    - Segundo.
  ```
* Los números pueden ir como texto (`rank: "1"`, `movement: "9"`). Los campos desconocidos se ignoran, así que
  un pack escrito para una versión futura sigue cargando.
* Toda entrada necesita `name`. Sin nombre se **omite** con un aviso; el resto del pack carga igual.
* `id` es opcional (se deriva del nombre). Debe ser único dentro de su archivo; si se repite, se renumera y se avisa.
* `source` y `page`: ver más abajo. Una entrada dice su página una sola vez, con `page`.
* `fields`: cualquier ficha (menos criaturas y tablas) acepta `fields: { Etiqueta: valor }` para mostrar líneas
  extra, sin tocar el código.
* `tables`: cualquier ficha (hechizo, raza, profesión, equipo...) puede llevar **sus propias tablas**, con el mismo formato que `tables.yaml`
  (`name`, `dice`, `columns`, `rows`, `page`); heredan la `source` de la ficha. Se ven en el detalle de la entrada; la búsqueda las cubre. No aparecen entre las tablas de las reglas (Rules).
* Un pack con YAML inválido, un `manifest.yaml` roto o hecho para un formato más nuevo **se rechaza entero**, con el
  archivo y la posición del error. Los problemas de una sola entrada nunca rechazan el pack.

## Descripción del pack: manifest.yaml, o la cabecera de un YAML

Un pack se describe (nombre, autor, fuentes...) en un `manifest.yaml`, **o, si no tiene, en la cabecera de su primer archivo de datos
que la tenga**: las mismas claves, arriba de todo en el YAML del tipo (se prueba en el orden `rules`, `spells`, `abilities`, `skills`,
`kin`, `professions`, `weapons`, `armor`, `gear`, `tables`, `creatures`). Si hay las dos cosas, manda el `manifest.yaml`. El `id` de un
pack sin manifest es el nombre de su carpeta (minúsculas, dígitos, `-` y `_`); una carpeta sin manifest ni archivos de datos no es un
pack. Importar un `.zip` o una carpeta pide `manifest.yaml`, porque el `id` no se puede deducir de una carpeta temporal.
```yaml
name: Mi Tome
author: Alguien
sources:
  - key: tome
    title: Mi Tome
    short: Tome
spells:
  - name: Zap
```
(Así se describe Core: en su `manifest.yaml`.) Con un `manifest.yaml` aparte:

```yaml
format: 1
id: frostmarch
name: Frostmarch Tales
version: 1.0.0
author: Alguien
description: Una frase sobre el pack.
sources:
  - key: frostmarch
    title: Frostmarch Tales
    short: Frostmarch
```

| campo | |
|---|---|
| `format` | siempre `1` por ahora. Un número mayor lo rechaza esta versión de la app |
| `id` | Minúsculas, dígitos, `-` y `_` (`mi-pack`). Identifica al pack; `core` está reservado. Sin manifest.yaml (o sin `id`), es el nombre de la carpeta |
| `name` | nombre a mostrar (por defecto, el `id`) |
| `version`, `author`, `description` | informativos |
| `sources` | opcional. Los libros o suplementos de donde sale el contenido. Sin esto, hay una fuente con el nombre del pack |

Cada fuente se muestra como **Homebrew · `short`** y tiene su propio botón/filtro (menú *Homebrew* de la barra superior),
su color y su etiqueta en cada tarjeta. Una entrada elige su fuente con `source: <key>`; sin él usa la primera.

### Páginas

`page: 12` es solo una referencia para mostrar (*p.12*): un pack no tiene PDF, así que no hay botón «Original». Las entradas de
los libros (Core) sí llevan enlace a la página del PDF, y ahí `page` es la **página física del PDF**: es la única que hace falta
escribir. El número impreso en la página se deduce de la cabecera del libro (en Core, la de su `manifest.yaml`):

```yaml
key: adventure
title: "…"
short: Adventure
file: References/dragonbane/en/AdventureMistyVale.pdf
pages: 120
page_offset: 2
first_numbered_page: 5
unnumbered_pages: [6, 7, 8]
```
El número impreso es la página del PDF menos `page_offset`, desde `first_numbered_page` (por defecto, la que sigue al offset), salvo las
`unnumbered_pages`, que no tienen número. Si un libro no sigue ninguna fórmula, `printed_pages: [0, 0, 5, 6, …]` da el número de cada
página. Ninguna entrada escribe el número impreso: solo `page`, y el número se deduce del libro.

## Tipos

Todos los campos son opcionales salvo `name`. Cualquier tarjeta (de cualquiera de estos archivos) puede llevar:
* `image`: una ilustración chica de la tarjeta, ruta relativa al pack (`images/orco.png`), igual que ya usan las criaturas.
* `replaces`: en vez de agregar una tarjeta nueva, **cambia** la que tenga esa clave (`core/kin/human`, por ejemplo): conserva su
  lugar y su clave, toma el resto de los datos de la nueva, y queda marcada *"Changed by \<pack\>"* — igual que `replaces` en una regla
  (ver más abajo). Sirve para cambiar una tarjeta del libro o de otro pack desde el tuyo: el original nunca se toca, y quitar tu pack
  (o apagarlo) la deja como estaba. Un pack llamado `custom` se carga siempre **último**, así que puede reemplazar tarjetas de cualquier otro pack.

**Lo que no hace falta escribir** (los archivos del Core van así, lo más cortos posible): `format: 1` (es el valor por defecto);
el `id` cuando es lo que daría el nombre (`Hard to Catch` → `hard-to-catch`); `source` cuando es la primera fuente del pack (en el Core, *rulebook*);
`type: heroic` en una aptitud, `trick: false` y `school: General Magic` en un hechizo, `category: core` en una habilidad,
`kind: melee` en un arma, `slot: armor` en una armadura y `kind: monster` en una criatura. En un archivo de entidades, `kind`, `category` y
`source` se escriben **una vez al principio del archivo** si todas las entidades los comparten (una entidad que escribe el suyo lo conserva), y sin
`category` la categoría es el nombre del archivo; las entidades de una carta (los nombres de un kin, el equipo de una profesión) sin `category`
se llaman `<carta>: <Kind>` (*Human: First Name*).

Cualquiera de estos archivos puede además llevar un `"intro"` de nivel superior
(junto a su lista, no dentro de una tarjeta): un texto general de esa categoría
(`intro: "..."`, o con secciones y tablas propias). También puede llevar sus propias secciones con título y sus propias tablas, igual
que una regla:
```yaml
intro:
  body: "…"
  sections:
    - name: "…"
      body: "…"
  tables:
    - name: "…"
      dice: D6
      columns: [COL1, COL2]
      rows:
        - cells: [val1, val2]
spells:
  - name: "…"
```
— así es como los capítulos "Skills", "Bestiary", "Magic" y "Gear" de Rules terminaron adentro de `skills.yaml`,
`creatures.yaml`, `spells.yaml` y `gear.yaml`. Un pack posterior con `intro` no vacío reemplaza el de uno anterior para esa categoría.

El **intro se escribe en el YAML** (`data/systems/dragonbane/<categoría>.yaml` en Core). Una tabla del intro se coloca en una sección con
`{{table: Nombre}}` (sin él, la tabla sale al final de la página). Las celdas de una tabla también aceptan enlaces. Como cualquier texto, se escribe una línea por párrafo:
`- ` o `* ` abre una viñeta, `1. ` una línea numerada (dos espacios al principio de la línea = un nivel más adentro: listas anidadas), `✦Etiqueta: texto` una línea con etiqueta, y hay **enlaces** en cualquier texto
(el de una regla, el de una tarjeta, un intro): `[[Fighter]]` va a la entrada, página o regla con ese nombre (también `[[Spells]]`, una
categoría); `[[texto|destino]]` muestra otro texto (el destino puede ser una clave completa, como `core/spell/birdsong`, o una categoría);
`[[texto|Pushing Your Roll]]` (o `skills/Pushing Your Roll` para decir de qué intro) lleva a una **sección** de un intro: abre esa página en su
Intro, con la sección arriba; `[texto](https://...)` abre una dirección web. Un enlace a algo que no existe se ve en rojo.

**Palabras clave** (keywords): en el texto donde una palabra se explica, se la marca con `{{key: boon}}` (se ve como "boon"; con
`{{key: boons | boon}}` se ve "boons" y la clave es "boon"). Desde cualquier otro texto, `[[boon]]` (o `[[boons|boon]]`) lleva ahí: a la
sección del intro, a la regla o a la ficha que la marca. Las marcas se quitan al cargar, así que en pantalla, en la búsqueda y en la web es
solo la palabra; en el editor del intro ves la marca. La primera marca de una palabra manda, y una clave tiene prioridad sobre un nombre
de entrada, categoría o regla igual. Core ya trae las suyas (boon, bane, condition, hp, wp, initiative, heroic ability...), enlazadas la
primera vez que aparecen en cada regla o sección.

**Tablas en cualquier texto**: una línea que sea solo `{{table: Nombre}}` muestra ahí mismo la tabla con ese título —una tabla de una regla, la
de un intro (p. ej. "Sizes" de `creatures.yaml`) o la de una ficha—, en cualquier texto de la app (regla, ficha, intro, sección); con sangría
sale sangrada. Si el texto es de un intro y ese intro tiene una tabla con ese nombre, gana esa; una tabla que ninguna línea pide sigue
apareciendo al final del intro. Si no existe, la línea sale en rojo ("No table called…").

Las categorías con página propia (creatures, spells, abilities, skills, kin, professions) son una lista + el detalle de la
entrada elegida; si además tienen `intro`, se muestra como una pestaña "Intro" separada de la pestaña con la lista; sin
`intro` no hay pestañas, solo la lista. Weapons, armor y gear no tienen lista propia — su categoría **Gear**, en Reference, es solo esa página
(el `intro` de `gear.yaml`, con sus tablas).

### spells.yaml — hechizos y trucos
`school` (por defecto *General Magic*), `trick` (`true` = truco de magia), `rank`, `prerequisite`, `requirement`,
`casting_time`, `range`, `duration`, `description`.
`school` es la habilidad de la escuela, por id (`skills_animism`); `prerequisite` nombra lo que hay que saber antes: una habilidad o un hechizo
por id (`spell_fireBlast`), una lista si hacen falta todos (`[spell_fireBlast, spell_whirlwind]`) o `{any: [spell_protector, spell_dispel]}`
si basta uno. Un texto suelto (`Any School of Magic`) sigue valiendo. En la carta, cada nombre es un link.
Una escuela nueva (por ejemplo `Frostcraft`) aparece sola en la lista de Spells (el filtro también busca por escuela). Para que también se pueda **elegir al crear un mago**, basta una habilidad `category: magic` con el nombre de la escuela: el creador ofrece las escuelas que nombra el mago (`skills_by_school`) más todas las habilidades de esa categoría; una escuela sin lista propia recibe su habilidad y las que las demás escuelas tienen en común.

### abilities.yaml — aptitudes
`type` (`heroic` o `kin`), `kin` (para las innatas: el id de la raza, `kin_human`), `requirement`, `rank`, `wp_cost` (número), `description`.
`requirement` es la habilidad que se pide, por id (`skills_knives`), con su nivel aparte en `rank: 12`; si basta una de varias, una lista
(`[skills_axes, skills_swords]`: "Axes or Swords 12"). Para lo que no es una habilidad concreta ("Any melee weapon skill") se escribe el texto
(una clave `LOC_…`) y se deja el `rank`. La carta muestra "Knives 12" con la habilidad como link; sin `requirement` no hay línea.

### skills.yaml — habilidades
`attribute` (`STR CON AGL INT WIL CHA`), `category` (`core`, `weapon`, `magic` u otra), `description`.
El atributo define la probabilidad base del personaje. Las de categoría `magic` no se eligen libremente al crear un
personaje (vienen con la profesión).

### kin.yaml — razas
`description`, `movement` (número), `innate_abilities` (nombres de aptitudes; pueden ser de cualquier pack cargado),
`names` (lista de nombres típicos: el creador de personajes los ofrece). Si el kin trae su **tabla de nombres** en `tables` (ver arriba), no hace falta la lista: los nombres son la primera columna de esa tabla (Core lo hace así: la tabla «Human: First Name» está en la ficha de Human).

### professions.yaml — profesiones
* `key_attribute`, `description`.
* `skills`: las habilidades entre las que se eligen las 6 de profesión.
* `heroic_abilities`: aptitudes heroicas entre las que se elige la inicial (de cualquier pack).
* `starting_gear`: los conjuntos de equipo inicial (típicamente 3), como texto. Dentro de un conjunto se separa con comas;
  `A/B/C` es una elección; `D6 food rations` / `D8 silver` se tiran solos. Si la profesión trae su propia tabla `tables` llamada
  `"<Profesión>: Gear"` (mismo formato que en cualquier ficha, ver arriba), no hace falta la lista: el creador toma cada conjunto de la
  primera celda de cada fila (Core lo hace así: la tabla de equipo de cada profesión vive en su propia ficha).
* `nicknames`: apodos típicos. Igual que `starting_gear`: si hay una tabla `"<Profesión>: Nickname"`, la lista sale de ahí.
* Magia: `skills_by_school: { Animism: [ … ], … }` y `magic: { spells: 3, tricks: 3, spell_rank: 1 }`.
  Si existe `skills_by_school` el creador pide elegir escuela, y la profesión no da aptitud heroica.

### equipment.yaml — equipo
Un solo archivo con tres listas de primer nivel, una por tipo (el Core lo usa así; `data/systems/dragonbane/packs/core/equipment.yaml`):
```yaml
format: 1
weapons:
  - name: Sling
    kind: ranged
    damage: D8
armor:
  - name: Leather
    slot: armor
gear:
  - name: Boots
    category: Clothes
```
Cualquiera de las tres listas puede faltar. Un pack escrito antes, con `weapons.yaml`, `armor.yaml` y `gear.yaml` por separado, se carga igual
(y puede convivir con un `equipment.yaml`). La vista no cambia: siguen siendo los tipos *weapons*, *armor* y *gear*.

* Arma: `kind` (`melee`/`ranged`), `grip`, `str_req`, `range`, `damage`, `damage_types` (lista: uno o varios, por ejemplo `[Piercing, Slashing]`),
  `durability`, el precio, `supply`, `features`.
* **Lo que son reglas son datos, no textos:** el precio son números (`cost_gold`, `cost_silver`, `cost_copper`, y `cost_note` para lo que sigue: `× potency`, `/ day`),
  `range` es un número, y `grip`, `supply` y `features` nombran por id lo que son (`grip_1h`, `supply_common`, `features: [feature_toppling, feature_canBeThrown]`, `size_tiny`):
  esas listas viven en `grip.yaml`, `supply.yaml`, `feature.yaml` y `size.yaml`, que llevan `hidden: true` (dan nombres a las cartas pero no son una tabla para el lector).
  Los textos de siempre (`cost: 10 silver`, `supply: Rare`, `features: Subtle`) siguen valiendo en un pack propio.
* Armadura: `slot` (`armor` o `helmet`), `armor_rating`, `armor_bonuses` (lista de bonus condicionales: `damage_type` y `bonus`, por ejemplo
  `- damage_type: Slashing` / `bonus: 2`; puede haber varios), `banes` (lista de habilidades que reciben un bane mientras se lleva puesta,
  por ejemplo `[Evade, Sneaking]`, o `Ranged attacks`; la ficha web los aplica sola al equiparla), `cost`, `supply`, `effect`.
* Los tipos de daño son entidades (`category: Damage Types`, en `damage-types.yaml` del Core): un pack agrega un tipo nuevo escribiendo su
  entidad, y ya se puede usar en `damage_types` de las armas y en `armor_bonuses` de las armaduras. En el Core se nombran por id
  (`damageTypes_slashing`); un nombre suelto (`Slashing`) también vale.
* Objeto: `category`, `cost_*` (o `cost`), `supply`, `weight`, `effect`.

Este equipo no tiene una lista propia: las armas, armaduras y objetos del libro son las tablas de la categoría **Gear**
(en Reference, con su propio `gear.yaml`, ver más arriba); se puede igual añadir a la ficha de un personaje y buscarlo en la Reference.

### creatures.yaml — criaturas (un archivo grande)
```yaml
creatures:
  - id: frost-wight
    name: Frost Wight
    kind: monster
    category: Undead
    quote: |
      "The cold does not kill you. It just waits."
      – Old northern saying
    description:
      - Frost wights are the frozen dead of the marches, risen when a blizzard lasts longer than the food.
      - A wight will not stop while there is still warmth to take.
    image: images/frost-wight.png
    attack_dice: D6
    statblocks:
      - fields:
          monster_ferocity: 2
          core_size: sizes_normal
          core_movement: 10
          core_armor: 2
          core_hp: 18
          Weakness: Fire
    attacks:
      - roll: 1-2
        name: Rimed Claws
        text: The wight rakes one target for D8 damage.
      - roll: 3-4
        name: Grave Chill
        text: Everyone within 4 meters must make a WIL roll or become Scared.
    abilities:
      - name: Undead
        text: Immune to poison, sleep and fear. Takes double damage from fire.
    adventure_seed: A caravan is stranded at a mountain pass.
    page: 40
```
* `kind`: `monster`, `npc` o `animal`. `category` agrupa la lista.
* `statblocks`: uno o varios (por ejemplo *Scout* y *Warrior*); `fields` conserva el orden que escribas. Las claves que empiezan con `core_` (lo que toda criatura
  tiene: `core_hp`, `core_wp`, `core_movement`, `core_armor`, `core_size`) o `monster_` (lo propio de los monstruos de este juego: `monster_ferocity`) son **reglas**:
  un número, o el id de algo (`core_size: sizes_large`), y su etiqueta sale de la palabra de esa regla (`LOC_LABEL_HP`, en cada idioma). Cualquier otra clave es la etiqueta misma
  con su texto (`Weakness: Fire`). Una regla que no es un número (`core_armor: Leather (1)`, `monster_ferocity: 1/head`) se escribe como texto.
  Otras reglas con forma propia (el programa dice las palabras en cada idioma):
  `core_skills: {skills_awareness: 10, skills_evade: 8}` ("Awareness 10, Evade 8"), `core_damage_bonus: {strength: D4}` (`{}`: "—"),
  `monster_typical_armor: [armor_leather]` ("Leather (1)": el nivel sale de la carta), `monster_spells: [spell_fireball]`, `monster_abilities: [ability_veteran, {ability_robust: 4}]`
  ("Robust × 4"), `monster_typical_weapons` y `monster_attack: [{name: LOC_…, skill_level: 12, damage: 2D8}]` ("Scimitar (skill level 12, damage 2D6)"; el `name` es el texto, el `damage`
  un dado o un texto). Lo que no entra en estas formas (una lista con "Robusta × 4" en femenino, un arma suelta) sigue como `etiqueta: texto`.
* `attacks`: la tabla de ataques de monstruo. `roll` es `"1"`, `"1-2"`…; sin `roll`, las filas se numeran en orden.
  Si `text` no empieza por el `name`, se antepone. `attack_dice` (por defecto `D6`) es el dado de esa tabla.
* `image`: ruta **relativa a la carpeta del pack**, dentro de ella. Una ruta con `..` o absoluta se ignora con un aviso.
* `stats_ref`: para criaturas cuyas estadísticas están en otra página («stats as per page 87»).

### tables.yaml — tablas (forma antigua)
```yaml
tables:
  - name: Frostmarch Weather
    dice: D6
    columns:
      - WEATHER
      - EFFECT
    rows:
      - roll: "1"
        cells:
          - Whiteout
          - Travel is impossible; everyone outside takes a bane on all rolls.
      - roll: 3-4
        cells:
          - Snowfall
          - Tracks are covered. Bane on tracking.
```
Con `dice` la tabla tiene botón *Roll* que resalta la fila. Sin `dice`, es una tabla simple (las filas pueden ser solo
listas de celdas). Dos campos opcionales: `browse: false` la deja fuera de Rules, y
`role: weakness | memento | appearance` hace que el creador de personajes tire en ella (además de las del Core).

**Dónde se ve una tabla.** No hay una lista aparte de tablas: se leen dentro de **Rules**, en la sección a la que pertenecen. Lo
más cómodo es escribirla **dentro de su regla**, con la clave `tables` (igual que `children`; la tabla toma la `source` de la
regla si no pone otra):
```yaml
rules:
  - name: Foraging
    source: zine
    body: "…"
    tables:
      - name: Finds
        dice: D6
        columns:
          - FIND
        rows:
          - roll: 1-3
            cells:
              - Berries
          - roll: 4-6
            cells:
              - Roots
    children:
      - name: "…"
```
Una tabla de `tables.yaml` (sin regla) aparece en Rules bajo una sección propia del pack, **«Tables · <nombre del pack>»**, al final
del árbol. Buscar una tabla en la Reference o abrirla desde una criatura lleva a su sección. Una criatura enlaza
su tabla con `tables: ["First Name"]`; si existe una tabla llamada `<Criatura>: First Name` (por ejemplo `Goblin: First Name`),
enlaza a esa, y si no, a la primera con ese título.

### age.yaml — las edades
Cada edad (`age_young`, `age_adult`, `age_old`) lleva sus reglas en `fields`: `trained_skills_profession` y `trained_skills_free` (cuántas habilidades entrenadas da, de la profesión y a elección) y `mods` (atributo -> lo que suma o resta al tirado, nunca por encima de 18). Lo que se ve (la tabla de edades, el resumen del creador) se arma con eso y con el idioma; el programa usa los mismos números.

### Cantidades con dado en los `fields` de una entidad
Una cantidad que se tira se escribe como regla, no como texto: `rations_amount: 2` y `rations_dice: core_dice_D6` (en `data/systems/dragonbane/dice.yaml`: `core_dice_D3`, `D4`, `D6`, `D8`, `D10`, `D12`, `D20`, `D100`; o `"-"` si no hay dado) son **una columna**, RATIONS, que dice "2D6". Una cantidad de 1 con dado dice solo "D3"; sin dado, el número (`rations_amount: 1` + `"-"` dice "1"). La palabra de la columna es `LOC_LABEL_RATIONS` (el nombre de la regla en mayúsculas). Sirve para cualquier `<nombre>_amount` / `<nombre>_dice`.

### Entidades — los datos no son tablas

En el Core no hay ninguna tabla escrita a mano: cada fila de un libro es una **entidad**, un dato como cualquier otro (una criatura,
un hechizo). Una **tabla** es solo una forma de *mostrar* entidades, y eso es cosa de la vista. Cualquier archivo `.yaml` del pack (y los
de `data/systems/dragonbane` en Core) puede llevar una lista `entities:` en su primer nivel; una carta (`kin`, `professions`…) o la `intro` de un
archivo puede llevar la suya, y esas entidades pertenecen a esa carta o a esa página.
```yaml
rollable:                     # opcional: las categorías sobre las que se puede tirar
  - Odd Weather
entities:
  - name: Fog                 # obligatorio
    kind: weather             # qué es; encabeza la primera columna (WEATHER) y es el rol de la tabla ("weakness"...)
    category: Odd Weather     # las entidades de una categoría son las filas de una tabla con ese título; si falta, es el nombre del archivo
    description: Nothing is visible.
    fields:                   # el resto de columnas, en este orden
      RANGE: 2 m
  - name: Hail
    kind: weather
    category: Odd Weather
    description: Ouch.
    fields:
      RANGE: 10 m
```
Sin `category`, la categoría es el **nombre del archivo** (`weakness.yaml` → *Weakness*, `improvised-weapons.yaml` → *Improvised Weapons*): así están `weakness.yaml`, `memento.yaml` y `appearance.yaml` del Core, un archivo por categoría. Las entidades no llevan número: el orden del archivo es el orden de las filas. Una categoría en `rollable` se puede tirar: el dado
tiene tantas caras como entidades hay (dos entidades, D2) y sale una al azar entre ellas. (Con `roll: "1-3"` en cada entidad se
puede fijar a mano qué tirada da cuál.)
Una regla muestra la tabla de una categoría donde su texto tiene una línea `{{table: Odd Weather}}`; si ningún texto la coloca,
aparece en la regla `Tables · <pack>`. Un pack puede sumar entidades a una categoría del Core (o traer categorías propias) con solo
escribirlas. La forma antigua, una lista `tables:` con `columns` y `rows`, sigue aceptándose (y `tables.yaml`, más abajo).

### actions.yaml — acciones de juego

Las acciones (Actions, Free Actions, Movement…) van en grupos. El cargador las convierte en el capítulo **Actions** de Reference:
una página (una pestaña) por grupo y, en cada una, las acciones como filas; en la web, cada acción es un elemento de la lista con su
descripción al lado. Otro pack puede **sumar acciones a un grupo que ya existe** (nombrando su `id`) o traer **grupos propios**.
```yaml
format: 1
source: rulebook            # opcional: la fuente del capítulo
# el texto general del capítulo (la pestaña General Info) va en `intro:` aquí, arriba del todo (Core: body y secciones, como cualquier intro)
intro: "Texto general que va arriba de todo el capítulo."
groups:
  - id: stealth             # lo que usan las acciones en "group"
    name: Stealth           # el título de la pestaña
    table: Stealth Actions  # opcional: título de la tabla (por defecto, el nombre del grupo)
    intro: |
      Texto que va antes de la lista de esa pestaña.
actions:
  - name: Hide
    group: stealth
    description: Slip out of sight.
    fields:                 # opcional: partes con nombre de la acción (cada nombre es una columna más de la tabla del grupo)
      Durability: Texto que solo esta acción tiene.
```
Un grupo con un `id` que ya existe no se vuelve a definir: sus acciones se agregan a la tabla del grupo. Una acción sin `name`,
o de un grupo que no existe, se avisa y se omite. Los `fields` de una acción se muestran, con su nombre como título, debajo de su
descripción (los campos vacíos no se muestran). Una palabra clave `{{key: parry}}` escrita en una descripción o en un campo
funciona como en cualquier texto y apunta a la página del grupo.

### rules.yaml — reglas y homerules
```yaml
rules:
  - name: Camping
    source: zine
    body: Descansar bien cuesta una ración.
    children:
      - name: Fogatas
        body:
          - Mantené una encendida.
          - Con lluvia, tirada de Supervivencia.
      - name: Guardias
        children:
          - name: Guardia de noche
            body: "…"
  - name: Fumbles
    parent: core/rule/combat
    body: Un 20 en un ataque es un desastre.
  - name: Melee, a nuestra manera
    replaces: core/rule/melee-combat
    body: Sin paradas gratis.
```
Las reglas forman un **árbol** (lo que muestra el módulo Rules) y se escriben **anidadas**: una regla lista sus `children` dentro de sí
misma. Las de Core traen el texto de los libros; cualquier otro pack puede sumar las suyas:
* `name` (obligatorio) y `body` (un texto, o una lista de párrafos). `page` funciona como en los demás tipos.
* `source`: de dónde viene. Una regla **hija que no lo pone hereda el de su padre**, así que basta escribirlo en la raíz.
* `id`: opcional; sale del `name` en minúsculas (`Guardia de noche` → `guardia-de-noche`, y con un repetido `-2`). Solo hace falta
  ponerlo para fijar una clave que otros packs van a nombrar. La clave de cada regla es `<pack>/rule/<id>`
  (en Core: `melee-combat`, `boons-banes`; los títulos repetidos llevan delante el de su padre).
* `parent` (solo para reglas **en la raíz del archivo**): cuelga la regla de otra que ya existe. Es la clave completa de una
  regla de un pack anterior (`core/rule/combat`) o el `id` de otra regla de este pack. Dentro de un árbol se ignora: manda
  el lugar donde está escrita. Si el padre no existe se avisa y va a la raíz.
* `replaces`: en lugar de agregar una regla, **cambia** la que tenga esa clave: conserva su lugar y su clave, toma el título y el
  texto nuevos, muestra la fuente del pack y dice *"Changed by <pack>"*. Sus `children` se agregan debajo. Si la regla no existe,
  se avisa y se omite.
* `see`: a qué otros datos apunta la regla, para que quien la lee salte ahí (aparece como una fila **See also** de botones). Es una lista
  de textos, cada uno una **categoría** (`kin`, `professions`, `skills`, `abilities`, `spells`, `weapons`, `armor`, `gear`, `creatures`:
  abre esa lista), la **clave de una entrada** (`core/kin/human`, `core/profession/thief`, `core/skill/languages`: abre la ficha) o la
  **clave de otra regla** (`core/rule/melee-combat`). Un `see` que no apunta a nada se avisa al cargar el pack. Así una regla
  puede decir «elegí un kin» y llevar a la lista de Kin, que vive en otro YAML.
* `nav`: solo en un capítulo de primer nivel. Le da **página propia** en ese grupo de la barra de la izquierda, en vez de estar
  dentro de Rules: `nav: Reference` (así están *Character Creation*, *Combat*, *Actions* y *World*). El grupo también puede ser otro texto (aparece como un encabezado nuevo).
  La página aparece al abrir la app (tras un cambio en caliente, al reiniciarla). Si el capítulo
  no tiene texto propio (ni `body`, ni `sections`, ni `tables`), no aparece como entrada: sus `children` son el primer nivel de su
  página (así está *Combat*).
* **Cualquier otra clave** de una regla se conserva como dato para el programa, como en las fichas (`step: "4"`, `trained_skills: 6`,
  `attribute_mods: { AGL: 1 }`, `optional: true`): el creador de personajes los lee de ahí. Texto y números tal cual; objetos y listas,
  como su YAML. `step` además se muestra delante del título («4. Age») en Rules.
* Core se carga siempre primero, así que sus reglas existen cuando el homebrew las nombra. Apagar el pack de homerules
  deja las reglas del libro como estaban. El árbol admite hasta 24 niveles.

Un ejemplo es **Character Creation** en Core: los trece pasos del libro en orden (`step` del 1 al 13), cada uno con su texto, sus tablas
y un `see` hacia donde salen sus opciones, y con los datos que el creador necesita (por ejemplo, `Young`, `Adult` y `Old` dicen cuántas
habilidades entrenadas dan y cómo cambian los atributos). Sirve como referencia para el máster y como base del creador de personajes.

## changes.yaml: ediciones y borrados desde la web

Un pack puede traer un `changes.yaml` (lo escribe la web, docs/WEB.md "Editar las reglas"): `removed: {clave: título}`, `changed: {clave: ficha}` y `added: [ficha con `key`]`. Se aplica sobre todo lo cargado, sin tocar los archivos de los demás packs; el formato de una ficha está en la cabecera de `src/parsing/changes.cpp`.

## Cómo se combina con el resto

* La búsqueda cubre todos los packs activos; las criaturas, hechizos, etc. del homebrew se listan en sus páginas
  junto a los del Core, con su fuente.
* Cada entrada tiene una **clave estable** `<pack>/<tipo>/<id>` (`frostmarch/spell/rime-ward`). Los personajes, el
  encuentro y los «recientes» se guardan con esas claves, no con números: apagar, quitar, actualizar o reordenar un pack no los rompe.
  Si un pack se quita, las fichas siguen mostrando el nombre que guardaron.
* Cambiar el `id` de una entrada en una versión nueva del pack rompe el vínculo con los personajes que ya la usan: conviene
  fijar los `id` desde el principio.
* Límites: 64 MB por archivo YAML, 5 000 archivos y 512 MB por pack; solo se importan `.yaml .png .jpg .jpeg .gif .bmp .txt .md`.
  Un `.zip` con rutas que intenten salir de la carpeta (`../`) se rechaza.

## Traducciones

### Archivos de textos: `i18n/en.csv` y `i18n/es.csv` (la forma nueva)

Los archivos de datos migrados (todo `data/systems/dragonbane` y los packs `core` y `mistyvale`, salvo manifiestos y `strings.yaml`) no llevan palabras:
cada entidad tiene un `id` explícito y cada texto es una **clave** `LOC_...` (`name: LOC_SKILL_BUSHCRAFT`, `description: LOC_SKILL_BUSHCRAFT_DESC`).
Las palabras viven en `i18n/en.csv` y `i18n/es.csv` del pack (o de `data/systems/dragonbane`), con la forma `key,text` (CSV estándar: comillas
dobles si el texto lleva coma, comillas o saltos de línea). Para agregar un idioma basta escribir su `xx.csv`.

* Los `id` son `<lo que es>_<nombre en camelCase>`: `skills_bluffing`, `ability_musician`, `spell_cookFood`, `profession_bard`, `injuries_teethKnockedOut`
  (en un archivo de `entities` el prefijo es el nombre del archivo). Un nombre con número aparte usa `_`: `creature_skeletons_2`. La **clave** de la
  carta (`core/skill/myths-and-legends`) sale del id sin el prefijo, con un `-` antes de cada mayúscula, y no cambia. Las listas que nombran
  otras cosas las nombran por id (`skills: [skills_acrobatics]`, `heroic_abilities`, `innate_abilities`, `banes`, y el `group` de una acción);
  un nombre suelto, como el de un homebrew, también se acepta. Los `id` de los capítulos de una aventura no cambian.
* Lo que una carta nombra de otra se ve como **link** por sí solo: la habilidad innata de una raza, las habilidades y la aptitud heroica de una
  profesión, las desventajas (`banes`) de una armadura. Para cualquier otro texto, escribe el link a mano (`[[Flexible|core/ability/adaptive]]`;
  el destino puede ser el nombre en inglés o la clave completa de la carta, y el link abre la página de su tipo).
* Una carta puede **incluir** a otra dentro de su texto con una línea que sea solo `{{include: ability_adaptive}}` (el id, la clave completa o
  el nombre): se dibuja ahí como una tarjeta propia que se **abre y se cierra**, con su nombre (que lleva a ella), sus campos y su texto. Hay dos formas de nombrar a otra carta: **Include** (se muestra ahí mismo) y **Link** (`[[nombre|clave]]`: solo el nombre, que lleva a su página); la guía para elegir está en `.claude/skills/linking-entities`. La página de Razas lo hace sola con
  cada `innate_abilities` de la raza que su texto no incluya ya; el yaml no escribe nada.
* Una clave es `LOC_` + mayúsculas, dígitos y `_`. Un texto que falta en el idioma pedido cae al inglés y, si tampoco está, se muestra la propia clave.
* Las claves valen en cualquier lugar de un archivo (valores y nombres de clave de un mapa). Los campos `fields` usan claves como etiqueta.
* `{agility}` dentro de un texto se reemplaza por la abreviatura de ese atributo en el idioma activo.
* Un `name` o `category` que es clave conserva su inglés (`_key`, `_category_key`), así las claves de entidades, los vínculos y `rollable` no cambian.
* Un homebrew puede seguir escribiendo texto plano, o traer su propio `i18n/*.csv` con sus claves.
* Atributos: `data/systems/dragonbane/attributes.yaml` (ids `strength`, `agility`...; `name`, `abbr`, `description` son claves) y las tablas numéricas
  (`base-chance`, `movement-modifier`, `damage-bonus`) en `data/systems/dragonbane/lookups.yaml`. Los códigos viejos (`STR`...) se aceptan como `aliases`.

### Superposición por idioma (la forma anterior, aún válida para packs que no migraron)

Los datos se escriben en inglés: los `id`, las claves, los nombres que usan los personajes guardados y los archivos de la app están
en inglés y no cambian con el idioma. Un pack (y `data/systems/dragonbane`) puede traer, al lado de sus archivos, la **traducción** de cada uno:

```
mipack/
  spells.yaml
  creatures.yaml
  i18n/
    es/
      spells.yaml        # solo lo que cambia: nombres, textos, categorías
      creatures.yaml
      images/maps/...    # opcional: un dibujo con palabras escritas, en ese idioma
```

Cuando se lee el contenido en ese idioma, la traducción se **superpone** al archivo inglés, que sigue siendo el que manda:

* Los objetos se combinan clave por clave: lo que la traducción no dice queda como en inglés (números, `rollable`, `roll`, `page`...).
* Una **lista de objetos** se empareja ítem por ítem: por `id` si lo tienen, o por el nombre inglés escrito como `en:`
  (`- en: Frost` / `name: Congelar`); si no hay ninguno de los dos, por posición. Un ítem de la traducción que no encuentra pareja se ignora.
* Una lista de valores simples y todo objeto `fields` (los atributos de una criatura) **se reemplazan enteros**: la traducción tiene que
  traerlos completos (`fields: { Ferocidad: 2, Tamaño: Normal, ... }`).
* Lo que se renombra conserva su inglés: un `name` traducido guarda el inglés como `_key` (de ahí sale la clave de la entrada, que no
  cambia) y una `category` traducida lo guarda como `_category_key`. Por eso un personaje guardado en inglés se abre igual en español.
* Los vínculos siguen apuntando al inglés y muestran el texto traducido: `[[Congelar|Frost]]`, `{{key: tirada de rescate | death roll}}`,
  `{{table: Random Events}}` (el nombre inglés de la tabla).
* `manifest.yaml` también se traduce: `name`, `description` y, en `sources`, el `title`, `short` y `file` de cada libro (el PDF en ese
  idioma). La numeración de páginas es la del libro inglés.
* Una aventura (`adventure.yaml`) se traduce igual: `title` y `chapters`, cada capítulo y sección emparejados por `id`, con su `title` y
  su `body`. Los dibujos de la aventura que llevan palabras (mapas con nombres, cabeceras de capítulo) pueden tener su versión en
  `i18n/<idioma>/images/...`, con la misma ruta que el inglés; los que no la tienen se muestran como están.
* Las palabras del programa (botones, mensajes) no están en los packs: van en `data/i18n/<idioma>/strings.yaml` (las de todos los sistemas) y `data/systems/<sistema>/i18n/<idioma>/strings.yaml` (las propias de un sistema)
  (`"English text": "traducción"`) y, en la web, en `web/client/src/locales/<idioma>.js`.

Idiomas disponibles: inglés (`en`) y español (`es`). Core y El Valle Brumoso traen la traducción completa de los libros en español
(textos tal como en los libros en español; si una regla difiere, vale la inglesa).
