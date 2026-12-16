# Aventuras

Una aventura **no es de ningún sistema de juego**: la misma se lee con Dragonbane o con DC20. Lo que cambia según el sistema que corre son las
fichas de sus PNJ y monstruos. Cada sistema les da las suyas, y si no tiene, la aventura muestra quién es cada uno (nombre, descripción,
retrato) sin ficha.

## Dónde están

| Qué | Dónde |
|---|---|
| Las de los libros | `data/adventures/<id>/` |
| Las que escribe el máster (Homebrew › Adventure) | `<carpeta del máster>/packs/<id>/` |
| Las que trae un sistema solo para él | `data/systems/<sistema>/packs/<id>/` (con su `adventure.yaml`) |

Si dos tienen el mismo id gana la del máster. La pestaña **Adventures** lista todas, corra el sistema que corra.

## Qué tiene una aventura

```
data/adventures/mistyvale/
  manifest.yaml      id, nombre, los PDF de los que sale; system: any
  adventure.yaml     el árbol: capítulos, secciones, lugares, PNJ, recuadros, mapas, tablas
  tables.yaml        sus tablas (las que los nodos nombran con table:)
  cast.yaml          su elenco: los PNJ y monstruos, sin sistema
  images/            mapas, ilustraciones, retratos
  i18n/<idioma>.csv  sus textos (LOC_...); i18n/es/images: los mapas con palabras traducidas
```

### El elenco (`cast.yaml`)

```yaml
cast:
  - id: hardy
    name: LOC_CREATURE_HARDY
    kind: npc                     # npc, monster o animal
    category: LOC_CATEGORY_OUTSKIRT
    description: LOC_CREATURE_HARDY_DESC
    image: images/people/outskirt-locations-2a-south-gate-hardy.jpg
    stats:                        # la ficha que cada sistema le da: la clave de una criatura de su contenido
      dragonbane: mistyvale/monster/hardy
```

Los nodos de `adventure.yaml` nombran al elenco por su id (`creatures: [hardy]`). Con el sistema que corre, cada uno se muestra así:

1. Si `stats` dice qué criatura de ese sistema lo juega y está cargada, **esa ficha**.
2. Si no, y el sistema tiene una criatura **con el mismo nombre** en inglés (un *Wolf*), esa, marcada como «la ficha de Wolf de DC20».
3. Si no, **su perfil**: nombre, categoría, descripción y retrato, con el aviso de que el sistema todavía no tiene ficha para él.

Un nodo puede nombrar también la clave de una criatura (`core/monster/wolf`), como hacían las aventuras de antes del elenco. Se busca
primero en el elenco quién la tiene en `stats`, y si nadie, se toma tal cual.

### Las fichas

Las fichas son contenido del sistema: un pack más, que se carga solo cuando corre ese sistema. Las de Misty Vale para Dragonbane están en
`data/systems/dragonbane/packs/mistyvale` (sus 34 PNJ con nombre); los 47 grupos y monstruos de la aventura siguen en el Core de Dragonbane
(`core/monster/adventure-...`). Para darle fichas en otro sistema alcanza con un pack de ese sistema con sus criaturas y una línea más en
`stats` de cada uno.

## Las aventuras del máster

El editor de Homebrew › Adventure guarda el árbol y, al guardar, el **elenco**: cada criatura que se eligió del desplegable (las del
sistema que corre) queda en `cast.yaml` con su nombre, tipo, categoría y descripción, y su ficha en ese sistema (`stats`). Así la aventura
sigue diciendo quién es cada uno cuando corre otro sistema. Su manifiesto dice `system: any`; las que se hicieron antes lo dicen desde la
próxima vez que se guardan (y mientras tanto, como no tienen contenido de ningún sistema, se leen igual).

## De dónde sale Misty Vale

`tools/mistyvale.py` lee el PDF y escribe un pack de Dragonbane con todo junto (el formato de antes); `tools/split_adventure.py` lo
reparte en la aventura (`data/adventures/mistyvale`) y las fichas (`data/systems/dragonbane/packs/mistyvale`). Ver `tools/README.md`.
