# Motor de combate de Pokémon Cell Zero — documento de diseño

- **Fecha:** 21/12/2026
- **Estado:** borrador para aprobar antes de construir
- **Repo:** `javiergdv100-arch/pokemon-cell-zero` (público, fan game sin ánimo de lucro)
- **Bloque:** solo el **motor de combate**. El mundo abierto y el resto del juego son bloques posteriores.

---

## 1. Intención y por qué

Pokémon Cell Zero va a ser un fan game de Pokémon con mundo abierto 3D (salto con botón,
cámara cenital clásica + tercera persona experimental, movimiento libre con cuadrícula solo
como ayuda en pasos muy justos) que se siente como los clásicos (referencia: *Gamma Emerald*).

**Antes que el mundo, se construye el combate.** El combate tiene que ser «el de Pokémon
normal, típico, el de verdad»: pantalla de combate por turnos, con todos sus menús,
**idéntico al de los juegos reales**, con animaciones cuidadas. Primero se juega contra la IA
(PvE); cuando esté pulido, contra otros jugadores (PvP) en modo multijugador. El objetivo
intermedio es que el motor sirva tal cual para las dos cosas.

Por qué en este orden: el combate es la parte que el usuario quiere que quede perfecta y la
que más se reutiliza (PvE, PvP, entrenadores, salvajes en el futuro). El mundo abierto es otro
proyecto que vendrá después y se apoyará en este motor.

---

## 2. Objetivos

1. **Reglas idénticas a los juegos reales.** Base **Gen 9 (Escarlata/Púrpura)**, más
   **Mega Evolución**, **Teracristalización**, **Z-movimientos** y **Dinamax/Gigantamax**.
   Todos los Pokémon (incluidas formas), todos los movimientos, habilidades, objetos,
   naturalezas, tipos, estados, clima, terreno, trampas, etc.
2. **Formatos:** individuales (1 activo por bando), dobles (2) y triples (3), con equipos de
   hasta 6 Pokémon.
3. **PvE primero:** combates contra entrenadores controlados por la IA (presentación del
   entrenador, diálogo antes/después, equipo, envío de Pokémon, cambios, experiencia, niveles,
   aprendizaje de movimientos, dinero, victoria/derrota).
4. **PvP después:** combates entre dos jugadores, con el mismo motor.
5. **Todos los menús de combate** (ver §6.7): menú principal, selector de movimientos con
   objetivos, mochila, equipo, huida, avisos de Sí/No, subida de nivel y aprendizaje de
   movimientos, vista previa de equipos en PvP.
6. **Aspecto:** arena 3D en Unreal (bosque soleado como primera arena) con sprites
   pixel-art 2D de Pokémon y entrenadores encima, cajas de PS pixel-art, registro de mensajes
   lateral, menú de 4 botones de colores con iconos y pantallas pixel-art.
7. **Animaciones con el listón de las referencias:** entrada por Pokébola, presentación de
   entrenador, ataques con VFX por movimiento/tipo, estados y cambios de estadísticas,
   debilitamiento, subida de nivel, barras, gritos y efectos de sonido.
8. **Inglés y español**, cambiable, con los **nombres oficiales** de las traducciones de los
   juegos (Arañazo/Scratch, Contoneo/Swagger, Amnesia/Amnesia…).
9. **Motor determinista y serializable** desde el día uno (semilla, comandos, eventos,
   instantáneas del estado) para que PvP, pruebas y repeticiones sean posibles sin rehacerlo.

---

## 3. No objetivos de este bloque (se harán después)

- Mundo abierto, exploración, NPCs en el mapa, hierba alta, capturas y combates salvajes.
  (El motor deja la puerta abierta a salvajes: captura, huida y objetos ya existen en la API.)
- Historia, mapas, gimnasios, guardado de partida, menús fuera del combate.
- Música original y doblaje (el primer bloque lleva gritos y efectos; la música se decide
  aparte).
- Modelos 3D de Pokémon o entrenadores: los Pokémon y entrenadores en combate son sprites
  pixel-art 2D; la arena sí es 3D.
- Móvil, consolas, cuentas online, emparejamiento competitivo con rangos, anti-trampas
  avanzado.

---

## 4. Anti-objetivos (qué haría fracasar el bloque)

- Un motor «aproximado»: fórmulas parecidas, movimientos con efectos genéricos donde el real
  tiene una mecánica propia, habilidades que «más o menos» funcionan. Si un combate no puede
  compararse con el de los juegos reales y cuadrar, no vale.
- Que PvP obligue a reescribir el motor.
- Menús o animaciones de relleno que se queden como definitivos.
- Convertir el bloque en el juego entero: el mundo abierto no entra aquí.

---

## 5. Restricciones y decisiones ya tomadas

**Motor y herramientas**
- **Unreal Engine 5.9** en Windows PC (`C:\Program Files\Epic Games\UE_5.9`), usando el
  servidor **MCP** del editor (plugin `ModelContextProtocol` + `AllToolsets`, puerto 8000)
  con cabeza.
- El proyecto de prueba `Documents\Unreal Projects\MundoVacio` es solo un template
  Blueprint; el bloque se hará en un **proyecto C++** (VS 2022 Build Tools, MSVC 14.44 y
  UnrealBuildTool ya presentes). *Ver llamada 1.*
- El proyecto de Unreal vivirá en el repo (`game/`) para versionar código, configuración y
  contenido con el resto de assets. *Ver llamada 1.*

**Arte y datos que ya existen en el repo**
- `assets/sprites/sprites/`: **10.488 PNG** — Front 1.634, Back 1.605, Front shiny 1.600,
  Icons 1.518, más Back shiny, Footprints e Icons shiny. Incluye formas.
- `assets/sprites/sprites-trainers/`: front 172 + back 30.
- `assets/sprites/escenarios/`: 143 fondos `b2w2` + fondos `otros` (playa, ciudad, cueva…).
- `assets/sprites/sprites-master/`: 2.580 PNG (medallas, objetos, bayas, tipos).
- `docs/galeria/`: selección para la web; `models/`: logo y modelos de Blender.

**Reglas y datos**
- **Conjunto de reglas «Cell Zero» = `[Gen 9] National Dex AG` de Showdown + Dinamax/Gigantamax
  («todo, sin vetos, sin las cuatro a la vez»)**: mecánicas de Gen 9 + **todo el contenido
  histórico** (especies y formas, movimientos, habilidades y objetos de todas las
  generaciones) + **Teracristalización** (incluida Stellar), **Z-movimientos** y, a elegir,
  **Mega Evolución o Dinamax/Gigantamax** (excluyentes entre sí; ver §6.4) en el mismo
  combate + **sin cláusulas, vetos ni prohibiciones** (todo vale; no es una liga competitiva:
  no se banea ninguna habilidad, Pokémon, movimiento ni objeto).
- Referencia de comportamiento y fuente de mecánicas: **Pokémon Showdown**
  (`smogon/pokemon-showdown`, proyecto abierto con licencia MIT), que mantiene las reglas
  actuales al día. Se usa como oráculo de pruebas (ver §8): `[Gen 9] National Dex AG` oficial
  sin modificar para todo lo demás, y la implementación de Gen 8 de Showdown para la parte de
  Dinamax/Gigantamax. La exclusión Mega ↔ Dinamax es regla propia de «Cell Zero» (ver §6.4);
  nadie tiene las cuatro a la vez.
- Nombres localizados oficiales en **inglés y español** (fuente: datos de nombres oficiales
  de PokeAPI y/o los textos de Showdown; se validarán los nombres ES).
- Todos los Pokémon disponibles; equipos de hasta 6.

**Juego**
- **PvE contra la IA primero; PvP entre jugadores cuando PvE esté pulido.**
- Formatos: **individuales, dobles y triples**.
- Referencias visuales y de sensación: capturas del usuario (combate tipo *Slaking vs
  Voltorbe* y *Sceptile vs Swampert*: arena de bosque 3D, sprites pixel 2D, cajas de PS,
  log lateral, menú FIGHT/PKMN/ITEMS/RUN, rejilla de movimientos) y vídeos de *Gamma Emerald*
  («Early Access! 2» y «How To Make Pokemon Trainers»: presentación de entrenadora, pantalla
  de equipo teal, submenús, prompts de cambio, EXP/nivel, aprendizaje de movimientos,
  victoria con ¥, animaciones de ataque como Absorb, Quick Attack, Sand Attack, Growl…).
- Licencia: fan game sin ánimo de lucro; créditos a Pokémon (Nintendo/Game Freak/Creatures),
  Showdown y PokeAPI.

---

## 6. Qué se construye

### 6.1 Estructura del proyecto (propuesta)

```
PokemonCellZero/
  game/
    CellZero/                  proyecto Unreal 5.9 C++ (uproject, Config, Content)
      Source/CellZeroCore/     motor de reglas C++ puro (sin render, sin mundo)
      Source/CellZero/         juego: escena de combate, UI, VFX, audio, IA, red
      Source/CellZero.Target.cs / CellZeroEditor.Target.cs
    tools/
      build_data/              genera datos de juego desde Showdown + PokeAPI
      parity/                  comparador contra Showdown (Node headless)
  assets/ ...                  sprites y datos existentes (se quedan donde están)
  docs/ ...                    web del repo
```

- **`CellZeroCore`**: estado de combate, datos, comandos, eventos y RNG determinista. No
  depende de render, mapa ni UI; se puede probar aislado.
- **`CellZero`**: lo que se ve y se oye. Consume la lista de eventos del core y pide comandos
  al jugador o a la IA.
- La frontera es estricta: la UI nunca calcula reglas; el core nunca dibuja.

### 6.2 Datos

- **Generador** (`game/tools/build_data`): lee Showdown (especies y formas, movimientos,
  habilidades, objetos, learnsets, tabla de tipos, naturalezas, efectos) y los nombres
  oficiales EN/ES; escribe datos compactos que Unreal carga al arrancar (DataTables/JSON).
  Los ficheros generados se versionan junto al commit exacto de Showdown usado.
- **Localización**: nombres de especies, movimientos, habilidades, objetos, tipos,
  naturalezas y descripciones en EN y ES; más plantillas de mensajes de combate en ambos
  idiomas (p. ej. «What will MAY do?» / «¿Qué hará MAY?»).
- **Alcance de objetos**: todos los que se usan en combate (incluidas bayas y objetos
  equipados) y los que se usan desde la mochila en combate (pociones, curas de estado,
  revives, Pokébolas…).
- **Pokémon**: todos, con sus formas, tipos, estadísticas base, habilidades (normales y
  ocultas), ratio de género, grupo de huevo, movimientos por nivel/máquina/tutor si el
  combate los necesita, y evoluciones para los niveles.

### 6.3 Motor de reglas (`CellZeroCore`)

- **Determinista**: semilla explícita; dentro de CellZero, misma semilla + mismos comandos →
  mismo resultado. Un único flujo de aleatoriedad con las tiradas del juego real (precisión,
  crítico, daño variable, efectos secundarios…), cada una con su probabilidad correcta.
- **Turno**: petición de comandos a ambos bandos → orden por prioridad/velocidad →
  resolución de eventos → fin de turno (clima, trampas, estados…).
- **Comandos**: usar movimiento (con índice y objetivo), usar Z-movimiento (con su cristal Z),
  cambiar de Pokémon, usar objeto (con objetivo), huir, Mega Evolución, Teracristalización
  (tipo elegido), Dinamax/Gigantamax, y respuestas a preguntas (Sí/No, aprender/olvidar
  movimiento, elegir reemplazo).
- **Mecánicas**: cálculo de estadísticas con naturalezas, IV/EV (y su representación en el
  modelo de datos), etapas de stats, tipos y eficacias, físico/especial por movimiento,
  STAB, críticos, precisión/evasión, prioridades, multi-golpe, drenaje, retroceso, efectos
  secundarios, estados (quemadura, parálisis, veneno, toxina, sueño, congelación, confusión,
  enamoramiento…), clima, terreno, pantallas/reflejo, trampas, protección, relevo,
  sustitución, objetos y habilidades con sus interacciones, Mega, Tera (incluida Stellar),
  Z-movimientos, Dinamax/Gigantamax (PS doblados, 3 turnos, movimientos Máximos, factores G)
  y todas las excepciones raras.
- **Salida**: flujo ordenado de **eventos** para presentación (daño, fallo, crítico,
  eficacia, cambio de PS, estado aplicado/curado, subida/bajada de stat, texto, petición,
  entrada/salida de Pokémon, debilitamiento, EXP/nivel, victoria/derrota…). La presentación
  solo reproduce eventos.
- **Serialización**: instantánea completa del estado para guardar, repetir batallas,
  reconectar y depurar.
- **EXP, niveles y aprendizaje**: al debilitar un rival se reparte EXP al equipo (como en el
  vídeo de referencia: «The rest of your party gained 8 EXP Points!»), subida de nivel con
  recalculo de stats, nuevos movimientos con la pantalla de aprender/olvidar.
- **Batallas salvajes** (preparado, no en la primera entrega jugable): captura con Pokébolas,
  huida, caja de equipo. La API ya lo contempla.

### 6.4 Formatos

| Formato | Activos por bando | Notas |
|---|---|---|
| Individuales | 1 | Flujo clásico completo (PvE y PvP) |
| Dobles | 2 | Varios objetivos, movimientos de área, habilidades de dobles |
| Triples | 3 | Posiciones izquierda/centro/derecha y alcance de objetivos como en los juegos clásicos (Gen 5); se detalla al llegar a M4 |

- Equipos de 6 por defecto. El tamaño exacto y reglas de cada formato se definen en datos
  por formato.
- **PvE**: sin vista previa del equipo rival (como en los juegos). **PvP**: vista previa y
  orden del equipo antes de empezar (como en los juegos / Showdown).
- **Mega o Dinamax (excluyentes):** en cada combate se elige una de las dos. **Mega**: una
  por combate. **Dinamax/Gigantamax**: uno por combate (3 turnos, PS doblados, movimientos
  Máximos; G-Max si el Pokémon tiene factor G). Si se usa una, la otra queda bloqueada para el
  resto del combate.
- **Tera**: una por combate (tipo elegido al usarla, incluido Stellar). **Z-movimiento**: uno
  por combate (el Pokémon debe llevar su cristal Z equipado). Tera y Z se pueden usar además
  de la Mega o el Dinamax elegido.
- **Resumen por combate: 1 Mega o 1 Dinamax + 1 Tera + 1 Z.** Cómo se combinan en un mismo
  Pokémon (p. ej. Tera + Z, Mega + Tera…) se fija en M1 y se documenta.

### 6.5 Flujo del combate PvE (entrenadores)

1. **Diálogo** en el mundo (fuera de este bloque) → transición de Pokébola girando sobre negro.
2. **Presentación**: retrato pixel-art grande de la entrenadora sobre fondo animado + texto
   («LASS TIARA quiere combatir», traducido).
3. **Envío**: se coloca la entrenadora de pie detrás de su lado de la arena; sale su primer
   Pokémon con la animación de Pokébola; después el jugador envía el suyo.
4. **Turnos**: menú principal; sinopsis en el registro lateral; animaciones y mensajes; si un
   Pokémon se debilita → mensaje; si al rival le quedan Pokémon → «La entrenadora X va a
   enviar a Y» (cuadro de diálogo blanco con flecha) y, si es el caso, pregunta «¿Quieres
   cambiar de Pokémon? Sí/No»; si tu activo cae → eliges reemplazo; obligatorio/opcional
   según corresponda.
5. **Fin**: derrota del rival → «MAY derrotó a LASS TIARA» → diálogo de despedida →
   «LASS TIARA le dio a MAY ¥360» → fundido al mundo. Derrota del jugador → mensaje y salida
   sencilla (el «blackout» completo es del bloque de mundo).
6. **Experiencia**: mensajes de EXP, barras, subidas de nivel y movimientos aprendidos.

### 6.6 IA

- Juega con las mismas reglas y comandos que un jugador (no hace trampas).
- Niveles de dificultad (fácil / normal / difícil): desde tiradas aleatorias hasta estimar
  daño y KOs, elegir el mejor movimiento según tipos y estados, cambiar ante amenazas, usar
  objetos y aprovechar Mega/Tera.
- Los entrenadores se definen en datos: nombre, clase, retrato, sprite, equipo (especie,
  nivel, movimiento, habilidad, objeto, naturaleza), dinero y reglas de IA.

### 6.7 Presentación (Unreal)

**Arena**
- Arena 3D **HD-2D**: terreno, árboles, arbustos, rocas, hierba, cielo con nubes, sol, luz y
  sombras (estilo de las capturas). La primera y única obligatoria para M2 es el **bosque
  soleado**; se añadirán más (playa, cueva/noche, ciudad) en pulido.
- Las plataformas de tierra donde se posan los Pokémon y la entrenadora forman parte de la
  arena.
- Cámara fija para individuales (plano de las capturas: jugador en primer plano a la
  izquierda, rival más lejos a la derecha); encuadres propios para dobles y triples.

**Pokémon y entrenadores en pantalla**
- Sprites pixel-art 2D del repo (`Front`, `Back`, shiny si toca) con filtrado de píxel duro,
  sin iluminar demasiado (que se lean como pixel-art) y con sombra propia.
- Entrenadora rival en sprite pixel-art de pie detrás de su Pokémon; intro con retrato
  grande. Al entrar/salir se usan las animaciones de la referencia (lanzamiento de Pokébola
  con destello, estallido de entrada, debilitamiento).
- Sprites animados de Showdown (si se pueden obtener para todas las especies) para el idle;
  si no, sprites estáticos del repo con animación procedural suave (respiración/bob).

**Menús y pantallas (todos pixel-art)**
1. **Menú principal de combate**: 4 botones de colores con icono alrededor de un rombo
   oscuro — LUCHA/FIGHT (rojo), POKéMON/PKMN (verde), MOCHILA/ITEMS (naranja),
   HUIR/RUN (azul). Navegación con teclado, mando y ratón; selección resaltada.
2. **Selector de movimientos**: rejilla 2×2 con nombre, PP actual/máximo e icono circular del
   tipo; hueco libre oscuro; selección resaltada en magenta; rótulo de arriba con la
   categoría del movimiento seleccionado (FÍSICO/ESPECIAL/ESTADO); cancelar; en dobles y
   triples, elegir objetivo. Si el Pokémon lleva cristal Z se ofrece su Z-movimiento; Mega,
   Tera y Dinamax se activan desde esta misma pantalla (como en los juegos reales).
3. **Mochila**: categorías y lista de objetos con cantidad, icono y descripción; elegir
   objeto → elegir objetivo si procede; cancelar.
4. **Equipo**: pantalla teal con lista de hasta 6 (sprite, nombre, PS, nivel, estado, activo),
   vista del Pokémon seleccionado en círculo radar, y submenú (Resumen, Cambiar, Volver…);
   sirve para cambio normal, cambio por debilitamiento y cambio obligatorio.
5. **Huir**: animación y resultado; falla contra entrenador.
6. **Preguntas**: cuadro de diálogo blanco abajo con flecha y Sí/No (cambios propuestos por
   el rival, «¿Seguir usando a X?», etc.).
7. **Subida de nivel / aprendizaje de movimientos**: avisos y pantalla de olvidar/renunciar/
   aprender.
8. **Cajas de estado** (HUD): icono de tipo, nombre, nivel, barra de PS verde/amarilla/roja,
   números de PS, chip de estado (PAR, QUEM, DORM…), y fila de 6 bolas del equipo por bando
   (bola del activo, apagadas las debilitadas). El rival oculta sus números si el formato lo
   requiere (no en las referencias).
9. **Registro de mensajes lateral**: tiras oscuras apiladas a la derecha con el texto de cada
   acción, colores según bando/resultado y resaltado de la última línea.
10. **Presentación de entrenadora**: retrato pixel-art grande + fondo ondulado animado +
    texto «X quiere combatir».
11. **Resultado / PvP**: vista previa de equipos y elección de orden (PvP), pantalla de
    victoria/derrota.
12. **Lanzador de pruebas** (solo desarrollo): elegir formato, equipo del jugador, equipo
    rival y nivel de IA, idioma, arena.

**Animaciones y sonido (listón de las referencias)**
- Ataques: gesto/embestida del sprite + VFX de partículas en Niagara (fogonazos, ráfagas,
  haces, anillos, hojas, orbes que viajan, polvo, estrellas, según tipo y forma del
  movimiento) + impacto en el objetivo (destello, sacudida, partículas) + sacudida de cámara
  en golpes fuertes/críticos.
- Estados y stats: partículas alrededor del usuario u objetivo, flechas de subida/bajada de
  estadística, mensajes («¡El Ataque de Zigzagoon bajó!»).
- Curación/drenaje: orbes que viajan del rival al usuario y brillo verde (como Absorb).
- Barras de PS y EXP animadas; bolas del equipo apagándose; parpadeo de estado.
- Texto a máquina de escribir en los cuadros de diálogo.
- Sonido: gritos de Pokémon (cries), golpes, VFX y clics de menú. Música fuera de M2
  (*ver llamada 13*).

**Volumen de animaciones (cómo se hace sin morir)**
- No se hacen 900 animaciones únicas a mano. Se construye una **biblioteca de efectos
  parametrizados** (≈20–30 plantillas en Niagara: proyectil, rayo, estallido, anillo, aura,
  drenaje, clima, pantalla, polvo, hojas…) que cada movimiento elige por datos (su tipo,
  categoría, objetivo, potencia y forma), más **overrides propios** para los movimientos
  icónicos (Absorb, Quick Attack, Sand Attack, Growl, Tackle, lanzallamas, rayos, terremotos,
  etc.). Todos los movimientos tienen un VFX acorde; los icónicos, uno hecho a medida.

### 6.8 Textos EN/ES

- Todo el texto visible sale de tablas de localización; nunca cadenas sueltas en el código.
- Nombres oficiales de Pokémon, movimientos, habilidades, objetos y tipos en ES y EN;
  plantillas de mensajes en ambos idiomas.
- Se cambia de idioma desde ajustes y desde el lanzador de pruebas.

### 6.9 PvP (fase posterior a PvE, pero el diseño ya lo prepara)

- El mismo `CellZeroCore` corre en un **servidor autoritativo** (servidor dedicado de Unreal
  o anfitrión que hace de servidor): los clientes mandan comandos, el servidor valida y
  reparte eventos; instantáneas para reconectar.
- Vista previa de equipo y orden; rematch; desconexión/abandono controlados.
- Orden de puesta en marcha: dos instancias en la misma máquina/LAN por IP directa → luego
  servicio online (EOS/Steam) si se decide.
- Trampas: el servidor es la única autoridad; el cliente jamás calcula resultados.

### 6.10 Cómo se trabaja con Unreal y el MCP

- El **código** (reglas, presentación, UI, IA, pruebas) se escribe en archivos y se compila
  con UnrealBuildTool desde consola; el MCP no es para teclear código.
- El **MCP del editor** se usa para lo que solo se hace dentro del editor: importar ajustes
  de assets (sprite, filtro, pivot), montar la arena y sus actores, ajustar materiales,
  inspeccionar/retocar widgets, lanzar PIE y sacar capturas para verificar, y cambiar
  ajustes de proyecto.
- El editor se arranca **solo cuando toca** y se cierra al acabar; nada de dejarlo abierto o
  relanzarlo sin necesidad. (En la sesión de diseño se abrió una vez para comprobar el MCP y
  se cerró; no se tocó nada del proyecto.)
- La verificación visual se hace con capturas reales del juego en PIE comparadas con las
  referencias.

### 6.11 Rendimiento y consumo (Unreal ligero)

Objetivo: que el proyecto pese y gaste lo mínimo razonable, tanto en desarrollo como al
jugar. Todo esto se aplica en la configuración del proyecto desde M0.

- **Render ligero (DefaultEngine.ini):** sin Lumen (GI y reflejos desactivados), sin Nanite,
  sin Virtual Shadow Maps, sin Ray Tracing y sin Mesh Distance Fields. Iluminación con sol
  direccional + skylight y sombras estándar; sin Motion Blur ni AutoExposure si no hacen
  falta. Escalabilidad por defecto baja/media (sombras, postproceso, efectos, texturas y
  follaje a 1), VSync opcional y **tope de 60 fps** en juego.
- **Plugins mínimos:** solo lo necesario (MCP `ModelContextProtocol` y los toolsets que se
  usen de verdad); fuera `AllToolsets` completo y plugins que no se usan (animación, tela,
  Chaos, etc.).
- **Assets ligeros:** los sprites de Pokémon y entrenadores **no se importan** como 10.000
  assets al Content del proyecto; se cargan en runtime solo los del combate (desde los PNG
  del repo o atlas empaquetados) y se liberan al salir. Texturas de pixel-art diminutas; arena
  con pocas texturas y geometría low-poly; VFX Niagara ligeros.
- **Editor:** se arranca solo cuando toca, con «Use Less CPU in Background» activado, DDC
  local y cerrándolo al acabar. Nada de escanear `assets/` con el auto-import del editor.
- **Juego:** build Windows 64-bit; objetivo 60 fps en GPU modesta y RAM baja. En M0 se mide
  el consumo real (editor en reposo y juego en combate) y se anota en el repo; si algo
  gasta de más, se recorta antes de seguir.
- **Perfil de editor ya aplicado en este PC (21/12/2026):** en
  `%LOCALAPPDATA%\UnrealEngine\5.9\Saved\Config\WindowsEditor\` (`EditorSettings.ini` +
  `Engine.ini` nuevo; copia de seguridad en `backup-20261221\`): escalabilidad baja (sombras
  1, postproceso 0, GI 0, reflejos 0, texturas/efectos/follaje/sombreado 1…), sin Lumen,
  Nanite, ray tracing, VSM, Mesh Distance Fields ni Skin Cache; FXAA; tope de 60 fps;
  compilación de shaders con solo ~30 % de los hilos (11 de 16 reservados); telemetría,
  envío de informes, miniaturas en tiempo real y auto-reimport desactivados. Aplica a
  cualquier proyecto que se abra en esta máquina.
- **RHI (API gráfica) del juego:** se elige por rendimiento real, no por corazonada: en **M0
  se prueban Vulkan y DX12** con la misma escena (fps, consumo y estabilidad). Si Vulkan
  aporta o va igual de fino, **Vulkan por defecto** (preferencia del usuario); si no aporta
  nada o da problemas, **DX12** (ruta principal de Unreal en Windows). DX11 como respaldo
  para PCs antiguos.

- **Contexto de ambición (para no cerrar puertas):** el juego final aspira a un mundo abierto
  enorme (bloque posterior, escala «media Skyrim»). Este bloque solo hace el combate y su
  perfil ligero está pensado para este portátil y el desarrollo del combate; el bloque de
  mundo abierto tendrá su propio presupuesto de render (World Partition + HLOD, streaming,
  LODs, y valorar Nanite/Lumen/DLSS si compensan) y podrá revisar estos ajustes. Lo que sí
  queda fijado desde ya: `CellZeroCore` es independiente del render y del mundo, y el
  pipeline de datos/sprites escala al mundo abierto (atlas/streaming, tablas compactas, nada
  de assets gigantes por Pokémon).
- **RHI con la vista puesta en el mundo abierto:** en Windows, Unreal tiene su ruta principal
  y más probada en **DX12** (World Partition, Nanite, Lumen, DLSS/Frame Generation, etc.),
  que es la que más conviene a un mundo enorme; Vulkan se prueba en M0 y solo se elegiría
  para el mundo abierto si va igual o mejor y no nos deja sin las herramientas que hagan
  falta. Decisión final: lo que digan las medidas.

---

## 7. Fases y criterios de aceptación

### M0 — Esqueleto
Proyecto C++ `CellZero` en `game/` que compila en UE 5.9; MCP conectado y probado; generador
de datos v0 (especies, movimientos, habilidades, objetos, tipos, naturalezas, learnsets, EN y
ES); primer test automático en verde; **ajustes de rendimiento de §6.11 aplicados y consumo
medido**; commit.
**Hecho cuando:** compila, el test pasa, el juego arranca en vacío con el render ligero
puesto y el consumo medido queda anotado.

### M1 — Reglas (núcleo, individuales)
`CellZeroCore` completo para individuales: todo Gen 9 + Mega + Tera + Z-movimientos +
Dinamax/Gigantamax, todos los Pokémon, movimientos, habilidades y objetos; turnos, cambios,
estados, clima, terreno, trampas, EXP y niveles. Suite de paridad contra Showdown
(`[Gen 9] National Dex AG` y, para Dinamax, Gen 8).
**Hecho cuando:** la suite de escenarios y batallas aleatorias comparadas con Showdown pasa
sin diferencias conocidas; el estado se serializa y se restaura.

### M2 — Combate PvE jugable (individuales) ← primer entregable para jugar
Arena de bosque 3D + sprites + HUD + menús (principal, movimientos, equipo, mochila, huida,
preguntas) + log lateral + intro de entrenadora + transición + entrada/salida/debilitamiento
+ EXP/nivel/aprender movimientos + victoria/derrota/dinero + IA + lanzador de pruebas;
animaciones base de la biblioteca de VFX, gritos y sonidos; EN/ES.
**Hecho cuando:** se juega de principio a fin un combate contra una entrenadora (equipo de
6, formato individual) en PIE y en build de Windows, con todo lo anterior y sin errores
bloqueantes; se enseña con capturas/vídeo al usuario.

### M3 — Pulido de individuales
Paridad amplia con Showdown; VFX para todos los movimientos (biblioteca + overrides
icónicos); más animaciones (entrada, debilitamiento, nivel, victoria); sonido; revisión de
UX y animaciones con el usuario; rendimiento a 60 fps; arenas extra si apetece.
**Hecho cuando:** el usuario da el combate individual por «perfecto» para pasar a PvP.

### M4 — Dobles y triples
Posiciones, selección de objetivo, movimientos de área, habilidades/objetos de dobles,
reglas de triples, UI y pruebas.
**Hecho cuando:** los tres formatos funcionan contra la IA y pasan sus pruebas.

### M5 — PvP
Servidor autoritativo, vista previa de equipo, reconexión, prueba con dos clientes.
**Hecho cuando:** dos jugadores completan un combate (primero en LAN/IP directa) con las
mismas reglas y sin desincronización.

### Bloque siguiente (fuera de este documento)
Mundo abierto, exploración, entrenadores en el mapa, capturas, guardado… reutilizando el
motor.

---

## 8. Pruebas

- **Unitarias** de fórmulas y piezas sueltas (daño, crítico, estados, etapas, tipos, Mega,
  Tera, EXP…), integradas en el sistema de tests de Unreal.
- **Paridad con Showdown**: un banco de escenarios (movimientos y habilidades raros,
  interacciones, objetos, clima, trampas…) y batallas aleatorias; se ejecuta Showdown en
  Node sin interfaz con su formato oficial `[Gen 9] National Dex AG` (y con el mod de Gen 8
  para Dinamax/Gigantamax) y se compara el resultado (PS, estados, stats, ganador, eventos
  clave). La paridad es **de resultados y
  transiciones con las tiradas aleatorias fijadas**: el banco inyecta en ambos motores las
  mismas tiradas (acierta/falla, crítico sí/no, dado de daño, efecto secundario sí/no…) y se
  comparan los cambios de estado, no el orden interno del generador aleatorio de Showdown.
  Las probabilidades de cada tirada se verifican aparte (pruebas unitarias y de reparto).
  Dentro de CellZero la semilla sigue siendo determinista de principio a fin.
- **Presentación**: pruebas de humo con PIE y capturas (MCP) de cada pantalla; comparación
  visual con las referencias.
- **PvP**: pruebas de dos instancias con la misma semilla y comandos guionizados.

---

## 9. Llamadas mías (revísalas; si alguna no te gusta, se cambia)

1. Proyecto **Unreal C++ nuevo** llamado `CellZero` dentro de `game/` (el `MundoVacio` era
   un template de prueba y se queda fuera).
2. Reglas en módulo C++ puro `CellZeroCore`; presentación en el módulo `CellZero`.
3. Contenido = **todo el histórico de Showdown** (el pool de `[Gen 9] National Dex AG`, sin
   vetos ni tiers) **+ Dinamax/Gigantamax de Gen 8**; datos + nombres ES/EN de PokeAPI;
   generador versionado y commit de Showdown anotado.
4. Animaciones: biblioteca procedural parametrizada por datos + overrides para icónicos.
5. Sprites animados de Showdown si se pueden conseguir; si no, estáticos del repo + idle
   procedural.
6. **Mecánicas:** Mega **o** Dinamax/Gigantamax (excluyentes: se elige una por combate; si
   se usa una, la otra ya no se puede usar), más una Tera (con Stellar) y un Z-movimiento por
   combate.
7. EXP compartida para todo el equipo (como en el vídeo de referencia).
8. Equipos de 6 por defecto; PvE sin vista previa rival; PvP con vista previa.
9. IA con 3 niveles de dificultad.
10. Primera arena: **bosque soleado**; más adelante las demás.
11. PvP: servidor autoritativo en Unreal; primero IP directa/LAN, luego servicio online.
12. UI pixel-art **propia** inspirada en las capturas (no copiar los assets de Gamma
    Emerald); fuentes pixel con licencia abierta.
13. Música fuera de M2 (solo gritos y efectos al principio); se decide después.
14. Idioma por defecto español, cambiable a inglés.
15. Etiqueta de versión/rama: se trabaja en `main` con commits descriptivos; el proyecto de
    Unreal y los datos generados se versionan en el repo.
16. La paridad con Showdown se hace **fijando las tiradas** (resultados y transiciones), no
    replicando su generador aleatorio; dentro de CellZero sí hay semilla determinista.
17. **Unreal ligero desde M0** (§6.11): sin Lumen/Nanite/ray tracing/VSM, plugins mínimos,
    sprites cargados en runtime (no importar los 10.000 PNG como assets), tope de 60 fps y
    editor solo cuando toca con «Use Less CPU in Background» y consumo medido y anotado.

---

## 10. Lo que queda en manos de quien construya

- Esquema exacto de los datos generados y cómo se cargan en Unreal.
- Diseño interno del sistema de eventos/efectos de `CellZeroCore` (cómo se portan los
  movimientos, habilidades y objetos de Showdown a C++) y de la instantánea.
- Elección de UMG/Slate y estructura de widgets; cómo se dibuja el pixel-art de la UI
  (materiales, 9-slice, texturas propias).
- Implementación de Niagara de la biblioteca de VFX y de los sonidos.
- Detalle de las reglas de triples (Gen 5) y de los tamaños de equipo por formato.
- Cómo se comparan las partidas con Showdown en detalle (formato de casos, tolerancias).
- Elección de fuentes pixel abiertas concretas y de los gritos (de Showdown o de otra fuente
  abierta).
- Detalles de red de Unreal (RPCs, replicación, reconexión) para M5.
- Orden interno de implementación de mecanismos dentro de cada fase.

---

## 11. Riesgos y notas

- **Volumen de mecánicas**: «idéntico al real» son ~1.000 movimientos y ~300 habilidades con
  interacciones finas; Showdown lleva años haciéndolo. Por eso el oráculo automático y la
  arquitectura de efectos por datos son el centro del plan; M1 y M3 son las fases más
  largas.
- **MCP de Unreal**: algunas operaciones del editor pueden tardar o no estar soportadas;
  el plan no depende de él para compilar ni para las reglas, solo para contenido y
  verificación visual.
- **Assets**: la UI pixel-art (botones, cajas de PS, iconos, marcos) hay que dibujarla; los
  sprites de Pokémon y entrenadores ya están; la arena 3D se monta en Unreal.
- **Licencias**: fan game no comercial; Pokémon y sus nombres son de sus dueños; Showdown
  (MIT) y PokeAPI se acreditan; no se copian assets de otros fangames.
- **Repo**: el proyecto Unreal añade `Content` binario; se mantendrá ligero (solo lo
  necesario para el combate).
- **Pausa de diseño**: no se toca Unreal ni se construye nada hasta que este documento (y
  las llamadas de §9) estén aprobados.
