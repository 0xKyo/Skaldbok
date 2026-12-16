---
name: crear-monstruo
description: Crear Monstruo. Cómo crear monstruos de DC20 para Skaldbok con las reglas del DC20 Monster Starter Pack (estadísticas por nivel y dificultad, rasgos, acciones, mejoras, reacciones y acciones legendarias), con su texto y un prompt de arte para ComfyUI en el estilo del bestiario. Usala siempre que haya que crear, cambiar o revisar un monstruo, una criatura o un PNJ de combate de DC20, uno o cientos.
---

# Crear Monstruo (DC20)

Un monstruo de DC20 se escribe a mano en `tools/dc20/monsters/<familia>.yaml` y lo convierte en carta `python tools/dc20/monsters.py`:
- revisa sus números contra las tablas de abajo;
- lo escribe en su pack;
- agrega su prompt a los archivos de arte.

Destinos:
- `starter.yaml` contiene los cinco ejemplos del Starter Pack y va al pack **Core**.
- Todos los demás archivos van al pack **Skaldbok Bestiary** (`data/systems/dc20/packs/bestiary/`).

Nunca edites `data/systems/dc20/packs/*/monsters.yaml`: el comando lo reescribe.

## Pasos

1. **Concepto.** Decidí qué es y qué hace en combate:
   - una frase de lore;
   - un rol, un nivel y una dificultad;
   - qué lo hace distinto de los otros monstruos.
   Nada de criaturas ni nombres propios de otros juegos (por ejemplo beholder, mind flayer/illithid, displacer beast, owlbear, githyanki, yuan-ti, umber hulk, slaad, kuo-toa, tarrasque). Los seres del folclore y la mitología sí se pueden usar (troll, harpía, basilisco, wyvern, kelpie, draugr...).
2. **Números.** Partí de la fila de su nivel y la columna de su dificultad en la tabla de abajo. Después **mezclá alto con bajo**:
   - un asesino tiene más daño y menos PV;
   - un bruto tiene PD alta y AD baja;
   - una bestia enorme pega fuerte pero es lenta y fácil de acertar.
   Nunca todo alto a la vez.
3. **Al menos un rasgo** que lo distinga (ver *Rasgos rápidos*). Después sus **acciones** con su costo en PA y, si tiene sentido, **mejoras**, **reacciones** (pocas: cada reacción complica al DJ) y, solo para Boss y Solo, **acciones legendarias**.
4. **Texto.**
   - `lore`: 1 o 2 frases de qué es.
   - `tactics`: cómo pelea, su "combo" de PA.
   - `habitat`: dónde se lo encuentra.
5. **Arte.** En `art`, una descripción visual del monstruo en inglés (ver *Prompt de arte*).
6. **Revisá** con `python tools/dc20/monsters.py --check`: 0 errores y 0 avisos. Si un aviso es una decisión de diseño, cambiá el número igual. El rango ya es generoso.
7. **Escribí** con `python tools/dc20/monsters.py`, que arma los packs y `data/systems/dc20/art/`. Con `--stats` ves cuántos hay por nivel, tipo, rol y dificultad.

## Formato

Los textos van **siempre entre comillas dobles**: un texto con «: » sin comillas rompe el YAML.

```yaml
monsters:
  - name: "Bog Lantern"          # nombre en inglés (DC20 está en inglés); único en todo el bestiario
    size: "Small"                # Tiny, Small, Medium, Large, Huge, Gargantuan
    type: "Fey"                  # Aberration, Beast, Celestial, Construct, Dragon, Elemental, Fey, Fiend, Giant,
                                 # Humanoid, Monstrosity, Ooze, Plant, Undead
    level: 2                     # 1 a 10
    role: "Controller"           # Brute, Skirmisher, Lurker, Leader, Artillery, Controller, Defender, Support
    tier: "Low"                  # Minion, Low, Mid, High, Boss, Solo (la dificultad)
    hp: 7
    pd: 13
    ad: 8
    pdr: 0                       # opcionales: reducción de daño Física, Elemental, Mística
    edr: 0
    mdr: 0
    attributes: [-2, 3, 1, 0]    # MIG, AGI, CHA, INT (de -4 al Límite de Atributo del nivel)
    saves: ["agility"]           # salvaciones con Maestría: atributo + Maestría de Combate
    # attack: 4                  # opcional: por defecto el de la tabla (±1 permitido)
    # save_dc: 14                # opcional: siempre 10 + Ataque
    speed: 5                     # opcional, por defecto 5 (tortuga 2, caballo 8)
    movement: ["Fly 5", "Hover"] # opcional: otras formas de moverse
    # ap: 4                      # opcional: por defecto el de su dificultad (Minion 2, Solo 8)
    # lap: 2                     # opcional: Puntos de Acción Legendaria (Boss 2, Solo 4)
    # boss_points: 1             # opcional: Puntos de Jefe (1-3), se recuperan con un Descanso Largo
    skills: ["Stealth +5", "Trickery +5"]       # las 12 de DC20, ± el Ataque
    senses: "Darkvision 10"
    languages: "Sylvan"
    resistances: ["Cold (1)"]                    # también "Fire (Half)"
    vulnerabilities: ["Radiant (1)"]
    immunities: ["Poison"]
    condition_immunities: ["Charmed"]
    features:                    # «Nombre: texto»
      - "Will-o'-Wisp: It sheds Dim Light in 3 Spaces and can make it go dark for free."
    actions:                     # «(PA) Nombre: texto»; el daño, «N Tipo»
      - "(1) Lure: Ranged 10, 1 Psychic. The target makes a Charisma Save. Failure: It must move 1 Space toward the Bog Lantern."
    enhancements:                # «(+PA) Nombre: texto»
      - "(+1) Mire: Physical Save. Failure: Slowed 1 until the end of its next turn."
    reactions:                   # «(PA) Nombre: texto» (pocas)
      - "(1) Flicker: When it is targeted by an Attack, it teleports 1 Space; the Attack has DisADV."
    legendary: []                # «(LAP) Nombre: texto», solo Boss y Solo
    lore: "A drowned light of the marsh that leads travelers into the deep water and feeds on their fear as they sink."
    tactics: "It keeps its distance, lures one target into the bog with Lure + Mire, and flickers away from anything that closes in."
    habitat: ["Swamp", "Marsh"]
    art: "a small glowing marsh spirit made of greenish flame and drifting reeds, hollow eyes in a lantern-like body, trailing wisps over black water"
```

## Números por nivel y dificultad

Es la tabla de `python tools/dc20/monsters.py --table`.
- Los niveles 1 y 2 son los del Starter Pack.
- Desde nivel 3 se extrapolan como crecen los PJ:
  - Ataque = Maestría de Combate + Límite de Atributo de un PJ;
  - CD = 10 + Ataque;
  - las Defensas buscan un 65 % de acierto de los PJ;
  - los PV crecen 5 por nivel, como la fórmula de PV del encuentro del pack (×10 en nivel 1, ×15 en nivel 2);
  - el daño base crece 1 cada 2 niveles (un tercio de los PV de un PJ por ronda).

| Nivel | Ataque / CD | CM | Límite atr. | PD (rango) | AD (rango) | RD máx | Daño base (Mid) | PV Minion | Low | Mid | High | Boss | Solo |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | +4 / 14 | 1 | 3 | 12 (8–17) | 10 (6–16) | 1 | 1 | 1 | 5 | 10 | 15 | 20 | 25 |
| 2 | +4 / 14 | 1 | 3 | 12 (8–17) | 10 (6–16) | 1 | 1 | 2 | 7 | 15 | 20 | 25 | 35 |
| 3 | +5 / 15 | 2 | 3 | 13 (9–18) | 11 (7–17) | 1 | 2 | 2 | 10 | 20 | 30 | 40 | 50 |
| 4 | +5 / 15 | 2 | 3 | 13 (9–18) | 11 (7–17) | 1 | 2 | 3 | 12 | 25 | 35 | 45 | 60 |
| 5 | +7 / 17 | 3 | 4 | 15 (11–20) | 13 (9–19) | 2 | 3 | 3 | 15 | 30 | 45 | 60 | 75 |
| 6 | +7 / 17 | 3 | 4 | 15 (11–20) | 13 (9–19) | 2 | 3 | 3 | 17 | 35 | 50 | 65 | 85 |
| 7 | +8 / 18 | 4 | 4 | 16 (12–21) | 14 (10–20) | 2 | 4 | 3 | 20 | 40 | 60 | 80 | 100 |
| 8 | +8 / 18 | 4 | 4 | 16 (12–21) | 14 (10–20) | 2 | 4 | 4 | 22 | 45 | 65 | 85 | 110 |
| 9 | +9 / 19 | 5 | 4 | 17 (13–22) | 15 (11–21) | 3 | 5 | 4 | 25 | 50 | 75 | 100 | 125 |
| 10 | +10 / 20 | 5 | 5 | 18 (14–23) | 16 (12–22) | 3 | 5 | 4 | 27 | 55 | 80 | 105 | 135 |

**Ajustes por dificultad**, sobre la columna Mid de la fila:

| | Minion | Low | Mid | High | Boss | Solo |
|---|---|---|---|---|---|---|
| PD | −2 | −4 | ±0 | +2 | +4 | +4 |
| AD (Mid = la de la tabla −2) | −2 | −2 | −2 | ±0 | +2 | +4 |
| Daño base | ±0 | ±0 | ±0 | +1 | +2 | +2 |
| PA | 2 | 4 | 4 | 4 | 4 | 8 |
| PA Legendaria | 0 | 0 | 0 | 0 | 2 | 4 |
| RD habitual | 0 | 0 | 0 | 0 | 1 (×RD máx) | 1 (×RD máx) |

Qué revisa el validador (`monsters.py`):
- **PV**:
  - entre 60 % y 135 % del de su dificultad;
  - cada punto de RD permite 4 PV menos (el pack: 1 PDR = 6 PV en vez de 10 a nivel 1);
  - un Minion, entre 1 y el de la tabla (cae de un golpe).
- **Defensas**: PD y AD dentro del rango del nivel (el *Low* y el *High* del pack). PV, PD y AD altos a la vez dan aviso.
- **Ataque**: el de la tabla ±1. La CD es 10 + Ataque. Las habilidades con Maestría van alrededor del Ataque (+0 a +1).
- **Daño** de una acción: hasta el daño base de su nivel y dificultad, **+1 por cada PA por encima de 1**.
  - Ejemplo: una acción de (2) a nivel 1 Mid hace hasta 2 (+1 de margen).
  - Un monstruo hace más daño **gastando PA**: 1 PA de ataque + PA de mejoras.
  - Apuntá a un tercio de los PV de un PJ por ronda: unos 3 a nivel 1, 6 a nivel 5 y 9 a nivel 10.
- **Atributos**: de −4 al Límite de Atributo, +1 para Boss y Solo.

**Encuentros** (del pack, extrapolado):
- PV totales de los monstruos = PJ × (5 × nivel + 5): ×10 en nivel 1, ×15 en nivel 2.
- PA totales = PJ × 4.

## Rasgos rápidos (del Starter Pack)

- **Ataque**:
  - *Cleave*: 1 Ataque a 2 objetivos adyacentes por turno.
  - *Rampage*: +1 al daño base cada ronda.
  - *Enrage*: +1 de daño al quedar Bloodied.
- **Defensa**:
  - *Regeneration*: cura 2 PV al empezar su turno.
  - *Resistance*: Resistencia (Half) a un tipo.
  - *Shielded*: 1 PA por 2 PV temporales, no se acumulan.
- **Utilidad**:
  - *Shot Caller*: su Help da +1 de daño.
  - *Inspire*: un dado de Help gratis por turno.
  - *Walls*: 1 PA para un muro de 4 Spaces.
- **Otras ideas**:
  - cambiar el tipo de daño;
  - *Reach* 2 o 3;
  - darle Death's Door como a un PJ;
  - darle rasgos de clase de un PJ (Action Surge, Arcane Sigil, Debilitating Strike, Rage...).
- **Pasivos**: +1 de daño contra un objetivo con una condición (Bleeding, Prone, Poisoned, Exposed...) o en una situación (flanqueado, tras moverse 2 Spaces...).

## Mejoras y efectos de salvación (del Starter Pack)

- **Mejoras de ataque, (+1) cada una**:
  - ADV para sí;
  - +1 Space de alcance (+5 a distancia);
  - +1 de daño, que puede ser de otro tipo.
- **Efectos de salvación, (+1) cada uno**. El objetivo hace una sola salvación aunque se combinen varios.
  - Los efectos posibles son: Knockback (1 Space, +1 cada 5 de fallo), Slowed 1, Exposed, Hindered, Impaired, Dazed, Grappled, Bleeding, Burning y Vicious (DisADV en una salvación que imponga).
  - Los fuertes cuestan **(+2)**: Prone, Poisoned, Restrained, Exhausted, Weakened.
- Se escriben como «(+1) Nombre: Physical Save. Failure: ...». Las salvaciones son *Physical Save*, *Mental Save* o la de un atributo, por ejemplo *Might Save*.

## Monstruos legendarios (Boss y Solo)

- **PA Legendaria (LAP)**:
  - se gastan entre los turnos de los PJ, nunca en el propio turno;
  - 1 LAP equivale a una acción de 1 PA;
  - se recargan al empezar la ronda;
  - por lo general no son más que la cantidad de PJ.
- **Acciones legendarias**: «(1) Nombre: texto», alguna de 2.
- **Puntos de Jefe** (`boss_points`, 1–3, se recuperan con un Descanso Largo):
  - tener éxito en una salvación fallada;
  - reducir a la mitad el daño recién recibido;
  - un uso propio del monstruo, como recargar el aliento o absorber fuego.
- También podés dárselos, con mesura, a un High (un jefe goblin).

## Tipos de daño

- **Físico**: Bludgeoning, Piercing, Slashing.
- **Elemental**: Cold, Corrosion, Fire, Lightning, Poison.
- **Místico**: Psychic, Radiant, Umbral.
- **True**, que nada reduce.

Las reducciones van por familia: PDR para el físico, EDR para el elemental, MDR para el místico.

## Prompt de arte

`art` es **solo la descripción visual del monstruo**, en inglés. El comando le agrega el tamaño y el estilo del bestiario, una ilustración de cuento pintada:
- acuarela y tinta sepia sobre papel;
- paleta terrosa: ocre, rojo óxido, verde oliva y gris cálido;
- la criatura entera sobre fondo blanco.

El estilo completo está en `data/systems/dc20/art/style.txt` y el prompt negativo en `negative.txt`.

Una buena descripción tiene, en este orden:
1. qué es: "a hunched goblin scavenger";
2. cuerpo y cara;
3. ropa, armadura o piel, con color y material;
4. arma u objeto;
5. pose o acción;
6. un detalle que lo haga único: "a string of stolen spoons around its neck".

Reglas:
- De 25 a 60 palabras.
- Sin nombres de artistas, juegos ni marcas, y sin texto en la imagen.
- Sin escenario elaborado: a lo sumo un elemento, como "standing in shallow water".
- El tamaño no se escribe: lo agrega el comando.

## Muchos monstruos de una vez

Un archivo por familia: `beasts.yaml`, `undead.yaml`, `humanoids.yaml`... Repartí niveles y dificultades:
- unos 30 por nivel;
- más Mid y Low que High;
- pocos Boss y Solo, y casi todos los Solo de nivel 5 o más.

Cada monstruo necesita algo propio: un rasgo, una acción con un efecto o una táctica. Dos lobos que solo cambian los números son uno. Antes de terminar corré `--check` y `--stats`.

## Dónde se ve

- En Skaldbok, pestaña **Reglas → Monsters**: el bloque de estadísticas del monstruo, con su prompt para copiar.
- El capítulo **Monsters** de Reglas tiene el texto del Starter Pack.
- Cuando generes la imagen en ComfyUI, guardala con el nombre de la columna `file` de `data/systems/dc20/art/prompts.csv` (`images/monsters/<id>.png` dentro de su pack). Después corré otra vez `python tools/dc20/monsters.py` y reiniciá el servidor: la ficha la muestra.
