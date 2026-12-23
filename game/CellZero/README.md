?# CellZero ÔÇö motor de combate de Pok├®mon Cell Zero (Unreal Engine 5.9)

Estado: **M0a** ÔÇö esqueleto del proyecto C++ y **arena de pruebas de combate** generada por c├│digo.
La arena es provisional (suelo de rejilla, dos plataformas, sol/cielo y c├ímara fija de combate);
no es la arena final del juego.

- Dise├▒o: `../../docs/superpowers/specs/2026-12-21-motor-combate-design.md`
- Plan de este trozo: `../../docs/superpowers/plans/2026-12-21-m0-arena-pruebas.md`
- Captura: `../../docs/arena_pruebas.png`

## Requisitos

- Unreal Engine **5.9** en `C:\Program Files\Epic Games\UE_5.9`
- VS 2022 Build Tools (MSVC 14.44) y **Windows SDK** 10.0.22621 o superior (10.0.26100 recomendado)
- PowerShell

## Comandos (PowerShell)

Compilar el m├│dulo del editor:

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" CellZeroEditor Win64 Development -Project="C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" -WaitMutex -FromMsBuild
```

Tests de automatizaci├│n (`CellZero.Arena.*`, 7 tests):

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" '-ExecCmds=Automation RunTests CellZero.Arena' '-TestExit=Automation Test Queue Empty' -unattended -nopause -nullrhi -nosplash -log -stdout
```

Ver la arena en vivo (la coloca en el segundo monitor si existe):

```powershell
.\game\tools\launch_test_arena.ps1
```

Captura autom├ítica (pide la foto y sale solo a los ~4 s; queda en `Saved\Screenshots\WindowsEditor\`):

```powershell
.\game\tools\launch_test_arena.ps1 -Shot test_arena.png
```

Tambi├®n se puede lanzar a pelo: `UnrealEditor.exe <uproject> -game -windowed -ResX=1280 -ResY=720`
(se cierra con Alt+F4). Unreal recentra la ventana unos segundos despu├®s de abrir; si se quiere
en el otro monitor, usar el script o moverla cuando ya est├® colocada.

## Estructura

- `Source/CellZero/Arena/TestArenaSpec.h/.cpp` ÔÇö datos de la arena (`FTestArenaSpec`):
  suelo de rejilla de 90 m, dos plataformas (`PlayerPlatform` cerca a la izquierda,
  `EnemyPlatform` lejos a la derecha), c├ímara fija (FOV 58), sol y intensidades.
- `Source/CellZero/Arena/TestArenaGameMode.h/.cpp` ÔÇö `ATestArenaGameMode`: construye la arena al
  arrancar sobre `/Engine/Maps/Entry` con mallas y materiales `/Engine/*`, pone la c├ímara como view
  target y lleva el modo `-arenashot=<archivo>`.
- `Source/CellZero/Tests/` ÔÇö tests de automatizaci├│n (`CellZero.Arena.*`).
- `Config/DefaultEngine.ini` ÔÇö mapa y GameMode por defecto, render ligero (DX12 SM6, sin Lumen,
  Nanite, ray tracing, VSM ni Mesh Distance Fields; FXAA; `t.MaxFPS=60`).
- `../../game/tools/launch_test_arena.ps1` ÔÇö lanzador de la arena (opcionalmente en el monitor 2 o
  con captura).

## CellZeroCore (M1a–M1n + M1l-a/M1k/M1l-b/M1l-c/M1l-d/M1l-e/M1l-f/M1m — C++ puro, sin Unreal)

`game/CellZero/Source/CellZeroCore/` es el n├║cleo de reglas en C++20 est├índar (sin headers de UE):
`CcJson` (parser y serializador JSON m├¡nimo), `CcData` (carga `Data/*.json` y `meta.json`), `CcBattle`
(estad├¡sticas Gen 9, tipos, da├▒o y combates individuales con equipos y cambios; RNG inyectable, eventos y
serializaci├│n/restauraci├│n de la batalla).

```powershell
# Compilar y pasar los tests (233 tests, 12.949 comprobaciones; usa MSVC via vcvars64)
.\game\tools\core_tests\build.ps1

# Sonda de paridad con Showdown real (RNG guionizado): saca los n├║meros dorados
node game\tools\parity\probe.cjs

# Arn├®s de paridad de batallas aleatorias (M1n-c): compila el runner C++ y ejecuta perfiles
.\game\tools\parity\build_runner.ps1
node game\tools\parity\random_battles.cjs --profile p0 --cases 100 --seed 20261222
node game\tools\parity\random_battles.cjs --profile all --cases 100 --seed 20261222
node game\tools\parity\random_battles.cjs --profile p0 --case 20261228 --cases 1   # reproducir un fallo
```

- **Cubierto:** carga de datos v0; stats Gen 9 (IV/EV/naturaleza); efectividad de tipos; f├│rmula de
  da├▒o Gen 9 (base, cr├¡tico ├ù1,5, randomizer 85ÔÇô100, STAB, tipos con resistencia 0,5├ù/0,25├ù truncando
  como Showdown ÔÇödos `/2` en doble resistenciaÔÇö, quemadura; modificadores mitad-hacia-abajo);
  **equipos de varios Pok├®mon** (cambios voluntarios antes que los movimientos, reemplazo obligatorio
  tras debilitarse sin gastar turno ni tiradas, ganador cuando cae el equipo entero; al salir se
  reinician boosts y etapa de t├│xico); turnos con prioridad/velocidad (etapas antes de la par├ílisis
  ├ù0,5) y **empate de velocidad** con `Random(2)` (1 ÔåÆ bando 1), PP, **inmunidad de tipo comprobada
  antes de la tirada de precisi├│n** (sin gastar tiradas), precisi├│n (`random(100) < precisi├│n tras etapas`), **cr├¡tico
  seg├║n `critRatio`** (`willCrit` fijo sin tirada; si no, `randomChance(1, [24,8,2,1])`), secundarios
  de estado (`random(100) < chance`, tirados tambi├®n si el golpe debilita), estados brn/par/psn/tox
  con inmunidades de tipo, par├ílisis 25 % de no atacar, residuos en orden Showdown (veneno/t├│xico
  orden 9 antes que quemadura 10; a igualdad, el m├ís r├ípido; t├│xico = `max(PS/16,1) ├ù etapa`, tope 15)
  y boosts ÔêÆ6..+6 con objetivos resueltos para individuales (`self`/`allies`/`allyTeam`/
  `adjacentAllyOrSelf` ÔåÆ usuario; `adjacentAlly` falla; resto ÔåÆ rival); **estados y efectos (M1c):**
  sue├▒o (`slp`: `Random(2,5)` turnos, se descuenta al intentar moverse y al llegar a 0 despierta y
  ataca), congelaci├│n (`frz`: 20 % `Random(5) < 1` de descongelarse; movimientos con `defrost` y
  golpes de tipo Fuego descongelan; Hielo inmune), confusi├│n (vol├ítil: `Random(2,6)`; `Random(100) < 33`
  de golpearse con 40 BP f├¡sico sin tipo, STAB, cr├¡tico ni quemadura (como `getConfusionDamage` de
  Showdown)), flinch (vol├ítil de un turno), orden antes de moverse slp/frz 10 ÔåÆ flinch 8 ÔåÆ confusi├│n 3 ÔåÆ
  par├ílisis 1; secundarios con `volatileStatus`/`boosts` al objetivo y `self.boosts` al usuario;
  `self.boosts` del movimiento (Close Combat, OverheatÔÇª) tira `Random(100)` siempre y respeta
  `self.chance` (Diamond Storm); un bloque `secondary: {}` vac├¡o tambi├®n consume su `Random(100)`;
  descongelar al objetivo por tipo Fuego o `thawsTarget` (ScaldÔÇª) ocurre despu├®s del secundario;
  drenaje (`round(da├▒o_real ├ù num/den)`, evento `Drain`), retroceso
  (`clamp(round(da├▒o_real ├ù num/den), 1)`, evento `Recoil`) y curaci├│n (`heal`: falla con PS lleno,
  `round(maxHP ├ù num/den)`, evento `Heal`); da├▒o fijo (`damage: "level"` o n├║mero, sin cr├¡tico ni
  tirada de da├▒o). Los movimientos de estado ignoran la inmunidad de tipo salvo `ignoreImmunity: false`
  (Onda Trueno). **Multi-golpe, `secondaries[]` y potencia variable (M1d):**
  - multi-golpe: n├║mero fijo sin tirada de conteo, o `[2,5]` con `Random(20)` tras la precisi├│n y la
    muestra de Showdown (`<7`ÔåÆ2, `<14`ÔåÆ3, `<17`ÔåÆ4, si no 5); por golpe cr├¡tico (`Random(critMult)`) y
    da├▒o (`Random(16)`); el bucle se corta al debilitar al objetivo (un solo `Faint`/`Winner`, sin
    tiradas de m├ís); el da├▒o real total alimenta drenaje/retroceso;
  - `secondaries[]`: una tirada `Random(100)` por entrada y golpe, en orden, se aplica si
    `roll < chance` (sin `chance` en los datos = 100); manda sobre `secondary` (Showdown trae ambos
    duplicados; `secondary` queda de respaldo si no hay `secondaries`). Con el objetivo debilitado se
    tiran igualmente y solo se aplica el `self` del secundario. Double Iron Bash y Twineedle tiran su
    secundario por golpe;
  - potencia variable: Low Kick/Grass Knot (peso del rival en hectogramos: ÔëÑ2000ÔåÆ120, ÔëÑ1000ÔåÆ100,
    ÔëÑ500ÔåÆ80, ÔëÑ250ÔåÆ60, ÔëÑ100ÔåÆ40, si no 20), Heavy Slam/Heat Crash (ratio de pesos ÔëÑ5ÔåÆ120, ÔëÑ4ÔåÆ100,
    ÔëÑ3ÔåÆ80, ÔëÑ2ÔåÆ60, si no 40), Stored Power/Power Trip (`20 + 20 ├ù` etapas positivas, incluidas
    precisi├│n/evasi├│n), Eruption/Water Spout/Dragon Energy (`floor(base ├ù PS/maxPS)`, m├¡n 1) y Hard
    Press (f├│rmula exacta de Showdown con `floor(hp├ù4096/maxHP)`, m├¡n 1);
  - `selfBoost` (Scale Shot, Clanging Scales, Clangorous Soulblaze): se aplica al usuario una vez tras
    acertar el movimiento, sin tirada;
  - **precisi├│n/evasi├│n y multiaccuracy (M1e):** las etapas de precisi├│n/evasi├│n (`StatAccuracy`/
    `StatEvasion`, ÔêÆ6..+6, se reinician al salir) modifican la tirada como `hitStepAccuracy` de
    Showdown: `boost = clamp(precisi├│n,ÔêÆ6,6) ÔêÆ clamp(evasi├│n,ÔêÆ6,6)` y de nuevo a ÔêÆ6..+6;
    `trunc(acc ├ù (3+boost)/3)` o `trunc(acc ├ù 3/(3ÔêÆboost))`; `ignoreEvasion` (Sacred Sword, Chip Away,
    Darkest Lariat, NiHiLight) ignora la evasi├│n del rival e `ignoreDefensive` (los mismos cuatro)
    ignora las etapas de Def/SpD del objetivo; Toxic usado por un Pok├®mon de tipo Veneno
    y los movimientos de estado con objetivo propio aciertan sin tirada; en los movimientos con
    `multiaccuracy` (Population Bomb 10 golpes, Triple Kick 10/20/30 BP, Triple Axel 20/40/60) el
    primer golpe usa esa f├│rmula y los siguientes la tabla multiplicativa de Showdown (4/3, 5/3, 2,
    7/3, 8/3, 3, sin truncar); cada golpe tira precisi├│n, cr├¡tico y da├▒o, y el movimiento se corta al
    fallar o debilitar;
  - **callbacks de potencia con estado actual (M1e):** Hex/Infernal Parade ├ù2 si el objetivo tiene
    estado; Smelling Salts ├ù2 si est├í paralizado y lo cura tras el golpe; Wake-Up Slap ├ù2 si est├í
    dormido y lo despierta tras el golpe; Facade ├ù2 si el usuario tiene estado distinto de sue├▒o e
    ignora la reducci├│n de la quemadura; Flail/Reversal por PS (`ratio = max(floor(PS├ù48/maxPS),1)`:
    <2ÔåÆ200, <5ÔåÆ150, <10ÔåÆ100, <17ÔåÆ80, <33ÔåÆ40, si no 20); Crush Grip/Wring Out (120 ├ù PS del rival,
    f├│rmula exacta de Showdown, m├¡n 1); Gyro Ball `floor(25├ùVel rival/Vel usuario)+1` (tope 150);
    Electro Ball `floor(Vel usuario/Vel rival)` ÔåÆ 40/60/80/120/150; Acrobatics ├ù2 sin objeto (en v0
    nadie lleva objeto: siempre 110 BP); Punishment `60 + 20├ù` etapas positivas del rival (tope 200);
    Last Respects `50 + 50├ù` aliados debilitados; Rage Fist `50 + 50├ù` veces golpeado (`timesAttacked`,
    una por golpe recibido, tambi├®n de da├▒o fijo; persiste al cambiar como en Showdown 0.11.11, tope
    350);
  - **estado de turno, felicidad y Trump Card (M1f):** Bolt Beak/Fishious Rend ├ù2 si el objetivo entr├│
    este turno (`newlySwitched`) o a├║n no ha movido (`willMove`); Payback ├ù2 si NO se cumple ninguna
    de las dos; Avalanche/Revenge ├ù2 si el rival hizo da├▒o al usuario este turno (`hitByFoeThisTurn`);
    Assurance ├ù2 si el objetivo ya recibi├│ da├▒o este turno (`hurtThisTurn`, incluido el autogolpe de
    confusi├│n o el retroceso); Stomping Tantrum/Temper Flare ├ù2 si el movimiento del turno anterior
    fall├│ (`lastTurnMoveFailed`: fallo antes de moverse, precisi├│n, inmunidad, estado fallido, etc.);
    Return/PikaPapow/VeeveeVolley `max(1, floor(felicidad├ù10/25))` y Frustration
    `max(1, floor((255ÔêÆfelicidad)├ù10/25))` (felicidad por defecto 255); Trump Card seg├║n el PP restante
    tras gastar el uso (0ÔåÆ200, 1ÔåÆ80, 2ÔåÆ60, 3ÔåÆ50, restoÔåÆ40). Los iniciales no cuentan como
    `newlySwitched`, ni tampoco el que entra por reemplazo tras un debilitamiento (Showdown lo limpia
    en el `endTurn` de ese reemplazo); al cambiar se limpian los estados de turno; `timesAttacked` no.
    Los movimientos de estado sin efectos modelados (Splash, Celebrate, Protect, SustitutoÔÇª) se tratan
    como ├®xito sin efecto y no cuentan como movimiento fallido para Stomping Tantrum/Temper Flare; si
    un movimiento de estado con estado primario falla al aplicarlo (Toxic Thread sobre un objetivo ya
    envenenado, tras bajar Velocidad), cuenta como fallido aunque las etapas se apliquen. El movimiento da├▒ino
    con `basePower: 0` sin callback soportado (Bide, L3) falla con `Failed "nobp"` tras la precisi├│n y sin cr├¡tico
    ni tirada de da├▒o; el resto est├í implementado en M1l-d (m├ís abajo);
  - **evento `StatusCured`** al despertar, descongelarse (natural, `defrost`, Fuego/`thawsTarget`) o
    curarse con Smelling Salts/Wake-Up Slap;
  - **habilidades (M1g, primer lote de 34):** `BattlePokemon.abilityId` (id en min├║sculas; vac├¡o = sin
    habilidad). Stats/da├▒o: Huge Power/Pure Power (Atk ├ù2), Guts (Atk ├ù1,5 con estado e ignora la
    quemadura), Technician (potencia Ôëñ60 ├ù1,5), Adaptability (STAB ├ù2), Tough Claws (contacto ├ù1,3),
    Rock Head y Magic Guard (sin retroceso; Magic Guard tampoco recibe da├▒o residual), Multiscale/Shadow
    Shield (├ù0,5 a PS lleno), Filter/Solid Rock (├ù0,75 a supereficaces), Thick Fat (Fuego/Hielo: stat
    ofensiva ├ù0,5), Fluffy (contacto ├ù0,5, Fuego ├ù2). Inmunidades por `onTryHit` antes de tipo y
    precisi├│n (sin tirada): Levitate (Tierra, en el paso de inmunidad de tipo), Water Absorb/Volt
    Absorb/Earth Eater/Dry Skin (inmunes y curan 1/4; Dry Skin adem├ís Fuego ├ù1,25), Sap Sipper (+1
    Atk), Lightning Rod/Storm Drain (+1 SpA), Motor Drive (+1 Vel), Wonder Guard (solo pasan los
    supereficaces). Estados: Immunity (veneno), Limber (par├ílisis), Water Veil (quemadura), Magma
    Armor (congelaci├│n), Insomnia/Vital Spirit (sue├▒o), Own Tempo (confusi├│n e Intimidate); Natural
    Cure (cura al salir); Shed Skin (33 % al final del turno, antes de los residuales); Intimidate
    (al entrar, inicial o cambio: Atk rival ÔêÆ1). Cada habilidad se activa solo si `abilityId` coincide
    (sin habilidad por defecto asignada a la especie). Los modificadores de un mismo c├ílculo se
    encadenan como `chainModify` (p. ej. Guts + Thick Fat); Thousand Arrows ignora la inmunidad de su
    tipo (Levitate y el 0 de Volador); las habilidades `onTryHit` solo act├║an sobre objetivos rivales
    (Spikes, Rain Dance, Water SportÔÇª no las disparan); Intimidate en reemplazos simult├íneos se
    dispara cuando ya han entrado ambos; `innerfocus`/`oblivious`/`scrappy` solo se modelan como
    inmunes a Intimidate;
  - **objetos (M1h, primer lote de 12):** `BattlePokemon.itemId` (id en min├║sculas; vac├¡o = sin objeto;
    se vac├¡a al consumirse). Restos (cura `floor(maxPS/16)` al final del turno, orden 5 tras Shed
    Skin); Vidasfera (da├▒o ├ù5324/4096 y retroceso `floor(maxPS/10)` tras golpear con da├▒o, tambi├®n si
    debilita; lo bloquea Magic Guard; sin retroceso si falla); Cinta/Gafas/Pa├▒uelo Elegidos
    (Atk/SpA/Vel ├ù1,5; bloquean la ranura usada hasta cambiar; el Pa├▒uelo afecta a orden, Gyro/Electro
    Ball y desempates v├¡a `EffectiveSpeed`); Chaleco Asalto (SpD ├ù1,5, proh├¡be movimientos de estado);
    Mineral Evoluci├│n (Def/SpD ├ù1,5 si la especie tiene `nfe` propio: 489 especies; las formas no lo
    heredan, igual que en Showdown 0.11.11); Banda Focus
    (a PS lleno sobrevive con 1 PS y se consume); Cinta Experto (├ù4915/4096 a supereficaces); Casco
    Dentado (al contacto, el atacante pierde `floor(maxPS/6)`, bloqueado por Magic Guard); Baya Zidra
    (cura `floor(maxPS/4)` al bajar a Ôëñ mitad y se consume; tambi├®n tras retroceso de movimiento,
    autogolpe de confusi├│n o da├▒o residual); Baya Ziuela (cura estado o confusi├│n al instante y se
    consume). Los modificadores de objeto se encadenan con los de habilidad. `EffectiveSpeed` aplica
    primero el modificador del Pa├▒uelo Elegido (├ù1,5 con `modify`) y despu├®s la par├ílisis divide
    entre 2 truncando (como Showdown). Acrobatics solo dobla si el usuario no lleva objeto.
  - **clima y trampas de entrada (M1i):** `Battle::CurrentWeather()` / `WeatherTurnsLeft()` (`sun`, `rain`,
    `sand`, `snow`, `hail`) y `SideLayers(side, id)` (`stealthrock`, `spikes`, `toxicspikes`, `stickyweb`).
    Clima: Sunny Day, Rain Dance, Sandstorm, Snowscape y Hail (y las habilidades Drizzle/Drought/Sand
    Stream/Snow Warning) duran 5 turnos (8 con Heat/Damp/Smooth/Icy Rock del setter, tambi├®n si lo pone
    la habilidad; al entrar los l├¡deres se resuelven por velocidad: el clima del m├ís lento sustituye);
    repetir el mismo clima falla (cuenta como movimiento fallido) y otro clima lo sustituye. Residual
    orden 1: se descuenta la duraci├│n y al llegar a 0 termina sin tick (`Weather` text `none`); si sigue,
    `onWeather` de Dry Skin (lluvia cura 1/8, sol da├▒a 1/8), Rain Dish e Ice Body (1/16 en lluvia /
    granizo o nieve) y Solar Power (sol da├▒a 1/8) y da├▒o de arena/granizo 1/16 trunc a no inmunes
    (arena: Roca/Tierra/Acero + Sand Veil/Sand Rush/Sand Force; granizo: Hielo + Ice Body/Snow Cloak;
    Magic Guard lo bloquea). Da├▒o: el modificador de clima va tras `+2` y antes de cr├¡tico/tirada/STAB/
    tipos (sol Fuego ├ù1,5 y Agua ├ù0,5 con Hydro Steam ├ù1,5; lluvia Agua ├ù1,5 y Fuego ├ù0,5); arena SpD
    ├ù1,5 a Roca y nieve Def ├ù1,5 a Hielo (modify inmediato de prioridad 10, como Showdown) y despu├®s el
    objeto (Eviolite/Chaleco, `chainModify`) sobre el valor ya redondeado; Solar Power SpA ├ù1,5 en sol;
    Sand Force ├ù1,3 a Roca/Tierra/Acero en arena; Swift Swim/Chlorophyll/Sand Rush/Slush Rush Vel ├ù2
    encadenadas con Choice Scarf y luego par├ílisis (tambi├®n en Gyro/Electro Ball); el sol impide
    congelar; Sand Veil/Snow Cloak modifican la precisi├│n num├®rica ├ù3277/4096 antes de las etapas en el
    primer golpe; en los golpes siguientes de `multiaccuracy` la tabla por etapas no trunca y el
    modificador de habilidad solo se aplica si el resultado es entero (67,5 no se toca; 54 ÔåÆ 43).
    Thunder/Hurricane: lluvia = precisi├│n `true` (sin tirada, ignora evasi├│n), sol = 50; Blizzard:
    nieve/granizo = `true` (si no, 70). Trampas: Stealth Rock (da├▒o `maxPS ├ù 2^typeMod / 8` con typeMod
    de Roca ┬▒6, trunc, m├¡n 1; a todos salvo Botas Ligeras), Spikes (hasta 3: 3/24, 4/24 y 6/24 de PS
    m├íx.), Toxic Spikes (hasta 2: 1 capa `psn`, 2 `tox`; un Veneno no volador las absorbe, Acero y Botas
    Ligeras las ignoran) y Sticky Web (Vel ÔêÆ1); Spikes/TSpikes/Web solo a no voladores (sin tipo Volador
    ni Levitate). Se aplican al entrar en su orden de creaci├│n y antes de la habilidad de entrada; al
    m├íximo fallan (movimiento fallido); Magic Guard bloquea el da├▒o de SR/Spikes (no el estado de
    TSpikes ni la Vel. de Web) y las Botas Ligeras ignoran todo. Defog: evasi├│n ÔêÆ1 al rival y limpia
    las 4 trampas del lado rival y luego del propio (Spikes, TSpikes, Stealth Rock, Sticky Web); falla
    si no baja evasi├│n ni limpia nada. Rapid Spin (50 BP Normal, contacto): +1 Vel propio y tras
    golpear con da├▒o limpia las 4 trampas del lado del usuario (tambi├®n si debilita; inmune Fantasma;
    si el atacante cae por Casco Dentado no limpia). Da├▒o/curaci├│n de clima con m├¡nimo 1 aunque
    `maxPS/16` o `/8` den 0 (nivel 1). Las bayas (Baya Zidra) se comprueban en el `Update` de Showdown,
    no entre da├▒os: al final del lote de trampas + habilidad de entrada, tras el evento de clima
    completo y al terminar el residual (si el Pok├®mon cae durante el lote, no come baya). En reemplazos
    simult├íneos el orden de trampas/habilidades es por la velocidad de los que entran antes de las
    trampas (Sticky Web no cambia el orden) y por cada uno van sus trampas antes que su habilidad. (Las
    pantallas y Chilly Reception quedan cubiertas en M1j; Tailwind, Safeguard, MistÔÇª siguen siendo no-op
    con ├®xito.)
  - **terreno, pantallas y Chilly Reception (M1j):** `CurrentTerrain()` / `TerrainTurnsLeft()` (`electric`,
    `grassy`, `psychic`, `misty`) y `SideLayers(side, "reflect"|"lightscreen"|"auroraveil")` (1/0; tambi├®n
    `SideConditionTurnsLeft`). `CalcDamage` recibe `FieldMods{terrain, reflect, lightScreen, auroraVeil}`
    (por defecto vac├¡o): los modificadores de potencia de terreno van en `BasePower` en el orden de Showdown
    (Technician ÔåÆ Tough Claws/Sand Force ÔåÆ Dry Skin ÔåÆ terreno ÔåÆ `onBasePower` del movimiento) y las pantallas
    al final de `ModifyDamage` (despu├®s de habilidad/objeto; el cr├¡tico las ignora; Aurora Veil no apila con
    Reflect/Light Screen). Terreno: movimientos Electric/Grassy/Psychic/Misty Terrain y habilidades Electric/
    Grassy/Psychic/Misty Surge al entrar (tambi├®n en `Start`, cambios y reemplazos, en orden de velocidad;
    el lento sustituye): duran 5 turnos (8 con Terrain Extender del setter, tambi├®n con habilidad), repetir
    el mismo falla (sin RNG, cuenta como fallido) y otro lo sustituye reiniciando duraci├│n; una habilidad
    Surge con el mismo terreno activo no lo reinicia. Se descuenta en el residual orden 27,7 (termina sin
    tick). Efectos (requieren `IsGrounded`: sin tipo Volador ni Levitate): El├®ctrico impide dormir a grounded
    (sin tirada de duraci├│n) y sube ├ù1,3 los movimientos El├®ctricos de atacante grounded; Herboso cura
    `floor(maxPS/16)` m├¡nimo 1 en residual 5,2 (antes de Mudar/Hidrataci├│n 5,3 y Restos 5,4, tambi├®n el ├║ltimo
    turno), sube ├ù1,3 los movimientos Planta de atacante grounded y baja a la mitad Earthquake/Bulldoze/
    Magnitude si el defensor est├í grounded; Ps├¡quico hace inmunes a los grounded frente a movimientos de
    prioridad > 0 de rivales (antes de habilidades de inmunidad/tipo/precisi├│n, sin tiradas; no aplica a
    `self`/aliados; cuenta como fallo para Stomping Tantrum) y sube ├ù1,3 los Ps├¡quicos de atacante grounded;
    Niebla impide estados primarios y confusi├│n a grounded (sin tiradas de duraci├│n) y baja Drag├│n ├ù0,5
    contra objetivos grounded. Movimientos: Rising Voltage ├ù2 BP si el objetivo est├í grounded y hay terreno
    el├®ctrico; Expanding Force ├ù1,5 con usuario grounded en ps├¡quico; Misty Explosion ├ù1,5 en niebla (el
    `selfdestruct: always` que debilita al usuario se modela en M1l-d); Grassy Glide +1 de prioridad en herboso con
    usuario grounded; Terrain Pulse ├ù2 BP y cambia de tipo (El├®ctrico/Planta/Ps├¡quico/Hada) si el usuario
    est├í grounded; Steel Roller falla sin terreno (antes de precisi├│n, sin tiradas; Stomping Tantrum siguiente
    dobla), con terreno 130 BP y limpia el terreno tras golpear (tambi├®n si debilita; no si es inmune);
    Psyblade ├ù1,5 en terreno el├®ctrico (sin exigir grounded); Raging Bull cambia de tipo en Tauros de Paldea
    (Lucha/Fuego/Agua); Magnitude se calcula con su `Random(100)` antes de precisi├│n (10/30/50/70/90/110/150
    BP) y sufre el ├ù0,5 de Grassy. Objetos: Terrain Extender (8 turnos) y Electric/Grassy Seed (Def +1),
    Psychic/Misty Seed (SpD +1), que se activan al entrar si el terreno coincide (prioridad ÔêÆ1, tras trampas
    y habilidad de entrada) y al cambiar el terreno con el Pok├®mon activo (TerrainChange, activos por
    velocidad); como en Showdown 0.11.11 NO exigen grounded (un volador consume semilla) y se consumen
    aunque la etapa ya est├® a +6. Pantallas por lado: Reflect (f├¡sico ├ù0,5), Light Screen (especial ├ù0,5) y
    Aurora Veil (ambos; falla sin nieve ni granizo activos), duran 5 turnos (8 con Light Clay del usuario),
    repetir la misma falla, se descuentan en el residual orden 26 (Reflect 1, Light Screen 2, Aurora Veil 10;
    el turno en que se ponen cuenta) y el cr├¡tico las ignora. Defog quita pantallas solo del lado rival (no
    las propias; no da ├®xito por s├¡ solo), trampas de ambos lados (s├¡ da ├®xito) y limpia el terreno (aunque
    el movimiento falle; no da ├®xito por s├¡ solo). Brick Break, Psychic Fangs y Raging Bull (`breaksScreens`)
    rompen Reflect/Light Screen/Aurora Veil del lado objetivo tras acierto e inmunidades, antes del da├▒o (si
    fallan precisi├│n o el objetivo es inmune, no rompen). Chilly Reception pone nieve (5/8 con Icy Rock) y
    autoconmuta: con banca el movimiento tiene ├®xito aunque la nieve ya estuviera activa, el turno se pausa
    (`NeedsPivotSwitch(side)`, solo ese bando elige con `ChooseSwitch`; `BothChosen` solo valida ese cambio),
    y el siguiente `Step()` introduce al nuevo activo (trampas, habilidad, semilla, Update), resuelve los
    movimientos rivales pendientes y cierra el turno (residual incluido, sin gastar tiradas de m├ís ni contar
    otro turno); sin banca no pide cambio y falla si la nieve ya estaba activa (Stomping Tantrum siguiente
    dobla).
- **Progresi├│n y learnsets (M1n):** `CcProgress.h/.cpp` (m├│dulo puro, sin estado de partida): tablas de EXP Gen V+/Gen 9
  (`ExpForLevel`, `LevelForExp`, `ExpToNextLevel`), `ExpGain` con la f├│rmula oficial Gen VIIÔÇôIX
  (`round_half_down(floor(b┬ÀL/5) ┬À ((2L+10)/(L+Lp+10))^2.5 + 1)`, sin ├ù1,5 de entrenador ni reparto entre
  participantes) y `ExpGainFlat` hist├│rica; `LearnsetTable::Load(dataDir)` con `CanLearn`, `LearnLevel`,
  `MovesLearnedAtLevel` y `MovesLearnedBetween`. Datos: `growthRate` y `baseExp` (Gen 9) en las 1.416 especies,
  `learnsets.json` (set completo por herencia, 1.416 especies) y `learnLevels.json` (niveles de subida, 0 = evoluci├│n).
- **habilidades L1 (M1g2, 47 habilidades de la matriz):** lote L1 completo de
    `docs/superpowers/specs/2026-12-22-m1-matrix-habilidades.md` (27 de da├▒o/stats, 10 de
    inmunidades/estados, 6 de precisi├│n/cr├¡tico y 4 de entrada/velocidad). `MoveData` carga los flags
    `bullet`, `sound`, `punch`, `bite`, `pulse`, `slicing` y `powder` (validados en `check_data.mjs`).
    `CalcDamage` ordena los modificadores como Showdown: Hustle hace `modify(Atk, 1,5)` directo y el resto
    de `ModifyAtk/SpA` se encadena por prioridad/velocidad (habilidad del atacante, `onSourceModifyAtk/SpA`
    del defensor ÔÇöThick Fat/Heatproof/Purifying Salt prioridad 6 en f├¡sico y 5 en especial, Water Bubble
    Fuego prioridad 5ÔÇö y objeto Choice prioridad 1); clima ├ù1,5 y despu├®s Fur Coat/Marvel Scale (prioridad
    6) ÔåÆ Eviolite (2) ÔåÆ Chaleco Asalto (1); `BasePower` Technician 30 ÔåÆ Iron Fist 23 ÔåÆ Steely Spirit 22 ÔåÆ
    Tough Claws/Sand Force 21 ÔåÆ Sharpness/Strong Jaw/Mega Launcher/Flare Boost/Toxic Boost 19 ÔåÆ Dry Skin 17
    ÔåÆ terreno 6 ÔåÆ `onBasePower` del movimiento 0; `ModifyDamage` con Prism Armor, Ice Scales, Tinted Lens ├ù2
    a poco eficaz, Neuroforce ├ù5120/4096 a supereficaz y Sniper ├ù1,5 en cr├¡tico. Da├▒o/stats:
    `blaze`/`torrent`/`overgrow`/`swarm` ├ù1,5 con PS Ôëñ maxPS/3 y movimiento del tipo; `defeatist` Atk/SpA
    ├ù0,5 con PS Ôëñ maxPS/2; `dragonsmaw` (Drag├│n), `rockypayload` (Roca), `steelworker` (Acero),
    `steelyspirit` (Acero en potencia ├ù1,5), `transistor` (El├®ctrico ├ù5325/4096), `waterbubble` (Agua ├ù2 en
    Atk/SpA, Fuego recibido ├ù0,5 e inmune a quemadura), `heatproof` (Fuego recibido ├ù0,5 y quemadura residual
    /2), `purifyingsalt` (Fantasma recibido ├ù0,5 e inmune a estados primarios), `hustle` (Atk ├ù1,5 directo y
    precisi├│n de movimientos f├¡sicos ├ù3277/4096), `furcoat` (Def ├ù2), `marvelscale` (Def ├ù1,5 con estado),
    `flareboost` (especial ├ù1,5 quemado), `toxicboost` (f├¡sico ├ù1,5 con psn/tox),
    `ironfist`/`sharpness`/`strongjaw`/`megalauncher` (├ù1,5 a pu├▒etazo/corte/mordisco/pulso), `sniper`,
    `tintedlens`, `neuroforce`, `prismarmor`, `icescales` y `skilllink` (multi-golpe al m├íximo sin
    `Random(20)` y sin `multiaccuracy`). `ModifyAccuracy`: Sand Veil/Snow Cloak (prioridad 0) ÔåÆ Hustle
    f├¡sico/Compound Eyes (5325)/Victory Star (4506) del atacante (prioridad ÔêÆ1), encadenados;
    `compoundeyes` 60ÔåÆ78 y `victorystar` 60ÔåÆ66. Cr├¡tico: `superluck` critRatio +1 (`Random(8)`),
    `merciless` critRatio 5 (tope 4, `Random(1)`) contra psn/tox, `battlearmor`/`shellarmor` consumen la
    tirada y anulan el cr├¡tico (sin evento `Crit`). Inmunidades `onTryHit` antes de tipo/precisi├│n:
    `bulletproof` (bullet), `soundproof` (sound), `wellbakedbody` (Fuego + Def +2); inmunidad natural a polvo
    (`powder`) de tipo Planta antes de la tirada de precisi├│n. Estados (`ApplyStatus`): `sweetveil` bloquea
    slp, `pastelveil` psn/tox (y cura al entrar/cambiar en `RunUpdateCures`), `purifyingsalt` todos los
    primarios (no confusi├│n), `thermalexchange`/`waterbubble` brn (curan en Update); `thermalexchange` da
    Atk +1 al recibir da├▒o de Fuego; `earlybird` resta 2 al contador de sue├▒o; `innerfocus` bloquea flinch
    tras consumir la tirada del secundario; `regenerator` cura `floor(maxPS/3)` al salir. Entrada/velocidad:
    `intrepidsword` (+1 Atk), `dauntlessshield` (+1 Def) y `supersweetsyrup` (Evasi├│n ÔêÆ1 al rival) una vez
    por batalla por Pok├®mon (`swordBoostUsed`/`shieldBoostUsed`/`syrupUsed` persistentes a cambios);
    `speedboost` +1 Vel en residual 28/2 (respeta `activeTurns`: no sube en el turno en que entra por
    cambio voluntario).
- **Paridad:** los n├║meros de da├▒o/turno de los tests salen de `probe.cjs` ejecutando Showdown
  `0.11.11` real con cola de tiradas guionizada (p. ej. Pikachu L50 TruenoÔåÆBlastoise L50: 60 con roll
  15, 72 con roll 0, 90 cr├¡tico; SurfÔåÆPikachu 76/91; Tackle de Snorlax quemado 15 vs 31; Mew Aerial
  AceÔåÆAron 5; t├│xico a Blastoise 145ÔåÆ127ÔåÆ100; cambio a Pikachu recibiendo Tackle 83/110; KO y
  reemplazo con Blastoise/Snorlax L5; Stone Edge 1/8 cr├¡tico 154 vs 181; Bullet Seed 2├ù14ÔåÆ207 y
  conteos 3/4/5ÔåÆ193/179/165; Double Kick 2├ù34ÔåÆ167; Double Iron Bash 2├ù33ÔåÆ169 + flinch; Twineedle
  2├ù11 + psn + residualÔåÆ113; Fire Fang 35 + brnÔåÆ186 + flinch; Triple Arrows 96ÔåÆ139 + Def ÔêÆ1;
  Scale Shot 5 golpesÔåÆ165 + Def ÔêÆ1/Vel +1; Low Kick/Grass Knot 107/193; Heavy Slam/Heat CrashÔåÆ125 y
  Heavy Slam peque├▒o 213; Stored Power con Danza Espada 202 y con Coil (precisi├│n cuenta) 193; Power
  Trip 171; Eruption 150/175ÔåÆ128 BPÔåÆ190; Dragon Energy 150/175ÔåÆ128 BPÔåÆ190; Water SpoutÔåÆ183; Hard
  Press 185/235ÔåÆ78 BPÔåÆ143; Sand AttackÔåÆTackle con 75 de precisi├│n (raw 74 acierta / 75 falla); Double
  Team (+1 evasi├│n)ÔåÆTackle 75; Sacred Sword ignora evasi├│n (raw 99 acierta) e ignora la Def +1 de
  Coil (Mew 157); Toxic de Ekans (Veneno)
  sin tirada vs Mew con tirada; Triple Kick 3 golpesÔåÆ167 y fallo en el 2.┬║ÔåÆ223; Triple Axel con +1
  evasi├│n: golpe 2 con 67,5 acierta con raw 67ÔåÆ149; Population Bomb 10 golpesÔåÆ125 y fallo en el 3.┬║ÔåÆ213;
  Hex 65 BPÔåÆ130 (quemado 130 BPÔåÆ89); Infernal Parade 60ÔåÆ132 (quemado 120ÔåÆ92); Smelling Salts 140ÔåÆ60 y
  cura par├ílisis; Wake-Up Slap 140ÔåÆ87 y despierta; Facade 70ÔåÆ132 y quemado 140ÔåÆ90 (sin reducir por
  quemadura); Flail/Reversal 100 BPÔåÆ181/127; Crush Grip/Wring Out 94 BPÔåÆ134/151; Gyro Ball 61 BPÔåÆ149
  y 150 BPÔåÆ113; Electro Ball 80 BPÔåÆ207 y 40 BPÔåÆ164; Acrobatics 110 BPÔåÆ176; Punishment 100 BPÔåÆ93; Last
  Respects con 1 aliado ca├¡do 100 BPÔåÆ130; Rage Fist 50 BPÔåÆ134 y con 2 golpes recibidos 150 BPÔåÆ51;
  Payback 100 BPÔåÆMew 93 (tambi├®n en turno 1 si el objetivo ya movi├│) y 50 BP contra cambio (Blastoise
  133); Bolt Beak 170ÔåÆ145 si el objetivo no ha movido, 85ÔåÆ140 si ya movi├│ y 170ÔåÆBlastoise 26 al entrar
  cambiado; Fishious Rend 170ÔåÆ145; Avalanche 60ÔåÆ150 y 120ÔåÆ125 tras recibir Tackle; Revenge 60ÔåÆ163 y
  120ÔåÆ150; Assurance 60ÔåÆ125 y 120ÔåÆ59 tras el autogolpe de confusi├│n; Stomping Tantrum 150 BPÔåÆ155 tras
  fallo/inmunidad/flinch y 75 BPÔåÆ173 tras acierto; Temper Flare 150 BPÔåÆ155 tras fallo;
  Return/Frustration 102 BPÔåÆ180/234 con felicidad 255/0; PikaPapow 102ÔåÆ199; VeeveeVolley 1 BPÔåÆ234;
  Trump Card 40/50/60/80/200 BPÔåÆ220/202/180/152/82; Payback tras reemplazo 100 BPÔåÆBlastoise 113 y
  Bolt Beak 85 BPÔåÆ84 (el reemplazo no queda `newlySwitched`); Splash o Protect y Stomping Tantrum ÔåÆ
  195 (75 BP), Swords Dance y Stomping Tantrum ÔåÆ155; Toxic Thread fallido (Vel ÔêÆ1, veneno falla) y
  Stomping Tantrum 150 BPÔåÆBlastoise 43; Scald usado congelado (defrost) se autodescongelaÔåÆSnorlax
  207; eventos `StatusCured` al despertar/descongelar/curar con su `moveId`; habilidades: Huge
  Power/Pure Power 192, Guts quemadoÔåÆMew 138/Snorlax 207, Technician 202 (Tackle) y 180 (Return),
  Adaptability 141, Tough Claws 207, Rock Head sin retrocesoÔåÆ100/235, Magic Guard 235/138, Multiscale
  y Shadow Shield 224, Filter y Solid Rock 103, Thick Fat 218, Fluffy 224/171, Levitate sin tiradas,
  Water/Volt Absorb y Earth Eater 135ÔåÆ193 (+58), Dry Skin 235/196, Sap Sipper/Lightning Rod/Storm
  Drain/Motor Drive +1, Wonder Guard bloquea Tackle y deja pasar Aura Sphere 2├ùÔåÆ179, Immunity/Limber/
  Water Veil/Magma Armor/Insomnia/Vital Spirit/Own Tempo, Natural Cure al cambiar, Shed Skin 235
  (cura) vs 221 (falla), Intimidate inicial/en cambio y Own Tempo inmune; Thousand Arrows a Levitate
  ÔåÆ138 y a PidgeotÔåÆ111; Spikes/Rain Dance/Water Sport no disparan habilidades; Volt Absorb absorbe
  Thunder Wave; Fire Punch (Fuego+contacto) contra FluffyÔåÆ195; Technician Low KickÔåÆ169 y Flame
  Charge + Dry SkinÔåÆ184; Guts + Thick Fat encadenadoÔåÆ47 (Snorlax 188); objetos: Restos 213ÔåÆ227,
  Vidasfera 206/158 (KO: 158; fallo: sin retroceso; Magic Guard: 175/206), Cinta Elegida 138, Gafas
  Elegidas 188, Pa├▒uelo Elegido mueve primero a Snorlax (75) sobre Rhydon (60)ÔåÆRhydon 169, Chaleco
  Asalto 213/150, Mineral Evoluci├│n Pikachu 89, Banda Focus sobrevive a 1 y cae al siguiente golpe,
  Cinta Experto 72, Casco Dentado Mew 146 / Magic Guard 175, Baya Zidra 97ÔåÆ155 y Baya Ziuela cura
  Toxic y confusi├│n al instante; Acrobatics con RestosÔåÆSnorlax 205 (55 BP); Pikachu-Alola con Mineral
  Evoluci├│nÔåÆ79/110 (no hereda `nfe`); Baya Zidra tras retroceso de Double-EdgeÔåÆ168 y tras quemadura
  residualÔåÆ151; Snorlax Vel 49 con Pa├▒uelo y par├ílisis = 36 (73 ÔåÆ 36), no 37). Clima y trampas (M1i):
  Rain Dance + Water Gun 22├ù4 y luego 15; sol + Flamethrower 48├ù4 y luego 32 (KO en T7); sol+Agua 7 / lluvia+Fuego 16;
  repetir Rain Dance falla (sin RNG) y Stomping Tantrum siguiente 150 BPÔåÆ155; arena Mew 165ÔåÆ135 en 4 ticks y
  Rhydon 180 inmune; arena + Restos + quemadura 165ÔåÆ155; nieve sin da├▒o y Glalie 155ÔåÆ134; granizo Mew 165ÔåÆ135 /
  Snorlax 221ÔåÆ179; arena SpD Roca: Psychic a Rhydon 180ÔåÆ117 (sin arena 94); Hydro Steam en sol 192; Thunder y
  Hurricane: lluvia sin tirada de precisi├│n (196), sol 50 (raw 49 acierta / 50 falla); Blizzard 70 normal, sin
  tirada en nieve/granizo (196; con granizo 168), Hail 221ÔåÆ179; sol bloquea congelaci├│n (Ice Beam 203 sin frz);
  Sand Veil/Snow Cloak 100ÔåÆ80 (raw 79 acierta, 80 falla) e inmunidad a arena/granizo; l├¡deres Drizzle (98) +
  Drought (50) ÔåÆ sol (Snorlax 226, Blastoise 152); cambios con Drizzle/Drought/Sand Stream/Snow Warning activan
  clima antes del movimiento rival (Snorlax 205, 226; Mew 165; Glalie 134); Dry Skin lluvia 185ÔåÆ214ÔåÆ193 y sol
  235ÔåÆ206ÔåÆ127; Rain Dish 199/163; Ice Body 199/163 (inmune al granizo); Solar Power 206/177 y Swift a Mew 139;
  Hydration cura toxico en lluvia (235); velocidad ├ù2 (Swift Swim/Chlorophyll/Sand Rush/Slush Rush) cambia el
  orden en T2 (Rhydon 169ÔåÆ158 + evasi├│n +1); Sand Force Accelerock 221ÔåÆ155 y Tackle 155ÔåÆ113; rocas: Heat Rock
  (Agua 7├ù7 y 15), Damp Rock+Drizzle (Dragonite 151ÔåÆ46 y 36), Icy Rock+Snow Warning (Blissey 302ÔåÆ124 y T9
  falla con 99), Smooth Rock+Sand Stream (Snorlax 221ÔåÆ137 y despu├®s estable); trampas: Blastoise con las 4
  (135 SR ÔåÆ 116 Spikes ÔåÆ psn ÔåÆ 97; Vel ÔêÆ1) y Pidgeot solo SR (119), Spikes 3 capas/TSpikes 2 (116ÔåÆ107 tox),
  Veneno absorbe TSpikes (Gengar 119), Acero las ignora (Registeel 136), Volador y Levitate no las sufren,
  Snorlax con 1 capa 177 psn, SR por tipos (Charizard 77, Blastoise 135, Rhydon 169, Snorlax 206), Magic Guard
  (235 psn Vel ÔêÆ1), Botas Ligeras (235 limpio), SR repetido falla y Stomping Tantrum 155, trampas antes de la
  habilidad de clima (Snorlax 206ÔåÆ192 y Mew 165), Defog limpia ambos lados (evasi├│n ÔêÆ1; Snorlax 235 y 235),
  6 Defog a ÔêÆ6 y el 7.┬║ falla (Stomping Tantrum 155), Rapid Spin Mew 144 + Vel +1 y limpia (Mew entra 175;
  tambi├®n con KO), Rapid Spin contra Fantasma falla y Mew entra con SR (154). Revisi├│n M1i: Rhydon con
  Eviolite o Chaleco en arena recibe Snipe Shot 180ÔåÆ24 (156; clima modify y luego objeto: sin arena 228);
  Triple Axel con Sand Veil: evasi├│n +1 raw 67 hace 3 golpes (Mew 124) y 68 falla el 2.┬║ (166); evasi├│n +2:
  42 hace 3 (124) y 43 falla (166); Snow Cloak sin etapas: 71 hace 3 (124) y 72 falla (166); Volcarona 110/160
  con Baya Zidra y SR (80) + Spikes 3 (40) entra y cae sin comer baya (0/160 fnt), con solo SR queda en 70 y
  la consume; reemplazo simult├íneo con Sticky Web en p1: Rhydon (Drizzle, Vel 60ÔåÆ40) entra antes que Snorlax
  (Drought, 50): Web ÔåÆ lluvia ÔåÆ sol (gana sol); nivel 1 con arena: Mew 13ÔåÆ12ÔåÆ9 en 4 ticks y Snorlax 14ÔåÆ13ÔåÆ10;
  Rain Dish con maxPS 14 cura 1 (12ÔåÆ13)). Terreno, pantallas y Chilly Reception (M1j): Electric Terrain
  repetido falla y Stomping Tantrum dobla (235ÔåÆ155); EV T1 dura hasta T5, Grassy T3 sustituye y termina T7;
  Grassy Surge + Terrain Extender del lento gana a Electric Surge y dura 8 turnos (termina T8); Electric Surge
  con EV activo no reinicia (termina T5); Terrain Extender en el movimiento dura 8 (termina T8); Spore
  bloqueado por EV a Snorlax sin Random(2,5) y permitido a Pidgeot (duerme 2 con raw 0), Thunderbolt con
  boost 235ÔåÆ194; Misty Terrain bloquea Toxic/Confuse Ray (solo tirada de precisi├│n), Dragon Pulse 235ÔåÆ219 a
  grounded; Pidgeot (volador) recibe tox (149) y Dragon Pulse normal (106ÔåÆ88); Psychic Surge al inicio:
  Fake Out/Quick Attack bloqueados sin tiradas y Stomping Tantrum siguiente dobla (175ÔåÆ113), Pidgeot (volador)
  bloqueado contra Mew grounded y Quick Attack de Mew s├¡ golpea a Pidgeot (158ÔåÆ138), Psychic 235ÔåÆ174 y el
  terreno termina en T5; Grassy: EQ 235ÔåÆ181, cura +14 (Grassy) y +14 (Restos) = 209, Energy Ball 209ÔåÆ168
  +14+14=196, en el ├║ltimo turno (T5) 196ÔåÆ155 +14+14=183 y `fieldend`, T6 183ÔåÆ151 +14=165; nivel 1 con
  maxPS 14: Tackle 14ÔåÆ12 y cura +1ÔåÆ13; Pidgeot (volador) no recibe cura (158ÔåÆ138); semillas: Mew y Snorlax
  consumen Electric/Grassy Seed al poner el terreno (Def +1) y Pidgeot volador consume Electric Seed al
  ponerse Electric Terrain (Def +1); Raichu (Surge) y Pidgeot @Electric Seed cambian: terreno ÔåÆ SR
  158ÔåÆ119 ÔåÆ semilla Def +1; Snorlax a Def +6 consume igualmente la semilla; Rising Voltage 25 sin terreno
  (235ÔåÆ210), 63 con EV vs grounded (210ÔåÆ147) y 92 vs Pidgeot volador (158ÔåÆ66); Expanding Force 193ÔåÆ111 en
  Psychic Terrain; Terrain Pulse 217 sin terreno, 172 en EV, 155 en Grassy (tras cura), 168 en Psychic
  (235ÔåÆ168) y 133 en Misty (168ÔåÆ133); Pidgeot volador con Terrain Pulse no dobla ni cambia tipo (Mew 153) y
  con Thunderbolt no recibe ├ù1,3 (Mew 149); Misty Explosion 183 en niebla y 200 sin terreno (en Showdown el
  usuario cae por `selfdestruct: always`; modelado en M1l-d); Grassy Glide sin terreno va despu├®s de
  Blastoise (Snorlax 216, Blastoise 108), con Grassy va antes (Snorlax 225, Blastoise 66), Pidgey volador no
  gana prioridad; Steel Roller falla sin terreno sin RNG (Stomping 155), con Grassy golpea 169ÔåÆ100 y limpia
  (sin cura), Grassy en T5 cura a 114 y contra Shedinja (Wonder Guard) es inmune y conserva el terreno;
  Steel Roller debilita a Blastoise L5 y limpia (gana p1); Psyblade 158ÔåÆ133 en EV y Pidgeot volador tambi├®n
  recibe boost (133ÔåÆ114); Magnitude raw 0 ÔåÆ 10 BP (235ÔåÆ229), raw 99 ÔåÆ 150 BP a la mitad en Grassy (235ÔåÆ209)
  y Bulldoze 60 BP a la mitad con Vel ÔêÆ1 (209ÔåÆ206). Pantallas: Reflect reduce Tackle 25ÔåÆ12 y repetir falla,
  Light Screen reduce Hyper Voice 37ÔåÆ18; Mew 163/151/133/115/103/78/53/28, Reflect termina en T5 y Light
  Screen en T7; cr├¡tico ignora Reflect (163ÔåÆ124); Aurora Veil falla sin clima/hail (sin RNG), en nieve
  reduce Hyper Voice 18 y Tackle 12, repetir falla, Brick Break la rompe antes del da├▒o (120ÔåÆ105) y funciona
  en granizo (hail); Reflect + Aurora Veil coexisten sin apilar (Tackle 12, Hyper Voice 18) y Brick Break
  rompe ambas (Mew 130); con Light Clay Reflect/Light Screen/Aurora Veil (T2/T3/T4) duran 8 turnos (terminan
  T9/T10/T11); Brick Break (175ÔåÆ160) y Psychic Fangs (160ÔåÆ143) rompen ambas pantallas antes del da├▒o; Brick
  Break que falla con evasi├│n +1 (raw 99) o contra Gengar (inmune) no rompe Reflex; Raging Bull de
  Tauros-Paldea-Combat (Lucha) rompe ambas y hace 55 (154ÔåÆ99); Defog quita pantallas y trampas del rival y
  limpia el terreno (propia Reflect intacta); Defog a evasi├│n ÔêÆ6 que solo quita Reflect o solo limpia
  terreno falla (Stomping siguiente 155 y 75) pero limpia pantalla/terreno igualmente. Chilly Reception:
  Blastoise m├ís r├ípido pausa el turno y Pikachu entra y recibe Tackle (110ÔåÆ59); Rhydon (60) pega antes a
  Slowbro (152) y luego Chilly pausa, Pikachu entra (110); con SR Pikachu entra 110ÔåÆ97 y Tackle lo deja a
  46; Icy Rock da 8 turnos y Snow Warning al entrar con la misma nieve no reinicia (termina T8); con nieve
  ya activa y banca autoconmuta igual; sin banca pone nieve y no pide cambio (Stomping 201), y con nieve ya
  activa falla (Stomping siguiente 133)). 48 escenarios `m1j_*` en total (316 en la sonda).
- **M1l-e ÔÇö phazing, pivotes, prioridad y Focus Punch:** integrado con M1l-a/M1l-b/M1l-d/M1l-f/M1k/M1n-a (ver secci├│n ┬½M1l-e ÔÇö phazing,
  pivotes, prioridad y Focus Punch┬╗ m├ís abajo): autoswitch, phazing, Sucker/Upper/Thunderclap, Focus Punch, Fake
  Out/First Impression, Mat Block, Shed Tail/Baton Pass con sustituto y vol├ítiles M1l-b (noCopy respetado), trapping
  vs pivotes, interacciones con M1l-d/M1l-f y serializaci├│n M1n-a; 100 escenarios `m1le_*` y 15 tests nuevos M1l-e/M1l-d/M1n-a; con M1l-c fusionado: 211 tests, 12.305
  comprobaciones y 1101 escenarios en total.
- **Arn├®s de paridad aleatoria (M1n-c):** `game/tools/parity/random_battles.cjs` (generador determinista
  por semilla + orquestador), `game/tools/parity/runner.cpp` y `build_runner.ps1` (binario
  `bin/CellZeroParityRunner.exe`, ignorado por git). Genera batallas en Showdown 0.11.11
  (`gen9customgame`, singles) con `b.prng.random` guionizado, captura la cola exacta de tiradas
  `(base, span, raw)` por paso, ejecuta el mismo caso en `CellZeroCore` y compara llamada a llamada
  (sin overdraws ni sobrantes) y snapshot can├│nico tras `Start()` y cada `Step()` (turno, ganador,
  clima/terreno con duraci├│n, activos, trampas/pantallas por lado, PS/estado/etapas/objeto/habilidad/
  confusi├│n/`timesAttacked` por Pok├®mon). Perfiles: **P0** (1v1, da├▒o puro, `runaway`, sin objetos,
  velocidades distintas), **P1** (estados, cambios, secundarios, drenaje/retroceso, multi-golpe,
  multiaccuracy y callbacks; 1ÔÇô3), **P2** (clima, terreno, trampas, pantallas, Defog/Spin/Break, Chilly
  Reception, 53 habilidades y 23 objetos de M1gÔÇôM1j; naturalezas/EV variados; 1ÔÇô3) y **P3** (pools de
  P2 con equipos de 2ÔÇô6). Salidas en `game/tools/parity/.cache/` (ignorado): `random_report*.json`,
  `random_cases*.json`, `runner_out*.json`, `failures/<seed>.json`; c├│digo 0 si todo pasa, 1 si hay
  fallos de paridad (diff legible en consola). **Tanda 100 casos/perfil (seed 20261222):** P0 98/100,
  P1 82/100, P2 79/100, P3 75/100 (8 omisiones `speed_tie` en P3 de 108 intentos; 0 omisiones en
  P0ÔÇôP2); todos los fallos son divergencias reales del motor, clasificadas en el plan M1n-c: redondeo
  secuencial de eficacia de tipos en duales (resiste + d├®bil = neutro, p. ej. P0 seed 20261228),
  cr├¡tico que no ignora etapas (ya listado en ┬½A├║n fuera┬╗), drenaje/retroceso omitidos si el golpe
  decide el combate (regla M1c), `selfBoost` de Scale Shot/Clanging Scales aplicado al debilitar,
  residual de clima cortado al decidirse el combate, y acci├│n del rival saltada si el activo r├ípido
  cae a mitad de turno (p. ej. por Casco Dentado). PP Ups: no se compara PP, el driver evita agotar
  el PP base del motor y trunca el caso si se agotara; empates de velocidad (`PRNG.shuffle`) se omiten
  como `speed_tie`. `--roundtrip` (M1n-a): en `Start()` y antes/despu├®s de cada `Step()` hace
  `Serialize` ÔåÆ `Battle::Restore` (con un `ParityRng` nuevo cargado desde la instant├ínea) y comprueba
  `Events()` vac├¡o, `Serialize()` byte a byte igual y cola/overdraws del RNG iguales; la batalla contin├║a
  desde la restaurada (las comprobaciones se cuentan en `roundtripChecks`). Detalle,
  casos m├¡nimos y limitaciones en `docs/superpowers/plans/2026-12-22-m1n-paridad-arnes.md`.
  Habilidades L1 (M1g2): Hustle Tackle
  37 vs base 25 (Cinta Elegida 55) y Body Slam 100ÔåÆ80 (raw 79 acierta y hace 78, 80 falla); Fur Coat 11 vs
  19; Marvel Scale 15 vs 22; Ice Scales 24 vs 48; Transistor 41; Dragon's Maw/Steelworker/Steely Spirit/
  Sharpness/Strong Jaw 64; Rocky Payload 60; Water Bubble Agua 42 vs 22, Fuego recibido 17 y quemadura
  inmune; Heatproof 17 y residual de quemadura 7 (235ÔåÆ228); Purifying Salt Fantasma 15 (Blastoise 139),
  inmune a Toxic y confusi├│n permitida; Flare Boost Ember 22 vs 15; Toxic Boost Tackle 37 vs 25; Tinted Lens
  8 vs 4; Neuroforce 100 vs 80; Prism Armor 60; Sniper cr├¡tico 58 vs 39; Defeatist 19 vs 37; Blaze/Torrent/
  Overgrow 36 vs 25 y Swarm 100; Iron Fist 96; Mega Launcher 84; Skill Link Bullet Seed 5├ù14 = 70 y
  Population Bomb 10├ù11 = 110; Bulletproof/Soundproof/Well-Baked Body sin tiradas (Well-Baked Body sube
  Def +2 y Tackle hace 11) y polvo natural de Planta sin tiradas; Thermal Exchange inmune a quemadura y +1
  Atk tras Flamethrower (32); Sweet Veil bloquea Spore y Pastel Veil Toxic (luego WoW quema, 221); Regenerator
  cura 78 al salir (107ÔåÆ185); Early Bird con sue├▒o 2 despierta en T2; Inner Focus evita el flinch de Fake Out
  (consumiendo el `100`); Battle/Shell Armor 25 vs cr├¡tico 39 con `Random(24)` consumido; Super Luck
  `Random(8)` 0/1 (39/25); Merciless cr├¡tico contra tox (160); Compound Eyes 77/78 y Victory Star 65/66;
  Intrepid Sword/Dauntless Shield +1 una vez por batalla; Supersweet Syrup Evasi├│n ÔêÆ1 una vez; Speed Boost
  +1/+2 y sin subir en el turno de cambio voluntario. 77 escenarios `m1g2_*` en total (393 en la sonda;
  `m1g2_pastelveil` incluye los dos shuffles 0-2 de Showdown por tener `onSetStatus` y `onAllySetStatus` en
  el mismo portador, que el motor no consume). Revisi├│n fresca L1 (corregido): Adrenaline Orb se consume tambi├®n
  cuando Inner Focus/Own Tempo/Oblivious/Scrappy borran `boost.atk` de Intimidate (Showdown lo deja `undefined`,
  no `0`; a Atk ÔêÆ6 no se activa); Solar Power usa el clima efectivo del portador (Utility Umbrella anula sol y
  lluvia); Freeze-Dry (Agua d├®bil ├ù2) y Flying Press (Lucha + Volador por tipo) aplican su `onEffectiveness` al
  da├▒o, Wonder Guard, bayas de resistencia/Enigma/Weakness Policy y Tinted Lens/Neuroforce/Filter. 7 escenarios
  `l1rev_*` nuevos (670 en la sonda).
  - **objetos M1h2 (68): cintas/placas/inciensos/orbes/m├íscaras, gemas y bayas de resistencia (M1h2):** tablas por id
    en `CcBattle.cpp`. Cintas de tipo (18), placas (17; 1.2x para cualquier portador, sin cambio de forma de Arceus),
    inciensos (5), orbes/cristales/Soul Dew (Dialga/Palkia/Giratina por `num`; Latias/Latios; 1.2x a sus tipos) y
    m├íscaras de Ogerpon (solo la forma concreta: `ogerponwellspring`/`ogerponhearthflame`/`ogerponcornerstone`,
    cualquier tipo; Teal con m├íscara no) aplican `chainModify(4915/4096)` (prioridad 15) en `BasePower`, despu├®s de
    habilidades/Muscle Band y antes de terreno/gema. Gemas (18): `TryPrimaryHit` tras precisi├│n/inmunidades consume la
    gema del tipo si el movimiento da├▒a, no es autoobjetivo y acierta (no con inmunidad, fallo de precisi├│n ni estado);
    activa el vol├ítil `gem` (5325/4096, prioridad 14, dura hasta fin de turno ÔåÆ potencia todos los golpes de un
    multigolpe; se limpia al final del turno). Bayas de resistencia (18): `onSourceModifyDamage` dentro de
    `CalcDamageImpl` (ModifyDamage) si el tipo coincide y el multiplicador neto es >1 (Chilan Normal no lo exige);
    consumen la baya en el primer golpe que cumple (multigolpe solo reduce ese golpe), no con da├▒o fijo, estado,
    inmunidad ni fallo; encadenan con habilidad defensiva/objeto del atacante/pantallas por velocidad y subOrden
    (Condition 2 < Ability 7 < Item 8) en `finalMod`. Goldens: Charcoal Flamethrower 61 vs 51 (174/184); Scizor
    Technician Metal Coat/Muscle Band 163/168 vs Swarm 186; Pixie Plate 201 vs 207; Occa vs Scizor 4x 11/145 y
    neutral intacta (184); Chilan Tackle 224 vs 213 (Aggron 144 vs 143); Yache Icicle Spear 22+44=66 (100/166) vs
    44+44 (78/166), Hielo neutro neto (Quagsire) no consume; Seismic Toss no activa Chilan; Normal Gem Double Hit 25+25
    vs 19+19; Normal Gem Tackle 207/28; Normal Gem contra Gengar inmune no se consume. Sondas `m1h2_*` (58).
  - **objetos M1h3 (27): `RunUpdate`, bayas de stats/curaci├│n/estado/Leppa y hierbas/soporte:** `TrySitrus` se
    generaliza a `RunUpdate()` (`eachEvent("Update")` de Showdown: ambos activos por velocidad) y se llama tras
    cambios de entrada/reemplazo/pivote, tras cada golpe, tras retroceso/autolesi├│n/Vidafera, tras clima en residual,
    al final del residual y **tras cada acci├│n de la cola** (`Step`), adem├ís de `AfterMoveSecondary` (Kee/Maranga una
    vez por movimiento, tambi├®n con da├▒o fijo) y `AfterMoveSecondarySelf` (Vidafera/Shell Bell/Throat Spray).
    Bayas de stats (Liechi/Ganlon/Salac/Petaya/Apicot +1 con PS Ôëñ maxPS/4; Lansat ÔåÆ vol├ítil `focusenergy` +2
    critRatio; Starf elige `Random(5)` entre [atk,def,spa,spd,spe] < +6 y da +2, si todo +6 no tira y se consume;
    Kee/Maranga en `AfterMoveSecondary` seg├║n categor├¡a f├¡sica/especial, tambi├®n da├▒o fijo), curativas (Oran 10 PS a
    Ôëñ mitad; Aguav/Wiki/Mago/Figy/Iapapa curan floor(maxPS/3) con m├¡n 1 a Ôëñ cuarto y confunden si la naturaleza baja
    `spd`/`spa`/`spe`/`atk`/`def` respectivamente, Random(2,6) tras curar; Own Tempo/Misty Terrain bloquean sin RNG,
    si ya est├í confundido no tira), estado (Cheri/Chesto/Pecha/Rawst/Aspear/Persim en `Update`, curan antes de la
    acci├│n del portador si el rival lo estado-ific├│ en su acci├│n; el RNG de la inflicci├│n ya se consumi├│ antes) y
    Leppa (come en `Update` si alguna ranura tiene 0 PP y restaura 10 PP con tope en el PP base del motor; los
    iniciales/ranuras vac├¡as no cuentan). White Herb (entrada/`onAnySwitchIn` -2, tras cualquier movimiento
    `onAnyAfterMove`, residual orden 29; pone a 0 solo etapas negativas y se consume) y Mirror Herb (acumula subidas
    positivas del rival ya topadas en `ApplyBoosts`/AfterBoost, las aplica en `onAnySwitchIn` -3 / `onAnyAfterMove` /
    residual 29, se consume aunque est├® a +6 aplicando +0; no copia bajadas, subidas propias ni otro Mirror Herb; se
    limpia al cambiar). Covert Cloak: en `runSecondaries` filtra secundarios sin bloque `self` **sin tirar
    Random(100)** (los `self` se conservan y tiran). Safety Goggles: bloquea movimientos `flags.powder` en TryHit
    antes de inmunidad de tipo/precisi├│n sin RNG y da inmunidad al tick de arena/granizo. Clear Amulet: en
    `ApplyBoosts` bloquea bajadas de otro (`sourceSide != targetSide`, incluidas Intimidate, Sticky Web y
    secundarios; el secundario tira igual pero no baja; Growl bloqueado falla como movimiento) y no las propias.
    Goldens: Oran 117ÔåÆ127 / 118 no; Sitrus 117ÔåÆ175; Aguav 4 Toss ÔåÆ 113; Figy Modest 35ÔåÆ113ÔåÆautogolpe 26ÔåÆ87 con
    Random(2,6)+33%+Random(16); Figy Own Tempo 113 sin RNG; Spore/Cheri/Rawst/Wisp/Pecha/Persim/Aspear curan en el
    mismo turno; Liechi 58 s├¡ / 59 no; Starf raw 0 Atk+2 / raw 1 Def+2; Lansat cr├¡tico con Random(2) (Mew 136);
    Kee Tackle Def+1 y Water Gun no; Bullet Seed Kee un solo +1; Close Combat con White Herb 107 y Def/SpD 0; Overheat
    T1 restaura y T2 queda ÔêÆ2; Growl+White Herb Tackle 30 (Mew 150); Web/Intimidate con White Herb; Mirror Herb copia
    Swords Dance (+2), Dragon Dance (+1/+1), cap +0, delta topado; Covert Cloak Rock Slide sin tirada de flinch
    (195/235 y Tackle 25) vs sin capa flinchea; Flame Charge conserva el secundario `self` (Spe+1); Goggles Spore sin
    RNG y arena inmune; Clear Amulet Growl/Web/Shadow Ball (SpD 0 con tirada consumida)/Intimidate y Close Combat
    propio. Sondas `m1h3_*` (48).
  - **objetos M1h4 (67): precisi├│n/cr├¡tico, flinch/RNG/turno, reacci├│n, soporte, gemas y opcionales:** Muscle Band /
    Wise Glasses (4505, prioridad 16); Scope Lens/Razor Claw (+1 critRatio), Lucky Punch/Stick/Leek (+2 por especie,
    M1h5) y Focus Energy/Lansat (+2) con clamp 0..4 y tabla [0,24,8,2,1] (Random(1) con ratio 4). ModifyAccuracy en un
    solo `modify`: Sand Veil/Snow Cloak (3277, prioridad -1) + Bright Powder/Lax Incense (3686) + Wide Lens (4505) /
    Zoom Lens (4915 si el objetivo ya no tiene movimiento pendiente), los objetos ordenados por velocidad; validado
    Hydro Pump 80ÔåÆ88/72/79/96 y Zoom primero 80; multiaccuracy aplica la cadena solo si el float es entero. Micle Berry:
    `onResidual` sin order (├║ltimo; duraci├│n 2 del vol├ítil), a Ôëñ maxPS/4; en `Accuracy` tras etapas multiplica 4915/4096
    (Thunder 70ÔåÆ84: raw 83 acierta / 84 falla), se consume aunque falle o con precisi├│n `true` (no en movimientos de
    estado autoobjetivo ni OHKO). Blunder Policy: solo fallo de tirada de precisi├│n (!OHKO): consume y +2 Vel. King's
    Rock/Razor Fang: a├▒aden `{chance:10, flinch}` al final de los secundarios en movimientos da├▒inos si no hay ya
    flinch; se tira por golpe (multigolpe y da├▒o fijo incluidos), Growl no; Covert Cloak lo filtra. Loaded Dice:
    muestreo 2ÔÇô5 sigue tirando Random(20) y solo si da 2/3 tira Random(2) ÔåÆ 5ÔêÆRandom(2); Population Bomb 10ÔêÆRandom(7);
    elimina multiaccuracy (Population Bomb/Triple Axel una tirada de precisi├│n). Focus Band: `Random(10)` en **cada**
    paquete de da├▒o (golpes, da├▒o fijo, autogolpe de confusi├│n, quemadura/veneno/clima/trampas/Casco/Jaboca/Rowap...);
    raw 0 + da├▒o ÔëÑ PS + efecto movimiento ÔåÆ sobrevive con 1 PS (a 1 PS el da├▒o queda en 0); no se consume; en da├▒o
    indirecto/objeto tira pero no salva. Quick Claw (Random(5)==0 ÔåÆ +0.1) y Custap Berry (hp Ôëñ maxPS/4, se come al
    construir la cola del turno y +0.1) se eval├║an para cualquier movimiento (tambi├®n prioridad +1); Lagging Tail/Full
    Incense ÔêÆ0.1; comparaci├│n prioridad├ù10+frac antes de velocidad. Objeto Metronome: contador de usos consecutivos
    con ├®xito (mismo move id y `moveLastTurnResult`), tabla 4096/4915/5734/6553/7372/8192, se reinicia al cambiar/fallar
    y se pierde al salir. Big Root: drenaje ├ù5324/4096 (Giga Drain 14ÔåÆ18); Shell Bell: `AfterMoveSecondarySelf`
    floor(damage total/8) m├¡n 1 (+2 Tackle, +3 Bullet Seed); Throat Spray: `flags.sound` con ├®xito (da├▒o o estado;
    Howl, Hyper Voice, no inmune/fallo/contacto) consume y SpA+1; Weakness Policy: `DamagingHit` supereficaz neto no
    da├▒o fijo y vivo ÔåÆ useItem Atk+2/SpA+2; Absorb Bulb/Cell Battery/Luminous Moss/Snowball por tipo del golpe ÔåÆ
    SpA+1/Atk+1/SpD+1/Atk+1; Adrenaline Orb: `AfterBoost` con Intimidate y Vel < +6 ÔåÆ Vel+1; Enigma: `Hit` tras da├▒o
    supereficaz cura floor(maxPS/4) y consume (no da├▒o fijo; si cae no come); Jaboca (f├¡sico)/Rowap (especial):
    `DamagingHit` da├▒an al atacante floor(maxPS/8) salvo Magic Guard (y no se consumen con Magic Guard; s├¡ pueden
    consumirse si el portador cae con el golpe); Air Balloon: no grounded ÔåÆ inmune a Tierra (salvo ignoreImmunity),
    Spikes/TSpikes/Web, no a SR; se pincha con cualquier golpe da├▒ino (tambi├®n da├▒o fijo); Utility Umbrella: clima
    efectivo por Pok├®mon (sol/lluvia ignorados para el portador): da├▒o Fuego/Agua seg├║n defensor, Hydro Steam seg├║n
    atacante, Thunder/Hurricane seg├║n objetivo (lluvia sin tirada/sol 50 salvo paraguas 70), inmunidad a congelaci├│n en
    sol, Swift Swim/Chlorophyll/Dry Skin/Rain Dish/Solar Power (SpA y da├▒o residual), EffectiveSpeed; Protective Pads:
    bloquea efectos de contacto (Casco, Sticky Barb...) sin borrar `flags.contact` (Tough Claws/Fluffy siguen);
    Punching Glove: `flags.punch` ├ù4506 en BasePower prioridad 23 (tras Technician, antes de Tough Claws) y borra
    `flags.contact` del movimiento (pierde Tough Claws/Fluffy, no activa Casco); Black Sludge (hueco 5,4: Veneno cura
    maxPS/16, resto pierde maxPS/8 bloqueado por Magic Guard); Flame Orb/Toxic Orb (residual 28/3 tras da├▒o de estado,
    no da├▒an el mismo turno; respetan inmunidades; Magic Guard no impide el estado); Sticky Barb (residual 28/3 ÔêÆmaxPS/8;
    `onHit` por contacto real a atacante sin objeto); Iron Ball/Macho Brace/Power items ├ù0.5 Vel, Iron Ball grounded y
    anula inmunidad Tierra de Volador/Levitate; Float Stone peso ├ù0.5 (Low Kick 120ÔåÆ100 a Regirock); Ring Target anula
    inmunidades de tipo del portador (no Levitate ni Air Balloon); gemas 18 (ya en M1h2). Goldens: Hydro Pump
    87/88, 71/72, 78/79, 95/96, 80; Scope Lens 202/213; Muscle Band 211; Wise Glasses 183; Blunder Policy fallo +
    Vel+2; King's Rock Fire Punch 181+brn+flinch / 195 flinch, Iron Head 192, Bullet Seed 207, Seismic Toss 185,
    Stone Axe 200, Growl atkÔêÆ1; Loaded Dice Bullet Seed 5├ù14=70 (165), raw 13/14 4 golpes (179), Pop Bomb 7├ù11=158 y
    4├ù11=191, Triple Axel 6+22+33 (169); Focus Band 1 PS y 2┬¬ activaci├│n a 1 PS, quemadura tira Random(10) (221/207/193);
    Quick Claw/Custap/Lagging/Full Incense orden; Metronome 213ÔåÆ187ÔåÆ156ÔåÆ121; Micle 83 acierta (145) / 84 falla;
    Big Root 168 vs 164; Shell Bell 152/153; Throat Spray Hyper Voice 203+SpA1 y Howl Atk1/SpA1; Weakness Policy 94/
    110/KO no consume/Seismic no; bulbos 220/203; Enigma 138 vs 161; Jaboca/Rowap 154; Adrenaline AtkÔêÆ1/Vel+1;
    Air Balloon EQ inmune, Thousand Arrows 187 y pincha, Tackle+EQ 213ÔåÆ159, hazards solo SR 206; Utility Umbrella sol
    Fuego 184 vs 159, Agua 216 vs 226, lluvia Thunder 196 con tirada 70 vs sin tirada, sol Thunder 69 acierta vs 49,
    congelaci├│n en sol se descongela [5,0] vs inmune, Solar Power 235 vs 206/177, Dry Skin 213 vs 235, Swift Swim
    orden; Punching Glove Perrserker 187 vs 179, sin hab 187 vs 191, casco sin da├▒o; Protective Pads casco 175 vs 146;
    Black Sludge Muk 141/102 y Snorlax 156; Flame Orb/Toxic Orb 235ÔåÆ221ÔåÆ207/193 y Charizard inmune; Sticky Barb 206 y
    transferencia (Mew 154, Snorlax 213); Iron Ball/Macho/Power orden y Ground a Pidgeot/Gengar (110/21); Float Stone
    Low Kick 111 vs 105; Ring Target Gengar 112, Pidgeot 110, Sandshrew 43 par. Sondas `m1h4_*` (108).
  - **objetos M1h5 (9): objetos de especie:** Light Ball (Pikachu y formas, no Pichu/Raichu: Atk y SpA ├ù2), Thick Club
    (Cubone/Marowak/Marowak-Alola: Atk ├ù2), Deep Sea Tooth (SpA ├ù2 de Clamperl), Deep Sea Scale (SpD ├ù2 de Clamperl),
    Metal Powder (Def ├ù2 de Ditto), Quick Powder (Vel ├ù2 de Ditto en `EffectiveSpeed`), Lucky Punch (+2 critRatio solo
    Chansey), Stick (+2 Farfetch'd/Farfetch'd-Galar) y Leek (+2 Farfetch'd/Farfetch'd-Galar/Sirfetch'd). Goldens:
    Pikachu Light Ball Thunderbolt 116 vs 60 (38/94), Pikachu-Alola 38, Raichu 64, Tackle 207 vs 221; Thick Club
    Marowak EQ 133 (102/235) vs 67 (168), Marowak-Alola 89 (146/235); Clamperl Deep Sea Tooth Water Gun 202 vs 219,
    Deep Sea Scale Ps├¡quico 68 vs 28; Metal Powder Tackle 109 vs 95; Quick Powder Ditto mueve antes que Pikachu;
    Lucky Punch Chansey tira Random(2) vs Blissey Random(24); Leek/Stick con Random(2). Sondas `m1h5_*` (21).
    **Total objetos implementados M1h2ÔÇôM1h5: 171** (los 171 implementables de la matriz; 581 en `items.json`).
    `items.json` exporta adem├ís `isBerry` (77), `isGem` (18), `boosts` (13) e `itemUser`; `MoveData` lee `flags.powder`
    (8 movimientos), `flags.sound` (33) y `flags.punch` (24); `SecondaryData.hasSelf` para Covert Cloak. 235 escenarios
    nuevos `m1h2_*`ÔÇô`m1h5_*` (634 en la sonda); los 634 se ejecutan sin errores y todos los `m1h*` con `queueLeft` vac├¡o.
    Revisi├│n fresca de objetos (corregido): `probe.cjs` recupera `turn.hp` (los 9 escenarios `m1h*` que lo usan vuelven
    a reproducir sus dorados); Hydration usa el clima efectivo (Utility Umbrella en lluvia no cura); Micle Berry no se
    consume con movimientos de lado/campo (`all`/`foeSide`/`allySide`/`allyTeam`, sin etapa de precisi├│n como Showdown);
    las m├íscaras de Ogerpon tambi├®n potencian las formas `-Tera` de `species.json`. 4 escenarios `itemsrev_*` (724 en la sonda).
  - **Familia Protect/Endure y Sustituto (M1l-a):** `BattlePokemon` gana `subHp` (`-1` sin sustituto; API
    `Battle::SubstituteHp(side)`), `protectKind` (`protect`, `banefulbunker`, `kingsshield`, `spikyshield`,
    `obstruct`, `burningbulwark`, `silktrap`, `endure`), `stallTurns`/`stallCounter`, `lastMoveId` y
    `activeTurns` (adem├ís de `leechSeed`/`partialTrap*` reservados para M1l-b, ya limpiados al cambiar y
    consultados por Rapid Spin/Substitute); eventos nuevos `EventType::Volatile` (`text` = id, `value` =
    duraci├│n/contador/PS del sub, 0 al terminar) y `EventType::Activate` (`text` = `protect` | `feint` |
    `substitute` | `endure` | `broken`; `side` = due├▒o, `otherSide` = atacante, `moveId` = movimiento en
    ejecuci├│n, `value` = da├▒o absorbido por el sub) y `turnMoveResult = 3` (NOT_FAIL: bloqueado por escudo,
    no cuenta como fallido para Stomping Tantrum/Temper Flare). Protect, Detect, Baneful Bunker, King's
    Shield, Spiky Shield, Obstruct, Burning Bulwark, Silk Trap y Endure (`stallingMove`): `onPrepareHit` de
    `stall` antes de cualquier inmunidad/precisi├│n (`Random(counter)` con contador 3ÔåÆ9ÔåÆ27ÔåÆ81ÔåÆ243ÔåÆ729 solo si
    el `stall` sigue activo; si falla lo borra, `-fail` y movimiento fallido; primer uso sin RNG); al acertar
    fija el escudo (dura 1 turno, se limpia al final del residual) y a├▒ade/reinicia `stall` (duraci├│n 2,
    contador ├ù3 con tope 729; se decrementa al final del residual y sin usarlo un turno se borra). Bloqueo
    (`checkMoveBypassesProtect`): movimientos con `flags.protect` (da├▒inos siempre; de estado solo si el
    escudo bloquea estado: Protect/Detect, Baneful Bunker, Spiky Shield) antes de habilidades `onTryHit`,
    tipo y precisi├│n (sin tiradas), con `Activate "protect"` y efecto de contacto: Baneful Bunker envenena
    (`trySetStatus` silencioso si falla), Burning Bulwark quema (tambi├®n bajo sol), Spiky Shield da├▒a
    `floor(maxPS/8)` m├¡n 1 (`IndirectDamage "spikyshield"`, Magic Guard lo bloquea), King's Shield Atk ÔêÆ1,
    Obstruct Def ÔêÆ2, Silk Trap Vel ÔêÆ1; Endure no bloquea. Endure (`onDamage` ÔêÆ10, antes de Banda Focus): si el da├▒o de un movimiento es letal activa `Activate "endure"` y deja el da├▒o en `hpÔêÆ1`
    (con 1 PS deja 0 y se reactiva en cada golpe multi-hit); Detect comparte vol├ítil `protect` y `stall`
    con Protect. Feint y dem├ís `breaksProtect` rompen tras precisi├│n e inmunidades los escudos de la lista
    (no Endure) con `Activate "feint"`/`"broken"` y, si rompen, borran `stall` (el siguiente Protect vuelve
    a ser 100 %). Sustituto: `onTryHit` falla con `Failed "substitute"` si ya hay sub o `Failed "weak"` si
    `hp <= maxPS/4` o `maxPS == 1` (fallido); crea el vol├ítil con `floor(maxPS/4)` PS y quita
    `partiallytrapped` en silencio; coste `floor(maxPS/4)` (`Damage` text `substitute`, sin bayas ni Sash y
    sin marcar `hurtThisTurn`); contra ├®l, los golpes da├▒inos calculan cr├¡tico+randomizer con el mismo
    `CalcDamageImpl` de main (se consumen las tiradas y se emiten `Crit`/`Effectiveness`), capan el da├▒o al
    PS del sub, rompen (`Volatile` 0) o emiten `Activate "substitute"` con el da├▒o, aplican retroceso sobre
    el da├▒o capeado, drenaje con `ceil(da├▒o*num/den)` (Draining Kiss 19 ÔåÆ cura 15), `AfterSubDamage` de
    Rapid Spin/Mortal Spin (limpia Leech Seed/parcialmente atrapado/trampas del usuario) y los efectos
    `self` del movimiento y de los secundarios (con sus `Random(100)`, King's Rock/Razor Fang incluidos);
    no disparan Casco Dentado, da├▒o al Pok├®mon real, secundarios sobre el objetivo, bayas (Sitrus/Enigma) ni
    `DamagingHit`; multi-golpe sigue golpeando al sub hasta romperlo y los golpes restantes pegan al Pok├®mon
    (el contador de golpes no se gasta); `flags.bypasssub` (Hyper Voice, DefogÔÇª) lo ignora; los movimientos
    de estado contra sub consumen precisi├│n y emiten `Failed "substitute"` sin efectos (y en Showdown
    0.11.11 `moveThisTurnResult` queda en ├®xito, no fallido); golpes al sub aplican `selfBoost`, Vidasfera
    (`ApplyLifeOrbRecoil`) y Throat Spray si el movimiento tuvo ├®xito; los movimientos propios no se
    bloquean. Defog contra sub no baja evasi├│n (pero limpia pantallas/trampas/terreno y falla si no limpia
    nada); Rapid Spin con golpe real ampl├¡a su limpieza a `leechSeed`/`partialTrap`. El sub no bloquea da├▒o
    indirecto (quemadura/veneno/clima), boosts propios ni drenaje/retroceso sufridos; se pierde al cambiar
    (tambi├®n escudos, stall, lastMoveId y contadores de M1l-b) sin emitir eventos; `activeTurns` se
    incrementa al final del turno para los activos no debilitados. `RunUpdate` de main sustituye al antiguo
    `TrySitrus` en los caminos nuevos (coste del sub sin Update inmediato; Sitrus en el Update de fin de
    turno). 29 escenarios `m1l_*` nuevos (663 en main; 724 en la sonda de main con las 50 `m1k_*`, las 7 `l1rev_*` y las 4 `itemsrev_*`; 786 en la sonda fusionada con las 62 `m1lb_*`).
    Revisi├│n fresca M1l-a (corregido): las bayas de resistencia no se aplican ni consumen si el golpe lo absorbe el
    sustituto (`DamageContext.hitSubstitute`); los efectos de contacto de los escudos usan contacto efectivo
    (Protective Pads y Punching Glove de pu├▒os los evitan); Intimidate y Supersweet Syrup no atraviesan el
    sustituto (`-immune`, sin Adrenaline Orb); el objeto Metronome exige ├®xito real (`lastTurnMoveSucceeded`;
    un bloqueo por escudo NOT_FAIL reinicia el contador); `onAfterSubDamage` de Globo Helio (se pincha) y Steel
    Roller (limpia terreno) al golpear al sustituto; el da├▒o fijo contra sustituto consume secundarios/King's
    Rock/Razor Fang (`Random(100)`); `lastMoveId` se registra tambi├®n en `[notarget]`. 13 tests `m1la_review_regressions`
    nuevos (sin escenarios nuevos; 1101 en la sonda fusionada).
    nuevos (sin escenarios nuevos; 786 en la sonda).
- **Trapping familiar, soporte, overrides de stats y movimientos simples (M1l-f, fusionado con M1l-b/M1l-d/M1l-e/M1n-a):**
  - **Datos:** `moves.json`/`MoveData` exportan `overrideOffensivePokemon` (Foul Play `target`), `overrideOffensiveStat` (Body Press `def`), `overrideDefensiveStat` (Psyshock/Psystrike/Secret Sword `def`), `overrideDefensivePokemon` (vac├¡o en gen9), `stealsBoosts` (Spectral Thief) y `pseudoWeather` (Fairy Lock `fairylock`); `check_data` valida las listas exactas (junto con los campos M1l-b/M1l-d).
  - **Overrides de stats (`CalcDamageImpl`):** Foul Play usa stats y etapas del defensor como base ofensiva (`overrideOffensivePokemon="target"`) pero los modificadores ofensivos (Huge Power, Choice Band, quemadura...) siguen siendo del usuario; Body Press usa Def del usuario (con etapas) como stat ofensiva y los modificadores de `ModifyAtk` del usuario; Psyshock/Psystrike/Secret Sword usan Def del defensor con sus modificadores de Def (Fur Coat, nieve, Eviolite; no Assault Vest) manteniendo categor├¡a Especial (STAB, quemadura, Light Screen/Reflect...). El cr├¡tico ignora etapas negativas de la stat ofensiva usada y positivas de la defensiva usada. Compatible con Tera/Stellar/Z/Max.
  - **Trapping familiar (`trapped`) y unificaci├│n con M1l-b:** Mean Look, Block, Spider Web, Jaw Lock (da├▒a y atrapa a ambos; si el objetivo es Ghost el usuario s├¡ queda atrapado; KO no atrapa), Spirit Shackle (da├▒o + secundario con tirada `Random(100)` y `onHit`; KO no atrapa), Thousand Waves y Octolock (vol├ítil propio con -1 Def/-1 SpD por residual orden 14; `onTryImmunity` Ghost antes de precisi├│n; se elimina silencioso si la fuente no est├í activa/viva o `activeTurns==0`), No Retreat (+1 a los 5 stats y `noretreat`; falla si ya lo tiene; no se autoatrapa si ya tiene el vol├ítil `trapped`; Ghost no queda atrapado; si s├│lo hay trampa parcial M1l-b s├¡ se autoatrapa), Fairy Lock (pseudo-clima `fairylock` duraci├│n 2, `Activate fairylock`, residual sin orden; repetir falla; atrapa el turno siguiente). Estado en `BattlePokemon`: `boundTrapMove`/`boundTrapSourceSide`/`boundTrapSourceTeam` (vol├ítil `trapped` ligado al `trapper` en individuales: al salir/debilitarse la fuente se libera el rival v├¡a `ReleaseBoundTrapsFrom`), `octolockMove`/`octolockSourceSide`/`octolockSourceTeam`, `noRetreat`, `gastroacid`, `statsLoweredThisTurn`, `sideFaintedLastTurn`; en `Battle`: `fairyLockTurns`, `faintedThisTurn[2]`, `faintedLastTurn[2]`. **API unificada:** `IsTrapped(side)` es la regla completa (trampa parcial M1l-b con fuente activa/viva y `activeTurns>0` + volatil `trapped` persistente M1l-f + Octolock + No Retreat + Fairy Lock; Ghost con tipos actuales/Tera inmune a todas; ya no existen `IsBoundTrapped`/`IsSwitchBlockedByTrap`), `BindingMove(side)` devuelve el movimiento del vol├ítil `trapped` activo ("" si no) y `FairyLockTurns()` los turnos restantes. `IsValidSwitchChoice(side, idx, forced)` bloquea s├│lo el cambio voluntario (`forced=true` en reemplazos y pivotes: DragOut/reemplazo/pivote no se bloquean). `ClearSwitchVolatiles` limpia ambos bloques (M1l-b y M1l-f); al salir/fallecer el trapper se libera el rival. Tera Ghost libera del atrapamiento (comprobado con tipos actuales). Octolock (14) queda entre Curse (12)/parcial (13) y Taunt (15) en el residual.
  - **Objetos y Sappy Seed:** Knock Off (BP x1.5 con `ModifyDamage(bp,6144)`=98 si el objetivo lleva objeto, tambi├®n contra sustituto; `onAfterHit` quita objeto aunque el objetivo caiga, no si el usuario cae por Casco Dentado ni si el golpe fue al sustituto; sin objeto 35), Trick/Switcheroo (intercambio de `itemId`, falla si ambos vac├¡os, bloqueado por Protect/sustituto, resetea `choiceLockSlot` en ambos y el objetivo con Choice queda bloqueado al usar movimiento; eventos `Activate`+`Item`), Thief/Covet (roban tras da├▒o si el usuario no lleva objeto/gema; KO roba; Covet no emite `-enditem`), Corrosive Gas, Incinerate (quema bayas/gemas, tambi├®n en KO; no Restos), Pluck/Bug Bite (roba y come bayas con `EatBerryOn`), Fell Stinger (+3 Atk si debilita), Stone Axe/Ceaseless Edge (Stealth Rock/Spikes tras da├▒o, contra sub y KO; Sheer Force lo anula; consumen la tirada del secundario vac├¡o), **Sappy Seed** (100 BP Planta f├¡sico, 90 acc: 54 a Snorlax/24 resistido a Exeggutor y Dragapult; `onHit` aplica Leech Seed si el objetivo sobrevive, no es Planta y no estaba ya sembrado; repetir no falla; sub bloquea; KO no siembra; sin `bypasssub`). Interacciones con M1l-d verificadas: Fling consume el objeto y luego Knock Off no lleva x1.5 ni quita nada, Trick intercambia con objetos no consumidos, Poci├│n/etc. intactas.
  - **Soporte:** Purify, Strength Sap (cura la stat Atk con etapas del objetivo; falla a -6; Clear Amulet bloquea bajada pero cura), Core Enforcer (a├▒ade `gastroacid` si el objetivo no entr├│ este turno y ya actu├│; tambi├®n tras golpear sustituto) y movimiento Gastro Acid; `gastroacid` suprime la habilidad en todos los chequeos (`EffAbility`, extendido a los sitios nuevos de M1l-b/M1l-d/be5ea74: da├▒o, inmunidades, velocidad, entrada, residuales, estados, Yawn/Insomnia, Leech Seed/Magic Guard, Soundproof de Perish Song...) y se pierde al cambiar; Tidy Up (quita sustitutos de ambos activos y trampas de ambos lados: spikes/toxicspikes/stealthrock/stickyweb/gmaxsteelsurge; +1 Atk/+1 Vel), Mortal Spin (30 BP, psn 100 %, limpieza tipo Rapid Spin tambi├®n tras sustituto), Take Heart, Jungle Healing/Lunar Blessing (cura `modify(maxPS,0.25)`=44 en Mew y estado), Life Dew (`heal [1,4]`), Synthesis/Morning Sun/Moonlight (0.5 / 0.667 en sol / 0.25 en lluvia-arena-nieve-granizo; Utility Umbrella anula sol/lluvia/extremos), Shore Up (0.667 en arena), Growth (+2 Atk/SpA en sol, +1/+1 si no; Utility Umbrella lo anula), Floral Healing y Heal Pulse (curan al rival: 50 % ceil, 66.7 % en Grassy Terrain Floral, 75 % con Mega Launcher Heal Pulse), Clangorous Soul (-33 % PS y +1 a los 5; falla por PS <= 33 % o si no sube nada sin coste), Fillet Away (-50 % PS y +2 Atk/SpA/Vel; mismas reglas), Poltergeist (falla sin RNG sin objeto; `Activate poltergeist` antes del sub; 110 BP), Spectral Thief (roba etapas positivas antes del da├▒o con `ClearPositiveBoost` + `Boost` al usuario; inmune si el tipo no afecta; bypasssub), Brine/Venoshock/Lash Out/Retaliate (`onBasePower` x2: PS objetivo <= mitad, psn/tox, `statsLoweredThisTurn` del usuario, `sideFaintedLastTurn` espejo en cada `BattlePokemon`), Psych Up (8 etapas + focusenergy + capas G-Max Chi Strike; bypasssub), Spite (-4 PP del ├║ltimo movimiento), Synchronoise (`onTryImmunity` comparte tipo con el usuario, sin tirada). `statsLoweredThisTurn` se marca en `ApplyBoosts` y se resetea en `FinishTurn` (tambi├®n en pivotes: snapshot con Chilly Reception); `faintedThisTurn`/`faintedLastTurn[2]` se promocionan en `FinishTurn` (todos los sitios de debilitamiento, incluidos M1l-b/M1l-d, llaman a `NoteFaint`). `activeTurns` inicial = 1 en los activos iniciales (como Showdown; usado por Octolock).
  - **Eventos:** `Item` (side, otherSide, moveId, text=itemId, value 0 perdido /1 ganado; tambi├®n usado por M1l-d con moveId "fling"), `ClearPositiveBoost` (Spectral Thief). Reutilizados: `Volatile` (`trapped`, `octolock`, `noretreat`, `gastroacid`, `fairylock`), `Activate` (`trapped`, `trick`, `tidyup`, `copyboost`, `fairylock`, `poltergeist`, `spite`).
  - **Serializaci├│n (M1n-a):** `CcBattleSerialization.cpp` (esquema `cellzero.battle` v1) incluye los 10 campos nuevos por Pok├®mon (106 campos por Pok├®mon en total junto a los 12 de M1l-d, los 5 de M1l-e y `partyOrder`/`ohko`/`selfdestruct` de la revisi├│n M1n-a) (`boundTrapMove`/`boundTrapSourceSide`/`boundTrapSourceTeam`, `octolockMove`/`octolockSourceSide`/`octolockSourceTeam`, `noRetreat`, `gastroacid`, `statsLoweredThisTurn`, `sideFaintedLastTurn`) y los 3 de `Battle` (`fairyLockTurns` 0..2, `faintedThisTurn[2]`, `faintedLastTurn[2]`), todos opcionales al leer con defaults; validaci├│n estricta (movimiento conocido, fuentes -1 o coherentes con el vol├ítil, rangos, booleanos). `save_roundtrip_preserves_all_fields`, `save_initial_and_determinism` (orden de claves) y el test nuevo `m1lf_serialization_roundtrip` cubren round-trip exacto, continuaci├│n id├®ntica (Mean Look/Octolock/No Retreat/Fairy Lock, Retaliate tras debilitar, statsLoweredThisTurn con pivote, gastroacid + Levitate) y corruptos b├ísicos; claves de `Battle` unificadas con M1l-e (`pendingMoveIdx[2]`, `actionSelfSwitchKind/MoveId`, `queueWillAct`, `pivot.kind/moveId`, `sides[].matBlock` adem├ís de `fairyLockTurns`/`faintedThisTurn[2]`/`faintedLastTurn[2]` y `partyOrder[2]`); `--roundtrip` del arn├®s OK.
  - **Paridad y pruebas:** 8 tests nuevos M1l-f (`m1lf_data_and_stat_overrides`, `m1lf_trapping_family`, `m1lf_knockoff_trick_and_items`, `m1lf_spectral_thief_and_damage_moves`, `m1lf_support_heals_and_gastro`, `m1lf_growth_poltergeist_costs_and_floral`, `m1lf_unified_trapping_sappy_seed_and_gastro`, `m1lf_serialization_roundtrip`): **211 tests, 12.305 comprobaciones, 0 fallos en la fusi├│n con M1l-c/M1l-e**. 65 escenarios `m1lf_*` nuevos en `probe.cjs` (1101 en total en la sonda fusionada: 1033 de main con 100 `m1le_*` + 68 `m1lc_*`; ejecuci├│n completa OK): los 63 previos (Mean Look vs Ghost/liberaci├│n/Protect; Spider Web bloqueado; Jaw Lock 43/192 y vs Ghost; Spirit Shackle 61; Thousand Waves 48/44/inmune; Octolock ticks y limpieza; No Retreat ya atrapado; Fairy Lock; Knock Off 52/35/sub/KO/Casco 29; Trick; Spectral Thief 68; Body Press 86/Cinta 128; Foul Play 55/109; Psyshock 64, Psystrike 81, Secret Sword 90; Purify; Strength Sap; Core Enforcer vs Levitate/r├ípido; Tidy Up; Mortal Spin 17+psn 29/29; Take Heart; Jungle/Lunar 44; Synthesis sol 253/lluvia 214; Shore Up arena 312ÔåÆ292; Growth sol/neutral; Poltergeist 33; Clangorous Soul 118 y Fillet Away 88; Lash Out 98/42; Retaliate 85/43; Brine 12/23; Venoshock 23/45; Fell Stinger KO; Thief/Covet 33; Corrosive Gas; Incinerate 22; Pluck; Stone Axe/Ceaseless Edge 35; Psych Up; Spite; Synchronoise 42; Floral Healing 233) + `m1lf_sappyseed` (Snorlax 152 tras seed 54+29) y `m1lf_sappyseed_grass` (Exeggutor 148 sin seed). Tera de overrides verificado en C++ (Psyshock Tera Ps├¡quico/Stellar 86, Body Press Tera Lucha 128, Foul Play Tera Siniestro 82); Ghost+Mean Look+Movimiento v├¡a Tera Ghost en C++.
  - **Pendiente M1l-f / notas de fusi├│n:** Sticky Hold/Unnerve/Klutz/Big Root en Strength Sap/Mental Herb no modelados; Knock Off no comprueba `TakeItem` de habilidades no modeladas; `lastItem` no se guarda (gen 9 no lo usa Knock Off); `gastroacid` no modela `cantsuppress` (ninguna habilidad modelada lo tiene); Floral Healing no reproduce `staleness` (s├│lo bayas); Poltergeist no muestra el nombre del objeto en el evento `Activate`; Mortal Spin con Sheer Force contra sustituto no omite la limpieza; Sappy Seed no modela `reflectable` (Magic Coat fuera); `IsBoundTrapped`/`IsSwitchBlockedByTrap` se sustituyeron por `IsTrapped`/`BindingMove`/`FairyLockTurns`; los campos nuevos quedan serializados y documentados para M1n-a.
- **Mega/Primal/Ultra, Teracristalizaci├│n (incl. Stellar), Z-movimientos y Dynamax/G-Max (M1k):**
  - **Datos:** `species.json` a├▒ade `baseSpeciesId` (siempre), `isMega` (97), `isPrimal` (2), `canGigantamax` (id del G-Max move, 41 especies), `cannotDynamax` (6), `requiredItem` (131), `requiredMove` (3), `changesFrom` (235) y `battleOnly` (129, array de ids); `items.json` exporta `megaStone` (92 piedras, claves/valores EN como Showdown), `itemUser` (153 objetos, EN), `isBerry` (77), `isGem` (18) y `boosts` (13), y a├▒ade `isPrimalOrb` (2) y `zMoveId`/`zMoveFromId` de los 35 cristales Z (18 gen├®ricos + 17 espec├¡ficos); `moves.json` a├▒ade `maxMovePower` a los 594 movimientos base da├▒inos no-Z/no-Max (validado en `check_data`), `basePowerCallback` (53, para la excepci├│n del boost Tera a 60 BP) y ya exportaba `flags`, `zMove`, `isZ`, `isMax`, `self`/`selfBoost`, `selfSwitch`, `secondary`/`secondaries`. `CcData`: `SpeciesData` gana los campos anteriores + `abilityIds` (nombre EN ÔåÆ id); `ItemData` gana `itemUser` (EN, como main), `itemUserIds` (ids normalizados para `GetZMove`), `isPrimalOrb`, `zMoveGeneric`, `zMoveId`, `zMoveFromId`, `zMoveType` en min├║sculas, `isBerry`/`isGem`/`boosts` y `megaStone` normalizado; `MoveData` gana `maxMovePower`, `zMoveBasePower`, `hasZMove`, `zMoveBoost`, `zMoveEffect`, `basePowerCallback`, `selfVolatileStatus` y los flags de main (`bullet`, `sound`, `punch`, `bite`, `pulse`, `slicing`, `powder`), y comparte con M1l-a `protectFlag`, `bypassSub`, `stallingMove`, `breaksProtect` y `nonGhostTarget`. `check_data.mjs` valida 97/2/41/6/131/3/235/129 especies, 92/2/153/35/18/17 objetos, 594/829/35/52 movimientos, `megaStone`/`itemUser` con el formato Showdown (EN sin normalizar en JSON) y los campos M1k.
  - **Estado/API (`Battle`):** en `BattlePokemon`: `baseSpeciesId`, `megaFormId` (Mega/Ultra cacheada al iniciar: `canMegaEvo`/`canUltraBurst` de Showdown; Rayquaza exige `dragonascent` y no cristal Z; piedra por especie actual o base; Necrozma-Dusk-Mane/Dawn-Wings + Ultranecrozium Z ÔåÆ `necrozmaultra`), `teraType` (vac├¡o ÔçÆ primer tipo de la especie base), `teraTypeActive`, `terastallized`, `megad`, `primal`, `gigantamaxFactor`, `dynamaxed`, `dynamaxTurns`, `dynamaxLevel` (10 por defecto), `baseMaxHp`, `stellarBoosted[19]`, `gmaxChiStrikeLayers`, `followMe`, `tailwind`, `lastMoveBaseId/lastMoveWasZ/lastMoveWasMax` (`protectKind`/`stallTurns`/`stallCounter`/`lastMoveId` compartidos con M1l-a). En `Battle`: `megaUsed/dynamaxUsed/teraUsed/zMoveUsed[2]`, `pendingGimmick[2]`, `Choice` con banderas, `SideConds` con `gmaxwildfire/gmaxvinelash/gmaxcannonade/gmaxvolcalith` (turnos), `gmaxsteelsurge`, `healreplacement`, `tailwindTurns`; clima extremo con `extremeWeatherSource`.
    Consultas: `CanMegaEvolve`, `CanUltraBurst`, `CanTerastallize`, `CanDynamax`, `CanGigantamax`, `HasAnyZMove`, `GetZMove(side, moveIndex)` (`ZMoveInfo`), `GetMaxMove` (`MaxMoveInfo`); declaraci├│n: `SetMegaChoice`, `SetZMoveChoice`, `SetTeraChoice(side, tipo)` (19 tipos, `""` = `teraType`), `SetDynamaxChoice`, `ClearGimmickChoices`; lectura: `MegaUsed`, `DynamaxUsed`, `TeraUsed`, `ZMoveUsed`, `IsDynamaxed`, `IsTerastallized`, `DynamaxTurnsLeft`. Los setters son excluyentes entre s├¡ y validan disponibilidad (no mutan si false); `ChooseSwitch` limpia gimmicks y `ChooseMove` copia la declaraci├│n pendiente.
  - **Flujo de turno (`Step`):** cambios 103 ÔåÆ gimmicks 104 Mega/Ultra, 105 Dynamax, 106 Tera (orden por `order`, luego Velocidad de ese momento; empate `Random(2)` convenci├│n del motor) ÔåÆ movimientos 200 con `ActiveMove` construido antes de ordenar: la Velocidad post-Mega cuenta en el mismo turno; Z/Max tienen prioridad de acci├│n 0 (Max Guard 4; Z de estado gen├®rico conserva la prioridad del base) y la velocidad es la del usuario. Mega/Ultra/Primal/Tera se ejecutan aunque el usuario duerma/est├® paralizado; la Mega dispara la habilidad nueva (`Drought`, `Intimidate`, `Delta Stream`, `Desolate Land`ÔÇª) antes de los movimientos. `FinishTurn`: residual (en `ApplyEndOfTurn` caducan escudos/stall de M1l-a y sube `dynamaxTurns`) ÔåÆ expiraci├│n de Dynamax (`dynamaxTurns >= 3`, `ceil(hp┬ÀbaseMaxHp/maxHP)`) ÔåÆ limpieza (`followMe`, `activeTurns`, `turnMoveResult`) ÔåÆ `TurnEnd`.
  - **Mega/Primal/Ultra:** `RunMegaOrUltra` recalcula stats desde la especie Mega/Ultra (PS actual conservado; `updateMaxHp` con `max(1, nuevoMax ÔêÆ (viejoMax ÔêÆ PS))` si cambia el PS base), cambia `abilityId` (`abilityIds["0"]`) y llama a `ApplyEntryAbility` (eventos `FormeChange` value 0/1, `Mega` o `UltraBurst`); Mega/Ultra consumen `megaUsed[side]`; un segundo portador del bando no puede Mega. Primal Reversion es autom├ítica en `SwitchIn`/`Start` tras las trampas (con el tipo base: Groudon 175ÔåÆ165 con SR; Beedrill SR 140ÔåÆ105) y antes de la habilidad de entrada: `groudon`+`redorb` ÔåÆ `groudonprimal` (Desolate Land), `kyogre`+`blueorb` ÔåÆ `kyogreprimal` (Primordial Sea); no toca `megaUsed`, bloquea Tera/Dynamax del Pok├®mon. Climas extremos (`Weather::DesolateLand/PrimordialSea/DeltaStream`, `WeatherCode` `desolateland`/`primordialsea`/`deltastream`): persistentes (duraci├│n 0), no sustituibles por clima normal; Desolate Land bloquea movimientos de Agua da├▒inos y potencia Fuego ├ù1.5 (e impide congelar); Primordial Sea bloquea Fuego da├▒ino y potencia Agua ├ù1.5; Delta Stream neutraliza debilidades del tipo Volador; al salir el Pok├®mon que los mantiene el clima termina. `megaFormId` cacheado: Transform no otorga Mega (Transform no est├í modelado en el motor).
  - **Teracristalizaci├│n:** `CanTerastallize` exige `!teraUsed`, no Mega/Primal/Ultra, no piedra Mega (`megaFormId` no vac├¡o), sin cristal Z (`hasZMove`), no Dynamaxed ni teracristalizado ya. `RunTerastallize` fija `teraTypeActive`/`terastallized`, gasta `teraUsed[side]` y emite `Terastallize`; persiste al cambiar y no se repite en todo el bando. Tipos actuales (`CurrentTypes`/`HasCurrentType`): si Tera y no Stellar, solo `teraTypeActive` (efectividad, inmunidades de tipo/estado, `IsGrounded`, trampas, clima residual, terreno, STAB); Stellar conserva defensivamente los tipos originales y un movimiento Stellar contra un objetivo teracristalizado es ├ù2. `CalcDamageEx` implementa STAB Tera (2.0 si el tipo Tera coincide con el movimiento y era tipo original; 1.5 si es tipo nuevo; 1.5 conservado para movimientos del tipo original con Tera distinto; Stellar: 2.0/1.2 la primera vez por tipo de movimiento y 1.5/1.0 despu├®s, `stellarBoosted[19]` persistente por Pok├®mon y por uso del movimiento; Adaptabilidad: 2.25/2.0 seg├║n tipo actual, no aplica con Tera Stellar), boost de potencia a 60 BP antes de la f├│rmula (tras `BasePower`: tipo Tera actual o Stellar no potenciado, prioridad del movimiento en datos Ôëñ 0, sin multigolpe, excepto `(basePower 0/150 && basePowerCallback)`) y `ignoreAbility`/`sheerForce`/`bypassProtect`. Tera Blast: tipo Tera al teracristalizar, 100 BP con Stellar, Physical si `StagedStat(Atk) > StagedStat(SpA)` (empate Especial), y con Stellar desciende Atk/SpA ÔêÆ1 tras golpear (tirada `Random(100)` de `selfDrops`); Tera Starstorm tipo Stellar y objetivo `allAdjacentFoes` con Terapagos-Stellar (base, sin formas Tera).
  - **Z-movimientos:** `GetZMove` valida `!zMoveUsed`, cristal Z, `itemUser` contra la especie **actual** (`necrozmaultra`, `raichualola`, `lycanrocdusk`ÔÇª), PP base > 0 y `zMoveFromId` (espec├¡fico) o tipo del cristal (gen├®rico); estado gen├®rico solo si el base tiene bloque `zMove`; da├▒ino gen├®rico usa `zMoveBasePower` y tabla `Z_MOVES` de 18 tipos. `SetZMoveChoice` solo exige `HasAnyZMove`; la ranura se valida en `IsValidChoice`. En `ResolveAction`: tras `BeforeMove` y PP del base (1 PP), se gasta `zMoveUsed[side]` y se emite `ZPower` antes de `MoveUsed`; los Z da├▒inos/espec├¡ficos son `accuracy:true` (sin tirada) y el Z de estado conserva precisi├│n/flags/efectos del base; la cola le da prioridad 0 (salvo Z de estado gen├®rico). `RunZPower` (Z de estado): `boost` (+ topes, eventos Boost/BoostFailed), `heal`, `healreplacement` (slot condition: cura al entrante a tope tras habilidad/semilla y antes del Update; evento `HealReplacement`/`Heal`), `clearnegativeboost` (pone a 0 etapas negativas, evento `ClearNegativeBoost`), `crit2` (`focusEnergy`: +2 ratio cr├¡tico hasta cambiar), `redirect` (`followMe`), `curse` (cura a tope si Fantasma; si no +1 Atk). Los 17 Z espec├¡ficos: efectos por datos (`secondary`, `selfBoost`) y tabla C++ (`genesissupernova` ÔåÆ Psychic Terrain 5; `splinteredstormshards` ÔåÆ limpia terreno; `guardianofalola` da├▒o fijo `clamp(floor(PS no-Dynamax┬À3/4),1)` y contra Protect/Baneful Bunker/King's Shield/Spiky Shield `-zbroken` + `clamp(ceil(hp75/4 ÔêÆ 0.5),1)` sin ├ù0.25 extra; `lightthatburnsthesky` Physical si Atk>SpA; `lightthatburnsthesky`/`menacingmoonrazemaelstrom`/`searingsunrazesmash` ignoran habilidades; `maliciousmoonsault` ├ù2 vs Minimize no modelado). Z da├▒ino/espec├¡fico contra Protect no-Max Guard: `bypassProtect` ├ù0.25 y evento `ZBroken`, efectos Max/Z se aplican; Z de estado con `flags.protect` queda bloqueado (Z-Power ya aplicado); `gmaxoneblow/gmaxrapidflow` atraviesan escudos sin reducir. Sheer Force no potencia Z/Max (sin secundarios) y s├¡ el movimiento base (├ù1.3, elimina secundarios y `self` sin tiradas). `Parting Shot`/`Haze` base implementados (necesarios para sus Z); `Haze` limpia etapas de ambos activos; Tailwind (movimiento y Z) dura 4 turnos y dobla Velocidad (`tailwind` en `BattlePokemon`/`EffectiveSpeed`). `lastMove*` registra el movimiento activo para G-Max Depletion.
  - **Dynamax/Gigantamax:** `CanDynamax` exige `!dynamaxUsed && !megaUsed`, sin Mega/Primal/Ultra ni piedra (`megaFormId`), sin cristal Z, especie no `cannotDynamax` (Zacian/Zamazenta/Eternatus y coronados) y al menos un Max utilizable; `StartDynamax` (order 105) duplica PS (`floor(maxPS┬À(30+nivel)/20)`, Shedinja 1/1 no cambia), limpia `choiceLockSlot` y emite `DynamaxStart` (+`Heal`); `GetMaxMove`: da├▒ino ÔåÆ Max del tipo (19) o G-Max si `gigantamaxFactor` y el tipo coincide con `species.canGigantamax`, BP = `maxMovePower` del base (160 fijo en `gmaxdrumsolo/fireball/hydrosnipe`, que ignoran habilidades), Estado ÔåÆ Max Guard (`priority 4`, deshabilitado con Chaleco Asalto), Struggle no tiene Max; efectos Max (`ApplyMaxEffects`) tras golpear con da├▒o: bajadas/boosts de stat (Strike/Flutterby/Phantasm/Darkness/Wyrmwind/Knuckle/Ooze/Steelspike/Quake/Airstream), clima (Flare/Geyser/Rockfall/Hailstorm), terreno (Lightning/Mindstorm/Overgrowth/Starfall), y G-Max (33): `gmaxwildfire/vinelash/cannonade/volcalith` (side condition 4 turnos, residual orden 5,1 `baseMaxHp/6` a quienes no tengan el tipo, fin 26,11), `gmaxsteelsurge` (trampa de entrada tipo Acero, 1 capa, da├▒o `maxPS┬À2^typeMod/8`, se quita con Defog/Rapid Spin/Wind Rage), `gmaxstonesurge` (Stealth Rock), `gmaxwindrage` (quita pantallas del rival, trampas de ambos lados y terreno), `gmaxmalodor`/`voltcrash` (estado), `gmaxbefuddle` (`Random(3)` slp/par/psn), `gmaxstunshock` (`Random(2)` par/psn), `gmaxchistrike` (capas 1..3, +ratio cr├¡tico), `gmaxfinale` (cura `maxPS/6`), `gmaxfoamburst` (Vel ÔêÆ2), `gmaxtartness` (evasi├│n ÔêÆ1), `gmaxsweetness` (cura estado del equipo), `gmaxgoldrush`/`gmaxsmite` (confusi├│n), `gmaxdepletion` (quita 2 PP al ├║ltimo movimiento del rival, no Z), `gmaxresonance` (Aurora Veil propio). Duraci├│n 3 turnos contando el de activaci├│n: `dynamaxTurns` sube al final del residual (`onResidualPriority -100`), expira en `FinishTurn` (`ceil(hp┬ÀbaseMaxHp/maxHP)`); cambio voluntario termina el Dynamax antes de salir (`EndDynamax`, cura proporcional) y el reemplazo de un Dynamaxed ca├¡do limpia en silencio. Inmunidades/cambios en Dynamax: no puede hacer flinch (secundario ignorado), movimientos de peso (Low Kick/Grass Knot/Heavy Slam/Heat Crash) fallan contra el objetivo Dynamaxed con `Failed` `"dynamax"` sin tiradas y OHKO/Sheer Cold con `"ohkoimmune"` tras habilidades/tipo (revisi├│n M1l-d); Choice Band/Specs/Scarf se suprimen en da├▒o/velocidad y el lock de Choice se ignora y limpia al iniciar, fij├índose en el primer movimiento normal tras expirar; Chaleco Asalto sigue dando SpD ├ù1.5 y proh├¡be Max Guard; Behemoth Bash/Blade y Dynamax Cannon ├ù2 contra Dynamaxed. Protecci├│n: la familia Protect/Endure, `stall` y sustituto usan la implementaci├│n can├│nica M1l-a (ver secci├│n anterior: `protectKind`, efectos de contacto, Endure, Feint/`breaksProtect`, `stallCounter`/`stallTurns` y eventos `Volatile`/`Activate`). M1k a├▒ade **Max Guard** con el mismo `protectKind = "maxguard"` y `stall` compartido: bloquea todo salvo la lista blanca `BypassesMaxGuard` de Showdown (`Activate "maxguard"`, NOT_FAIL = 3); los Z/Max da├▒inos atraviesan Protect y escudos con `bypassProtect` (├ù0.25 en `CalcDamageEx` y evento `ZBroken`) salvo `gmaxoneblow`/`gmaxrapidflow`; un Z de estado con `flags.protect` queda bloqueado (su Z-Power ya se aplic├│); Feint rompe los escudos de la familia Protect pero no Max Guard (est├í en su lista blanca). Eventos nuevos M1k: `FormeChange`, `Mega`, `UltraBurst`, `Primal`, `Terastallize`, `ZPower`, `MaxMove`, `DynamaxStart`, `DynamaxEnd`, `ZBroken`, `ClearNegativeBoost`, `HealReplacement`, `ClearAllBoosts` (mas `Activate`/`Volatile` compartidos con M1l-a).
  - **Paridad y pruebas:** 11 tests nuevos M1k (con main + M1l-a + revisi├│n L1 + revisi├│n de objetos + revisi├│n M1l-a + M1l-b + M1l-c + M1l-d + M1l-e + M1l-f + M1n-a fusionados: 211 tests, 12.305 comprobaciones, 0 fallos): `m1k_data_validation`, `m1k_mega_stats_and_ability_start`, `m1k_primal_rayquaza_and_ultra`, `m1k_tera_stab_defense_and_grounded`, `m1k_tera_blast_and_stellar_once`, `m1k_z_generic_and_status_effects`, `m1k_z_specific_protect_priority_and_sheerforce`, `m1k_dyna_hp_duration_and_rounding`, `m1k_dyna_duration_and_max_effects`, `m1k_maxguard_protect_and_dynamax_items`, `m1k_dyna_sleep_and_cellzero_exclusions`. 50 sondas nuevas `m1k_*` en `probe.cjs` (gen9nationaldexag para Mega/Tera/Z, gen8customgame para Dynamax; 713 en la sonda de M1k; 724 en main; 1101 en la sonda fusionada: 1033 de main con las 62 `m1lb_*`, 82 `m1ld_*`, 65 `m1lf_*` y 100 `m1le_*` + 68 `m1lc_*`, ejecuci├│n completa OK): orden Mega 165 vs Mew 120; Garchomp Mega 150/183 + Dragon Claw 102; Manectric Intimidate; Charizard Y sol + Flamethrower 126; Rayquaza Mega; Ultra Burst + Light That Burns the Sky 162 (Snorlax 267ÔåÆ105); Groudon SR 10ÔåÆ165 y Beedrill SR 35ÔåÆ105; Desolate Land bloquea Origin Pulse; Tera STAB 64/86/64, defensa 40/80/20/immune, Adaptabilidad 154/173/115 y 124/62, Tera Blast 36/54/76/81/54 (+Atk/SpA ÔêÆ1)/108/127, Stellar 23ÔåÆ19/56ÔåÆ42/34ÔåÆ28 y persistencia 19, grounded Pidgeot 61/97 y Spikes 19/19, Ember 56/28, Quick Attack 42, Fury Swipes 2├ù19; Z Psychic 117 + normal 60, Z-Splash +3, Z-Swords +2, Z-Haze 207 + clear boosts, Z-Tailwind Focus Energy+Tailwind, Z-Sing fallo +Spe +1, Z-Parting Shot healreplacement y cura del reemplazo, Pancake 132, Z-Protect 29, Z-Parting vs Protect, Sheer Force Z 105/base 70 vs 54, Z prioridad 0 (Pikachu primero, Mew 164); Dynamax PS 235ÔåÆ470ÔåÆ102 y expiraci├│n 235; rounding 192ÔåÆ384/470ÔåÆ341/470ÔåÆ171/235; Max Knuckle 94/+Atk, Airstream 86/+Vel, Max Flare 91/+sol/136, G-Max Wildfire 64 + 4 ticks 60 (Blissey 362ÔåÆ298ÔåÆ238ÔåÆ178ÔåÆ118ÔåÆ58), G-Max Steelsurge 40 (Togekiss 160ÔåÆ120), Protect vs Max Strike 25, Max Guard bloquea, Choice Band suprimido 102, cambio voluntario 427/470ÔåÆ214/235, Shedinja 1/1, Dynamax dormido (470, pierde 2 turnos, despierta T4 y expira 235), G-Max Chi Strike 3 capas (267ÔåÆ135ÔåÆ3ÔåÆ0), G-Max Finale cura 23 (214ÔåÆ237).
  - **Revisi├│n fresca M1k (corregido):** las cantidades de residuales/bayas/recoil (Restos, Black Sludge, arena/nieve,
    Grassy Terrain, psn/tox/brn, Sticky Barb, Spiky Shield, Rocky Helmet, Jaboca/Rowap, Enigma, Absorb Bulb/healQuarter,
    Dry Skin/Rain Dish/Ice Body/Solar Power, Life Orb, bayas de RunUpdate, G-Max Finale) usan `baseMaxHp` bajo Dynamax
    (los umbrales siguen con `stats[StatHp]`); los efectos `self` de Max/G-Max, Z espec├¡ficos y Tera Blast Stellar se
    aplican tambi├®n cuando el golpe lo absorbe el sustituto; `ModifyType` (Terrain Pulse/Raging Bull/Natural Gift) se
    aplica antes de elegir Max/G-Max (`ModifiedMoveType`); el bloqueo por Desolate Land/Primordial Sea es NOT_FAIL;
    `healreplacement` cura antes de trampas/Primal/habilidad/semilla; Utility Umbrella anula tambi├®n Desolate Land y
    Primordial Sea (da├▒o, congelaci├│n, velocidad, ticks de habilidad); Z exige al menos una ranura habilitada
    (`mustStruggle`); en Dynamax solo se suprime Choice Scarf (Macho Brace/Power items/Iron Ball/Quick Powder siguen);
    Delta Stream neutraliza debilidades de Volador tambi├®n en `eff` (Weakness Policy/Enigma/Wonder Guard); los Z/Max de
    contacto que atraviesan escudos disparan su efecto de contacto; el clima extremo se transfiere si otro activo tiene
    la misma habilidad al salir su fuente (el revertido de especie de Mega/Primal al debilitar sigue documentado como
    diferencia). Test `m1k_review_regressions` (6 bloques).
- **Vol├ítiles de control, Leech Seed, Curse, trampas parciales, Perish Song, Yawn y Destiny Bond (M1l-b):**
  `BattlePokemon` a├▒ade `cursed`, `tauntTurns`, `encoreMoveId`/`encoreTurns`, `disableMoveId`/`disableTurns`,
  `torment`, `imprison`, `perishTurns`, `yawnTurns`, `destinyBond` (m├ís los ya reservados `leechSeed` y
  `partialTrap*`), todos limpiados en `ClearSwitchVolatiles` al salir/entrar junto a los de M1k/M1l-a;
  `MoveData.failEncore` lee `flags.failencore`; los activos iniciales fijan `activeTurns = 1` (Showdown; los que
  entran por cambio siguen con 0 en el turno de entrada) y el fin de turno lo incrementa para los no debilitados.
  API nueva de solo lectura: `IsTrapped`, `IsSeeded`, `IsCursed`, `PartialTrapTurns`, `PartialTrapMove`,
  `IsTaunted`, `TauntTurns`, `IsEncored`, `EncoreTurns`, `EncoredMove`, `IsDisabled`, `DisableTurns`,
  `DisabledMove`, `HasTorment`, `HasImprison`, `PerishTurns`, `YawnTurns` y `HasDestinyBond`. Eventos
  `Volatile` (`leechseed`, `curse`, `partiallytrapped`, `taunt`, `encore`, `disable`, `torment`, `imprison`,
  `yawn`, `destinybond`, `perish3`/`perish2`/`perish1`/`perish0`) y `Activate` (`partiallytrapped` al aplicar la
  trampa, `perishsong` como fieldactivate, `destinybond` al activarse); fallos con `Failed` y textos `already`,
  `taunt`, `disable`, `imprison`, `encore`, `yawn`, `typeimmune`, `substitute`, `abilityimmune`,
  `electricterrain`, `perishsong`, `destinybond`.
  **Leech Seed:** precisi├│n 90; tipo Planta inmune antes de precisi├│n (`-immune` sin tirada, fallido; tipos
  actuales con Tera/Stellar v├¡a `HasCurrentType`); falla sobre un objetivo ya sembrado; el sustituto lo bloquea
  (accuracy consumida, `Failed "substitute"`, `turnMoveResult = 1` como el resto de estados de M1l-a); residual
  orden 8: `floor(baseMaxHp/8)` m├¡n 1 al sembrado (`Damage` text `leechseed`; Magic Guard del sembrado lo bloquea
  y no cura) y cura al activo rival de la ranura del sembrador por el da├▒o real (`Heal` text `leechseed`; Big
  Root del que cura ├ù5324/4096; sin Heal si el que cura est├í lleno o debilitado; si el drenaje debilita, se cura
  antes del Faint y se cura lo realmente drenado); se limpia al cambiar el objetivo y por Rapid Spin/Mortal Spin
  (no al cambiar el sembrador, que pasa la cura al activo entrante de su lado).
  **Trampas parciales** (Bind, Wrap, Fire Spin, Whirlpool, Sand Tomb, Magma Storm, Thunder Cage, Infestation,
  Snap Trap, Clamp): `partiallytrapped` con duraci├│n `Random(5,7)` (5 o 6) o 8 con **Grip Claw** sin tirada y
  divisor 8 o 6 con **Binding Band**; se aplica tras el golpe s├│lo si el objetivo sobrevive y no estaba ya
  atrapado (si no, sin RNG y sin `-activate`; el golpe del movimiento sigue contando); residual orden 13: se
  decrementa duraci├│n (ticks = duraci├│nÔêÆ1; al llegar a 0 `-end` sin da├▒o) y si la fuente concreta dej├│ de estar
  activa/viva o tiene `activeTurns == 0` se borra silenciosa sin da├▒o; da├▒o `floor(baseMaxHp/divisor)` m├¡n 1
  (Magic Guard lo bloquea); **Ghost** (tipo actual) recibe el vol├ítil y los tics pero no queda atrapado
  (`IsTrapped` false: inmunidad `trapped` del TypeChart) y puede cambiar; `IsTrapped` impide el cambio
  voluntario (no pivotes/reemplazos); Rapid Spin/Mortal Spin y crear sustituto la quitan; Snap Trap no tiene
  inmunidad Planta en 0.11.11; `partialtrappinglock` no existe en Gen 9 (el usuario no queda bloqueado).
  **Curse:** usuario Fantasma (tipo actual; Tera Ghost tambi├®n) aplica `curse` al objetivo (`-start`) y pierde
  `floor(maxPS/2)` por da├▒o directo al usuario (puede debilitarse, verificado en Showdown 0.11.11); falla si el
  objetivo ya est├í maldito; residual orden 12 `floor(baseMaxHp/4)` m├¡n 1 (Magic Guard lo bloquea); `bypasssub`
  atraviesa sustituto; limpieza al cambiar el objetivo. Usuario no Fantasma: consume `Random(100)` y aplica
  +1 Atk/+1 Def/ÔêÆ1 Vel (orden de eventos speÔåÆatkÔåÆdef), sin vol├ítil.
  **Taunt/Encore/Disable/Torment/Imprison:** legalidad en `IsValidMoveChoice` (`onDisableMove`: Taunt bloquea
  `Status` salvo Me First; Disable su movimiento; Encore todo salvo el forzado; Torment `lastMove` salvo
  Struggle; Imprison los movimientos que conoce el rival con `imprison` salvo Struggle) y bloqueo en `BeforeMove`
  con `Failed` para Taunt (prioridad 5), Disable (7) e Imprison (4) sobre el movimiento efectivo tras Encore;
  Torment no tiene `BeforeMove` (si se eligi├│ el mismo movimiento antes de aplicarse en el turno, se ejecuta).
  Encore hace `OverrideAction` antes de `BeforeMove` (usa el movimiento forzado y gasta su PP, no el del
  elegido) salvo en Z/Max. Duraciones: Taunt 3 (+1 si el objetivo ya no tiene movimiento pendiente y
  `activeTurns > 0`), residual 15; Encore 3 (+1 si `!willMove`), residual 16, y termina al expirar o si la
  ranura forzada no tiene PP; Disable 5 (4 si `willMove(target)`), residual 17; Torment e Imprison persisten
  hasta cambiar. Encore y Disable fallan sin `lastMove`, con `flags.failencore` (Sleep Talk, StruggleÔÇª), Z/Max o
  sin PP; Encore adem├ís falla si el objetivo est├í Dynamaxed y, si el ├║ltimo movimiento fue Max (incl. Max Guard),
  usa su movimiento base (`lastMoveBaseId`); Disable rechaza un ├║ltimo movimiento Z/Max powered
  (`lastMoveWasZ`/`lastMoveWasMax`). `BeforeMove` deja pasar Disable/Taunt con Z de estado y Disable/Taunt/
  Imprison con Z/Max powered (como Showdown); reaplicarlos falla. Todos con `bypasssub`.
  **Perish Song:** `target: all`, sin RNG; aplica `perish3` (duraci├│n 4) a los activos que no lo tengan
  (Soundproof s├│lo inmuniza al rival; el usuario no se autobloquea) y emite `Activate "perishsong"`; falla si
  nadie nuevo lo recibi├│; residual orden 24: `perish2`/`perish1` y al llegar a 0 `perish0` + faint directo
  (ignora Magic Guard/Endure/Banda Focus), con todos los Faint tras los mensajes `perish0`; cambiar limpia el
  vol├ítil; KO simult├íneo de equipos completos deja `Winner() == -1` (v0; Showdown declara ganador al lado del
  ├║ltimo debilitado).
  **Yawn:** accuracy true sin tirada; falla si el objetivo ya tiene estado primario (antes del sustituto); el
  sustituto lo bloquea (sin `bypasssub`) contando ├®xito; residual orden 23: no hace nada mientras la duraci├│n
  > 0; al expirar emite `Volatile` end silencioso y `ApplyStatus(Sleep, quiet)` (`Random(2,5)` para
  `statusCounter`, coherente con el sue├▒o de M1c; falla sin tirada si ya tiene estado o es inmune);
  Insomnia/Vital Spirit/Sweet Veil/Purifying Salt bloquean `yawn` con `Failed "abilityimmune"` y el movimiento
  cuenta fallido (`moveLastTurnResult=false`; Stomping Tantrum dobla; revisi├│n M1l-b); Electric Terrain (grounded) lo bloquea (`Failed "electricterrain"`, fallido);
  Misty Terrain deja aplicar `yawn` y bloquea el sue├▒o al final; cambiar limpia `yawn`; repetir sobre `yawn`
  activo falla.
  **Destiny Bond:** `onPrepareHit` quita el vol├ítil y falla si ya estaba activo; se retira al intentar otro
  movimiento (`onBeforeMovePriority -1`) o al abortar `BeforeMove`; si el usuario cae por da├▒o directo de un
  movimiento rival emite `Activate "destinybond"` y cae tambi├®n el atacante, salvo que el atacante est├®
  Dynamaxed (inmune, sin `Activate`; no por da├▒o residual, autogolpe de confusi├│n, retroceso/objetos/
  habilidades, ni si us├│ otro movimiento); cambiar lo limpia. Todos los residuales nuevos usan `baseMaxHp`
  (sin el ├ù2 de Dynamax) y se ordenan por los ├│rdenes Showdown 8/12/13/15/16/17/23/24 respecto a los de
  M1k/M1g2 (G-Max 5,1; Grassy 5,2; Shed Skin/Hydration 5,3; Restos 5,4; psn/tox 9; brn 10; pantallas 26;
  G-Max fin 26,11; terreno 27,7). 13 tests `m1lb_*` y 62 escenarios `m1lb_*` nuevos (1101 en la sonda fusionada: 933 de main con 62 `m1lb_*`, 82 `m1ld_*` y 65 `m1lf_*` + 100 `m1le_*` + 68 `m1lc_*`; `queueLeft` vac├¡o en todos los `m1lb_*`/`m1le_*`/`m1lc_*`; los 2 de M1l-f no vac├¡os son `m1lf_octolock_ghost`/`m1lf_spectralthief_immune`, m├ís los 4 previos). Revisi├│n fresca M1l-b (corregido): Torment falla contra objetivo Dynamaxed y
  Dynamax borra Torment y el sustituto al empezar; el reemplazo entra con `activeTurns=1` (Taunt del rival lento
  dura 4); Yawn bloqueado por habilidad cuenta fallido; Taunt deshabilita Max Guard; Curse no Fantasma no consume
  Micle Berry; Perish Song dispara Throat Spray.
  - **M1l-e ÔÇö phazing, pivotes, prioridad y Focus Punch (integrado con M1l-a/M1l-b/M1l-d/M1l-f/M1k/M1n-a):** `MoveData` gana `forceSwitch`,
    `selfSwitchKind` (`true`/`copyvolatile`/`shedtail`), `slotCondition`, `priorityCharge`, `beforeMove`, `callsMove`
    y `flags.protect` (`protectFlag`, compartido con M1l-a); `BattlePokemon` gana `activeMoveActions`, `focusPunch`/
    `focusPunchLost`, `chillyPrepare` y `forceSwitchFlag` (limpiados en `ClearSwitchVolatiles` junto a los de
    M1l-a/M1l-b/M1k); `Battle` gana `pendingMoveIdx`, `pivotKind/pivotMoveId`, `actionSelfSwitchKind/MoveId`,
    `queueWillAct`, `SideConds.matBlock` y `NeedsRevivalChoice(side)`; `Switched.moveId` lleva la causa (`drag` o id
    del movimiento pivote) y hay evento `Prepare` (Focus Punch `-singleturn`, Chilly Reception `-prepare [premajor]`).
    Fases de `Step`: cambios 103 ÔåÆ gimmicks M1k 104ÔÇô106 ÔåÆ `priorityCharge` 107 (Focus Punch/Chilly Reception, por
    velocidad; se omite si el movimiento se convierte en Z/Max) ÔåÆ movimientos 200 con `ActiveMove`. Phazing:
    Roar/Whirlwind (estado, ÔêÆ6, sin `flags.protect` ÔçÆ atraviesan Protect; Soundproof inmune) y Dragon Tail/Circle
    Throw (60 BP, 90 %, ÔêÆ6): arrastran al final de la acci├│n con `Random(n)` entre los vivos de la banca (`Random(1)`
    incluido), el arrastrado pierde su acci├│n pendiente (`cancelAction`) y sufre trampas/habilidad; sin banca
    Roar/Whirlwind fallan (Stomping 235ÔåÆ155); KO del objetivo, fallo, inmunidad o golpe absorbido por el sustituto ÔçÆ
    sin arrastre; Casco Dentado que debilita al usuario tras marcar el flag ÔçÆ el rival se arrastra igual (Showdown
    0.11.11). `ResolveForceSwitches`/`DragIn` ignoran `IsTrapped` de M1l-b (arrastran aunque el objetivo est├®
    parcialmente atrapado) y `ClearSwitchVolatiles` limpia los vol├ítiles M1l-b del saliente (Leech Seed, Curse,
    trampas parciales, Taunt/Encore/Disable/Torment/Imprison, Perish Song, Yawn, Destiny Bond, `trapped`): el que entra
    no hereda nada y los residuales usan `baseMaxHp` (sin ├ù2 de Dynamax). Pivotes (`selfSwitch` en `Step` ÔåÆ
    `pivotPending` + `ChooseSwitch` + `Step` de reanudaci├│n, conservando el `ActiveMove` de los movimientos rivales
    pendientes y las fases 103ÔÇô106ÔåÆ107ÔåÆ200): U-turn (38), Volt Switch (25), Flip Turn (33) con ├®xito y usuario vivo (KO
    del rival s├¡; Life Orb/Casco que lo debilitan no; sin banca ├®xito sin pivote; contra sustituto hace da├▒o al sub y
    pivotea); Parting Shot (1 tirada de precisi├│n; Atk/SpA ÔêÆ1; pivote solo si algo baja; Clear Amulet o ÔêÆ6 ÔçÆ sin
    pivote y sin fallo, Stomping 195; sin banca baja y no pivotea; Soundproof inmune y fallido, Stomping 155; el
    Z-Parting Shot de M1k conserva `healreplacement` y su pivote); Teleport (ÔêÆ6, el rival pega antes; sin banca falla,
    Stomping 155); Chilly Reception con `Prepare` antes de slp/flinch; **trapping de M1l-b vs pivotes (verificado en
    Showdown 0.11.11):** `IsTrapped` (unificado con M1l-f: parcial + `trapped` + Octolock + No Retreat + Fairy Lock) s├│lo impide el cambio voluntario (`IsValidSwitchChoice` con `forced=false`; `forced=true` en reemplazos y pivotes);
    U-turn/Volt Switch/Flip Turn/Parting Shot/Teleport/Chilly Reception/Baton Pass/Shed Tail se ejecutan estando
    atrapados y el `switch` posterior (request `switch`) se acepta sin comprobar `trapped` (el pivote se aborta si
    el usuario cae o queda sin banca; `pivotPending` conserva el flujo y `ChooseSwitch` no re-valida trapping);
    Baton Pass: sin banca falla, Stomping con +2 Atk 235ÔåÆ76; con banca copia por `SwitchIn(copyKind="copyvolatile")`
    TODO lo que `copyVolatileFrom` de Showdown copia (sin `noCopy`): boosts, confusi├│n + tiempo de confusi├│n, Focus
    Energy, sustituto con su PS restante (sub 43ÔåÆ18 por Tackle), Leech Seed, Curse Fantasma, Perish Song con su
    contador restante, `partiallytrapped` (duraci├│n, movimiento, divisor y fuente: Pikachu hereda Bind y los tics
    110ÔåÆ97ÔåÆ84), Taunt con sus turnos (p. ej. Z-Baton Pass, que atraviesa Taunt), `stall` (turnos+contador),
    `micleberry` (M1h: el Thunderbolt con roll 83 acierta tras 70ÔåÆ84) y `gem`, y los pseudo-vol├ítiles
    `focuspunch`/`chillyreception`; NO copia los `noCopy` de Showdown (Encore, Disable, Torment, Imprison, Yawn,
    Destiny Bond, choicelock, dynamax, followme, gmaxchistrike; tampoco Stockpile de M1l-d ÔÇönoCopyÔÇö: Pikachu hereda los boosts +1 Def/+1 SpD pero Spit Up falla `noeffect`); Shed Tail (con banca y hp > ceil(maxPS/2): sube
    sustituto `floor(maxPS/4)` y paga `ceil(maxPS/2)` ÔÇöMew 175ÔåÆ87, sub 43ÔÇö, quita `partiallytrapped` en silencio
    (`-end Bind [partiallytrapped] [silent]`), pausa y el entrante hereda SOLO el sustituto con su PS restante:
    Pikachu 110 con sub 43ÔåÆ23ÔåÆ3ÔåÆroto por Tackles (20); falla `noeffect` sin banca, `substitute` si ya tiene sub y
    `weak` si hp Ôëñ ceil(maxPS/2), todos fallidos y sin pagar PS; PP 10ÔåÆ9); Revival Blessing (pide un debilitado de la
    banca con `NeedsRevivalChoice`/`ChooseSwitch` ÔÇö`IsValidSwitchChoice(..., forced=true)` permite debilitados y
    no bloquea por trappingÔÇö, lo revive con `floor(maxPS/2)` ÔÇöPikachu L5 20ÔåÆ10ÔÇö, el usuario sigue activo, el turno
    contin├║a; sin debilitado falla, Stomping 155; PP 1ÔåÆ0). Sucker Punch/Thunderclap (+1) y Upper Hand (+3, exige
    prioridad rival > 0): `onTry` sobre la acci├│n pendiente del rival (`pendingMove`/`pendingMoveIdx`, movimiento
    base elegido ANTES de `OverrideAction` de Encore y antes de `BeforeMove`; un Z/Max enemigo cuenta como da├▒ino si
    su base lo es); encorado a estado falla sin tiradas y encorado a da├▒ino acierta (aunque luego flinchee o quede
    totalmente paralizado); fallan contra estado, cambio o rival que ya actu├│; aciertan contra rival dormido; Upper
    Hand hace 70 y flincha; Sucker Punch 38. Focus Punch: priorityCharge (`Prepare` al inicio, tambi├®n durmiendo; no
    se prepara si el movimiento se convierte en Z/Max), ÔêÆ3; orden `BeforeMove` de Showdown con M1l-b: Chilly prepare
    (100) ÔåÆ slp/frz (10) ÔåÆ flinch (8) ÔåÆ Disable (7) ÔåÆ Taunt (5) ÔåÆ Imprison (4) ÔåÆ confusi├│n (3) ÔåÆ par├ílisis (1) ÔåÆ
    Destiny Bond (ÔêÆ1) ÔåÆ `beforeMoveCallback` de Focus Punch (`lostFocus`, antes de PP); Disable/Taunt/Imprison/
    par├ílisis/confusi├│n/flinch abortan sin gastar PP (Focus Punch fallido y Stomping Tantrum siguiente dobla a 150 BP:
    Snorlax 75ÔåÆ0); Focus Punch es f├¡sico (Taunt no lo bloquea), Torment no tiene `BeforeMove` (aplicado en el mismo
    turno no impide el Focus Punch elegido; s├¡ impide reelegirlo por `lastMove`); Encore (`OverrideAction` antes de
    `BeforeMove`, salvo Z/Max): si se eligi├│ Focus Punch el priorityCharge 107 ya emiti├│ `-singleturn` y Encore
    fuerza otro movimiento sin gastar PP de Focus Punch; si se eligi├│ otro y Encore fuerza Focus Punch no hay
    priorityCharge/vol├ítil y Focus Punch se ejecuta gastando SU PP; `lostFocus` cuando un da├▒ino rival le acierta
    (Tackle, Sucker Punch, da├▒o fijo, Z/Max; no si el golpe va al sustituto; los movimientos de estado como Leech
    Seed no lo rompen); Swords Dance no rompe el foco; si el rival cambia golpea al que entra (160: 235ÔåÆ75); contra
    Protect se bloquea (NOT_FAIL) sin perder foco; no permite flinch mientras prepara. Fake Out (+3, 22 + flinch
    100 %) y First Impression (+2): `activeMoveActions > 1` falla `firstturn` (se incrementa antes de
    `OverrideAction`: un Fake Out forzado por Encore en un turno posterior falla `firstturn` y gasta el PP del
    forzado; tambi├®n tras full para en la 1.┬¬ acci├│n; se reinicia al cambiar: Fake Out de Pikachu 213ÔåÆ199). Mat Block:
    `SideConds.matBlock` por lado, dura el turno y se limpia en `FinishTurn`; bloquea da├▒inos con `flags.protect`
    (`Failed "matblock"` en el atacante, NOT_FAIL = 3: Stomping siguiente 40 ÔçÆ Mew 144), deja pasar Thunder Wave/estado
    y los movimientos sin `flags.protect` (Feint lo atraviesa y `breaksProtect` borra la sideCondition `matblock`),
    los Z/Max de M1k lo atraviesan por `checkMoveBypassesProtect` con `bypassProtect` (da├▒o ├ù0.25 y `-zbroken`:
    Breakneck Blitz 175ÔåÆ160, Max Strike 175ÔåÆ161 + Vel ÔêÆ1) salvo `gmaxoneblow/gmaxrapidflow`, falla si el usuario es
    la ├║ltima acci├│n de la cola (`queueWillAct`), T2 falla `firstturn`. `ResolveAction`/`FinishTurn`:
    `turnMoveResult` 0..3 (2 = fallo para Stomping/Temper; 3 = NOT_FAIL por escudos/Mat Block) y limpieza de
    `focusPunch/focusPunchLost/chillyPrepare/forceSwitchFlag/matBlock/pendingMoveIdx` sin tocar los residuales/
    duraciones de M1l-b ni Dynamax. 100 escenarios `m1le_*` (1101 en la sonda fusionada: 1033 de main con 62 `m1lb_*`, 82 `m1ld_*`, 65 `m1lf_*` y 100
    `m1le_*` + 68 `m1lc_*`; todos los `m1le_*`, `m1lb_*`, `m1ld_*` y `m1lc_*` con `queueLeft` vac├¡o; los 2 de M1l-f con `queueLeft` no vac├¡o son `m1lf_octolock_ghost`/`m1lf_spectralthief_immune`; incluye 28 nuevos de interacci├│n con M1l-b y 16 con M1l-d:
    trapping vs pivotes/phazing, Baton Pass con Leech Seed/Curse/Perish/Taunt (Z-Baton Pass)/partiallytrapped/
    micleberry, Focus Punch vs Disable/Imprison/Torment/Encore/Leech Seed, Fake Out v├¡a Encore, Mat Block vs Z/Max,
    Sucker/Upper Hand vs Encore).
    **M1l-e x M1l-d (verificado en Showdown 0.11.11):** el fallo `[notarget]` se comprueba tras
    `BeforeMove`/`beforeMoveCallback`/PP/`lastMove`/`ModifyMove`/Z-Power/`selfdestruct: "always"`: un Focus Punch que
    pierde foco por Explosion/Super Fang falla `focuspunch` sin gastar PP (no `[notarget]`); un Focus Punch sin foco
    contra un objetivo muerto por Explosion falla `[notarget]` gastando PP; Magnitude/Present consumen su RNG de
    `ModifyMove` antes de fallar `[notarget]` (Magnitude emite Activate 4). Sucker Punch/Thunderclap aciertan contra
    movimientos da├▒inos BP0/OHKO/Explosion/Final Gambit/Counter (contra Explosion pegan antes de que explote: Snorlax
    235ÔåÆ197); Upper Hand falla contra Explosion/OHKO/Final Gambit (prioridad 0) y acierta contra Aqua Jet/Quick Attack.
    Mat Block bloquea el da├▒o de Explosion/OHKO/Final Gambit (NOT_FAIL=3): Explosion debilita igual por
    `selfdestruct: "always"` (Mew 175 intacto, gana p1), Final Gambit bloqueado NO debilita (`ifHit` no es hit) y
    Fissure se bloquea antes de precisi├│n (sin RNG); Focus Punch contra Mat Block se bloquea sin perder foco (PP
    20ÔåÆ19); el bloqueo por Mat Block reinicia el contador del objeto Metronome como un escudo (Tackles 25/30/25 con
    4915ÔåÆ4096). `ClearSwitchVolatiles` limpia tambi├®n los vol├ítiles M1l-d (`stockpile*`, `counter*`,
    `mirrorCoat*`, `lastDamagedBy*`, `flingPending`). Serializaci├│n (M1n-a): todos los campos M1l-e y M1l-d son
    opcionales v1 (`pendingMoveIdx` con fallback desde `chosen`/`pivotRemaining` para instant├íneas previas,
    `actionSelfSwitchKind/MoveId`, `queueWillAct`, `pivot.kind/moveId`, `sides[].matBlock`, `activeMoveActions`,
    `focusPunch*`, `chillyPrepare`, `forceSwitchFlag`, `stockpile*`, `counter*`, `mirrorCoat*`, `lastDamagedBy*`,
    `flingPending` y campos nuevos de `MoveData` en ActiveMove); round-trip probado con Focus Punch preparado, Mat
    Block activo, pivote Baton Pass con acci├│n rival pendiente y Revival Blessing con `NeedsRevivalChoice`.
    15 tests nuevos M1l-e/M1l-d/M1n-a (9 originales + 4 de interacci├│n M1l-b:
    `m1le_m1lb_trapping_pivots_phazing`, `m1le_m1lb_batonpass_volatiles`, `m1le_m1lb_focuspunch_and_choice`,
    `m1le_m1lb_matblock_and_sucker`, `m1le_m1ld_interactions` y `m1n_m1le_roundtrip_and_corruption`; con main 179:
    211 tests, 12.305 comprobaciones, 0 fallos).
    Pendiente/diferencias: `DragOut` ignora Suction Cups/Guard Dog y Mirror Armor no est├í modelada; si el usuario cae
    por Casco Dentado con Dragon Tail siendo su ├║ltimo Pok├®mon, Showdown arrastra tras `|win|` y el motor no (borde);
    `Beak Blast`/`Shell Trap` (`priorityCharge`) no modelados; `callsMove` solo exportado; los Z/Max enemigos se
    eval├║an por su movimiento base en Sucker/Upper/Thunderclap; `queueWillAct` de Mat Block cuenta acciones
    restantes aunque alguna quede cancelada por un arrastre previo (borde); Baton Pass no copia `Transform`/
    `lockedmove` (no modelados) y el caso raro de EncoreÔåÆBaton Pass que copia los pseudo-vol├ítiles `focuspunch`/
    `chillyreception` no tiene sonda propia. Integraci├│n M1l-e ├ù M1l-f: el trapping completo de M1l-f (vol├ítil `trapped`, Octolock, No Retreat, Fairy Lock) tampoco bloquea pivotes/reemplazos/Revival (`forced=true`), `ReleaseBoundTrapsFrom` libera al rival al salir/debilitarse el trapper y Baton Pass/Shed Tail no copian `trapped` ni `gastroacid` (se limpian al salir); `EffAbility`/`gastroacid` unificados en los caminos M1l-e (p. ej. flinch de sucker/secondaries y habilidades de entrada).
  - **Pendiente M1k / M1l-b / M1l-c / M1l-d / M1l-e / M1m+:** `selfdestruct: "ifhit"` de Memento (no modelado) y Bide (L3), resto de `sideCondition` (Safeguard, Mist, Quick/Wide GuardÔÇª), resto de habilidades (Flash Fire, contacto como Static/Flame Body/Rough Skin, Clear Body, Contrary, Unaware, Mold Breaker, Cloud Nine/Air Lock, Overcoat, Protosynthesis/Quark Drive, Surge Surfer, Sand Spit, Gorilla Tactics, Liquid Voice, Innards Out, Tera Shift/Tera Shell/Teraform Zero/Embody AspectÔÇª). Los objetos de M1h2ÔÇôM1h5 (bayas, gemas, cintas/placas/inciensos, orbes/m├íscaras, hierbas, objetos de especie, Globo Helio, Utility Umbrella, etc.) y las habilidades L1 de M1g2 ya est├ín integrados en el mismo motor (ver secciones anteriores). **Pendiente M1l-b+ (vol├ítiles/movimientos):** Transform, Levitation, Knock Off y robos de objeto (siguen sin sondas Knock Off de piedra Mega, Transform y Ditto Mega, Z desde ranura deshabilitada/Taunt, Z vs Sustituto o Disable tras Z contra Showdown ÔÇö el motor ya tiene los vol├ítiles y flags necesarios) y los efectos especiales G-Max que a├║n no se conectan a los estados de M1l-b/M1k o dependen de Attract/lastItem (`gmaxmeltdown`, `gmaxterror`, `gmaxcentiferno`, `gmaxsandblast`, `gmaxsnooze`, `gmaxcuddle`, `gmaxreplenish`), Gravedad de `gmaxgravitas` y los efectos de contacto de habilidades; `Feint`/`breaksProtect`, Sustituto, Torment, trampas parciales, Yawn, Leech Seed, Curse, Taunt/Encore/Disable/Imprison, Perish Song, Destiny Bond, autoconmutaci├│n (U-turn/Volt Switch/Flip Turn/Parting Shot/Teleport/Chilly Reception/Baton Pass/Shed Tail/Revival Blessing), phazing (Roar/Whirlwind/Dragon Tail/Circle Throw), Sucker Punch/Upper Hand/Thunderclap, Focus Punch, Fake Out/First Impression, Mat Block, M1l-d (BP0/OHKO/selfdestruct/Stockpile) y serializaci├│n M1n-a ya est├ín en M1l-a/M1l-b/M1l-d/M1l-e/M1n-a). **Pendiente K5 (formas Tera):** Terapagos (`Tera Shift`, `Tera Shell`, `Terapagos-Stellar`, `Teraform Zero`, `Tera Starstorm` completo) y Ogerpon-Tera (`Embody Aspect`) quedan fuera (la base de Tera Starstorm/Stellar en `CalcDamage` s├¡ est├í); `Guardian of Alola` implementa su `damageCallback` b├ísico; `maliciousmoonsault` no dobla por Minimize (Minimize no modelado); `gmaxchifire`ÔÇª no. **Serializaci├│n (M1n-a):** los campos de M1k, M1l-a, M1l-b, M1l-c, M1l-d, M1l-e y M1l-f ya est├ín en la instant├ínea JSON (`cellzero.battle` v1), ver la secci├│n ┬½Serializaci├│n y restauraci├│n (M1n-a)┬╗ al final de CellZeroCore. **Dobles/triples** (M1m) fuera: la API usa `slot = 0` y efectos ÔÇ£a todos los rivales/aliadosÔÇØ se resuelven en individuales. **Otros:** `teraType`/Tera se elige con `SetTeraChoice` (no viene en el set como en Showdown); `maxMovePower` usa datos Gen 9 (4 movimientos difieren de gen8); los RNG de desempate de handlers de Showdown (`PRNG.shuffle`) no se replican (convenci├│n del motor: solo `Random(2)` en empates de acciones); `Tailwind` se modela como efecto de velocidad de lado (no hay m├ís `sideCondition` de equipo); STAB Tera se aplica en `CalcDamageEx`, que comparte el n├║cleo `CalcDamageImpl` con los modificadores de M1g2ÔÇôM1h5 (objetos, habilidades, bayas de resistencia, orden de `DmgMod`...), mientras que `CalcDamage` cl├ísico usa copias sin consumir objetos ni Tera; los G-Max ÔÇ£a todos los rivalesÔÇØ (`malodor`, `voltcrash`, `befuddle`, `stunshock`, `foamburst`, `tartness`, `windrage`, `meltdown`, `terror`, `centiferno`, `sandblast`, `cuddle`) y ÔÇ£aliados+usuarioÔÇØ (`chistrike`, `finale`, `replenish`) est├ín implementados para el activo ├║nico de individuales; Endure y Max Guard comparten `stall` con Protect/Detect (M1l-a/M1k). El PS de Shedinja ya se fija a 1 en `InitBattlePokemon` (corrige la limitaci├│n previa).
  - **movimientos da├▒inos con `basePower: 0` y `selfdestruct` (M1l-d):** `MoveData.ohko` (`fissure`/`guillotine`/`horndrill` `true`, `sheercold` `ice`) y `MoveData.selfdestruct` (`explosion`/`selfdestruct`/`mistyexplosion` `always`, `finalgambit` y otros de estado `ifHit`); `ItemData` gana `hasFling`/`flingBasePower`/`flingStatus`/`flingVolatileStatus` (488 objetos con `fling` en `items.json`) y `hasNaturalGift`/`naturalGiftBasePower`/`naturalGiftType` (77 bayas). Nuevos eventos `Activate` (Magnitude: `value` = 4..10), `Volatile` (`stockpile`, `value` = capas; 0 = fin) e `Item` (`text` = objeto consumido por `fling`).
    - **OHKO (Fissure, Guillotine, Horn Drill, Sheer Cold):** precisi├│n 30 (20 Sheer Cold si el usuario no es Hielo) + `nivel_usuario ÔêÆ nivel_objetivo` si el usuario tiene nivel ÔëÑ y (OHKO normal o el objetivo no es Hielo); si no, `Failed "ohkoimmune"` sin tirada; ignora etapas de precisi├│n/evasi├│n, `ModifyAccuracy`, Micle y Blunder Policy; da├▒o = PS m├íximos del objetivo pasado por Focus Sash (deja 1 PS y se consume) / Focus Band (Random(10)), sin cr├¡tico, tirada, STAB ni tipos; inmunidad de tipo antes de precisi├│n (Fissure vs Volador sin tirada); contra objetivo Dynamaxed es inmune tras
    habilidades/tipo con `Failed "ohkoimmune"` (revisi├│n M1l-d).
    - **Counter / Mirror Coat:** al elegir el movimiento se arma su vol├ítil al inicio del turno (`beforeTurn`, antes de cambios/movimientos; dura 1 turno aunque el usuario luego no act├║e). `RecordFoeDamage` guarda por golpe el ├║ltimo da├▒o real de un movimiento rival del turno (incluye da├▒o fijo; multigolpe sobrescribe con el ├║ltimo golpe): Counter ├ù2 al f├¡sico, Mirror Coat ├ù2 al especial. `onTry` falla con `Failed "noeffect"` si no hay vol├ítil/golpe; precisi├│n 100 normal (Random(100)) y da├▒o fijo = 2├ù ├║ltimo golpe; inmunidad de tipo (Counter Lucha vs Fantasma) antes de precisi├│n sin tirada.
    - **Metal Burst / Comeuppance:** `onTry` exige haber recibido da├▒o de un movimiento rival este turno (`lastDamagedByThisTurn`, se reinicia en `FinishTurn`); da├▒o = trunc(├║ltimo da├▒o ├ù 1.5) m├¡n 1 (22ÔåÆ33, 50ÔåÆ75), precisi├│n 100 y sin cr├¡tico/tirada; en individuales el objetivo es el rival activo.
    - **Endeavor / Super Fang / Ruination / Nature's Madness / Psywave / Final Gambit:** callbacks de da├▒o fijo sin cr├¡tico/tirada/STAB/tipos (pero con inmunidad de tipo, precisi├│n y Focus Sash / Focus Band; alimentan Counter/Metal Burst). Endeavor es inmune (`Failed "immune"`) si PS usuario ÔëÑ PS objetivo antes de precisi├│n; Super Fang/Ruination/Nature's Madness `max(1, floor(PS objetivo/2))`; Psywave `random(50,151) ├ù nivel / 100` truncado (despu├®s de la precisi├│n); Final Gambit da├▒a el PS actual del usuario y lo debilita dentro del c├ílculo (no cae si falla precisi├│n, es inmune o bloqueado; `-damage` y luego `Faint` del usuario; si ambos equipos caen, v0 deja `winner = -1`).
    - **Explosion / Self-Destruct / Misty Explosion:** `selfdestruct: "always"`: tras `MoveUsed` el usuario cae (PS 0, `Faint`) antes de `onTry`, inmunidad de tipo, precisi├│n y Protect; el movimiento sigue resolvi├®ndose (da├▒o Gen 9 sin mitad de Def; si es inmune por tipo o falla precisi├│n el usuario cae igual y el rival no recibe da├▒o; sin tirada si es inmune). `CheckWinner` se eval├║a tras la acci├│n en `Step` para los caminos de fallo.
    - **Beat Up:** golpes = usuario (siempre, aunque tenga estado) + aliados no debilitados y sin estado, en el orden de `side.pokemon` de Showdown (`partyOrder`: activo en [0], swaps al cambiar; probado con Rayquaza/Mew/Pikachu); BP de cada golpe = `5 + floor(base Atk/10)` de la especie de ese aliado (15/16/10 para Mew/Snorlax/Pikachu); stats/etapas del usuario; sin tirada de conteo, cr├¡tico y tirada por golpe.
    - **Magnitude / Present:** Magnitude mantiene su `Random(100)` antes de precisi├│n y ahora emite `Activate` con el n├║mero (10 BP ÔåÆ 4 ÔÇª 150 BP ÔåÆ 10). Present tira `Random(10)` antes de `MoveUsed`/precisi├│n: <2 cura `round(maxPS/4)` al objetivo (sin BP; `healNum=1/4`, 235ÔåÆ59; a PS lleno `Failed "heal"` y movimiento fallido), <6 40 BP, <9 80 BP, si no 120 BP; la precisi├│n 90 se tira tambi├®n en la rama de curaci├│n; contra Fantasma (inmune a Normal) se consume `Random(10)` y luego es inmune sin tirada.
    - **Fling / Natural Gift:** `Fling` falla en `onPrepareHit` sin objeto o sin `fling` (`Failed "noitem"`, sin tirada); fija BP del objeto; si es baya, al golpear se aplica su `Eat` al objetivo (Sitrus cura floor(maxPS/4), Lum cura estado/confusi├│n, Oran cura 10); White Herb limpia etapas negativas del objetivo en silencio; `fling.status` (Flame Orb `brn`, Toxic Orb `tox`, Light Ball `par`) se a├▒ade como secundario con `Random(100)`; el objeto se consume en el siguiente `RunUpdate` (evento `Item`, tambi├®n si Fling falla precisi├│n/inmunidad). `Natural Gift` cambia tipo y BP seg├║n `naturalGift` del objeto y lo consume en `onPrepareHit` (tambi├®n si luego es inmune por tipo; con objeto sin naturalGift falla sin consumir). Mew+Restos Fling 6 (235ÔåÆ229); Mew+Baya Zidra Natural Gift Ps├¡quico 80 con STAB 64 (235ÔåÆ171); Baya Ziuela Volador 80 sin STAB 43 (235ÔåÆ192).
    - **Stockpile / Spit Up / Swallow:** Stockpile acumula 1ÔÇô3 capas (`+1 Def/SpD` por capa, con deuda por stat de solo lo que subi├│, incluso con tope +6), 4.┬¬ capa falla sin RNG; Spit Up exige Stockpile, BP 100/200/300 (100├ùcapas; 35/70/104 de da├▒o a Snorlax), y un `SpitUpCleanup` destruye Stockpile al salir de `ResolveAction` aunque falle precisi├│n o sea inmune (deshace boosts y emite `Volatile` 0); Swallow exige Stockpile, cura `ModifyDamage(maxPS, 1024/2048/4096)` = 44/87/175 en Mew (100ÔåÆ144, 75ÔåÆ162, 10ÔåÆ175), a PS lleno emite `Failed "heal"` pero consume Stockpile y cuenta como ├®xito (Stomping Tantrum siguiente no dobla: 40).
    - **Revisi├│n fresca M1l-d (corregido):** Endeavor/Super Fang/Ruination/Nature's Madness usan el PS sin Dynamax
      (`getUndynamaxedHP`); Beat Up calcula el BP con la especie base del set (`baseSpeciesId`); Fling de King's
      Rock/Razor Fang consume dos `Random(100)` (flinch 100 % + flinch 10 % del objeto en mano); `RecordFoeDamage`
      registra tambi├®n golpes de 0 da├▒o real (Counter/Metal Burst responden con 1); Present y la Baya Zidra lanzada
      curan sobre `baseMaxHp`; `-fail heal` de Present se atribuye al objetivo; OHKO vs Dynamaxed emite
      `ohkoimmune` tras habilidades/tipo.
    - **Pendiente en M1l-d (documentado):** Bide (L3) sigue fallando con `nobp`; Guardian of Alola ya lo implementa M1k como Z especifico con su dano fijo/ZBroken; `Fling` con `fling.effect` distinto de White Herb (Mental Herb) y `Eat` de bayas distintas de Sitrus/Lum/Oran no aplican el efecto (el objeto s├¡ se consume); `Natural Gift` no modela `lastItem`/AfterUseItem; no hay evento `-ohko` propio; Sturdy no modelada; Protect/Sustituto (M1l-a), Z/Max/Tera (M1k) y objetos/habilidades L1-M1h2-M1h5 ya integrados: `selfdestruct: "always"` debilita antes de Protect/Max Guard; los golpes absorbidos por sustituto no llaman a RecordFoeDamage ni aplican Fling/Spit Up (Spit Up si consume Stockpile); los Z/Max da├▒inos usan su ActiveMove propio (no disparan callbacks BP0) y Counter/Mirror Coat/Metal Burst si registran su dano; OHKO/Sheer Cold usan CurrentTypes (Tera) y fallan contra Dynamaxed con Failed "ohkoimmune" (revisi├│n M1l-d), y Banda Focus/Endure/Focus Band siguen aplicandose; M1l-b integrado: los BeforeMove (slp/frz/flinch/paralisis/Taunt/Disable/Encore/Imprison) abortan antes de PP/MoveUsed/selfdestruct (si Explosion no llega a ejecutarse no cae; Taunt no bloquea Explosion ni Spit Up daninos, si Stockpile/Swallow), Destiny Bond se activa cuando su portador cae por Explosion/Self-Destruct/Misty Explosion/Final Gambit/Counter/Metal Burst/OHKO/Fling/Beat Up (emite Activate "destinybond"; debilita al atacante si sigue vivo y no esta Dynamaxed; si el atacante ya cayo por selfdestruct/Final Gambit solo se registra la activacion), Stockpile/Spit Up/Swallow respetan la legalidad de eleccion de M1l-b y Beat Up/Fling/Natural Gift no se ven afectados por Leech Seed/Curse/trampas parciales salvo el residual de fin de turno.
    - **Pruebas y sondas M1l-d:** 10 tests nuevos (`m1ld_ohko_accuracy_level_type_sash`, `m1ld_counter_mirrorcoat_metalburst_comeuppance`, `m1ld_fixed_fraction_moves`, `m1ld_final_gambit_and_explosion`, `m1ld_beatup_allies_and_bp`, `m1ld_magnitude_present_rng`, `m1ld_fling_natural_gift_items`, `m1ld_stockpile_spitup_swallow`, `m1ld_merge_interactions`, `m1ld_m1lb_interactions`) y 82 sondas `m1ld_*` en `probe.cjs` (1101 en total en la sonda fusionada: 1033 de main con las 62 `m1lb_*`, 82 `m1ld_*`, 65 `m1lf_*` y 100 `m1le_*` + 68 `m1lc_*`; ejecuci├│n completa OK, todos los `m1ld_*`, `m1lb_*`, `m1le_*` y `m1lc_*` con `queueLeft` vac├¡o; los 2 de M1l-f no vac├¡os siguen siendo `m1lf_octolock_ghost`/`m1lf_spectralthief_immune`, m├ís los 4 previos). Verificado con Showdown 0.11.11: Destiny Bond se activa cuando su portador cae por Explosion/Self-Destruct/Misty Explosion/Final Gambit/OHKO/Fling/Beat Up (emite `-activate ... move: Destiny Bond`; si el atacante sigue vivo y no est├í Dynamaxed cae tambi├®n, y si ya cay├│ por `selfdestruct`/Final Gambit solo se registra la activaci├│n; Showdown declara ganador al ├║ltimo debilitado y el motor v0 deja `winner = -1`); paralizado/dormido/Taunt no impide comprobar BeforeMove (par├ílisis/sue├▒o abortan antes de PP/MoveUsed/`selfdestruct`); Taunt no bloquea Explosion/Spit Up/Fling (da├▒inos) pero s├¡ Stockpile/Swallow; Encore fuerza Stockpile y Disable lo bloquea (por eso `turnMoveResult`/`lastMoveId` son compartidos).
- **Dormir, curaci├│n y estados de equipo (M1l-c):** datos: `moves.json` exporta `sleepUsable` (Sleep Talk y Snore),
  `slotCondition` (`wish`, `healingwish`, `lunardance`, `revivalblessing`) y `selfdestruct` (7 movimientos);
  `MoveData` lee adem├ís `flags.nosleeptalk` y `flags.charge` (`sleepUsable`, `noSleepTalk`, `charge`,
  `slotCondition`, `selfdestruct`), validado en `check_data.mjs`. Nuevos eventos: `SetHp` (Pain Split),
  `ClearBoosts` (Clear Smog, `side=objetivo/text="target"`; Haze usa el `ClearAllBoosts` de main/M1k),
  `SetBoost` (Belly Drum `stat="atk"/value=6`) y `SlotCondition` (`text=id`, `value=1` al crear y `0` al consumirse);
  los movimientos llamados por Sleep Talk emiten `MoveUsed` con `text="sleeptalk"`. Antes de moverse: `slp` con
  `sleepUsable` emite el `cant` (`Failed "asleep"`) y **contin├║a** (el `onTry` del movimiento exige seguir dormido:
  Sleep Talk/Snore despiertos fallan con `Failed "awake"` sin RNG; al despertar en ese mismo intento se emite
  `StatusCured`, se gasta PP y falla el `onTry`); el bloque BeforeMove de M1l-b (Disable/Taunt/Imprison/Destiny Bond)
  se salta en los movimientos llamados por Sleep Talk (`called=true`), igual que PP, `lastMove` y choice lock (el
  OverrideAction de Encore es de `runMove` y no redirige llamadas). **Rest:** `onTry` falla si ya duerme, con PS
  llenos (`Failed "heal"`) o con Insomnia/Vital Spirit (`Failed "insomnia"/"vitalspirit"`), sin RNG; `onHit` aplica
  `slp` (consume `Random(2,5)` en `ApplyStatus`, tambi├®n con Baya Ziuela; Sweet Veil/terreno el├®ctrico o niebla
  interrumpen el estado y fallan), fija el contador a 3 y cura a tope (`Heal` con `moveId="rest"`); ciclo T2/T3
  `cant` y T4 despierta y act├║a. **Sleep Talk:** elige entre las ranuras en orden excluyendo vac├¡as,
  `flags.nosleeptalk`, `flags.charge`, Z con `basePower !== 1` y Max con `Random(N)` (tambi├®n con N=1 gasta tirada) y
  ejecuta `ResolveAction(side, pick, ActiveMove, called=true, "sleeptalk")`: sin BeforeMove, sin comprobar/gastar PP
  (un movimiento llamado con 0 PP funciona), sin fijar `lastMove`/choice lock ni el objeto Metronome; `turnMoveResult`
  de Sleep Talk es el del movimiento llamado (├®xito/fallo/NOT_FAIL de escudo) y Rest llamado dormido falla
  (`Failed "asleep"`, sin curar). Sin elegibles falla con `Failed "noeffect"` sin RNG. **Snore:** Normal especial
  50 BP, precisi├│n 100, `sound`/`bypasssub`, requiere dormido; secundario flinch 30% (`Random(100)` por golpe);
  Soundproof lo bloquea antes de precisi├│n (tambi├®n llamado por Sleep Talk) sin RNG; su `bypasssub` atraviesa
  sustituto (da├▒a al Pok├®mon real). **Dream Eater:** Ps├¡quico especial 100 BP, drena 1/2 (`round(da├▒o_real/2)`,
  m├¡n 1); `onTryImmunity` exige objetivo dormido **despu├®s** de la inmunidad de tipo (Dark inmune primero) y **antes**
  de precisi├│n: despierto emite `Failed "typeimmune"` sin tiradas; dormido da├▒a y drena (`Drain`); contra sustituto
  el golpe lo absorbe (`Activate substitute [damage]`) y drena `ceil(da├▒o_capeado/2)` (26 con 52/58). **Pain Split:**
  media `floor((PS objetivo + PS usuario)/2)` (m├¡n 1) y `sethp` con clamp 1..maxPS de cada uno; eventos `SetHp`
  (objetivo y luego usuario); sin RNG; ignora inmunidad de tipo (funciona con Fantasma); PS lleno no falla; clamp con
  Blissey 330 vs Snorlax L1 (maxPS 14) ÔåÆ 172/14. **Belly Drum:** falla si `PS*2 <= maxPS` (118 pasa, 117 no), Atk ya
  +6 o maxPS 1, sin RNG; si pasa, `Damage` por `floor(maxPS/2)` (sin `hurtThisTurn`, como directDamage) y `SetBoost`
  Atk 6; el AfterBoost del boost hace que Mirror Herb del rival copie el delta real (+6) y se consuma; White Herb no
  lo toca (solo negativas). **Haze** (bloque de main/M1k): `ClearAllBoosts` global y etapas a 0 en ambos activos;
  siempre tiene ├®xito, sin RNG; atraviesa Protect (target all) y no lo bloquea el sustituto. **Clear Smog:** Veneno
  especial 50 BP con precisi├│n `true`; tras el da├▒o limpia solo las etapas del objetivo (`ClearBoosts`) aunque lo
  debilite; Acero inmune antes de precisi├│n sin limpiar; contra sustituto da├▒a al sub y no limpia; sin tirada de
  precisi├│n (s├¡ cr├¡tico `Random(24)` y `Random(16)`). **Heal Bell/Aromatherapy:** curan el estado primario de todos
  los miembros vivos del equipo (activo y banca) y fallan con `Failed "noeffect"` si nadie ten├¡a estado; sin RNG; no
  curan confusi├│n; con sustituto propio funcionan y el sub permanece (Heal Bell tiene `bypasssub`; Aromatherapy es
  `allyTeam`). En Showdown 0.11.11 gen9 las habilidades de Pok├®mon en banca se ignoran (`ignoringAbility`) y en
  individuales no hay aliado activo distinto del usuario, as├¡ que Soundproof/Sap Sipper **no** bloquean a compa├▒eros
  de banca en individuales (verificado en sonda: Pikachu Soundproof/Sap Sipper en banca se cura); Heal Bell es
  `sound` y activa Throat Spray con ├®xito (Aromatherapy no). **Wish:** `slotCondition` por bando con
  `startingTurn = turnCount % 256` (getOverflowedTurnCount), duraci├│n nula; repetir Wish con el slot activo falla
  (`Failed "noeffect"`); residual orden 4 (despu├®s del clima, antes de G-Max 5,1/Grassy 5,2/Restos 5,4/estado): en el
  residual del turno siguiente (`turnCount % 256 > startingTurn`) elimina el slot (`SlotCondition` 0) y cura
  `floor(maxPS del usuario original / 2)` al activo de la ranura (175ÔåÆ87, 50ÔåÆ137; Blissey 330 ÔåÆ +165; cambio a
  Pikachu 50 PS ÔåÆ 110; a PS lleno o debilitado elimina sin curar); con Wish en ambos lados resuelve primero el activo
  m├ís r├ípido (sin `PRNG.shuffle` en empate). **Healing Wish/Lunar Dance:** sin banca viva fallan con
  `Failed "noswitch"` sin debilitarse; con banca ponen `slotCondition`, el usuario se debilita (`Faint`, selfdestruct
  `ifhit`) y `turnMoveResult` es 1 si el slot era nuevo; si el mismo slot ya estaba activo el usuario cae igualmente,
  sin `Failed` y con `turnMoveResult` fallido; son `self`, as├¡ que Protect/Max Guard/sustituto no los bloquean, y los
  Z/Max de estado de M1k conservan su flujo (`RunZPower` antes de `onHit`). Al entrar en la ranura (cambio
  voluntario, pivote o reemplazo) el slotCondition se aplica **antes** de las trampas de entrada, Primal Reversion y
  la habilidad: Healing Wish cura a tope, limpia el estado en silencio (`StatusCured` sin `-curestatus`, con
  `text="healingwish"`) y emite `Heal` (aunque el PS ya estuviera lleno si hab├¡a estado); Lunar Dance adem├ís restaura
  las 4 ranuras de PP (al PP base del motor, ver divergencia PP Ups) y exige alguna ranura con PP < m├íximo; solo se
  consume si el entrante lo necesita (PS < maxPS, estado o, en Lunar, PP gastado) y si no se conserva para el
  siguiente. Golden con Stealth Rock en p1: Pikachu 20 PS psn en banca ÔåÆ entra, `Heal` 110/110 de Healing Wish antes
  de `Damage` 97/110 de SR y sin psn; convive con `healreplacement` de Z-Parting Shot/Z-Memento (que mantiene su
  orden tras habilidad/semilla).
  **Integraci├│n M1l-a/M1k/M1l-b:** Snore/Dream Eater/Clear Smog y Pain Split se
  bloquean con `ShieldBlocksMove`/Max Guard (`Activate "protect"/"maxguard"`, NOT_FAIL `turnMoveResult=3`, sin
  tiradas; Z/Max da├▒inos atraviesan escudos con `bypassProtect`/`ZBroken` por el flujo com├║n); un movimiento de
  estado rival (Pain Split) contra sustituto emite `Failed "substitute"` y cuenta exitoso (`turnMoveResult=1`, como
  verific├│ M1l-a); Sleep Talk llamado contra Protect/Max Guard propaga NOT_FAIL; Heal Bell/Aromatherapy est├ín en la
  lista blanca de Max Guard y su `target: allyTeam` no lo bloquea; Haze usa el `ClearAllBoosts` de main; `Clear Smog`
  a├▒ade su `ClearBoosts` tras el da├▒o (no si lo absorbe el sub); Snore conserva `bypasssub`; Belly Drum/Mirror Herb
  conviven con M1h; Rest/Sleep Talk/Snore/Dream Eater usan el `statusCounter`/Early Bird de M1g2 y el Mutable de
  tests. De la revisi├│n M1l-a (`be5ea74`) se conservan `hitSubstitute`/`applySubMoveEffects`/`onAfterSubDamage` en las
  rutas de da├▒o de Dream Eater/Snore/Clear Smog (secundarios/King's Rock contra sub, Globo Helio), el `lastMoveId` en
  `[notarget]` tambi├®n bajo `!called` y `lastTurnMoveSucceeded` para Metronome (un movimiento llamado por Sleep Talk no
  toca PP, `lastMove`/choice lock ni el objeto Metronome). **Integraci├│n M1l-d:** Sleep Talk respeta
  `flags.nosleeptalk` (Bide excluido: sin elegibles falla `noeffect` sin RNG); si llama a Stockpile, Spit Up,
  Swallow, Fling, Explosion, Final Gambit o Healing Wish el resultado es el del movimiento llamado (`called=true`, sin
  gastar PP ni BeforeMove): Stockpile acumula capas, Spit Up consume Stockpile y falla `noeffect` sin capas, Fling
  falla `noitem` sin objeto, Explosion (`selfdestruct "always"`) debilita al usuario antes del da├▒o, Final Gambit
  (`ifhit`) debilita a ambos (el KO mutuo deja `Winner() == -1`, divergencia conocida con Showdown) y Healing Wish
  deja el slot activo y debilita al usuario; Memento sigue sin modelar (`ifhit`). `MoveData.selfdestruct` se normaliza
  a min├║sculas (`always`/`ifhit`) como en M1l-d; la serializaci├│n del `ActiveMove` acepta tambi├®n el `ifHit`
  hist├│rico y lo canonicaliza a `ifhit`. **Integraci├│n M1l-f:** las lecturas de habilidad de M1l-c usan
  `EffAbility` (Gastro Acid suprime Insomnia/Vital Spirit en el `onTry` de Rest y Early Bird en el contador de
  sue├▒o) y la inmunidad gen├®rica de habilidad de main bloquea Snore con Soundproof usando la habilidad efectiva;
  Sleep Talk puede llamar movimientos M1l-f (Knock Off, Trick/Switcheroo, Strength Sap, Core Enforcer, Poltergeist,
  Purify, Sappy Seed, etc.) con `called=true` (sin BeforeMove/PP/`lastMove`/choice/Metronome y con el resultado del
  movimiento llamado) y sus `onHit`/`onAfterHit` se ejecutan normalmente (quitar/intercambiar objeto, Gastro Acid,
  Leech Seed, bajar Atk y curar, activar Poltergeist, curar estado); Haze/Clear Smog limpian etapas sin marcar
  `statsLoweredThisTurn` (Showdown `clearBoosts` no dispara Lash Out); Healing Wish/Lunar Dance llaman a `NoteFaint`
  al caer (faintedThisTurn/faintedLastTurn para Retaliate; sonda `m1lc_healingwish_retaliate`). **Integraci├│n
  M1l-e:** el fallo `[notarget]` reordenado tras BeforeMove/beforeMoveCallback/PP/lastMove/ModifyMove/Z-Power/
  `selfdestruct always` se conserva para llamados: Sleep Talk llamado a Tackle con el rival debilitado emite MoveUsed
  `[from] Sleep Talk` + `Failed "notarget"` sin gastar PP de Tackle ni fijar `lastMove` (queda `sleeptalk`), y el
  llamado selfdestruct always cae antes del notarget; Sleep Talk puede llamar pivotes (U-turn, Baton Pass, Chilly
  Reception) con `called=true`: pivotea con `NeedsPivotSwitch`, Chilly Reception no emite `Prepare` y Baton Pass copia
  boosts; `Wish` (residual orden 4) cura al activo entrante tras un pivote; `Revival Blessing` (`NeedsRevivalChoice`)
  revive sin cambiar de activo y convive con el slot Healing Wish pendiente; Mat Block solo bloquea da├▒inos y
  Healing Wish/Lunar Dance (self) lo atraviesan; los slotConditions onSwitchIn (`healingwish`/`lunardance`/
  `healreplacement` de Z-Parting Shot/Z-Memento) se ejecutan en orden de inserci├│n (vector `slotConditionOrder`):
  con Healing Wish y healreplacement activos, el orden decide qui├®n cura/consume (sonda
  `m1lc_healingwish_healreplacement_order`). **Serializaci├│n M1n-a:** la instant├ínea `cellzero.battle` v1 incluye
  por lado `slotConditions` (`wish{active,heal,startingTurn,wisher}`, `healingWish`, `lunarDance` y `order`;
  opcionales con default vac├¡o y validados) y el estado de sue├▒o (`status`/`statusCounter`), junto a los 106 campos
  por Pok├®mon, `partyOrder[2]`, las claves M1l-e/M1l-f y `ohko`/`selfdestruct` del pivote;
  `save_roundtrip_m1lc_sleep_and_slots` cubre Wish activo + Sleep Talk dormido + Healing Wish/Lunar Dance y el
  round-trip del RNG scripted, y `m1n_m1le_roundtrip_and_corruption`/corruptos de `slotConditions` cubren el resto.
  `runScenario` de la sonda ampl├¡a `turn.hp` (restaurado en main para `m1h3_*`/`itemsrev_*`), `prep`/`bench`
  (estado de activo/banca v├¡a objetos JS) y `showpp`. **Pruebas:** 17 tests M1l-c (10 de la slice + 3 de integraci├│n
  con M1l-a/M1l-b/M1k + 1 de integraci├│n con M1l-d + 1 con M1l-f + 1 con M1l-e + 1 de serializaci├│n; 211 tests,
  12.305 comprobaciones, 0 fallos): `m1lc_data_fields`, `rest_cycle_and_rng`, `sleep_talk_selection_and_calls`,
  `snore_and_dream_eater`, `painsplit_clamps`, `bellydrum_edges`, `haze_clearsmog`, `healbell_aromatherapy_party`,
  `wish_slot_timing`, `healingwish_lunardance_before_hazards`, `m1lc_integration_protect_maxguard`,
  `m1lc_integration_substitute`, `m1lc_integration_sleep_talk_shields_encore`, `m1lc_integration_m1ld_called_moves`,
  `m1lc_integration_m1lf_interactions`, `m1lc_integration_m1le_interactions`, `save_roundtrip_m1lc_sleep_and_slots`.
  46 escenarios `m1lc_*` + 17 `m1lc_st_*` + 5 extra de integraci├│n = 68 en la sonda fusionada (1101 en total, 0
  errores, todos los `m1lc_*`/`m1lc_st_*` con `queueLeft` vac├¡o; los 6 `queueLeft` no vac├¡os son los 4 previos
  `howl_allies`, `bullet_seed`, `double_iron_bash_ko`, `bullet_seed_ko` y los 2 de M1l-f
  `m1lf_octolock_ghost`/`m1lf_spectralthief_immune`).
  - **Pendiente M1k / M1l-b / M1l-c / M1m+:** resto de movimientos con autoconmutaci├│n (U-turn, Volt Switch, Flip Turn, Baton Pass, Shed Tail, Teleport, Revival Blessing), `selfdestruct: "ifhit"` de Memento (no modelado) y Bide (L3), resto de `sideCondition` (Safeguard, Mist, Quick/Wide GuardÔÇª), resto de habilidades (Flash Fire, contacto como Static/Flame Body/Rough Skin, Clear Body, Contrary, Unaware, Mold Breaker, Cloud Nine/Air Lock, Overcoat, Protosynthesis/Quark Drive, Surge Surfer, Sand Spit, Gorilla Tactics, Liquid Voice, Innards Out, Tera Shift/Tera Shell/Teraform Zero/Embody AspectÔÇª). Los objetos de M1h2ÔÇôM1h5 (bayas, gemas, cintas/placas/inciensos, orbes/m├íscaras, hierbas, objetos de especie, Globo Helio, Utility Umbrella, etc.) y las habilidades L1 de M1g2 ya est├ín integrados en el mismo motor (ver secciones anteriores). **Pendiente M1l-b+ (vol├ítiles/movimientos):** Transform, Levitation y robos de objeto m├ís all├í de Knock Off/Trick/Thief/Covet/Corrosive Gas (siguen sin sondas Knock Off de piedra Mega, Transform y Ditto Mega, Z desde ranura deshabilitada/Taunt, Z vs Sustituto o Disable tras Z contra Showdown ÔÇö el motor ya tiene los vol├ítiles y flags necesarios) y los efectos especiales G-Max que a├║n no se conectan a los estados de M1l-b/M1k o dependen de Attract/lastItem (`gmaxmeltdown`, `gmaxterror`, `gmaxcentiferno`, `gmaxsandblast`, `gmaxsnooze`, `gmaxcuddle`, `gmaxreplenish`), Gravedad de `gmaxgravitas` y los efectos de contacto de habilidades; `Feint`/`breaksProtect`, Sustituto, Torment, trampas parciales, Yawn, Leech Seed, Curse, Taunt/Encore/Disable/Imprison, Perish Song, Destiny Bond, pivotes/phazing, Sucker/Upper/Thunderclap, Focus Punch, Fake Out/First Impression y Mat Block ya est├ín en M1l-a/M1l-b/M1l-e). **Pendiente M1l-c:** `Contrary`/`Simple` no modeladas para Belly Drum, `PP Ups` (Lunar Dance restaura al PP base del motor), quirk de Wish en el turno 255 replicado con `turnCount % 256`, empates de velocidad en Wish simult├íneo sin `PRNG.shuffle`, Rest con Sweet Veil/terreno emite `Failed statusimmune` (cosm├®tico), y en dobles activos Soundproof/Sap Sipper s├¡ bloquear├¡an aliados en Heal Bell/Aromatherapy; las interacciones con M1l-d/M1l-e/M1l-f est├ín cubiertas por `m1lc_integration_m1ld_called_moves`, `m1lc_integration_m1lf_interactions`, `m1lc_integration_m1le_interactions` y las sondas `m1lc_st_*`. **Pendiente K5 (formas Tera):** Terapagos (`Tera Shift`, `Tera Shell`, `Terapagos-Stellar`, `Teraform Zero`, `Tera Starstorm` completo) y Ogerpon-Tera (`Embody Aspect`) quedan fuera (la base de Tera Starstorm/Stellar en `CalcDamage` s├¡ est├í); `Guardian of Alola` implementa su `damageCallback` b├ísico; `maliciousmoonsault` no dobla por Minimize (Minimize no modelado); `gmaxchifire`ÔÇª no. **Serializaci├│n (M1n-a):** los campos de M1k, M1l-a, M1l-b, M1l-c, M1l-d, M1l-e y M1l-f ya est├ín en la instant├ínea JSON (`cellzero.battle` v1), ver la secci├│n ┬½Serializaci├│n y restauraci├│n (M1n-a)┬╗ al final de CellZeroCore. **Dobles/triples** (M1m) fuera: la API usa `slot = 0` y efectos ÔÇ£a todos los rivales/aliadosÔÇØ se resuelven en individuales. **Otros:** `teraType`/`Tera` se elige con `SetTeraChoice` (no viene en el set como en Showdown); `maxMovePower` usa datos Gen 9 (4 movimientos difieren de gen8); los RNG de desempate de handlers de Showdown (`PRNG.shuffle`) no se replican (convenci├│n del motor: solo `Random(2)` en empates de acciones); `Tailwind` se modela como efecto de velocidad de lado (no hay m├ís `sideCondition` de equipo); STAB Tera se aplica en `CalcDamageEx`, que comparte el n├║cleo `CalcDamageImpl` con los modificadores de M1g2ÔÇôM1h5 (objetos, habilidades, bayas de resistencia, orden de `DmgMod`...), mientras que `CalcDamage` cl├ísico usa copias sin consumir objetos ni Tera; los G-Max ÔÇ£a todos los rivalesÔÇØ (`malodor`, `voltcrash`, `befuddle`, `stunshock`, `foamburst`, `tartness`, `windrage`, `meltdown`, `terror`, `centiferno`, `sandblast`, `cuddle`) y ÔÇ£aliados+usuarioÔÇØ (`chistrike`, `finale`, `replenish`) est├ín implementados para el activo ├║nico de individuales; Endure y Max Guard comparten `stall` con Protect/Detect (M1l-a/M1k). El PS de Shedinja ya se fija a 1 en `InitBattlePokemon` (corrige la limitaci├│n previa).
- **A├║n fuera (fuera de M1l/M1k/M1l-b/M1l-c/M1l-d/M1l-e/M1l-f; M1m+):** `selfdestruct: "ifhit"` de Memento (no modelado), resto de `sideCondition` (Safeguard, Mist, Quick/Wide GuardÔÇª),
  objetos no modelados (Ability Shield, Booster Energy, Eject Button/Pack, Red Card, Mental Herb,
  Power Herb, Room Service, Shed Shell; Binding Band y Grip Claw s├│lo tienen modelado su efecto en las trampas
  parciales de M1l-b) y los 376 fuera de combate (TR, Pok├® Balls, evoluci├│n, f├│siles, recuerdos, drives, bayas Past/EVs...); interacciones de objetos no modeladas
  (Unnerve/Klutz/Ripen/Gluttony/Sheer Force/Contrary/Cloud Nine/Air Lock, Pickpocket/Sticky Hold y dem├ís interacciones de Trick/Knock Off (lo b├ísico est├í en M1l-f), cambios de forma por objeto,
  Venom Drench y dem├ís onHit; PP del
  motor = PP base sin PP Ups y Leppa restaura con tope en PP base)
  y de habilidades (Flash Fire, contacto como Static/Flame Body/Rough Skin, Clear Body, Contrary, Unaware,
  Mold Breaker, Cloud Nine/Air Lock, Overcoat, Protosynthesis/Quark Drive, Surge Surfer, Sand SpitÔÇª),
  **dobles y triples**, y el envoltorio
  Unreal (m├│dulo `CellZeroCore` + tests de automatizaci├│n). En v0 a├║n no se calculan: callbacks
  multi-turno o de campo (Fury Cutter, Rollout,
  Ice Ball, Echoed Voice, Pursuit, Bide; Round usa 60 BP fijo en individuales porque solo
  dobla si otro Round lo llama en el mismo turno; Weather Ball usa 50 BP fijo, Terablast 80 fijo); los
  movimientos da├▒inos con `basePower: 0` pendientes (Bide, L3) siguen fallando con `nobp`; efectos `onHit`/`onTry` no implementados (adem├ís de los cubiertos por M1l-c ÔÇöRest, Sleep Talk, Snore, Dream Eater, Pain Split, Belly Drum, Haze, Clear Smog, Heal Bell/Aromatherapy, Wish, Healing Wish y Lunar DanceÔÇö, M1l-f ÔÇöClangorous Soul/Fillet Away/Spectral Thief/Poltergeist/Sappy SeedÔÇö y M1l-e ÔÇöSucker Punch/Upper Hand/Thunderclap/Focus Punch/Fake Out/First Impression/Mat Block/pivotes/phazingÔÇö; y de
  curar/despertar de Smelling Salts/Wake-Up Slap, Steel Roller/Aurora Veil y la rotura de pantallas), efectos de secundarios con `volatileStatus` distinto de
  confusi├│n/flinch (p. ej. TrampaÔÇª), `secondaries[]` con `onHit` propio (Spirit Shackle va por id en M1l-f), otros
  `onBasePower`/condiciones no listados, modificadores de peso por habilidad/objeto, ni el reinicio de etapa
  de t├│xico al salir est├í validado contra Showdown; drenaje y retroceso no se aplican si el golpe decide el
  combate (regla del plan M1c; Showdown s├¡ los aplica). En clima/terreno, Cloud Nine/Air Lock no suprimen el
  clima y el desempate de velocidad entre habilidades de clima, semillas o residuales no consume RNG
  (Showdown baraja con `PRNG.shuffle`; en particular, con dos pantallas activas en el mismo lado Showdown
  baraja los handlers de `ModifyDamage`, algo que el motor no hace: las sondas evitan consumidores de RNG
  posteriores en ese caso). El orden de residuales mantiene el agrupado por suborden de M1i (Mudar/Hidrataci├│n,
  Restos) en vez de ordenar por velocidad primero; los n├║meros coinciden en lo probado. Habilidades L1 (M1g2): la inmunidad natural a polvo cubre
  solo al tipo Planta (Overcoat sigue pendiente); las curas/estados de `RunUpdateCures` (Water Bubble, Thermal
  Exchange, Pastel VeilÔÇª) se ejecutan al entrar/cambiar/reemplazo/pivote y en el residual; `Speed Boost` usa
  `newlySwitched` como sustituto de `activeTurns`; Well-Baked Body emite `Failed abilityimmune` tambi├®n a +6
  (cosm├®tico); el orden de `ModifyDamage` mantiene defensor ÔåÆ atacante ÔåÆ objeto ÔåÆ pantallas. M1l-a:
  Max Guard se modela en M1k sobre el mismo stall (ver secci├│n M1k); Mat Block se modela en M1l-e (bloquea
  da├▒inos con `flags.protect`; los Z/Max lo atraviesan con bypassProtect ├ù0.25 y `-zbroken`; Explosion/Final Gambit/OHKO
  bloqueados por Mat Block respetan `selfdestruct always/ifHit`; Feint lo atraviesa porque no tiene `flags.protect` y
  adem├ís borra la sideCondition `matblock`); Quick/Wide Guard y Crafty Shield no se modelan (no se rompen con Feint); no se modelan Unseen Fist,
  Infiltrator (solo `flags.bypasssub`), Protective Pads ni las inmunidades de estado propias de escudos m├ís
  all├í de Ability/Type/estado existente; las condiciones de lado de Feint no aplican; el `Substitute` emitido
  como `Damage` text `substitute` es traza del motor (Showdown no dispara `Damage`); los `-end` silenciosos
  de escudos/stall al expirar son eventos `Volatile` del motor; M1l-b, M1l-c, M1l-d, M1l-e y M1l-f ya est├ín
  modelados (ver secciones M1l-b, M1l-c, M1l-d, M1l-e y M1l-f). Quedan fuera **Struggle** por falta de movimientos legales (si
  todos los movimientos quedan deshabilitados `BothChosen` devuelve false), **Contrary/Simple** (no modeladas:
  Curse no Fantasma usa `ApplyBoosts` normal), **Liquid Ooze** (no modelada: no convierte en da├▒o la curaci├│n de
  Leech Seed/drenaje), **Oblivious/Aroma Veil/Good as Gold** (no modeladas), **Infiltrator** (s├│lo
  `flags.bypasssub`), **Mental Herb/Shed Shell** (objetos no modelados), `trapped` de Mean Look/Block/Spider
  Web/Jaw Lock/Spirit Shackle/Thousand Waves/Octolock/Fairy Lock/No Retreat (M1l-f), **Baton Pass/Shed Tail**
  ya modelados en M1l-e (copia de vol├ítiles con reglas `noCopy` de Showdown, incluido Stockpile de M1l-d; ver secci├│n M1l-e),
  `partialtrappinglock` (no existe en Gen 9), la inmunidad Ghost de trampas parciales se limita a `IsTrapped`, y
  el criterio de Showdown de ganador en KO simult├íneo de equipos completos (el motor v0 deja `Winner() == -1`);
  los eventos `Failed`/`Volatile`/`Activate` de M1l-b son trazas del motor, no protocolo literal de Showdown
  (`-immune`/`-block`/`-activate ... move: ...`/`-start`/`-end`). Los objetos de main que interact├║an con
  Protect/Sustituto (Protective Pads, Unseen Fist/Infiltrator no modelados; Covert Cloak no filtra los
  secundarios lanzados contra un sustituto; King's Rock/Razor Fang s├¡ consumen su tirada contra el sub sin
  aplicar flinch; Big Root multiplica el drenaje con da├▒o capeado; Banda Focus tira Random(10) tambi├®n en
  retroceso al sub). Limitaciones M1l-c: `Contrary`/`Simple` no modeladas para Belly Drum, `PP Ups` (Lunar
  Dance restaura al PP base del motor), quirk de Wish en el turno 255 replicado con `turnCount % 256`, empates de
  velocidad en Wish simultaneo sin `PRNG.shuffle`, Rest con Sweet Veil/terreno emite `Failed statusimmune`
  (cosmetico), en dobles activos Soundproof/Sap Sipper bloquearian aliados en Heal Bell/Aromatherapy, y el orden
  entre slotConditions onSwitchIn (`healingwish`/`lunardance`/`healreplacement`) se conserva por insercion pero
  instantaneas v1 antiguas sin `slotConditions.order` usan el orden canonico healingwish/lunardance/healreplacement;
  Memento (`selfdestruct: "ifhit"`) sigue sin modelar.
- **Serializaci├│n y restauraci├│n (M1n-a):** `Battle::Serialize()` / `Battle::Restore(data, json, rng[, allowDataMismatch])`
  con esquema JSON `cellzero.battle` v1 (claves ordenadas, `CcJson::JsonToString` compacto o `pretty`, determinista;
  `engine.showdown` == `CcData::showdownVersion` le├¡do de `meta.json`, y `dataHash` cuando exista ÔÇö pendiente de
  M1n-b). Incluye todo el estado mutable de `Battle`/`SideConds`/`BattlePokemon`: equipos, activos, `chosen`
  (kind/index + gimmick Mega/Z/Tera/Dynamax y teraType), `pendingGimmick[2]`, cupos `megaUsed`/`dynamaxUsed`/
  `teraUsed`/`zMoveUsed`, turno, ganador, clima (incl. climas extremos persistentes `desolateland`/`primordialsea`/
  `deltastream` con `extremeWeatherSource` y `weatherTurns` 0) y terreno con turnos, trampas con capas y orden
  (incl. `gmaxsteelsurge`), pantallas con turnos, efectos G-Max por lado (`gmaxwildfire`/`gmaxvinelash`/
  `gmaxcannonade`/`gmaxvolcalith`, `gmaxsteelsurge`, `healreplacement`, `tailwindTurns`), condiciones de ranura M1l-c
  por lado (`slotConditions`: `wish{active,heal,startingTurn,wisher}`, `healingWish`, `lunarDance` y `order` con el
  orden de insercion de slotConditions onSwitchIn `healingwish`/`lunardance`/`healreplacement`; opcionales con
  default vacio y validados rango/coherencia), pivote pendiente con
  `pivotRemaining` como `{side,index,activeMove}` (se serializa el `ActiveMove` completo ÔÇö `MoveData` con copia
  modificada Z/Max/Tera/Sheer Force, incluidos `ohko` (`""`/`"true"`/`"ice"`) y `selfdestruct` (`""`/`"always"`/`"ifhit"`
  en min├║sculas, convenci├│n de `CcData`; round-trip exacto) y campos M1l-e (`selfSwitchKind`, `forceSwitch`,
  `slotCondition`, `priorityCharge`, `beforeMove`, `callsMove`) ÔÇö y se acepta tambi├®n el formato v1 anterior `[side,slot]`),
  `pendingMove`/`turnMoveResult` (0..3, con 3 = NOT_FAIL)/`actionSelfSwitch`, `pendingMoveIdx[2]`,
  `actionSelfSwitchKind`/`actionSelfSwitchMoveId`, `queueWillAct`, `pivot.kind`/`pivot.moveId` y `sides[].matBlock`
  (M1l-e), `fairyLockTurns`/`faintedThisTurn[2]`/`faintedLastTurn[2]` (M1l-f), `partyOrder[2]`
  (orden `side.pokemon` de Beat Up, opcional con default `[active, resto en orden]`; validado como permutaci├│n con
  `partyOrder[0] == active`), y los **106 campos de cada Pok├®mon**: 25 base + 11 de M1g2/M1h3/M1h4 + 12 de M1l-a
  (`sub`=subHp, `protectKind` incluido `maxguard`, `stallTurns`/`stallCounter`, `lastMoveId`, `activeTurns`, `leechSeed`,
  `partialTrap*`) + `lastTurnMoveSucceeded` (M1l-a, revisi├│n be5ea74; ├®xito real del movimiento anterior para
  Metronome, opcional con default false) + 11 de M1l-b (`cursed`, `tauntTurns`, `encoreMoveId`/`encoreTurns`,
  `disableMoveId`/`disableTurns`, `torment`, `imprison`, `perishTurns`, `yawnTurns`, `destinyBond`) + 12 de M1l-d
  (`stockpileLayers`/`stockpileDefDebt`/`stockpileSpdDebt`, `counterArmed`/`counterDamage`/`counterHasTarget`,
  `mirrorCoatArmed`/`mirrorCoatDamage`/`mirrorCoatHasTarget`, `lastDamagedByDamage`/`lastDamagedByThisTurn`,
  `flingPending`) + 10 de M1l-f (`boundTrapMove`/`boundTrapSourceSide`/`boundTrapSourceTeam`,
  `octolockMove`/`octolockSourceSide`/`octolockSourceTeam`, `noRetreat`, `gastroacid`, `statsLoweredThisTurn`,
  `sideFaintedLastTurn`) + 5 de M1l-e (`activeMoveActions`, `focusPunch`, `focusPunchLost`, `chillyPrepare`,
  `forceSwitchFlag`) + 19 de M1k (`baseSpeciesId`, `megaFormId`, `teraType`/`teraTypeActive`/`terastallized`, `megad`,
  `primal`, `gigantamaxFactor`, `dynamaxed`/`dynamaxTurns`/`dynamaxLevel`/`baseMaxHp`, `stellarBoosted[19]`,
  `gmaxChiStrikeLayers`, `followMe`, `tailwind`, `lastMoveBaseId`/`lastMoveWasZ`/`lastMoveWasMax`), m├ís el estado
  del RNG externo (`Prng`: estado de 64 bits en hex de 16; `ScriptedRng`: cola restante + overdraws; un
  `IBattleRng` sin `Get/SetRngState` hace fallar `Serialize` con ┬½RNG no serializable┬╗). `events` no se serializa
  (`Events()` vac├¡o tras `Restore`). Todos los campos nuevos se leen como **opcionales con default** (compatibilidad
  v1; un Pok├®mon normal sin gimmick reconstruye `baseSpeciesId`/`teraType`/`baseMaxHp`/`dynamaxLevel` por defecto).
  Validaci├│n estricta con `std::runtime_error` (`SaveState v1: ruta: motivo`): formato/versi├│n, motor, coherencia
  de ganador/PS/orden/stall/tera/dynamax/baseMaxHp/extremeWeatherSource/pivot/partyOrder/slotConditions, rangos e ids existentes en
  (M1l-d: `stockpileLayers` 0..3, deudas -3..0 con `-deuda <= capas` y 0 si capas 0, `*HasTarget` exige `*Armed`,
  `lastDamagedByDamage` 0 si `!lastDamagedByThisTurn`, da├▒os 0..1e8, bools estrictos)
  `CcData` (especies, movimientos, habilidades, objetos, tipos Tera, escudos, `protectKind`, etc.); campos
  desconocidos ignorados; RNG externo intacto si falla. Tests: `json_dump_roundtrip`, `prng_state_get_set`,
  `rng_state_roundtrip`, `save_initial_and_determinism`, `save_roundtrip_prng_continues_identically`,
  `save_roundtrip_scripted_continues_identically`, `save_roundtrip_preserves_all_fields`,
  `save_roundtrip_mid_choice_and_replacement`, `save_roundtrip_probe_pivot`, `save_roundtrip_after_end`,
  `save_roundtrip_m1l_substitute_and_protect`, `save_roundtrip_m1k_gimmicks` (Mega Garchomp, Z Psychic, Tera
  Charizard, G-Max Wildfire + Dynamax + Max Guard, Groudon-Primal/Desolate Land + Tailwind),
  `m1n_m1le_roundtrip_and_corruption` (Focus Punch preparado, Mat Block activo, pivote Baton Pass con acci├│n rival
  pendiente y Revival Blessing con `NeedsRevivalChoice`; compatibilidad v1 sin `pendingMoveIdx` y corrupci├│n),
  `save_roundtrip_m1l_d_state` (StockpileÔåÆSpit Up, Beat Up con `partyOrder` cambiado y pivote pendiente con
  Explosion/OHKO tras restaurar), `m1lf_serialization_roundtrip` (M1l-f: trapping/Octolock/No Retreat/Fairy Lock,
  Retaliate, `statsLoweredThisTurn` con pivote, `gastroacid` y corruptos), `save_roundtrip_m1lc_sleep_and_slots`
  (Wish activo + Snorlax dormido con Sleep Talk + cola de ScriptedRng; Healing Wish y Lunar Dance activos con
  reemplazo pendiente) y `save_restore_rejects_invalid` (211 tests, 12.305 comprobaciones; 17 tests de serializaci├│n).
  Revisi├│n fresca M1n-a (corregido): los 12 campos de M1l-d, los 10 de M1l-f y los 5 de M1l-e, `partyOrder`,
  `MoveData.ohko` y `selfdestruct` (canonico en minusculas `always`/`ifhit`; se acepta el `ifHit` historico
  canonicalizandolo) del pivote se serializan como opcionales con default y con tests de continuaci├│n; M1l-c a├▒ade
  `slotConditions` por lado con `order` (opcional con default y casos corruptos en `save_restore_rejects_invalid`).
  `--roundtrip` del arn├®s disponible (`p0 --cases 10 --seed 20261222 --roundtrip` OK). Esquema, inventario y
  decisiones en `docs/superpowers/plans/2026-12-22-m1n-serializacion.md`.
- **Dobles y triples (M1m, fusionado con M1k/M1l-a/M1l-b/M1l-c/M1l-d/M1l-e/M1l-f/M1n-a/be5ea74):** formatos
  `Format::Singles`/`Doubles`/`Triples` (`BattleFormat` alias), constructor `Battle(data, format, team1, team2, rng)`,
  `active[2][3]` con índices de equipo **estables** (no se reordena `team[]`) y `SlotRef{side,slot}`; API multi-ranura
  (`Active/Get/Mutable/ActiveIndex(side,slot)`, `SlotOfTeamIndex`, `BenchIndices`, `NeedsReplacement(side,slot)`,
  `ChooseMove(side,slot,...targetSide,targetSlot)`, `ChooseSwitch(side,slot,teamIndex)`, `ChooseReplacement`,
  `ChooseShift`, `HasChosen(side,slot)`, `SideReady`, `AllChosen`); las sobrecargas singles (slot 0) siguen
  intactas y el camino singles conserva sus eventos/RNG. `Event` añade `slot`/`otherSlot`/`targetSlot` y tipos
  `Swapped`/`Activated` (todos los eventos de `ResolveActionSlot`/multi llevan su ranura).
  **Arquitectura de la fusión:** una sola ruta single-target `ResolveActionSlot(user,target,idx,am)` compartida por
  el wrapper singles `ResolveAction` (slot 0) y multi; el daño usa `CalcDamageEx`/`DamageContext` extendido con
  `MultiCalcContext` (spread ×0,75, Helping Hand, Battery/Power Spot/Steely Spirit de aliados, Plus/Minus, Friend
  Guard por aliado), `ActiveMove` (Z/Max/Tera/Sheer Force/ignoreAbility) y los escudos/sustituto de M1l-a;
  `ResolveQueuedMove` resuelve objetivos y despacha a single-target, `BeforeMoveChecksMulti` (con los BeforeMove de
  M1l-b: Disable/Taunt/Imprison/Destiny Bond/Encore, `activeMoveActions` por intento y `EffAbility`) para
  spread/multi-estado, `ExecuteSpreadDamage` (TryHit/Telepathy/absorciones/tipo/polvo/precisión por objetivo,
  escudos/sustituto por ranura, roll-all-then-apply, Dragon Darts `smartTarget`, selfDrops/secondaries/
  DamagingHit/drenaje/retroceso/Life Orb/Shell Bell/Throat Spray por objetivo, Mat Block, efectos Max/Z/Tera-Stellar)
  o `ExecuteMultiStatus` (boosts/estado/volátil/curación con precisión e inmunidades por objetivo). `Step()` singles
  intacto; `StepMulti()` para dobles/triples: cambios 103 → gimmicks 104 Mega/Ultra → 105 Dynamax/G-Max → 106 Tera →
  `priorityCharge` 107 (Focus Punch `Prepare`/Chilly Reception por ranura y velocidad) → movimientos 200 con
  `BuildActiveMove`/`ActiveMove`, cola con prioridad/velocidad/shuffle Fisher-Yates, `pendingMove`/`pendingMoveIdx`
  por ranura, `queueWillAct` (Mat Block), re-sort dinámico Gen 8/9, pivotes multi (`pivotQueue`, `pivotSlot`,
  `pivotKind`/`pivotMoveId`: U-turn/Volt Switch/Flip Turn/Parting Shot/Teleport/Chilly Reception/Baton Pass/Shed
  Tail/Revival Blessing), `ResolveForceSwitches`/`DragInSlot` (phazing), Shift order 200, auto-centro de triples,
  reemplazos por ranura (`StepReplacementMulti`, con `slotConditions` onSwitchIn antes de trampas/Primal/habilidad/
  semilla, `newlySwitched=false`, `activeTurns=1` y Update), residual/Update sobre N activos (clima, G-Max por lado,
  Grassy, Shed Skin/Hydration/Healer, Restos/Black Sludge, Leech Seed, estado, Curse, trampas parciales/Octolock,
  Taunt/Encore/Disable, Yawn/Perish Song/Destiny Bond, Wish por ranura orden 4, escudos/stall, Dynamax, Fairy Lock y
  `FinishTurn` por activo con `faintedLastTurn`/`faintedThisTurn` y `NoteFaint` por ranura). `pendingGimmick[2][3]`
  se consume y limpia en `StepMulti`; `pendingMove[2][3]`/`pendingMoveIdx[2][3]`/`turnMoveResult[2][3]`,
  `lastMoveTarget*`, `lastTurnMoveSucceeded` y `lastTurnMoveFailed` por Pokémon (`SwapPositions` transfiere el
  resultado de turno al cambiar de ranura).
  **Adaptación multi-ranura de main:** **M1l-b** por ranura (`IsTrapped(side,slot)`, `IsSeeded`, `IsCursed`,
  `PartialTrapTurns`, `IsTaunted`, `IsEncored`, `IsDisabled`, `HasTorment`, `HasImprison`, `PerishTurns`,
  `YawnTurns`, `HasDestinyBond`, con sobrecargas legacy `(side)`): Leech Seed guarda `leechSeedSourceSide/Slot`
  (cura la ranura del sembrador y no drena si esa ranura está vacía/caída), Curse/trampas parciales (fuente por
  `partialTrapSourceSide/Team` → limpieza al salir la fuente), Taunt/Encore/Disable/Torment/Imprison/Yawn/Perish
  Song/Destiny Bond con legalidad `IsValidMoveChoice` y `BeforeMove`/`OverrideAction` (Encore) por ranura; `Curse`,
  `Perish Song` (todos los activos), `Destiny Bond` (incluido contra daño spread: activa y debilita al atacante si no
  está Dynamaxed) y residuales 8/12/13/15/16/17/23/24 sobre `ActiveSlots`; `ClearSwitchVolatiles` incluye todos los
  volátiles M1k/M1l-a/M1l-b/M1l-c/M1l-d/M1l-e/M1l-f/M1m. **M1l-c** por ranura/equipo: Rest/Sleep Talk/Snore/Dream
  Eater/Pain Split/Belly Drum/Clear Smog/Heal Bell/Aromatherapy/Haze se resuelven en `ResolveActionSlot` (objetivo
  único/self/all/allyTeam) con dormir, `called` y PP de la ranura; `wishSlot[2][3]`, `healingWishSlot[2][3]`,
  `lunarDanceSlot[2][3]` y `slotConditionOrder[2][3]` guardan y consumen cada slotCondition en su ranura (Wish cura
  a la ranura al final del residual siguiente; Healing Wish/Lunar Dance al entrar en esa ranura antes de trampas);
  `healreplacement` es de lado y se añade al orden de todas las ranuras activas del bando. **M1l-d** por
  ranura/objetivo: OHKO/Counter/Mirror Coat/Metal Burst/Comeuppance (retarget al último atacante real
  `lastFoeAttackerSide/Slot`, registrado en `RecordFoeDamage` por ranura), Endeavor/Super Fang/Ruination/Nature's
  Madness/Psywave/Final Gambit/Explosion/Self-Destruct/Misty Explosion (selfdestruct `always` en spread: el usuario
  cae antes de precisión/objetivo y el daño resolve a todos los adyacentes, aliado incluido; `CheckWinner` tras la
  acción), Beat Up con `partyOrder` (activos al frente, swaps al cambiar), Present/Fling/Natural Gift/Stockpile/Spit
  Up/Swallow por ranura; `RecordFoeDamage` por slot. **be5ea74:** `lastTurnMoveSucceeded` por ranura (Metronome),
  `DamageContext.hitSubstitute`/`applySubMoveEffects` en daño fijo/normal contra sustituto, `shieldContact`,
  Intimidate/Supersweet Syrup contra sustituto por rival adyacente (`Failed "immune"`), `subHits` para Globo
  Helio/Steel Roller al golpear al sustituto y `lastMoveId` en notarget. **M1l-e** por ranura: pivotes con pausa y
  reanudación multi (incluidos `pivotKind`/`pivotMoveId`, Baton Pass/Shed Tail con `copyvolatile`/`shedtail` y
  Revival Blessing con `NeedsRevivalChoice`/`ChooseSwitch` que revive un debilitado de la banca sin cambiar de
  activo), phazing (`Roar/Whirlwind/Dragon Tail/Circle Throw` marcan `forceSwitchFlag` por ranura y
  `ResolveForceSwitches`/`DragInSlot` arrastra con `Random(n)` sólo la ranura objetivo), `Sucker Punch`/
  `Thunderclap`/`Upper Hand` leen `pendingMove`/`pendingMoveIdx` del rival por ranura, Focus Punch con
  `priorityCharge` y `lostFocus` al recibir daño rival, Fake Out/First Impression con `activeMoveActions`,
  Mat Block en `sides[].matBlock` (bloqueo NOT_FAIL en single-target y en daño spread) y reordenación de
  `[notarget]` en `ResolveQueuedMove`. **M1l-f** por ranura: trapping (`boundTrap*`, `noRetreat`, Octolock,
  Fairy Lock, `IsTrapped(side,slot)`, `ReleaseBoundTrapsFrom`), `statsLoweredThisTurn`/`faintedThisTurn` y
  `sideFaintedLastTurn` por Pokémon/lado, `IsTrapped`/`AddBoundTrap`/`ClearPositiveBoost`/`Gastro Acid` con
  `EffAbility` en `ResolveActionSlot`, `BeforeMoveChecksMulti`, `ExecuteSpreadDamage`, `ExecuteMultiStatus`,
  `BuildMultiCalcContext` y helpers de entrada/residual; overrides de stats (`Foul Play`, `Body Press`, `Psyshock`)
  en `CalcDamageImpl`/`CalcDamageEx` compartidos; Knock Off/Trick/Switcheroo/Thief/Covet/Pickpocket/Poltergeist/
  Strength Sap/Core Enforcer/Sappy Seed y movimientos simples se resuelven por objetivo único/ranura; Sappy Seed
  aplica Leech Seed a la ranura golpeada. **Objetivos/redirección:** tablas `validTargetLoc` (`normal`, `any`,
  `adjacentAlly`, `adjacentAllyOrSelf`, `adjacentFoe`), `GetMoveTargets`/`RandomTarget`/`ApplyRedirection`
  (Follow Me/Rage Powder prioridad 1; Storm Drain/Lightning Rod prioridad 0; Rage Powder no redirige a inmunes a
  polvo), `smartTarget`/`tracksTarget`, `dance` y áreas `allAdjacent*`/`allies`/`all`/`foeSide`/`allySide`/
  `allyTeam`. **Habilidades/movimientos/objetos:** Intimidate a rivales adyacentes (+ Defiant/Competitive y bloqueos
  de bajada), Helping Hand, Telepathy, Friend Guard, Battery/Power Spot/Steely Spirit, Plus/Minus, Healer, Sweet
  Veil, Flower Veil, Storm Drain/Lightning Rod, Hospitality, Costar básico, Follow Me/Rage Powder, Dancer, After
  You, Instruct, Ally Switch (contador 3→9→27), Howl, Life Dew, Jungle Healing/Lunar Blessing, Heal Pulse, Decorate,
  Coaching, Aromatherapy/Heal Bell, Make It Rain/Diamond Storm, Snipe Shot/Dragon Darts, Safety Goggles/Overcoat
  contra polvo, protecciones/sustituto por ranura (M1l-a), Z/Max/Tera/Mega/Dynamax por ranura (M1k), teras
  pendientes por ranura.
  **Serialización M1n-a multi-ranura:** `Serialize()` emite, solo fuera de singles, el objeto opcional `multi`
  (`activePerHalf`, `active`/`chosen`/`pendingGimmick`/`pendingMove`/`pendingMoveIdx`/`turnMoveResult`/
  `replacementDone` por ranura, `slotConditions` por ranura con Wish/Healing Wish/Lunar Dance/orden,
  `partyOrder`, `pivotSlot`, `actionSelfSwitchSide/Slot`, `queue`/`pivotQueue` con `ActiveMove` completo y
  `effectOrderCounter`); cada Pokémon añade campos opcionales M1m (último objetivo, Helping Hand, Rage Powder/Follow
  Me, Ally Switch, `attackedByMask`, `lastFoeAttacker*`, origen de Leech Seed), M1l-c (`slotConditions`), M1l-e
  (`focusPunch`, `focusPunchLost`, `chillyPrepare`, `forceSwitchFlag` ya en el esquema) y M1l-f (`boundTrap*`,
  `octolock*`, `noRetreat`, `gastroacid`, `statsLoweredThisTurn`, `sideFaintedLastTurn`) y M1l-d; serializa además
  los campos raíz nuevos (`pendingMoveIdx`, `actionSelfSwitchKind/MoveId`, `queueWillAct`, `fairyLockTurns`,
  `fainted*`, `matBlock`, `pivot.kind/moveId`) y `MoveData` (`sleepUsable`, `noSleepTalk`, `charge`, `pseudoWeather`,
  `dance`, `smartTarget`, `tracksTarget`, `ohko`, `selfdestruct`, `selfSwitchKind`, `forceSwitch`, `slotCondition`,
  `priorityCharge`, `beforeMove`, `callsMove`). Las instantáneas singles v1 conservan exactamente las 32 claves/
  orden de main y **no** emiten `multi`; `Battle::Restore` acepta v1 legacy (rellena defaults singles) y restaura
  dobles/triples con igualdad byte a byte de `Serialize()`, incluido un pivote a mitad de turno con `pivotQueue`
  pendiente, Mega/Tera por ranura, elecciones con objetivo, Wish/Healing Wish/Lunar Dance por ranura, Focus
  Punch preparado, Mat Block activo, `NeedsRevivalChoice`, `gastroacid`, `boundTrap`/Octolock y volatiles
  M1l-b/M1l-d/M1l-e/M1l-f. **Tests/paridad:** 233 tests (211 de main + 22 M1m: 19 `m1m_*`/`doubles_*`/`triples_*` +
  `m1m_doubles_m1le_priority_pending_matblock_phazing`, `m1m_doubles_m1lc_wish_sleep_and_sleeptalk` y
  `m1m_doubles_m1lf_slots_and_roundtrip`; 12.949 comprobaciones, 0 fallos); `probe.cjs` con **1.143 escenarios**
  (1.101 de main + 42 `m1m_*`: 34 dobles `gen9doublescustomgame` + 8 triples `gen6triplescustomgame`), ejecución
  completa sin errores y los 42 `m1m_*` con `queueLeft` vacío (los 6 no vacíos son los 4 previos de main y los 2 de
  M1l-f `m1lf_octolock_ghost`/`m1lf_spectralthief_immune`); `runScenario` acepta el format string de main o
  `opts.formatid` multi, `turn.hp` objeto legado y `[side,slot,hp]`, `prep`/`bench`/`showpp`, instantáneas por
  ranura y `forceSwitch`/`requestState`/`logFull`. `random_battles.cjs --profile p0 --cases 10 --seed 20261222
  --roundtrip` OK (10/10, 94 comprobaciones Serialize/Restore).
  **Pendiente/fuera de M1m (multi documentado):** la ruta spread/multi-estado
  (`ExecuteSpreadDamage`/`ExecuteMultiStatus`) conserva su alcance M1m (M1l-a/M1l-b/M1l-d/be5ea74/M1k compartidos,
  `EffAbility`, Mat Block en daño spread y `NoteFaint` en debilitamientos multi) y no aplica por objetivo los hooks
  nuevos M1l-c/M1l-e/M1l-f/M1l-d que no sean de la ruta single-target (p. ej. drenaje/retroceso spread siguen
  usando `stats[StatHp]` en vez de `BaseMaxHp`, y `Sleep Talk`/`Dream Eater` llamados fuera de `ResolveActionSlot`
  no cambian a multiobjetivo); `ExecuteMultiStatus` no incorpora los `BeforeMove`/onTry de M1l-e (Fake Out/First
  Impression/Sucker Punch/Upper Hand/Focus Punch/Mat Block ya son objetivo único/self y van por
  `ResolveActionSlot`); `Beak Blast`/`Shell Trap` (`priorityCharge`) no modelados; empates de velocidad en handlers
  `eachEvent`/`priorityEvent`/`fieldEvent` fuera de cola/reemplazo/residual no se barajan exactamente como
  Showdown; `Wide Guard/Quick Guard/Crafty Shield`, `Acupressure`, `Floral Healing` multi (sí existe en single),
  `Dragon Cheer`, `Sky Drop`, freeforall/multi/rotación, `Supreme Overlord`/`Flower Gift` y `Costar` completo
  siguen fuera; los G-Max “a todos los rivales/aliados” se resuelven en individuales (no en spread multi); los
  eventos `Failed`/`Volatile`/`Activate` de M1l-b/M1l-d/M1l-e/M1l-f son trazas internas del motor (no protocolo
  literal de Showdown); los objetivos scripted de Counter/Mirror Coat/Metal Burst/Comeuppance se resuelven al último
  rival que hizo daño real en el turno. En singles siguen fuera `selfdestruct: "ifhit"` de Memento (no modelado),
  Bide, resto de habilidades/objetos/interacciones listados en las secciones anteriores.
- `game/tools/core_tests/.gitignore` ignora `bin/`; `game/tools/parity/.gitignore` ignora `.cache/`
  (la sonda instala `pokemon-showdown@0.11.11` ah├¡ si no se le pasa `SD_CACHE`).

## Datos del juego (v0, `game/CellZero/Data/`)

Generados por `game/tools/build_data/build_data.mjs` desde `pokemon-showdown@0.11.11` (mec├ínicas,
Dex `gen9`) y los CSV de PokeAPI (nombres oficiales ES). Regenerar y validar:

```powershell
node game/tools/build_data/build_data.mjs
node game/tools/build_data/check_data.mjs
```

- 19 tipos (tabla de da├▒o ya convertida a multiplicadores), **1.416 especies** (sin CAP/Custom;
  `nfe: true` en las 489 que pueden evolucionar, para Mineral Evoluci├│n),
  **951 movimientos** (con `sideCondition` en las 15 trampas/pantallas, `weather` en los 6 movimientos de
  clima, `terrain` en los 4 de terreno, `selfSwitch` en 9 con modo (`batonpass` `copyvolatile`, `shedtail`
  `shedtail`), `forceSwitch` en 4 (Roar/Whirlwind/Dragon Tail/Circle Throw), `slotCondition` en 4,
  `priorityCharge` en 4, `beforeMove` en 2, `callsMove` en 7, `breaksScreens` en Brick Break/Psychic Fangs/
  Raging Bull, `stallingMove` en 11 ÔÇöProtect, Detect, Baneful Bunker, King's Shield, Spiky Shield, Obstruct,
  Burning Bulwark, Silk Trap, Endure, Max Guard y Mat BlockÔÇö, `breaksProtect` en Feint/Phantom Force/
  Shadow Force/Hyperspace Fury/Hole, `nonGhostTarget` en Curse, `ohko` en los 4 OHKO y `selfdestruct` en 7
  ÔÇö`always` en Explosion/Self-Destruct/Misty Explosion, `ifHit` en Final Gambit/Healing Wish/Lunar Dance/MementoÔÇö,
  `sleepUsable` en Sleep Talk/Snore; el motor modela las 4 trampas, las 3 pantallas, los 5 climas, los 4 terrenos,
  los 9 `selfSwitch`, los 4 phazing, la familia Protect/Endure/Max Guard/Feint/Sustituto, Mat Block, M1l-b, M1l-c,
  M1l-d, M1l-e y M1l-f),
  **317 habilidades** (flags en `moves.json`: `contact` 277, `bullet` 26, `sound` 33, `punch` 24,
  `bite` 10, `pulse` 7, `slicing` 26 y `powder` 8, cargados en `MoveData` para M1g2 y validados en
  `check_data`; `protect` en 686 y `bypasssub` se cargan adem├ís para M1l-a/M1l-e, `stallingMove`/`breaksProtect`/
  `nonGhostTarget` se exportan y validan, y `nosleeptalk`/`charge` se leen para Sleep Talk),
  **25 naturalezas**, **581 objetos** (`isBerry` 77, `isGem` 18, `boosts` 13, `itemUser`, `fling` en 488 y
  `naturalGift` en 77 para M1l-d), **1.416 learnsets** (set completo por herencia) y **1.416 learnLevels**
  (niveles de subida; 0 = evoluci├│n); `growthRate` y `baseExp` Gen 9 en todas las especies.
- Nombres EN + ES en todo; `meta.json` lleva `esFallbacks`: 0 especies base sin ES, 47 formas
  compuestas (base + forma), 33 movimientos G-Max sin nombre ES en PokeAPI (se quedan en EN),
  4 habilidades y 18 objetos sin ES en PokeAPI.
- La cach├® (`.cache/` con la npm de Showdown y los CSV) est├í ignorada por git.

## Medidas M0 (21/12/2026, este PC: RTX 4070 Laptop, 16 GB RAM, 16 hilos)

**MCP en `CellZero`** (editor abierto con `-nosplash -unattended`, luego cerrado):
- Puerto MCP 8000 escuchando a los **8 s** de lanzar.
- `list_toolsets` ÔåÆ **162 l├¡neas** de toolsets disponibles (EditorActor, UMG, FileSystem, ConsoleSubsystem,
  SceneCapture, AutomationTest, Perf, SlateInspector, Blueprint, ShellÔÇª), solo con `ModelContextProtocol`
  en el `.uproject` (no hace falta `AllToolsets`).
- `describe_toolsets(["Engine.ConsoleSubsystem"])` ÔåÆ 5 herramientas reales (Get/SetCVarValue, SearchCVars,
  SearchConsoleCommands, RunConsoleCommand).
- Editor en reposo (mapa Entry): **Working Set 3.441 MB / Privado 3.813 MB**, CPU 39,5 s; al cerrarlo
  la RAM libre del sistema pas├│ de 2,6 GB a 6,1 GB.

**Arena `-game` (sin cocinar; modo desarrollo, no es el juego final):**
- **DX12 (SM6)**: funciona; ventana en ~8 s; captura `-arenashot` en 68,7 s de reloj en fr├¡o (incluye
  compilaci├│n de shaders en el worktree); en r├®gimen Working Set ~2,6 GB / Privado ~3,1 GB.
- **Vulkan (`-vulkan`)**: el motor avisa que este proyecto no tiene datos Vulkan SM6
  (┬½User requested RHI 'Vulkan' but that is not supported by this project's data. Defaulting to
  Feature Level 'SM5'┬╗), carga `VulkanRHI` (Async Compute y Wave Ops OK en la RTX 4070) pero se queda
  colgado tras ┬½Running DelayedAutoRegister Phase ShaderTypesReady┬╗ m├ís de 4 minutos sin abrir ventana
  ni sacar captura (se mat├│ a los 240 s).
- **Decisi├│n: DX12 SM6 por defecto** (la ruta que funciona y la principal de Unreal en Windows). Vulkan
  no aporta y adem├ís pierde SM6; se puede revisar m├ís adelante si interesa.

## Notas de esta m├íquina

- Faltaba el Windows SDK; se instal├│ `Microsoft.WindowsSDK.10.0.26100` con winget.
- El UHT de UE 5.9 fallaba con ┬½Two headers with the same name is not allowed┬╗ por dos cabeceras
  `CustomizableObjectSkeletalMesh.h` dentro del plugin Mutable del motor (pasaba hasta con la
  plantilla `TP_Blank`). Se renombr├│ la interna de `MutableRuntime` a
  `CustomizableObjectSkeletalMeshInternal.h` (e includes actualizados) en
  `Engine\Plugins\Mutable\Source`; copia del original en `%TEMP%\opencode\ue59_workaround\`.
  Es reversible y no afecta a CellZero (no usamos Mutable).
- `CellZero.uproject` activa `ModelContextProtocol` (MCP) y desactiva `Mutable`/`MutableAgentSkills`.
