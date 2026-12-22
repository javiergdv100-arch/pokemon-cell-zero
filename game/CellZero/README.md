# CellZero — motor de combate de Pokémon Cell Zero (Unreal Engine 5.9)

Estado: **M0a** — esqueleto del proyecto C++ y **arena de pruebas de combate** generada por código.
La arena es provisional (suelo de rejilla, dos plataformas, sol/cielo y cámara fija de combate);
no es la arena final del juego.

- Diseño: `../../docs/superpowers/specs/2026-12-21-motor-combate-design.md`
- Plan de este trozo: `../../docs/superpowers/plans/2026-12-21-m0-arena-pruebas.md`
- Captura: `../../docs/arena_pruebas.png`

## Requisitos

- Unreal Engine **5.9** en `C:\Program Files\Epic Games\UE_5.9`
- VS 2022 Build Tools (MSVC 14.44) y **Windows SDK** 10.0.22621 o superior (10.0.26100 recomendado)
- PowerShell

## Comandos (PowerShell)

Compilar el módulo del editor:

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" CellZeroEditor Win64 Development -Project="C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" -WaitMutex -FromMsBuild
```

Tests de automatización (`CellZero.Arena.*`, 7 tests):

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" '-ExecCmds=Automation RunTests CellZero.Arena' '-TestExit=Automation Test Queue Empty' -unattended -nopause -nullrhi -nosplash -log -stdout
```

Ver la arena en vivo (la coloca en el segundo monitor si existe):

```powershell
.\game\tools\launch_test_arena.ps1
```

Captura automática (pide la foto y sale solo a los ~4 s; queda en `Saved\Screenshots\WindowsEditor\`):

```powershell
.\game\tools\launch_test_arena.ps1 -Shot test_arena.png
```

También se puede lanzar a pelo: `UnrealEditor.exe <uproject> -game -windowed -ResX=1280 -ResY=720`
(se cierra con Alt+F4). Unreal recentra la ventana unos segundos después de abrir; si se quiere
en el otro monitor, usar el script o moverla cuando ya esté colocada.

## Estructura

- `Source/CellZero/Arena/TestArenaSpec.h/.cpp` — datos de la arena (`FTestArenaSpec`):
  suelo de rejilla de 90 m, dos plataformas (`PlayerPlatform` cerca a la izquierda,
  `EnemyPlatform` lejos a la derecha), cámara fija (FOV 58), sol y intensidades.
- `Source/CellZero/Arena/TestArenaGameMode.h/.cpp` — `ATestArenaGameMode`: construye la arena al
  arrancar sobre `/Engine/Maps/Entry` con mallas y materiales `/Engine/*`, pone la cámara como view
  target y lleva el modo `-arenashot=<archivo>`.
- `Source/CellZero/Tests/` — tests de automatización (`CellZero.Arena.*`).
- `Config/DefaultEngine.ini` — mapa y GameMode por defecto, render ligero (DX12 SM6, sin Lumen,
  Nanite, ray tracing, VSM ni Mesh Distance Fields; FXAA; `t.MaxFPS=60`).
- `../../game/tools/launch_test_arena.ps1` — lanzador de la arena (opcionalmente en el monitor 2 o
  con captura).

## CellZeroCore (M1a–M1i — C++ puro, sin Unreal)

`game/CellZero/Source/CellZeroCore/` es el núcleo de reglas en C++20 estándar (sin headers de UE):
`CcJson` (parser JSON mínimo), `CcData` (carga `Data/*.json`), `CcBattle` (estadísticas Gen 9, tipos,
daño y combates individuales con equipos y cambios; RNG inyectable y eventos).

```powershell
# Compilar y pasar los tests (78 tests, 1.311 comprobaciones; usa MSVC via vcvars64)
.\game\tools\core_tests\build.ps1

# Sonda de paridad con Showdown real (RNG guionizado): saca los números dorados
node game\tools\parity\probe.cjs
```

- **Cubierto:** carga de datos v0; stats Gen 9 (IV/EV/naturaleza); efectividad de tipos; fórmula de
  daño Gen 9 (base, crítico ×1,5, randomizer 85–100, STAB, tipos con resistencia 0,5×/0,25× truncando
  como Showdown —dos `/2` en doble resistencia—, quemadura; modificadores mitad-hacia-abajo);
  **equipos de varios Pokémon** (cambios voluntarios antes que los movimientos, reemplazo obligatorio
  tras debilitarse sin gastar turno ni tiradas, ganador cuando cae el equipo entero; al salir se
  reinician boosts y etapa de tóxico); turnos con prioridad/velocidad (etapas antes de la parálisis
  ×0,5) y **empate de velocidad** con `Random(2)` (1 → bando 1), PP, **inmunidad de tipo comprobada
  antes de la tirada de precisión** (sin gastar tiradas), precisión (`random(100) < precisión tras etapas`), **crítico
  según `critRatio`** (`willCrit` fijo sin tirada; si no, `randomChance(1, [24,8,2,1])`), secundarios
  de estado (`random(100) < chance`, tirados también si el golpe debilita), estados brn/par/psn/tox
  con inmunidades de tipo, parálisis 25 % de no atacar, residuos en orden Showdown (veneno/tóxico
  orden 9 antes que quemadura 10; a igualdad, el más rápido; tóxico = `max(PS/16,1) × etapa`, tope 15)
  y boosts −6..+6 con objetivos resueltos para individuales (`self`/`allies`/`allyTeam`/
  `adjacentAllyOrSelf` → usuario; `adjacentAlly` falla; resto → rival); **estados y efectos (M1c):**
  sueño (`slp`: `Random(2,5)` turnos, se descuenta al intentar moverse y al llegar a 0 despierta y
  ataca), congelación (`frz`: 20 % `Random(5) < 1` de descongelarse; movimientos con `defrost` y
  golpes de tipo Fuego descongelan; Hielo inmune), confusión (volátil: `Random(2,6)`; `Random(100) < 33`
  de golpearse con 40 BP físico sin tipo, STAB, crítico ni quemadura (como `getConfusionDamage` de
  Showdown)), flinch (volátil de un turno), orden antes de moverse slp/frz 10 → flinch 8 → confusión 3 →
  parálisis 1; secundarios con `volatileStatus`/`boosts` al objetivo y `self.boosts` al usuario;
  `self.boosts` del movimiento (Close Combat, Overheat…) tira `Random(100)` siempre y respeta
  `self.chance` (Diamond Storm); un bloque `secondary: {}` vacío también consume su `Random(100)`;
  descongelar al objetivo por tipo Fuego o `thawsTarget` (Scald…) ocurre después del secundario;
  drenaje (`round(daño_real × num/den)`, evento `Drain`), retroceso
  (`clamp(round(daño_real × num/den), 1)`, evento `Recoil`) y curación (`heal`: falla con PS lleno,
  `round(maxHP × num/den)`, evento `Heal`); daño fijo (`damage: "level"` o número, sin crítico ni
  tirada de daño). Los movimientos de estado ignoran la inmunidad de tipo salvo `ignoreImmunity: false`
  (Onda Trueno). **Multi-golpe, `secondaries[]` y potencia variable (M1d):**
  - multi-golpe: número fijo sin tirada de conteo, o `[2,5]` con `Random(20)` tras la precisión y la
    muestra de Showdown (`<7`→2, `<14`→3, `<17`→4, si no 5); por golpe crítico (`Random(critMult)`) y
    daño (`Random(16)`); el bucle se corta al debilitar al objetivo (un solo `Faint`/`Winner`, sin
    tiradas de más); el daño real total alimenta drenaje/retroceso;
  - `secondaries[]`: una tirada `Random(100)` por entrada y golpe, en orden, se aplica si
    `roll < chance` (sin `chance` en los datos = 100); manda sobre `secondary` (Showdown trae ambos
    duplicados; `secondary` queda de respaldo si no hay `secondaries`). Con el objetivo debilitado se
    tiran igualmente y solo se aplica el `self` del secundario. Double Iron Bash y Twineedle tiran su
    secundario por golpe;
  - potencia variable: Low Kick/Grass Knot (peso del rival en hectogramos: ≥2000→120, ≥1000→100,
    ≥500→80, ≥250→60, ≥100→40, si no 20), Heavy Slam/Heat Crash (ratio de pesos ≥5→120, ≥4→100,
    ≥3→80, ≥2→60, si no 40), Stored Power/Power Trip (`20 + 20 ×` etapas positivas, incluidas
    precisión/evasión), Eruption/Water Spout/Dragon Energy (`floor(base × PS/maxPS)`, mín 1) y Hard
    Press (fórmula exacta de Showdown con `floor(hp×4096/maxHP)`, mín 1);
  - `selfBoost` (Scale Shot, Clanging Scales, Clangorous Soulblaze): se aplica al usuario una vez tras
    acertar el movimiento, sin tirada;
  - **precisión/evasión y multiaccuracy (M1e):** las etapas de precisión/evasión (`StatAccuracy`/
    `StatEvasion`, −6..+6, se reinician al salir) modifican la tirada como `hitStepAccuracy` de
    Showdown: `boost = clamp(precisión,−6,6) − clamp(evasión,−6,6)` y de nuevo a −6..+6;
    `trunc(acc × (3+boost)/3)` o `trunc(acc × 3/(3−boost))`; `ignoreEvasion` (Sacred Sword, Chip Away,
    Darkest Lariat, NiHiLight) ignora la evasión del rival e `ignoreDefensive` (los mismos cuatro)
    ignora las etapas de Def/SpD del objetivo; Toxic usado por un Pokémon de tipo Veneno
    y los movimientos de estado con objetivo propio aciertan sin tirada; en los movimientos con
    `multiaccuracy` (Population Bomb 10 golpes, Triple Kick 10/20/30 BP, Triple Axel 20/40/60) el
    primer golpe usa esa fórmula y los siguientes la tabla multiplicativa de Showdown (4/3, 5/3, 2,
    7/3, 8/3, 3, sin truncar); cada golpe tira precisión, crítico y daño, y el movimiento se corta al
    fallar o debilitar;
  - **callbacks de potencia con estado actual (M1e):** Hex/Infernal Parade ×2 si el objetivo tiene
    estado; Smelling Salts ×2 si está paralizado y lo cura tras el golpe; Wake-Up Slap ×2 si está
    dormido y lo despierta tras el golpe; Facade ×2 si el usuario tiene estado distinto de sueño e
    ignora la reducción de la quemadura; Flail/Reversal por PS (`ratio = max(floor(PS×48/maxPS),1)`:
    <2→200, <5→150, <10→100, <17→80, <33→40, si no 20); Crush Grip/Wring Out (120 × PS del rival,
    fórmula exacta de Showdown, mín 1); Gyro Ball `floor(25×Vel rival/Vel usuario)+1` (tope 150);
    Electro Ball `floor(Vel usuario/Vel rival)` → 40/60/80/120/150; Acrobatics ×2 sin objeto (en v0
    nadie lleva objeto: siempre 110 BP); Punishment `60 + 20×` etapas positivas del rival (tope 200);
    Last Respects `50 + 50×` aliados debilitados; Rage Fist `50 + 50×` veces golpeado (`timesAttacked`,
    una por golpe recibido, también de daño fijo; persiste al cambiar como en Showdown 0.11.11, tope
    350);
  - **estado de turno, felicidad y Trump Card (M1f):** Bolt Beak/Fishious Rend ×2 si el objetivo entró
    este turno (`newlySwitched`) o aún no ha movido (`willMove`); Payback ×2 si NO se cumple ninguna
    de las dos; Avalanche/Revenge ×2 si el rival hizo daño al usuario este turno (`hitByFoeThisTurn`);
    Assurance ×2 si el objetivo ya recibió daño este turno (`hurtThisTurn`, incluido el autogolpe de
    confusión o el retroceso); Stomping Tantrum/Temper Flare ×2 si el movimiento del turno anterior
    falló (`lastTurnMoveFailed`: fallo antes de moverse, precisión, inmunidad, estado fallido, etc.);
    Return/PikaPapow/VeeveeVolley `max(1, floor(felicidad×10/25))` y Frustration
    `max(1, floor((255−felicidad)×10/25))` (felicidad por defecto 255); Trump Card según el PP restante
    tras gastar el uso (0→200, 1→80, 2→60, 3→50, resto→40). Los iniciales no cuentan como
    `newlySwitched`, ni tampoco el que entra por reemplazo tras un debilitamiento (Showdown lo limpia
    en el `endTurn` de ese reemplazo); al cambiar se limpian los estados de turno; `timesAttacked` no.
    Los movimientos de estado sin efectos modelados (Splash, Celebrate, Protect, Sustituto…) se tratan
    como éxito sin efecto y no cuentan como movimiento fallido para Stomping Tantrum/Temper Flare; si
    un movimiento de estado con estado primario falla al aplicarlo (Toxic Thread sobre un objetivo ya
    envenenado, tras bajar Velocidad), cuenta como fallido aunque las etapas se apliquen. Los 22
    movimientos dañinos con `basePower: 0` aún sin soporte (Beat Up, Spit Up, OHKO, Counter/Mirror Coat,
    Endeavor, Super Fang…) fallan con `Failed "nobp"` tras la precisión y sin crítico ni tirada de daño;
  - **evento `StatusCured`** al despertar, descongelarse (natural, `defrost`, Fuego/`thawsTarget`) o
    curarse con Smelling Salts/Wake-Up Slap;
  - **habilidades (M1g, primer lote de 34):** `BattlePokemon.abilityId` (id en minúsculas; vacío = sin
    habilidad). Stats/daño: Huge Power/Pure Power (Atk ×2), Guts (Atk ×1,5 con estado e ignora la
    quemadura), Technician (potencia ≤60 ×1,5), Adaptability (STAB ×2), Tough Claws (contacto ×1,3),
    Rock Head y Magic Guard (sin retroceso; Magic Guard tampoco recibe daño residual), Multiscale/Shadow
    Shield (×0,5 a PS lleno), Filter/Solid Rock (×0,75 a supereficaces), Thick Fat (Fuego/Hielo: stat
    ofensiva ×0,5), Fluffy (contacto ×0,5, Fuego ×2). Inmunidades por `onTryHit` antes de tipo y
    precisión (sin tirada): Levitate (Tierra, en el paso de inmunidad de tipo), Water Absorb/Volt
    Absorb/Earth Eater/Dry Skin (inmunes y curan 1/4; Dry Skin además Fuego ×1,25), Sap Sipper (+1
    Atk), Lightning Rod/Storm Drain (+1 SpA), Motor Drive (+1 Vel), Wonder Guard (solo pasan los
    supereficaces). Estados: Immunity (veneno), Limber (parálisis), Water Veil (quemadura), Magma
    Armor (congelación), Insomnia/Vital Spirit (sueño), Own Tempo (confusión e Intimidate); Natural
    Cure (cura al salir); Shed Skin (33 % al final del turno, antes de los residuales); Intimidate
    (al entrar, inicial o cambio: Atk rival −1). Cada habilidad se activa solo si `abilityId` coincide
    (sin habilidad por defecto asignada a la especie). Los modificadores de un mismo cálculo se
    encadenan como `chainModify` (p. ej. Guts + Thick Fat); Thousand Arrows ignora la inmunidad de su
    tipo (Levitate y el 0 de Volador); las habilidades `onTryHit` solo actúan sobre objetivos rivales
    (Spikes, Rain Dance, Water Sport… no las disparan); Intimidate en reemplazos simultáneos se
    dispara cuando ya han entrado ambos; `innerfocus`/`oblivious`/`scrappy` solo se modelan como
    inmunes a Intimidate;
  - **objetos (M1h, primer lote de 12):** `BattlePokemon.itemId` (id en minúsculas; vacío = sin objeto;
    se vacía al consumirse). Restos (cura `floor(maxPS/16)` al final del turno, orden 5 tras Shed
    Skin); Vidasfera (daño ×5324/4096 y retroceso `floor(maxPS/10)` tras golpear con daño, también si
    debilita; lo bloquea Magic Guard; sin retroceso si falla); Cinta/Gafas/Pañuelo Elegidos
    (Atk/SpA/Vel ×1,5; bloquean la ranura usada hasta cambiar; el Pañuelo afecta a orden, Gyro/Electro
    Ball y desempates vía `EffectiveSpeed`); Chaleco Asalto (SpD ×1,5, prohíbe movimientos de estado);
    Mineral Evolución (Def/SpD ×1,5 si la especie tiene `nfe` propio: 489 especies; las formas no lo
    heredan, igual que en Showdown 0.11.11); Banda Focus
    (a PS lleno sobrevive con 1 PS y se consume); Cinta Experto (×4915/4096 a supereficaces); Casco
    Dentado (al contacto, el atacante pierde `floor(maxPS/6)`, bloqueado por Magic Guard); Baya Zidra
    (cura `floor(maxPS/4)` al bajar a ≤ mitad y se consume; también tras retroceso de movimiento,
    autogolpe de confusión o daño residual); Baya Ziuela (cura estado o confusión al instante y se
    consume). Los modificadores de objeto se encadenan con los de habilidad. `EffectiveSpeed` aplica
    primero el modificador del Pañuelo Elegido (×1,5 con `modify`) y después la parálisis divide
    entre 2 truncando (como Showdown). Acrobatics solo dobla si el usuario no lleva objeto.
  - **clima y trampas de entrada (M1i):** `Battle::CurrentWeather()` / `WeatherTurnsLeft()` (`sun`, `rain`,
    `sand`, `snow`, `hail`) y `SideLayers(side, id)` (`stealthrock`, `spikes`, `toxicspikes`, `stickyweb`).
    Clima: Sunny Day, Rain Dance, Sandstorm, Snowscape y Hail (y las habilidades Drizzle/Drought/Sand
    Stream/Snow Warning) duran 5 turnos (8 con Heat/Damp/Smooth/Icy Rock del setter, también si lo pone
    la habilidad; al entrar los líderes se resuelven por velocidad: el clima del más lento sustituye);
    repetir el mismo clima falla (cuenta como movimiento fallido) y otro clima lo sustituye. Residual
    orden 1: se descuenta la duración y al llegar a 0 termina sin tick (`Weather` text `none`); si sigue,
    `onWeather` de Dry Skin (lluvia cura 1/8, sol daña 1/8), Rain Dish e Ice Body (1/16 en lluvia /
    granizo o nieve) y Solar Power (sol daña 1/8) y daño de arena/granizo 1/16 trunc a no inmunes
    (arena: Roca/Tierra/Acero + Sand Veil/Sand Rush/Sand Force; granizo: Hielo + Ice Body/Snow Cloak;
    Magic Guard lo bloquea). Daño: el modificador de clima va tras `+2` y antes de crítico/tirada/STAB/
    tipos (sol Fuego ×1,5 y Agua ×0,5 con Hydro Steam ×1,5; lluvia Agua ×1,5 y Fuego ×0,5); arena SpD
    ×1,5 a Roca y nieve Def ×1,5 a Hielo (modify inmediato de prioridad 10, como Showdown) y después el
    objeto (Eviolite/Chaleco, `chainModify`) sobre el valor ya redondeado; Solar Power SpA ×1,5 en sol;
    Sand Force ×1,3 a Roca/Tierra/Acero en arena; Swift Swim/Chlorophyll/Sand Rush/Slush Rush Vel ×2
    encadenadas con Choice Scarf y luego parálisis (también en Gyro/Electro Ball); el sol impide
    congelar; Sand Veil/Snow Cloak modifican la precisión numérica ×3277/4096 antes de las etapas en el
    primer golpe; en los golpes siguientes de `multiaccuracy` la tabla por etapas no trunca y el
    modificador de habilidad solo se aplica si el resultado es entero (67,5 no se toca; 54 → 43).
    Thunder/Hurricane: lluvia = precisión `true` (sin tirada, ignora evasión), sol = 50; Blizzard:
    nieve/granizo = `true` (si no, 70). Trampas: Stealth Rock (daño `maxPS × 2^typeMod / 8` con typeMod
    de Roca ±6, trunc, mín 1; a todos salvo Botas Ligeras), Spikes (hasta 3: 3/24, 4/24 y 6/24 de PS
    máx.), Toxic Spikes (hasta 2: 1 capa `psn`, 2 `tox`; un Veneno no volador las absorbe, Acero y Botas
    Ligeras las ignoran) y Sticky Web (Vel −1); Spikes/TSpikes/Web solo a no voladores (sin tipo Volador
    ni Levitate). Se aplican al entrar en su orden de creación y antes de la habilidad de entrada; al
    máximo fallan (movimiento fallido); Magic Guard bloquea el daño de SR/Spikes (no el estado de
    TSpikes ni la Vel. de Web) y las Botas Ligeras ignoran todo. Defog: evasión −1 al rival y limpia
    las 4 trampas del lado rival y luego del propio (Spikes, TSpikes, Stealth Rock, Sticky Web); falla
    si no baja evasión ni limpia nada. Rapid Spin (50 BP Normal, contacto): +1 Vel propio y tras
    golpear con daño limpia las 4 trampas del lado del usuario (también si debilita; inmune Fantasma;
    si el atacante cae por Casco Dentado no limpia). Daño/curación de clima con mínimo 1 aunque
    `maxPS/16` o `/8` den 0 (nivel 1). Las bayas (Baya Zidra) se comprueban en el `Update` de Showdown,
    no entre daños: al final del lote de trampas + habilidad de entrada, tras el evento de clima
    completo y al terminar el residual (si el Pokémon cae durante el lote, no come baya). En reemplazos
    simultáneos el orden de trampas/habilidades es por la velocidad de los que entran antes de las
    trampas (Sticky Web no cambia el orden) y por cada uno van sus trampas antes que su habilidad. Las
    pantallas y demás `sideCondition` (Reflect, Light Screen, Tailwind, Safeguard…) siguen siendo no-op
    con éxito; Chilly Reception pone nieve pero no cambia de Pokémon.
- **Paridad:** los números de daño/turno de los tests salen de `probe.cjs` ejecutando Showdown
  `0.11.11` real con cola de tiradas guionizada (p. ej. Pikachu L50 Trueno→Blastoise L50: 60 con roll
  15, 72 con roll 0, 90 crítico; Surf→Pikachu 76/91; Tackle de Snorlax quemado 15 vs 31; Mew Aerial
  Ace→Aron 5; tóxico a Blastoise 145→127→100; cambio a Pikachu recibiendo Tackle 83/110; KO y
  reemplazo con Blastoise/Snorlax L5; Stone Edge 1/8 crítico 154 vs 181; Bullet Seed 2×14→207 y
  conteos 3/4/5→193/179/165; Double Kick 2×34→167; Double Iron Bash 2×33→169 + flinch; Twineedle
  2×11 + psn + residual→113; Fire Fang 35 + brn→186 + flinch; Triple Arrows 96→139 + Def −1;
  Scale Shot 5 golpes→165 + Def −1/Vel +1; Low Kick/Grass Knot 107/193; Heavy Slam/Heat Crash→125 y
  Heavy Slam pequeño 213; Stored Power con Danza Espada 202 y con Coil (precisión cuenta) 193; Power
  Trip 171; Eruption 150/175→128 BP→190; Dragon Energy 150/175→128 BP→190; Water Spout→183; Hard
  Press 185/235→78 BP→143; Sand Attack→Tackle con 75 de precisión (raw 74 acierta / 75 falla); Double
  Team (+1 evasión)→Tackle 75; Sacred Sword ignora evasión (raw 99 acierta) e ignora la Def +1 de
  Coil (Mew 157); Toxic de Ekans (Veneno)
  sin tirada vs Mew con tirada; Triple Kick 3 golpes→167 y fallo en el 2.º→223; Triple Axel con +1
  evasión: golpe 2 con 67,5 acierta con raw 67→149; Population Bomb 10 golpes→125 y fallo en el 3.º→213;
  Hex 65 BP→130 (quemado 130 BP→89); Infernal Parade 60→132 (quemado 120→92); Smelling Salts 140→60 y
  cura parálisis; Wake-Up Slap 140→87 y despierta; Facade 70→132 y quemado 140→90 (sin reducir por
  quemadura); Flail/Reversal 100 BP→181/127; Crush Grip/Wring Out 94 BP→134/151; Gyro Ball 61 BP→149
  y 150 BP→113; Electro Ball 80 BP→207 y 40 BP→164; Acrobatics 110 BP→176; Punishment 100 BP→93; Last
  Respects con 1 aliado caído 100 BP→130; Rage Fist 50 BP→134 y con 2 golpes recibidos 150 BP→51;
  Payback 100 BP→Mew 93 (también en turno 1 si el objetivo ya movió) y 50 BP contra cambio (Blastoise
  133); Bolt Beak 170→145 si el objetivo no ha movido, 85→140 si ya movió y 170→Blastoise 26 al entrar
  cambiado; Fishious Rend 170→145; Avalanche 60→150 y 120→125 tras recibir Tackle; Revenge 60→163 y
  120→150; Assurance 60→125 y 120→59 tras el autogolpe de confusión; Stomping Tantrum 150 BP→155 tras
  fallo/inmunidad/flinch y 75 BP→173 tras acierto; Temper Flare 150 BP→155 tras fallo;
  Return/Frustration 102 BP→180/234 con felicidad 255/0; PikaPapow 102→199; VeeveeVolley 1 BP→234;
  Trump Card 40/50/60/80/200 BP→220/202/180/152/82; Payback tras reemplazo 100 BP→Blastoise 113 y
  Bolt Beak 85 BP→84 (el reemplazo no queda `newlySwitched`); Splash o Protect y Stomping Tantrum →
  195 (75 BP), Swords Dance y Stomping Tantrum →155; Toxic Thread fallido (Vel −1, veneno falla) y
  Stomping Tantrum 150 BP→Blastoise 43; Scald usado congelado (defrost) se autodescongela→Snorlax
  207; eventos `StatusCured` al despertar/descongelar/curar con su `moveId`; habilidades: Huge
  Power/Pure Power 192, Guts quemado→Mew 138/Snorlax 207, Technician 202 (Tackle) y 180 (Return),
  Adaptability 141, Tough Claws 207, Rock Head sin retroceso→100/235, Magic Guard 235/138, Multiscale
  y Shadow Shield 224, Filter y Solid Rock 103, Thick Fat 218, Fluffy 224/171, Levitate sin tiradas,
  Water/Volt Absorb y Earth Eater 135→193 (+58), Dry Skin 235/196, Sap Sipper/Lightning Rod/Storm
  Drain/Motor Drive +1, Wonder Guard bloquea Tackle y deja pasar Aura Sphere 2×→179, Immunity/Limber/
  Water Veil/Magma Armor/Insomnia/Vital Spirit/Own Tempo, Natural Cure al cambiar, Shed Skin 235
  (cura) vs 221 (falla), Intimidate inicial/en cambio y Own Tempo inmune; Thousand Arrows a Levitate
  →138 y a Pidgeot→111; Spikes/Rain Dance/Water Sport no disparan habilidades; Volt Absorb absorbe
  Thunder Wave; Fire Punch (Fuego+contacto) contra Fluffy→195; Technician Low Kick→169 y Flame
  Charge + Dry Skin→184; Guts + Thick Fat encadenado→47 (Snorlax 188); objetos: Restos 213→227,
  Vidasfera 206/158 (KO: 158; fallo: sin retroceso; Magic Guard: 175/206), Cinta Elegida 138, Gafas
  Elegidas 188, Pañuelo Elegido mueve primero a Snorlax (75) sobre Rhydon (60)→Rhydon 169, Chaleco
  Asalto 213/150, Mineral Evolución Pikachu 89, Banda Focus sobrevive a 1 y cae al siguiente golpe,
  Cinta Experto 72, Casco Dentado Mew 146 / Magic Guard 175, Baya Zidra 97→155 y Baya Ziuela cura
  Toxic y confusión al instante; Acrobatics con Restos→Snorlax 205 (55 BP); Pikachu-Alola con Mineral
  Evolución→79/110 (no hereda `nfe`); Baya Zidra tras retroceso de Double-Edge→168 y tras quemadura
  residual→151; Snorlax Vel 49 con Pañuelo y parálisis = 36 (73 → 36), no 37). Clima y trampas (M1i):
  Rain Dance + Water Gun 22×4 y luego 15; sol + Flamethrower 48×4 y luego 32 (KO en T7); sol+Agua 7 / lluvia+Fuego 16;
  repetir Rain Dance falla (sin RNG) y Stomping Tantrum siguiente 150 BP→155; arena Mew 165→135 en 4 ticks y
  Rhydon 180 inmune; arena + Restos + quemadura 165→155; nieve sin daño y Glalie 155→134; granizo Mew 165→135 /
  Snorlax 221→179; arena SpD Roca: Psychic a Rhydon 180→117 (sin arena 94); Hydro Steam en sol 192; Thunder y
  Hurricane: lluvia sin tirada de precisión (196), sol 50 (raw 49 acierta / 50 falla); Blizzard 70 normal, sin
  tirada en nieve/granizo (196; con granizo 168), Hail 221→179; sol bloquea congelación (Ice Beam 203 sin frz);
  Sand Veil/Snow Cloak 100→80 (raw 79 acierta, 80 falla) e inmunidad a arena/granizo; líderes Drizzle (98) +
  Drought (50) → sol (Snorlax 226, Blastoise 152); cambios con Drizzle/Drought/Sand Stream/Snow Warning activan
  clima antes del movimiento rival (Snorlax 205, 226; Mew 165; Glalie 134); Dry Skin lluvia 185→214→193 y sol
  235→206→127; Rain Dish 199/163; Ice Body 199/163 (inmune al granizo); Solar Power 206/177 y Swift a Mew 139;
  Hydration cura toxico en lluvia (235); velocidad ×2 (Swift Swim/Chlorophyll/Sand Rush/Slush Rush) cambia el
  orden en T2 (Rhydon 169→158 + evasión +1); Sand Force Accelerock 221→155 y Tackle 155→113; rocas: Heat Rock
  (Agua 7×7 y 15), Damp Rock+Drizzle (Dragonite 151→46 y 36), Icy Rock+Snow Warning (Blissey 302→124 y T9
  falla con 99), Smooth Rock+Sand Stream (Snorlax 221→137 y después estable); trampas: Blastoise con las 4
  (135 SR → 116 Spikes → psn → 97; Vel −1) y Pidgeot solo SR (119), Spikes 3 capas/TSpikes 2 (116→107 tox),
  Veneno absorbe TSpikes (Gengar 119), Acero las ignora (Registeel 136), Volador y Levitate no las sufren,
  Snorlax con 1 capa 177 psn, SR por tipos (Charizard 77, Blastoise 135, Rhydon 169, Snorlax 206), Magic Guard
  (235 psn Vel −1), Botas Ligeras (235 limpio), SR repetido falla y Stomping Tantrum 155, trampas antes de la
  habilidad de clima (Snorlax 206→192 y Mew 165), Defog limpia ambos lados (evasión −1; Snorlax 235 y 235),
  6 Defog a −6 y el 7.º falla (Stomping Tantrum 155), Rapid Spin Mew 144 + Vel +1 y limpia (Mew entra 175;
  también con KO), Rapid Spin contra Fantasma falla y Mew entra con SR (154). Revisión M1i: Rhydon con
  Eviolite o Chaleco en arena recibe Snipe Shot 180→24 (156; clima modify y luego objeto: sin arena 228);
  Triple Axel con Sand Veil: evasión +1 raw 67 hace 3 golpes (Mew 124) y 68 falla el 2.º (166); evasión +2:
  42 hace 3 (124) y 43 falla (166); Snow Cloak sin etapas: 71 hace 3 (124) y 72 falla (166); Volcarona 110/160
  con Baya Zidra y SR (80) + Spikes 3 (40) entra y cae sin comer baya (0/160 fnt), con solo SR queda en 70 y
  la consume; reemplazo simultáneo con Sticky Web en p1: Rhydon (Drizzle, Vel 60→40) entra antes que Snorlax
  (Drought, 50): Web → lluvia → sol (gana sol); nivel 1 con arena: Mew 13→12→9 en 4 ticks y Snorlax 14→13→10;
  Rain Dish con maxPS 14 cura 1 (12→13)).
- **Aún fuera (M1j+):** terreno, pantallas (Reflect, Light Screen, Aurora Veil, Tailwind…), Chilly Reception,
  resto de objetos (Globo Helio, Utility Umbrella, cintas/pañuelos de tipo, bayas de stats, hierbas, etc.)
  y de habilidades (Flash Fire, contacto como Static/Flame Body/Rough Skin, Clear Body, Contrary, Unaware,
  Mold Breaker, Cloud Nine/Air Lock, Overcoat, Protosynthesis/Quark Drive, Sand Spit…),
  Mega/Tera/Z/Dinamax, crítico que ignora boosts, STAB Tera, **dobles y triples**, y el envoltorio
  Unreal (módulo `CellZeroCore` + tests de automatización). En v0 aún no se calculan: callbacks
  multi-turno o de campo (Fury Cutter, Rollout,
  Ice Ball, Echoed Voice, Spit Up, Pursuit, Beat Up; Round usa 60 BP fijo en individuales porque solo
  dobla si otro Round lo llama en el mismo turno; Weather Ball/Terrain Pulse usan 50 BP fijo, Rising
  Voltage 70 fijo, Terablast 80 fijo); los 22 movimientos dañinos con `basePower: 0` listados
  arriba; efectos `onHit`/`onTry` no implementados (salvo curar/despertar de Smelling Salts/Wake-Up
  Slap; p. ej. Clangorous Soul no pierde PS, Dream Eater no exige rival dormido), efectos de
  secundarios con `volatileStatus` distinto de confusión/flinch (Protección, Sustituto, Trampa…),
  `secondaries[]` con `onHit` propio, otros `onBasePower`/condiciones no listados, modificadores de
  peso por habilidad/objeto, ni el reinicio de etapa de tóxico al salir está validado contra Showdown;
  drenaje y retroceso no se aplican si el golpe decide el combate (regla del plan M1c; Showdown sí
  los aplica). En clima, Cloud Nine/Air Lock no suprimen el clima y el desempate de velocidad entre
  dos habilidades de clima o residuales no consume RNG (Showdown baraja con `PRNG.shuffle`).
- `game/tools/core_tests/.gitignore` ignora `bin/`; `game/tools/parity/.gitignore` ignora `.cache/`
  (la sonda instala `pokemon-showdown@0.11.11` ahí si no se le pasa `SD_CACHE`).

## Datos del juego (v0, `game/CellZero/Data/`)

Generados por `game/tools/build_data/build_data.mjs` desde `pokemon-showdown@0.11.11` (mecánicas,
Dex `gen9`) y los CSV de PokeAPI (nombres oficiales ES). Regenerar y validar:

```powershell
node game/tools/build_data/build_data.mjs
node game/tools/build_data/check_data.mjs
```

- 19 tipos (tabla de daño ya convertida a multiplicadores), **1.416 especies** (sin CAP/Custom;
  `nfe: true` en las 489 que pueden evolucionar, para Mineral Evolución),
  **951 movimientos** (con `sideCondition` en las 15 trampas/pantallas y `weather` en los 6 movimientos de
  clima, de los que el motor modela las 4 trampas y los 5 de clima más Chilly Reception), **317 habilidades**,
  **25 naturalezas**, **581 objetos**, **1.152 learnsets**.
- Nombres EN + ES en todo; `meta.json` lleva `esFallbacks`: 0 especies base sin ES, 47 formas
  compuestas (base + forma), 33 movimientos G-Max sin nombre ES en PokeAPI (se quedan en EN),
  4 habilidades y 18 objetos sin ES en PokeAPI.
- La caché (`.cache/` con la npm de Showdown y los CSV) está ignorada por git.

## Medidas M0 (21/12/2026, este PC: RTX 4070 Laptop, 16 GB RAM, 16 hilos)

**MCP en `CellZero`** (editor abierto con `-nosplash -unattended`, luego cerrado):
- Puerto MCP 8000 escuchando a los **8 s** de lanzar.
- `list_toolsets` → **162 líneas** de toolsets disponibles (EditorActor, UMG, FileSystem, ConsoleSubsystem,
  SceneCapture, AutomationTest, Perf, SlateInspector, Blueprint, Shell…), solo con `ModelContextProtocol`
  en el `.uproject` (no hace falta `AllToolsets`).
- `describe_toolsets(["Engine.ConsoleSubsystem"])` → 5 herramientas reales (Get/SetCVarValue, SearchCVars,
  SearchConsoleCommands, RunConsoleCommand).
- Editor en reposo (mapa Entry): **Working Set 3.441 MB / Privado 3.813 MB**, CPU 39,5 s; al cerrarlo
  la RAM libre del sistema pasó de 2,6 GB a 6,1 GB.

**Arena `-game` (sin cocinar; modo desarrollo, no es el juego final):**
- **DX12 (SM6)**: funciona; ventana en ~8 s; captura `-arenashot` en 68,7 s de reloj en frío (incluye
  compilación de shaders en el worktree); en régimen Working Set ~2,6 GB / Privado ~3,1 GB.
- **Vulkan (`-vulkan`)**: el motor avisa que este proyecto no tiene datos Vulkan SM6
  («User requested RHI 'Vulkan' but that is not supported by this project's data. Defaulting to
  Feature Level 'SM5'»), carga `VulkanRHI` (Async Compute y Wave Ops OK en la RTX 4070) pero se queda
  colgado tras «Running DelayedAutoRegister Phase ShaderTypesReady» más de 4 minutos sin abrir ventana
  ni sacar captura (se mató a los 240 s).
- **Decisión: DX12 SM6 por defecto** (la ruta que funciona y la principal de Unreal en Windows). Vulkan
  no aporta y además pierde SM6; se puede revisar más adelante si interesa.

## Notas de esta máquina

- Faltaba el Windows SDK; se instaló `Microsoft.WindowsSDK.10.0.26100` con winget.
- El UHT de UE 5.9 fallaba con «Two headers with the same name is not allowed» por dos cabeceras
  `CustomizableObjectSkeletalMesh.h` dentro del plugin Mutable del motor (pasaba hasta con la
  plantilla `TP_Blank`). Se renombró la interna de `MutableRuntime` a
  `CustomizableObjectSkeletalMeshInternal.h` (e includes actualizados) en
  `Engine\Plugins\Mutable\Source`; copia del original en `%TEMP%\opencode\ue59_workaround\`.
  Es reversible y no afecta a CellZero (no usamos Mutable).
- `CellZero.uproject` activa `ModelContextProtocol` (MCP) y desactiva `Mutable`/`MutableAgentSkills`.
