# Pokémon Cell Zero

<p align="center">
  <img src="docs/logo_animado.gif" width="280" alt="Logo animado de Pokémon Cell Zero">
</p>

Juego de Pokémon fan-made en **2.5D**: pixel art + low poly + mundo 3D.
Aquí vamos subiendo todo lo que creamos para el juego: modelos, materiales, sprites y, más adelante, el código del juego.

> Proyecto fan sin ánimo de lucro. Pokémon y todos los nombres relacionados son propiedad de Nintendo / Game Freak / The Pokémon Company. Los sprites incluidos pertenecen a sus autores originales.

## El ordenador de Cell Zero (demo interactiva)

![Ordenador CZ-79 de Pokémon Cell Zero cambiando de pantalla](docs/ordenador_demo.gif?v=2)

*Así va cambiando de pantalla: arranque → modelos 3D → sprites animados → entrenadores → escenarios → objetos → apagado.*

**`docs/index.html`** es un ordenador retro falso hecho con HTML/CSS/JS (sin dependencias): enciende la pantalla y cambia entre **modelos 3D, sprites animados, entrenadores, escenarios y objetos** del proyecto.

- **En línea (GitHub Pages):** https://javiergdv100-arch.github.io/pokemon-cell-zero/ — funciona directamente ahí, sin redirección.
- **En local:** abre `docs/index.html` en el navegador (doble clic; funciona sin conexión).
- **Controles:** teclas <kbd>1</kbd>–<kbd>5</kbd> cambian de categoría · <kbd>←</kbd> <kbd>→</kbd> o <kbd>Espacio</kbd> pasan diapositiva · <kbd>Enter</kbd> pone uno al azar · también puedes **clicar las teclas del ordenador** (`RUN`, `STOP`, flechas, `◄ ►`…) · el piloto **PWR** enciende y apaga la pantalla.

## Estructura

| Ruta | Qué es |
|---|---|
| `models/logo/` | Logo 3D del juego: emblema de cristal (esmeralda + zafiro + hielo) · `build_logo.py`, `boceto.py`, `LogoCellZero.blend`, `logo.glb` y renders 2048 / transparente |
| `models/hierba/` | Modelo 3D de hierba alta estilo Pokémon 2.5D · `HierbaPokemon.blend`, renders y script generador |
| `assets/sprites/` | Colección de sprites: Pokémon (front/back/shiny/icons/footprints), entrenadores, escenarios, objetos, medallas y tipos · incluye `index.html` como visor |
| `docs/` | Portada (`portada.png`), ordenador retro interactivo (`index.html`, `pc.css`, `pc.js`), su captura y `modelos/` + `galeria/` para que Pages sea autocontenido |

## Logo (`models/logo`)

*Logo animado (GIF con **fondo transparente**, 48 fotogramas en bucle, SIN giro): el cristal flota arriba/abajo con un ligero vaivén lateral y un giro muy suave, las motas de luz de alrededor se mueven en pequeñas órbitas y parpadean, los fragmentos flotan, y los materiales y la iluminación están animados (luces de color orbitando, emisión de los cristales respirando, núcleo latiendo). También en `docs/logo_animado.gif`, `models/logo/renders/logo_animado.gif` y en el Escritorio (`logo_pokemon_cell_zero.gif`).*

![Boceto del logo](docs/boceto_logo.png)

Emblema de cristal hecho en Blender con materiales procedurales (sin imágenes) y renderizado con **Cycles + OptiX** y post Bloom:

- **Diseño:** racimo vertical de cristales en punta sobre fondo gris oscuro (sin halo de agua): 8 puntas grandes al fondo (turquesa arriba, zafiro/azul profundo abajo y derecha, esmeralda y menta a la izquierda), segunda corona de 8 cristales girada 22,5°, 15 astillas medianas que rompen la silueta, corona frontal de 8 cristales, estrella interior, núcleo blanco-verde con destellos en cruz, 40 chispas y 9 fragmentos flotantes.
- **Materiales:** Glass + Emission mezclados por fresnel (aristas encendidas), grietas finas Voronoi, *Starry* (Voronoi F1) para el polvo de estrellas del zafiro, rampas de color por radio, variación de paleta con ruido 3D y grano de escarcha (bump); núcleo y chispas emisivos; luces de estudio clave/relleno/contra + luces de color verde y azul; Bloom en el compositor.
- **Boceto:** `boceto.py` → `renders/boceto.png` (esquema 2D de la forma actual: puntas grandes, segunda corona girada 22.5°, 15 astillas, corona frontal, estrella interior, núcleo con destellos y fragmentos).
- **Salidas:** `renders/logo_2048.png`, `renders/logo_transparent.png` (fondo transparente), `renders/logo_animado.gif` (**fondo transparente**, 48 fotogramas: flotación del cristal + motas moviéndose + materiales y luces animados, sin giro: `render_anim.py`), `logo.glb`; copias para web en `docs/logo.png` (512), `docs/logo_1024.png`, `docs/logo_256.png`, `docs/logo_animado.gif`.

Regenerar:

```powershell
blender --background --factory-startup --python models/logo/build_logo.py -- final
blender --background --factory-startup models/logo/LogoCellZero.blend --python models/logo/render_anim.py
```

## Modelo de hierba (`models/hierba`)

- **Low poly sin imágenes:** 6 hojas prototipo de 19 vértices / 22 triángulos cada una.
- **Materiales procedurales de Blender** (sin texturas de imagen): rejilla de píxeles 5×13 por hoja vía UV, rampa de color escalonada (8 tonos verde → punta amarilla), sombreado por columnas y dithering sutil con *White Noise* 2D.
- **Geometry Nodes:**
  - `GN_Penacho` — construye un penacho con N hojas aleatorias (parámetros: Hojas, Radio, Giro Aleatorio, Inclinación min/max, Escala min/max, Semilla).
  - `GN_Campo_Hierba` — esparce penachos infinitos sobre cualquier superficie (parámetros: Densidad, Escala min/max, Semilla).
- **Objetos listos:** `Hierba_Penacho`, `Hierba_Tile_1m` y `Hierba_Campo_6m`.

Regenerar el `.blend` y los renders:

```powershell
blender --background --factory-startup --python models/hierba/scripts/build_hierba.py
```

(La carpeta de salida se ajusta en la variable `OUT` al principio del script.)

## Sprites (`assets/sprites`)

Colección curada lista para usar en el juego:

- `sprites/` — Pokémon: Front, Back, shinies, Icons y Footprints
- `sprites-trainers/` — entrenadores (front y back)
- `escenarios/` — fondos B2W2 y otros
- `sprites-master/` — items, badges y tipos
- `index.html` — visor/informe de la colección

## Flujo de trabajo

- `main` siempre estable. Los cambios van en ramas `feat/...`, `fix/...`, `assets/...` y se integran con merge.
- Commits en [Conventional Commits](https://www.conventionalcommits.org/): `feat(hierba): ...`, `assets(sprites): ...`, `docs: ...`, `chore: ...`.
- Versiones etiquetadas con tags (`v0.1.0`, `v0.2.0`, ...).

## Portada y redes

La portada del repo es `docs/portada.png` (1280×640). Para usarla como *Social preview* de GitHub: **Settings → General → Social preview → Upload an image** y subir ese archivo.
