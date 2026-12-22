# CellZero â€” motor de combate de PokÃ©mon Cell Zero (Unreal Engine 5.9)

Estado: **M0a** â€” esqueleto del proyecto C++ y **arena de pruebas de combate** generada por cÃ³digo.
La arena es provisional (suelo de rejilla, dos plataformas, sol/cielo y cÃ¡mara fija de combate);
no es la arena final del juego.

- DiseÃ±o: `../../docs/superpowers/specs/2026-12-21-motor-combate-design.md`
- Plan de este trozo: `../../docs/superpowers/plans/2026-12-21-m0-arena-pruebas.md`
- Captura: `../../docs/arena_pruebas.png`

## Requisitos

- Unreal Engine **5.9** en `C:\Program Files\Epic Games\UE_5.9`
- VS 2022 Build Tools (MSVC 14.44) y **Windows SDK** 10.0.22621 o superior (10.0.26100 recomendado)
- PowerShell

## Comandos (PowerShell)

Compilar el mÃ³dulo del editor:

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" CellZeroEditor Win64 Development -Project="C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" -WaitMutex -FromMsBuild
```

Tests de automatizaciÃ³n (`CellZero.Arena.*`, 7 tests):

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Users\Javier\Projects\PokemonCellZero\game\CellZero\CellZero.uproject" '-ExecCmds=Automation RunTests CellZero.Arena' '-TestExit=Automation Test Queue Empty' -unattended -nopause -nullrhi -nosplash -log -stdout
```

Ver la arena en vivo (la coloca en el segundo monitor si existe):

```powershell
.\game\tools\launch_test_arena.ps1
```

Captura automÃ¡tica (pide la foto y sale solo a los ~4 s; queda en `Saved\Screenshots\WindowsEditor\`):

```powershell
.\game\tools\launch_test_arena.ps1 -Shot test_arena.png
```

TambiÃ©n se puede lanzar a pelo: `UnrealEditor.exe <uproject> -game -windowed -ResX=1280 -ResY=720`
(se cierra con Alt+F4). Unreal recentra la ventana unos segundos despuÃ©s de abrir; si se quiere
en el otro monitor, usar el script o moverla cuando ya estÃ© colocada.

## Estructura

- `Source/CellZero/Arena/TestArenaSpec.h/.cpp` â€” datos de la arena (`FTestArenaSpec`):
  suelo de rejilla de 90 m, dos plataformas (`PlayerPlatform` cerca a la izquierda,
  `EnemyPlatform` lejos a la derecha), cÃ¡mara fija (FOV 58), sol y intensidades.
- `Source/CellZero/Arena/TestArenaGameMode.h/.cpp` â€” `ATestArenaGameMode`: construye la arena al
  arrancar sobre `/Engine/Maps/Entry` con mallas y materiales `/Engine/*`, pone la cÃ¡mara como view
  target y lleva el modo `-arenashot=<archivo>`.
- `Source/CellZero/Tests/` â€” tests de automatizaciÃ³n (`CellZero.Arena.*`).
- `Config/DefaultEngine.ini` â€” mapa y GameMode por defecto, render ligero (DX12 SM6, sin Lumen,
  Nanite, ray tracing, VSM ni Mesh Distance Fields; FXAA; `t.MaxFPS=60`).
- `../../game/tools/launch_test_arena.ps1` â€” lanzador de la arena (opcionalmente en el monitor 2 o
  con captura).

## CellZeroCore (M1aâ€“M1j â€” C++ puro, sin Unreal)

`game/CellZero/Source/CellZeroCore/` es el nÃºcleo de reglas en C++20 estÃ¡ndar (sin headers de UE):
`CcJson` (parser JSON mÃ­nimo), `CcData` (carga `Data/*.json`), `CcBattle` (estadÃ­sticas Gen 9, tipos,
daÃ±o y combates individuales con equipos y cambios; RNG inyectable y eventos).

```powershell
# Compilar y pasar los tests (91 tests, 4.909 comprobaciones; usa MSVC via vcvars64)
.\game\tools\core_tests\build.ps1

# Sonda de paridad con Showdown real (RNG guionizado): saca los nÃºmeros dorados
node game\tools\parity\probe.cjs

# ArnÃ©s de paridad de batallas aleatorias (M1n-c): compila el runner C++ y ejecuta perfiles
.\game\tools\parity\build_runner.ps1
node game\tools\parity\random_battles.cjs --profile p0 --cases 100 --seed 20261222
node game\tools\parity\random_battles.cjs --profile all --cases 100 --seed 20261222
node game\tools\parity\random_battles.cjs --profile p0 --case 20261228 --cases 1   # reproducir un fallo
```

- **Cubierto:** carga de datos v0; stats Gen 9 (IV/EV/naturaleza); efectividad de tipos; fÃ³rmula de
  daÃ±o Gen 9 (base, crÃ­tico Ã—1,5, randomizer 85â€“100, STAB, tipos con resistencia 0,5Ã—/0,25Ã— truncando
  como Showdown â€”dos `/2` en doble resistenciaâ€”, quemadura; modificadores mitad-hacia-abajo);
  **equipos de varios PokÃ©mon** (cambios voluntarios antes que los movimientos, reemplazo obligatorio
  tras debilitarse sin gastar turno ni tiradas, ganador cuando cae el equipo entero; al salir se
  reinician boosts y etapa de tÃ³xico); turnos con prioridad/velocidad (etapas antes de la parÃ¡lisis
  Ã—0,5) y **empate de velocidad** con `Random(2)` (1 â†’ bando 1), PP, **inmunidad de tipo comprobada
  antes de la tirada de precisiÃ³n** (sin gastar tiradas), precisiÃ³n (`random(100) < precisiÃ³n tras etapas`), **crÃ­tico
  segÃºn `critRatio`** (`willCrit` fijo sin tirada; si no, `randomChance(1, [24,8,2,1])`), secundarios
  de estado (`random(100) < chance`, tirados tambiÃ©n si el golpe debilita), estados brn/par/psn/tox
  con inmunidades de tipo, parÃ¡lisis 25 % de no atacar, residuos en orden Showdown (veneno/tÃ³xico
  orden 9 antes que quemadura 10; a igualdad, el mÃ¡s rÃ¡pido; tÃ³xico = `max(PS/16,1) Ã— etapa`, tope 15)
  y boosts âˆ’6..+6 con objetivos resueltos para individuales (`self`/`allies`/`allyTeam`/
  `adjacentAllyOrSelf` â†’ usuario; `adjacentAlly` falla; resto â†’ rival); **estados y efectos (M1c):**
  sueÃ±o (`slp`: `Random(2,5)` turnos, se descuenta al intentar moverse y al llegar a 0 despierta y
  ataca), congelaciÃ³n (`frz`: 20 % `Random(5) < 1` de descongelarse; movimientos con `defrost` y
  golpes de tipo Fuego descongelan; Hielo inmune), confusiÃ³n (volÃ¡til: `Random(2,6)`; `Random(100) < 33`
  de golpearse con 40 BP fÃ­sico sin tipo, STAB, crÃ­tico ni quemadura (como `getConfusionDamage` de
  Showdown)), flinch (volÃ¡til de un turno), orden antes de moverse slp/frz 10 â†’ flinch 8 â†’ confusiÃ³n 3 â†’
  parÃ¡lisis 1; secundarios con `volatileStatus`/`boosts` al objetivo y `self.boosts` al usuario;
  `self.boosts` del movimiento (Close Combat, Overheatâ€¦) tira `Random(100)` siempre y respeta
  `self.chance` (Diamond Storm); un bloque `secondary: {}` vacÃ­o tambiÃ©n consume su `Random(100)`;
  descongelar al objetivo por tipo Fuego o `thawsTarget` (Scaldâ€¦) ocurre despuÃ©s del secundario;
  drenaje (`round(daÃ±o_real Ã— num/den)`, evento `Drain`), retroceso
  (`clamp(round(daÃ±o_real Ã— num/den), 1)`, evento `Recoil`) y curaciÃ³n (`heal`: falla con PS lleno,
  `round(maxHP Ã— num/den)`, evento `Heal`); daÃ±o fijo (`damage: "level"` o nÃºmero, sin crÃ­tico ni
  tirada de daÃ±o). Los movimientos de estado ignoran la inmunidad de tipo salvo `ignoreImmunity: false`
  (Onda Trueno). **Multi-golpe, `secondaries[]` y potencia variable (M1d):**
  - multi-golpe: nÃºmero fijo sin tirada de conteo, o `[2,5]` con `Random(20)` tras la precisiÃ³n y la
    muestra de Showdown (`<7`â†’2, `<14`â†’3, `<17`â†’4, si no 5); por golpe crÃ­tico (`Random(critMult)`) y
    daÃ±o (`Random(16)`); el bucle se corta al debilitar al objetivo (un solo `Faint`/`Winner`, sin
    tiradas de mÃ¡s); el daÃ±o real total alimenta drenaje/retroceso;
  - `secondaries[]`: una tirada `Random(100)` por entrada y golpe, en orden, se aplica si
    `roll < chance` (sin `chance` en los datos = 100); manda sobre `secondary` (Showdown trae ambos
    duplicados; `secondary` queda de respaldo si no hay `secondaries`). Con el objetivo debilitado se
    tiran igualmente y solo se aplica el `self` del secundario. Double Iron Bash y Twineedle tiran su
    secundario por golpe;
  - potencia variable: Low Kick/Grass Knot (peso del rival en hectogramos: â‰¥2000â†’120, â‰¥1000â†’100,
    â‰¥500â†’80, â‰¥250â†’60, â‰¥100â†’40, si no 20), Heavy Slam/Heat Crash (ratio de pesos â‰¥5â†’120, â‰¥4â†’100,
    â‰¥3â†’80, â‰¥2â†’60, si no 40), Stored Power/Power Trip (`20 + 20 Ã—` etapas positivas, incluidas
    precisiÃ³n/evasiÃ³n), Eruption/Water Spout/Dragon Energy (`floor(base Ã— PS/maxPS)`, mÃ­n 1) y Hard
    Press (fÃ³rmula exacta de Showdown con `floor(hpÃ—4096/maxHP)`, mÃ­n 1);
  - `selfBoost` (Scale Shot, Clanging Scales, Clangorous Soulblaze): se aplica al usuario una vez tras
    acertar el movimiento, sin tirada;
  - **precisiÃ³n/evasiÃ³n y multiaccuracy (M1e):** las etapas de precisiÃ³n/evasiÃ³n (`StatAccuracy`/
    `StatEvasion`, âˆ’6..+6, se reinician al salir) modifican la tirada como `hitStepAccuracy` de
    Showdown: `boost = clamp(precisiÃ³n,âˆ’6,6) âˆ’ clamp(evasiÃ³n,âˆ’6,6)` y de nuevo a âˆ’6..+6;
    `trunc(acc Ã— (3+boost)/3)` o `trunc(acc Ã— 3/(3âˆ’boost))`; `ignoreEvasion` (Sacred Sword, Chip Away,
    Darkest Lariat, NiHiLight) ignora la evasiÃ³n del rival e `ignoreDefensive` (los mismos cuatro)
    ignora las etapas de Def/SpD del objetivo; Toxic usado por un PokÃ©mon de tipo Veneno
    y los movimientos de estado con objetivo propio aciertan sin tirada; en los movimientos con
    `multiaccuracy` (Population Bomb 10 golpes, Triple Kick 10/20/30 BP, Triple Axel 20/40/60) el
    primer golpe usa esa fÃ³rmula y los siguientes la tabla multiplicativa de Showdown (4/3, 5/3, 2,
    7/3, 8/3, 3, sin truncar); cada golpe tira precisiÃ³n, crÃ­tico y daÃ±o, y el movimiento se corta al
    fallar o debilitar;
  - **callbacks de potencia con estado actual (M1e):** Hex/Infernal Parade Ã—2 si el objetivo tiene
    estado; Smelling Salts Ã—2 si estÃ¡ paralizado y lo cura tras el golpe; Wake-Up Slap Ã—2 si estÃ¡
    dormido y lo despierta tras el golpe; Facade Ã—2 si el usuario tiene estado distinto de sueÃ±o e
    ignora la reducciÃ³n de la quemadura; Flail/Reversal por PS (`ratio = max(floor(PSÃ—48/maxPS),1)`:
    <2â†’200, <5â†’150, <10â†’100, <17â†’80, <33â†’40, si no 20); Crush Grip/Wring Out (120 Ã— PS del rival,
    fÃ³rmula exacta de Showdown, mÃ­n 1); Gyro Ball `floor(25Ã—Vel rival/Vel usuario)+1` (tope 150);
    Electro Ball `floor(Vel usuario/Vel rival)` â†’ 40/60/80/120/150; Acrobatics Ã—2 sin objeto (en v0
    nadie lleva objeto: siempre 110 BP); Punishment `60 + 20Ã—` etapas positivas del rival (tope 200);
    Last Respects `50 + 50Ã—` aliados debilitados; Rage Fist `50 + 50Ã—` veces golpeado (`timesAttacked`,
    una por golpe recibido, tambiÃ©n de daÃ±o fijo; persiste al cambiar como en Showdown 0.11.11, tope
    350);
  - **estado de turno, felicidad y Trump Card (M1f):** Bolt Beak/Fishious Rend Ã—2 si el objetivo entrÃ³
    este turno (`newlySwitched`) o aÃºn no ha movido (`willMove`); Payback Ã—2 si NO se cumple ninguna
    de las dos; Avalanche/Revenge Ã—2 si el rival hizo daÃ±o al usuario este turno (`hitByFoeThisTurn`);
    Assurance Ã—2 si el objetivo ya recibiÃ³ daÃ±o este turno (`hurtThisTurn`, incluido el autogolpe de
    confusiÃ³n o el retroceso); Stomping Tantrum/Temper Flare Ã—2 si el movimiento del turno anterior
    fallÃ³ (`lastTurnMoveFailed`: fallo antes de moverse, precisiÃ³n, inmunidad, estado fallido, etc.);
    Return/PikaPapow/VeeveeVolley `max(1, floor(felicidadÃ—10/25))` y Frustration
    `max(1, floor((255âˆ’felicidad)Ã—10/25))` (felicidad por defecto 255); Trump Card segÃºn el PP restante
    tras gastar el uso (0â†’200, 1â†’80, 2â†’60, 3â†’50, restoâ†’40). Los iniciales no cuentan como
    `newlySwitched`, ni tampoco el que entra por reemplazo tras un debilitamiento (Showdown lo limpia
    en el `endTurn` de ese reemplazo); al cambiar se limpian los estados de turno; `timesAttacked` no.
    Los movimientos de estado sin efectos modelados (Splash, Celebrate, Protect, Sustitutoâ€¦) se tratan
    como Ã©xito sin efecto y no cuentan como movimiento fallido para Stomping Tantrum/Temper Flare; si
    un movimiento de estado con estado primario falla al aplicarlo (Toxic Thread sobre un objetivo ya
    envenenado, tras bajar Velocidad), cuenta como fallido aunque las etapas se apliquen. Los 22
    movimientos daÃ±inos con `basePower: 0` aÃºn sin soporte (Beat Up, Spit Up, OHKO, Counter/Mirror Coat,
    Endeavor, Super Fangâ€¦) fallan con `Failed "nobp"` tras la precisiÃ³n y sin crÃ­tico ni tirada de daÃ±o;
  - **evento `StatusCured`** al despertar, descongelarse (natural, `defrost`, Fuego/`thawsTarget`) o
    curarse con Smelling Salts/Wake-Up Slap;
  - **habilidades (M1g, primer lote de 34):** `BattlePokemon.abilityId` (id en minÃºsculas; vacÃ­o = sin
    habilidad). Stats/daÃ±o: Huge Power/Pure Power (Atk Ã—2), Guts (Atk Ã—1,5 con estado e ignora la
    quemadura), Technician (potencia â‰¤60 Ã—1,5), Adaptability (STAB Ã—2), Tough Claws (contacto Ã—1,3),
    Rock Head y Magic Guard (sin retroceso; Magic Guard tampoco recibe daÃ±o residual), Multiscale/Shadow
    Shield (Ã—0,5 a PS lleno), Filter/Solid Rock (Ã—0,75 a supereficaces), Thick Fat (Fuego/Hielo: stat
    ofensiva Ã—0,5), Fluffy (contacto Ã—0,5, Fuego Ã—2). Inmunidades por `onTryHit` antes de tipo y
    precisiÃ³n (sin tirada): Levitate (Tierra, en el paso de inmunidad de tipo), Water Absorb/Volt
    Absorb/Earth Eater/Dry Skin (inmunes y curan 1/4; Dry Skin ademÃ¡s Fuego Ã—1,25), Sap Sipper (+1
    Atk), Lightning Rod/Storm Drain (+1 SpA), Motor Drive (+1 Vel), Wonder Guard (solo pasan los
    supereficaces). Estados: Immunity (veneno), Limber (parÃ¡lisis), Water Veil (quemadura), Magma
    Armor (congelaciÃ³n), Insomnia/Vital Spirit (sueÃ±o), Own Tempo (confusiÃ³n e Intimidate); Natural
    Cure (cura al salir); Shed Skin (33 % al final del turno, antes de los residuales); Intimidate
    (al entrar, inicial o cambio: Atk rival âˆ’1). Cada habilidad se activa solo si `abilityId` coincide
    (sin habilidad por defecto asignada a la especie). Los modificadores de un mismo cÃ¡lculo se
    encadenan como `chainModify` (p. ej. Guts + Thick Fat); Thousand Arrows ignora la inmunidad de su
    tipo (Levitate y el 0 de Volador); las habilidades `onTryHit` solo actÃºan sobre objetivos rivales
    (Spikes, Rain Dance, Water Sportâ€¦ no las disparan); Intimidate en reemplazos simultÃ¡neos se
    dispara cuando ya han entrado ambos; `innerfocus`/`oblivious`/`scrappy` solo se modelan como
    inmunes a Intimidate;
  - **objetos (M1h, primer lote de 12):** `BattlePokemon.itemId` (id en minÃºsculas; vacÃ­o = sin objeto;
    se vacÃ­a al consumirse). Restos (cura `floor(maxPS/16)` al final del turno, orden 5 tras Shed
    Skin); Vidasfera (daÃ±o Ã—5324/4096 y retroceso `floor(maxPS/10)` tras golpear con daÃ±o, tambiÃ©n si
    debilita; lo bloquea Magic Guard; sin retroceso si falla); Cinta/Gafas/PaÃ±uelo Elegidos
    (Atk/SpA/Vel Ã—1,5; bloquean la ranura usada hasta cambiar; el PaÃ±uelo afecta a orden, Gyro/Electro
    Ball y desempates vÃ­a `EffectiveSpeed`); Chaleco Asalto (SpD Ã—1,5, prohÃ­be movimientos de estado);
    Mineral EvoluciÃ³n (Def/SpD Ã—1,5 si la especie tiene `nfe` propio: 489 especies; las formas no lo
    heredan, igual que en Showdown 0.11.11); Banda Focus
    (a PS lleno sobrevive con 1 PS y se consume); Cinta Experto (Ã—4915/4096 a supereficaces); Casco
    Dentado (al contacto, el atacante pierde `floor(maxPS/6)`, bloqueado por Magic Guard); Baya Zidra
    (cura `floor(maxPS/4)` al bajar a â‰¤ mitad y se consume; tambiÃ©n tras retroceso de movimiento,
    autogolpe de confusiÃ³n o daÃ±o residual); Baya Ziuela (cura estado o confusiÃ³n al instante y se
    consume). Los modificadores de objeto se encadenan con los de habilidad. `EffectiveSpeed` aplica
    primero el modificador del PaÃ±uelo Elegido (Ã—1,5 con `modify`) y despuÃ©s la parÃ¡lisis divide
    entre 2 truncando (como Showdown). Acrobatics solo dobla si el usuario no lleva objeto.
  - **clima y trampas de entrada (M1i):** `Battle::CurrentWeather()` / `WeatherTurnsLeft()` (`sun`, `rain`,
    `sand`, `snow`, `hail`) y `SideLayers(side, id)` (`stealthrock`, `spikes`, `toxicspikes`, `stickyweb`).
    Clima: Sunny Day, Rain Dance, Sandstorm, Snowscape y Hail (y las habilidades Drizzle/Drought/Sand
    Stream/Snow Warning) duran 5 turnos (8 con Heat/Damp/Smooth/Icy Rock del setter, tambiÃ©n si lo pone
    la habilidad; al entrar los lÃ­deres se resuelven por velocidad: el clima del mÃ¡s lento sustituye);
    repetir el mismo clima falla (cuenta como movimiento fallido) y otro clima lo sustituye. Residual
    orden 1: se descuenta la duraciÃ³n y al llegar a 0 termina sin tick (`Weather` text `none`); si sigue,
    `onWeather` de Dry Skin (lluvia cura 1/8, sol daÃ±a 1/8), Rain Dish e Ice Body (1/16 en lluvia /
    granizo o nieve) y Solar Power (sol daÃ±a 1/8) y daÃ±o de arena/granizo 1/16 trunc a no inmunes
    (arena: Roca/Tierra/Acero + Sand Veil/Sand Rush/Sand Force; granizo: Hielo + Ice Body/Snow Cloak;
    Magic Guard lo bloquea). DaÃ±o: el modificador de clima va tras `+2` y antes de crÃ­tico/tirada/STAB/
    tipos (sol Fuego Ã—1,5 y Agua Ã—0,5 con Hydro Steam Ã—1,5; lluvia Agua Ã—1,5 y Fuego Ã—0,5); arena SpD
    Ã—1,5 a Roca y nieve Def Ã—1,5 a Hielo (modify inmediato de prioridad 10, como Showdown) y despuÃ©s el
    objeto (Eviolite/Chaleco, `chainModify`) sobre el valor ya redondeado; Solar Power SpA Ã—1,5 en sol;
    Sand Force Ã—1,3 a Roca/Tierra/Acero en arena; Swift Swim/Chlorophyll/Sand Rush/Slush Rush Vel Ã—2
    encadenadas con Choice Scarf y luego parÃ¡lisis (tambiÃ©n en Gyro/Electro Ball); el sol impide
    congelar; Sand Veil/Snow Cloak modifican la precisiÃ³n numÃ©rica Ã—3277/4096 antes de las etapas en el
    primer golpe; en los golpes siguientes de `multiaccuracy` la tabla por etapas no trunca y el
    modificador de habilidad solo se aplica si el resultado es entero (67,5 no se toca; 54 â†’ 43).
    Thunder/Hurricane: lluvia = precisiÃ³n `true` (sin tirada, ignora evasiÃ³n), sol = 50; Blizzard:
    nieve/granizo = `true` (si no, 70). Trampas: Stealth Rock (daÃ±o `maxPS Ã— 2^typeMod / 8` con typeMod
    de Roca Â±6, trunc, mÃ­n 1; a todos salvo Botas Ligeras), Spikes (hasta 3: 3/24, 4/24 y 6/24 de PS
    mÃ¡x.), Toxic Spikes (hasta 2: 1 capa `psn`, 2 `tox`; un Veneno no volador las absorbe, Acero y Botas
    Ligeras las ignoran) y Sticky Web (Vel âˆ’1); Spikes/TSpikes/Web solo a no voladores (sin tipo Volador
    ni Levitate). Se aplican al entrar en su orden de creaciÃ³n y antes de la habilidad de entrada; al
    mÃ¡ximo fallan (movimiento fallido); Magic Guard bloquea el daÃ±o de SR/Spikes (no el estado de
    TSpikes ni la Vel. de Web) y las Botas Ligeras ignoran todo. Defog: evasiÃ³n âˆ’1 al rival y limpia
    las 4 trampas del lado rival y luego del propio (Spikes, TSpikes, Stealth Rock, Sticky Web); falla
    si no baja evasiÃ³n ni limpia nada. Rapid Spin (50 BP Normal, contacto): +1 Vel propio y tras
    golpear con daÃ±o limpia las 4 trampas del lado del usuario (tambiÃ©n si debilita; inmune Fantasma;
    si el atacante cae por Casco Dentado no limpia). DaÃ±o/curaciÃ³n de clima con mÃ­nimo 1 aunque
    `maxPS/16` o `/8` den 0 (nivel 1). Las bayas (Baya Zidra) se comprueban en el `Update` de Showdown,
    no entre daÃ±os: al final del lote de trampas + habilidad de entrada, tras el evento de clima
    completo y al terminar el residual (si el PokÃ©mon cae durante el lote, no come baya). En reemplazos
    simultÃ¡neos el orden de trampas/habilidades es por la velocidad de los que entran antes de las
    trampas (Sticky Web no cambia el orden) y por cada uno van sus trampas antes que su habilidad. (Las
    pantallas y Chilly Reception quedan cubiertas en M1j; Tailwind, Safeguard, Mistâ€¦ siguen siendo no-op
    con Ã©xito.)
  - **terreno, pantallas y Chilly Reception (M1j):** `CurrentTerrain()` / `TerrainTurnsLeft()` (`electric`,
    `grassy`, `psychic`, `misty`) y `SideLayers(side, "reflect"|"lightscreen"|"auroraveil")` (1/0; tambiÃ©n
    `SideConditionTurnsLeft`). `CalcDamage` recibe `FieldMods{terrain, reflect, lightScreen, auroraVeil}`
    (por defecto vacÃ­o): los modificadores de potencia de terreno van en `BasePower` en el orden de Showdown
    (Technician â†’ Tough Claws/Sand Force â†’ Dry Skin â†’ terreno â†’ `onBasePower` del movimiento) y las pantallas
    al final de `ModifyDamage` (despuÃ©s de habilidad/objeto; el crÃ­tico las ignora; Aurora Veil no apila con
    Reflect/Light Screen). Terreno: movimientos Electric/Grassy/Psychic/Misty Terrain y habilidades Electric/
    Grassy/Psychic/Misty Surge al entrar (tambiÃ©n en `Start`, cambios y reemplazos, en orden de velocidad;
    el lento sustituye): duran 5 turnos (8 con Terrain Extender del setter, tambiÃ©n con habilidad), repetir
    el mismo falla (sin RNG, cuenta como fallido) y otro lo sustituye reiniciando duraciÃ³n; una habilidad
    Surge con el mismo terreno activo no lo reinicia. Se descuenta en el residual orden 27,7 (termina sin
    tick). Efectos (requieren `IsGrounded`: sin tipo Volador ni Levitate): ElÃ©ctrico impide dormir a grounded
    (sin tirada de duraciÃ³n) y sube Ã—1,3 los movimientos ElÃ©ctricos de atacante grounded; Herboso cura
    `floor(maxPS/16)` mÃ­nimo 1 en residual 5,2 (antes de Mudar/HidrataciÃ³n 5,3 y Restos 5,4, tambiÃ©n el Ãºltimo
    turno), sube Ã—1,3 los movimientos Planta de atacante grounded y baja a la mitad Earthquake/Bulldoze/
    Magnitude si el defensor estÃ¡ grounded; PsÃ­quico hace inmunes a los grounded frente a movimientos de
    prioridad > 0 de rivales (antes de habilidades de inmunidad/tipo/precisiÃ³n, sin tiradas; no aplica a
    `self`/aliados; cuenta como fallo para Stomping Tantrum) y sube Ã—1,3 los PsÃ­quicos de atacante grounded;
    Niebla impide estados primarios y confusiÃ³n a grounded (sin tiradas de duraciÃ³n) y baja DragÃ³n Ã—0,5
    contra objetivos grounded. Movimientos: Rising Voltage Ã—2 BP si el objetivo estÃ¡ grounded y hay terreno
    elÃ©ctrico; Expanding Force Ã—1,5 con usuario grounded en psÃ­quico; Misty Explosion Ã—1,5 en niebla (el
    `selfdestruct: always` que debilita al usuario no se modela); Grassy Glide +1 de prioridad en herboso con
    usuario grounded; Terrain Pulse Ã—2 BP y cambia de tipo (ElÃ©ctrico/Planta/PsÃ­quico/Hada) si el usuario
    estÃ¡ grounded; Steel Roller falla sin terreno (antes de precisiÃ³n, sin tiradas; Stomping Tantrum siguiente
    dobla), con terreno 130 BP y limpia el terreno tras golpear (tambiÃ©n si debilita; no si es inmune);
    Psyblade Ã—1,5 en terreno elÃ©ctrico (sin exigir grounded); Raging Bull cambia de tipo en Tauros de Paldea
    (Lucha/Fuego/Agua); Magnitude se calcula con su `Random(100)` antes de precisiÃ³n (10/30/50/70/90/110/150
    BP) y sufre el Ã—0,5 de Grassy. Objetos: Terrain Extender (8 turnos) y Electric/Grassy Seed (Def +1),
    Psychic/Misty Seed (SpD +1), que se activan al entrar si el terreno coincide (prioridad âˆ’1, tras trampas
    y habilidad de entrada) y al cambiar el terreno con el PokÃ©mon activo (TerrainChange, activos por
    velocidad); como en Showdown 0.11.11 NO exigen grounded (un volador consume semilla) y se consumen
    aunque la etapa ya estÃ© a +6. Pantallas por lado: Reflect (fÃ­sico Ã—0,5), Light Screen (especial Ã—0,5) y
    Aurora Veil (ambos; falla sin nieve ni granizo activos), duran 5 turnos (8 con Light Clay del usuario),
    repetir la misma falla, se descuentan en el residual orden 26 (Reflect 1, Light Screen 2, Aurora Veil 10;
    el turno en que se ponen cuenta) y el crÃ­tico las ignora. Defog quita pantallas solo del lado rival (no
    las propias; no da Ã©xito por sÃ­ solo), trampas de ambos lados (sÃ­ da Ã©xito) y limpia el terreno (aunque
    el movimiento falle; no da Ã©xito por sÃ­ solo). Brick Break, Psychic Fangs y Raging Bull (`breaksScreens`)
    rompen Reflect/Light Screen/Aurora Veil del lado objetivo tras acierto e inmunidades, antes del daÃ±o (si
    fallan precisiÃ³n o el objetivo es inmune, no rompen). Chilly Reception pone nieve (5/8 con Icy Rock) y
    autoconmuta: con banca el movimiento tiene Ã©xito aunque la nieve ya estuviera activa, el turno se pausa
    (`NeedsPivotSwitch(side)`, solo ese bando elige con `ChooseSwitch`; `BothChosen` solo valida ese cambio),
    y el siguiente `Step()` introduce al nuevo activo (trampas, habilidad, semilla, Update), resuelve los
    movimientos rivales pendientes y cierra el turno (residual incluido, sin gastar tiradas de mÃ¡s ni contar
    otro turno); sin banca no pide cambio y falla si la nieve ya estaba activa (Stomping Tantrum siguiente
    dobla).
- **Paridad:** los nÃºmeros de daÃ±o/turno de los tests salen de `probe.cjs` ejecutando Showdown
  `0.11.11` real con cola de tiradas guionizada (p. ej. Pikachu L50 Truenoâ†’Blastoise L50: 60 con roll
  15, 72 con roll 0, 90 crÃ­tico; Surfâ†’Pikachu 76/91; Tackle de Snorlax quemado 15 vs 31; Mew Aerial
  Aceâ†’Aron 5; tÃ³xico a Blastoise 145â†’127â†’100; cambio a Pikachu recibiendo Tackle 83/110; KO y
  reemplazo con Blastoise/Snorlax L5; Stone Edge 1/8 crÃ­tico 154 vs 181; Bullet Seed 2Ã—14â†’207 y
  conteos 3/4/5â†’193/179/165; Double Kick 2Ã—34â†’167; Double Iron Bash 2Ã—33â†’169 + flinch; Twineedle
  2Ã—11 + psn + residualâ†’113; Fire Fang 35 + brnâ†’186 + flinch; Triple Arrows 96â†’139 + Def âˆ’1;
  Scale Shot 5 golpesâ†’165 + Def âˆ’1/Vel +1; Low Kick/Grass Knot 107/193; Heavy Slam/Heat Crashâ†’125 y
  Heavy Slam pequeÃ±o 213; Stored Power con Danza Espada 202 y con Coil (precisiÃ³n cuenta) 193; Power
  Trip 171; Eruption 150/175â†’128 BPâ†’190; Dragon Energy 150/175â†’128 BPâ†’190; Water Spoutâ†’183; Hard
  Press 185/235â†’78 BPâ†’143; Sand Attackâ†’Tackle con 75 de precisiÃ³n (raw 74 acierta / 75 falla); Double
  Team (+1 evasiÃ³n)â†’Tackle 75; Sacred Sword ignora evasiÃ³n (raw 99 acierta) e ignora la Def +1 de
  Coil (Mew 157); Toxic de Ekans (Veneno)
  sin tirada vs Mew con tirada; Triple Kick 3 golpesâ†’167 y fallo en el 2.Âºâ†’223; Triple Axel con +1
  evasiÃ³n: golpe 2 con 67,5 acierta con raw 67â†’149; Population Bomb 10 golpesâ†’125 y fallo en el 3.Âºâ†’213;
  Hex 65 BPâ†’130 (quemado 130 BPâ†’89); Infernal Parade 60â†’132 (quemado 120â†’92); Smelling Salts 140â†’60 y
  cura parÃ¡lisis; Wake-Up Slap 140â†’87 y despierta; Facade 70â†’132 y quemado 140â†’90 (sin reducir por
  quemadura); Flail/Reversal 100 BPâ†’181/127; Crush Grip/Wring Out 94 BPâ†’134/151; Gyro Ball 61 BPâ†’149
  y 150 BPâ†’113; Electro Ball 80 BPâ†’207 y 40 BPâ†’164; Acrobatics 110 BPâ†’176; Punishment 100 BPâ†’93; Last
  Respects con 1 aliado caÃ­do 100 BPâ†’130; Rage Fist 50 BPâ†’134 y con 2 golpes recibidos 150 BPâ†’51;
  Payback 100 BPâ†’Mew 93 (tambiÃ©n en turno 1 si el objetivo ya moviÃ³) y 50 BP contra cambio (Blastoise
  133); Bolt Beak 170â†’145 si el objetivo no ha movido, 85â†’140 si ya moviÃ³ y 170â†’Blastoise 26 al entrar
  cambiado; Fishious Rend 170â†’145; Avalanche 60â†’150 y 120â†’125 tras recibir Tackle; Revenge 60â†’163 y
  120â†’150; Assurance 60â†’125 y 120â†’59 tras el autogolpe de confusiÃ³n; Stomping Tantrum 150 BPâ†’155 tras
  fallo/inmunidad/flinch y 75 BPâ†’173 tras acierto; Temper Flare 150 BPâ†’155 tras fallo;
  Return/Frustration 102 BPâ†’180/234 con felicidad 255/0; PikaPapow 102â†’199; VeeveeVolley 1 BPâ†’234;
  Trump Card 40/50/60/80/200 BPâ†’220/202/180/152/82; Payback tras reemplazo 100 BPâ†’Blastoise 113 y
  Bolt Beak 85 BPâ†’84 (el reemplazo no queda `newlySwitched`); Splash o Protect y Stomping Tantrum â†’
  195 (75 BP), Swords Dance y Stomping Tantrum â†’155; Toxic Thread fallido (Vel âˆ’1, veneno falla) y
  Stomping Tantrum 150 BPâ†’Blastoise 43; Scald usado congelado (defrost) se autodescongelaâ†’Snorlax
  207; eventos `StatusCured` al despertar/descongelar/curar con su `moveId`; habilidades: Huge
  Power/Pure Power 192, Guts quemadoâ†’Mew 138/Snorlax 207, Technician 202 (Tackle) y 180 (Return),
  Adaptability 141, Tough Claws 207, Rock Head sin retrocesoâ†’100/235, Magic Guard 235/138, Multiscale
  y Shadow Shield 224, Filter y Solid Rock 103, Thick Fat 218, Fluffy 224/171, Levitate sin tiradas,
  Water/Volt Absorb y Earth Eater 135â†’193 (+58), Dry Skin 235/196, Sap Sipper/Lightning Rod/Storm
  Drain/Motor Drive +1, Wonder Guard bloquea Tackle y deja pasar Aura Sphere 2Ã—â†’179, Immunity/Limber/
  Water Veil/Magma Armor/Insomnia/Vital Spirit/Own Tempo, Natural Cure al cambiar, Shed Skin 235
  (cura) vs 221 (falla), Intimidate inicial/en cambio y Own Tempo inmune; Thousand Arrows a Levitate
  â†’138 y a Pidgeotâ†’111; Spikes/Rain Dance/Water Sport no disparan habilidades; Volt Absorb absorbe
  Thunder Wave; Fire Punch (Fuego+contacto) contra Fluffyâ†’195; Technician Low Kickâ†’169 y Flame
  Charge + Dry Skinâ†’184; Guts + Thick Fat encadenadoâ†’47 (Snorlax 188); objetos: Restos 213â†’227,
  Vidasfera 206/158 (KO: 158; fallo: sin retroceso; Magic Guard: 175/206), Cinta Elegida 138, Gafas
  Elegidas 188, PaÃ±uelo Elegido mueve primero a Snorlax (75) sobre Rhydon (60)â†’Rhydon 169, Chaleco
  Asalto 213/150, Mineral EvoluciÃ³n Pikachu 89, Banda Focus sobrevive a 1 y cae al siguiente golpe,
  Cinta Experto 72, Casco Dentado Mew 146 / Magic Guard 175, Baya Zidra 97â†’155 y Baya Ziuela cura
  Toxic y confusiÃ³n al instante; Acrobatics con Restosâ†’Snorlax 205 (55 BP); Pikachu-Alola con Mineral
  EvoluciÃ³nâ†’79/110 (no hereda `nfe`); Baya Zidra tras retroceso de Double-Edgeâ†’168 y tras quemadura
  residualâ†’151; Snorlax Vel 49 con PaÃ±uelo y parÃ¡lisis = 36 (73 â†’ 36), no 37). Clima y trampas (M1i):
  Rain Dance + Water Gun 22Ã—4 y luego 15; sol + Flamethrower 48Ã—4 y luego 32 (KO en T7); sol+Agua 7 / lluvia+Fuego 16;
  repetir Rain Dance falla (sin RNG) y Stomping Tantrum siguiente 150 BPâ†’155; arena Mew 165â†’135 en 4 ticks y
  Rhydon 180 inmune; arena + Restos + quemadura 165â†’155; nieve sin daÃ±o y Glalie 155â†’134; granizo Mew 165â†’135 /
  Snorlax 221â†’179; arena SpD Roca: Psychic a Rhydon 180â†’117 (sin arena 94); Hydro Steam en sol 192; Thunder y
  Hurricane: lluvia sin tirada de precisiÃ³n (196), sol 50 (raw 49 acierta / 50 falla); Blizzard 70 normal, sin
  tirada en nieve/granizo (196; con granizo 168), Hail 221â†’179; sol bloquea congelaciÃ³n (Ice Beam 203 sin frz);
  Sand Veil/Snow Cloak 100â†’80 (raw 79 acierta, 80 falla) e inmunidad a arena/granizo; lÃ­deres Drizzle (98) +
  Drought (50) â†’ sol (Snorlax 226, Blastoise 152); cambios con Drizzle/Drought/Sand Stream/Snow Warning activan
  clima antes del movimiento rival (Snorlax 205, 226; Mew 165; Glalie 134); Dry Skin lluvia 185â†’214â†’193 y sol
  235â†’206â†’127; Rain Dish 199/163; Ice Body 199/163 (inmune al granizo); Solar Power 206/177 y Swift a Mew 139;
  Hydration cura toxico en lluvia (235); velocidad Ã—2 (Swift Swim/Chlorophyll/Sand Rush/Slush Rush) cambia el
  orden en T2 (Rhydon 169â†’158 + evasiÃ³n +1); Sand Force Accelerock 221â†’155 y Tackle 155â†’113; rocas: Heat Rock
  (Agua 7Ã—7 y 15), Damp Rock+Drizzle (Dragonite 151â†’46 y 36), Icy Rock+Snow Warning (Blissey 302â†’124 y T9
  falla con 99), Smooth Rock+Sand Stream (Snorlax 221â†’137 y despuÃ©s estable); trampas: Blastoise con las 4
  (135 SR â†’ 116 Spikes â†’ psn â†’ 97; Vel âˆ’1) y Pidgeot solo SR (119), Spikes 3 capas/TSpikes 2 (116â†’107 tox),
  Veneno absorbe TSpikes (Gengar 119), Acero las ignora (Registeel 136), Volador y Levitate no las sufren,
  Snorlax con 1 capa 177 psn, SR por tipos (Charizard 77, Blastoise 135, Rhydon 169, Snorlax 206), Magic Guard
  (235 psn Vel âˆ’1), Botas Ligeras (235 limpio), SR repetido falla y Stomping Tantrum 155, trampas antes de la
  habilidad de clima (Snorlax 206â†’192 y Mew 165), Defog limpia ambos lados (evasiÃ³n âˆ’1; Snorlax 235 y 235),
  6 Defog a âˆ’6 y el 7.Âº falla (Stomping Tantrum 155), Rapid Spin Mew 144 + Vel +1 y limpia (Mew entra 175;
  tambiÃ©n con KO), Rapid Spin contra Fantasma falla y Mew entra con SR (154). RevisiÃ³n M1i: Rhydon con
  Eviolite o Chaleco en arena recibe Snipe Shot 180â†’24 (156; clima modify y luego objeto: sin arena 228);
  Triple Axel con Sand Veil: evasiÃ³n +1 raw 67 hace 3 golpes (Mew 124) y 68 falla el 2.Âº (166); evasiÃ³n +2:
  42 hace 3 (124) y 43 falla (166); Snow Cloak sin etapas: 71 hace 3 (124) y 72 falla (166); Volcarona 110/160
  con Baya Zidra y SR (80) + Spikes 3 (40) entra y cae sin comer baya (0/160 fnt), con solo SR queda en 70 y
  la consume; reemplazo simultÃ¡neo con Sticky Web en p1: Rhydon (Drizzle, Vel 60â†’40) entra antes que Snorlax
  (Drought, 50): Web â†’ lluvia â†’ sol (gana sol); nivel 1 con arena: Mew 13â†’12â†’9 en 4 ticks y Snorlax 14â†’13â†’10;
  Rain Dish con maxPS 14 cura 1 (12â†’13)). Terreno, pantallas y Chilly Reception (M1j): Electric Terrain
  repetido falla y Stomping Tantrum dobla (235â†’155); EV T1 dura hasta T5, Grassy T3 sustituye y termina T7;
  Grassy Surge + Terrain Extender del lento gana a Electric Surge y dura 8 turnos (termina T8); Electric Surge
  con EV activo no reinicia (termina T5); Terrain Extender en el movimiento dura 8 (termina T8); Spore
  bloqueado por EV a Snorlax sin Random(2,5) y permitido a Pidgeot (duerme 2 con raw 0), Thunderbolt con
  boost 235â†’194; Misty Terrain bloquea Toxic/Confuse Ray (solo tirada de precisiÃ³n), Dragon Pulse 235â†’219 a
  grounded; Pidgeot (volador) recibe tox (149) y Dragon Pulse normal (106â†’88); Psychic Surge al inicio:
  Fake Out/Quick Attack bloqueados sin tiradas y Stomping Tantrum siguiente dobla (175â†’113), Pidgeot (volador)
  bloqueado contra Mew grounded y Quick Attack de Mew sÃ­ golpea a Pidgeot (158â†’138), Psychic 235â†’174 y el
  terreno termina en T5; Grassy: EQ 235â†’181, cura +14 (Grassy) y +14 (Restos) = 209, Energy Ball 209â†’168
  +14+14=196, en el Ãºltimo turno (T5) 196â†’155 +14+14=183 y `fieldend`, T6 183â†’151 +14=165; nivel 1 con
  maxPS 14: Tackle 14â†’12 y cura +1â†’13; Pidgeot (volador) no recibe cura (158â†’138); semillas: Mew y Snorlax
  consumen Electric/Grassy Seed al poner el terreno (Def +1) y Pidgeot volador consume Electric Seed al
  ponerse Electric Terrain (Def +1); Raichu (Surge) y Pidgeot @Electric Seed cambian: terreno â†’ SR
  158â†’119 â†’ semilla Def +1; Snorlax a Def +6 consume igualmente la semilla; Rising Voltage 25 sin terreno
  (235â†’210), 63 con EV vs grounded (210â†’147) y 92 vs Pidgeot volador (158â†’66); Expanding Force 193â†’111 en
  Psychic Terrain; Terrain Pulse 217 sin terreno, 172 en EV, 155 en Grassy (tras cura), 168 en Psychic
  (235â†’168) y 133 en Misty (168â†’133); Pidgeot volador con Terrain Pulse no dobla ni cambia tipo (Mew 153) y
  con Thunderbolt no recibe Ã—1,3 (Mew 149); Misty Explosion 183 en niebla y 200 sin terreno (en Showdown el
  usuario cae por `selfdestruct: always`; el motor aÃºn no lo modela); Grassy Glide sin terreno va despuÃ©s de
  Blastoise (Snorlax 216, Blastoise 108), con Grassy va antes (Snorlax 225, Blastoise 66), Pidgey volador no
  gana prioridad; Steel Roller falla sin terreno sin RNG (Stomping 155), con Grassy golpea 169â†’100 y limpia
  (sin cura), Grassy en T5 cura a 114 y contra Shedinja (Wonder Guard) es inmune y conserva el terreno;
  Steel Roller debilita a Blastoise L5 y limpia (gana p1); Psyblade 158â†’133 en EV y Pidgeot volador tambiÃ©n
  recibe boost (133â†’114); Magnitude raw 0 â†’ 10 BP (235â†’229), raw 99 â†’ 150 BP a la mitad en Grassy (235â†’209)
  y Bulldoze 60 BP a la mitad con Vel âˆ’1 (209â†’206). Pantallas: Reflect reduce Tackle 25â†’12 y repetir falla,
  Light Screen reduce Hyper Voice 37â†’18; Mew 163/151/133/115/103/78/53/28, Reflect termina en T5 y Light
  Screen en T7; crÃ­tico ignora Reflect (163â†’124); Aurora Veil falla sin clima/hail (sin RNG), en nieve
  reduce Hyper Voice 18 y Tackle 12, repetir falla, Brick Break la rompe antes del daÃ±o (120â†’105) y funciona
  en granizo (hail); Reflect + Aurora Veil coexisten sin apilar (Tackle 12, Hyper Voice 18) y Brick Break
  rompe ambas (Mew 130); con Light Clay Reflect/Light Screen/Aurora Veil (T2/T3/T4) duran 8 turnos (terminan
  T9/T10/T11); Brick Break (175â†’160) y Psychic Fangs (160â†’143) rompen ambas pantallas antes del daÃ±o; Brick
  Break que falla con evasiÃ³n +1 (raw 99) o contra Gengar (inmune) no rompe Reflex; Raging Bull de
  Tauros-Paldea-Combat (Lucha) rompe ambas y hace 55 (154â†’99); Defog quita pantallas y trampas del rival y
  limpia el terreno (propia Reflect intacta); Defog a evasiÃ³n âˆ’6 que solo quita Reflect o solo limpia
  terreno falla (Stomping siguiente 155 y 75) pero limpia pantalla/terreno igualmente. Chilly Reception:
  Blastoise mÃ¡s rÃ¡pido pausa el turno y Pikachu entra y recibe Tackle (110â†’59); Rhydon (60) pega antes a
  Slowbro (152) y luego Chilly pausa, Pikachu entra (110); con SR Pikachu entra 110â†’97 y Tackle lo deja a
  46; Icy Rock da 8 turnos y Snow Warning al entrar con la misma nieve no reinicia (termina T8); con nieve
  ya activa y banca autoconmuta igual; sin banca pone nieve y no pide cambio (Stomping 201), y con nieve ya
  activa falla (Stomping siguiente 133)). 48 escenarios `m1j_*` en total (316 en la sonda).
- **ArnÃ©s de paridad aleatoria (M1n-c):** `game/tools/parity/random_battles.cjs` (generador determinista
  por semilla + orquestador), `game/tools/parity/runner.cpp` y `build_runner.ps1` (binario
  `bin/CellZeroParityRunner.exe`, ignorado por git). Genera batallas en Showdown 0.11.11
  (`gen9customgame`, singles) con `b.prng.random` guionizado, captura la cola exacta de tiradas
  `(base, span, raw)` por paso, ejecuta el mismo caso en `CellZeroCore` y compara llamada a llamada
  (sin overdraws ni sobrantes) y snapshot canÃ³nico tras `Start()` y cada `Step()` (turno, ganador,
  clima/terreno con duraciÃ³n, activos, trampas/pantallas por lado, PS/estado/etapas/objeto/habilidad/
  confusiÃ³n/`timesAttacked` por PokÃ©mon). Perfiles: **P0** (1v1, daÃ±o puro, `runaway`, sin objetos,
  velocidades distintas), **P1** (estados, cambios, secundarios, drenaje/retroceso, multi-golpe,
  multiaccuracy y callbacks; 1â€“3), **P2** (clima, terreno, trampas, pantallas, Defog/Spin/Break, Chilly
  Reception, 53 habilidades y 23 objetos de M1gâ€“M1j; naturalezas/EV variados; 1â€“3) y **P3** (pools de
  P2 con equipos de 2â€“6). Salidas en `game/tools/parity/.cache/` (ignorado): `random_report*.json`,
  `random_cases*.json`, `runner_out*.json`, `failures/<seed>.json`; cÃ³digo 0 si todo pasa, 1 si hay
  fallos de paridad (diff legible en consola). **Tanda 100 casos/perfil (seed 20261222):** P0 98/100,
  P1 82/100, P2 79/100, P3 75/100 (8 omisiones `speed_tie` en P3 de 108 intentos; 0 omisiones en
  P0â€“P2); todos los fallos son divergencias reales del motor, clasificadas en el plan M1n-c: redondeo
  secuencial de eficacia de tipos en duales (resiste + dÃ©bil = neutro, p. ej. P0 seed 20261228),
  crÃ­tico que no ignora etapas (ya listado en Â«AÃºn fueraÂ»), drenaje/retroceso omitidos si el golpe
  decide el combate (regla M1c), `selfBoost` de Scale Shot/Clanging Scales aplicado al debilitar,
  residual de clima cortado al decidirse el combate, y acciÃ³n del rival saltada si el activo rÃ¡pido
  cae a mitad de turno (p. ej. por Casco Dentado). PP Ups: no se compara PP, el driver evita agotar
  el PP base del motor y trunca el caso si se agotara; empates de velocidad (`PRNG.shuffle`) se omiten
  como `speed_tie`; `--roundtrip` queda pendiente de M1n-a (`Battle::Serialize/Restore`). Detalle,
  casos mÃ­nimos y limitaciones en `docs/superpowers/plans/2026-12-22-m1n-paridad-arnes.md`.
- **AÃºn fuera (M1k+):** resto de movimientos con autoconmutaciÃ³n (U-turn, Volt Switch, Flip Turn, Baton Pass,
  Parting Shot, Shed Tail, Teleport, Revival Blessing) y `selfdestruct: "always"` de Misty Explosion/Explosion/
  Self-Destruct (el usuario no cae), resto de `sideCondition` (Tailwind, Safeguard, Mist, Quick/Wide Guardâ€¦),
  resto de objetos (Globo Helio, Utility Umbrella, cintas/paÃ±uelos de tipo, bayas de stats, hierbas, etc.)
  y de habilidades (Flash Fire, contacto como Static/Flame Body/Rough Skin, Clear Body, Contrary, Unaware,
  Mold Breaker, Cloud Nine/Air Lock, Overcoat, Protosynthesis/Quark Drive, Surge Surfer, Sand Spitâ€¦),
  Mega/Tera/Z/Dinamax, crÃ­tico que ignora boosts, STAB Tera, **dobles y triples**, y el envoltorio
  Unreal (mÃ³dulo `CellZeroCore` + tests de automatizaciÃ³n). En v0 aÃºn no se calculan: callbacks
  multi-turno o de campo (Fury Cutter, Rollout,
  Ice Ball, Echoed Voice, Spit Up, Pursuit, Beat Up; Round usa 60 BP fijo en individuales porque solo
  dobla si otro Round lo llama en el mismo turno; Weather Ball usa 50 BP fijo, Terablast 80 fijo); los 21
  movimientos daÃ±inos con `basePower: 0` sin soporte (Beat Up, Spit Up, OHKO, Counter/Mirror Coat, Endeavor,
  Super Fangâ€¦; Magnitude ya se calcula); efectos `onHit`/`onTry` no implementados (salvo curar/despertar de
  Smelling Salts/Wake-Up Slap, Steel Roller/Aurora Veil y la rotura de pantallas; p. ej. Clangorous Soul no
  pierde PS, Dream Eater no exige rival dormido), efectos de secundarios con `volatileStatus` distinto de
  confusiÃ³n/flinch (ProtecciÃ³n, Sustituto, Trampaâ€¦), `secondaries[]` con `onHit` propio, otros
  `onBasePower`/condiciones no listados, modificadores de peso por habilidad/objeto, ni el reinicio de etapa
  de tÃ³xico al salir estÃ¡ validado contra Showdown; drenaje y retroceso no se aplican si el golpe decide el
  combate (regla del plan M1c; Showdown sÃ­ los aplica). En clima/terreno, Cloud Nine/Air Lock no suprimen el
  clima y el desempate de velocidad entre habilidades de clima, semillas o residuales no consume RNG
  (Showdown baraja con `PRNG.shuffle`; en particular, con dos pantallas activas en el mismo lado Showdown
  baraja los handlers de `ModifyDamage`, algo que el motor no hace: las sondas evitan consumidores de RNG
  posteriores en ese caso). El orden de residuales mantiene el agrupado por suborden de M1i (Mudar/HidrataciÃ³n,
  Restos) en vez de ordenar por velocidad primero; los nÃºmeros coinciden en lo probado. El PS de Shedinja no
  se fija a 1 (limitaciÃ³n previa del cÃ¡lculo de stats).
- `game/tools/core_tests/.gitignore` ignora `bin/`; `game/tools/parity/.gitignore` ignora `.cache/`
  (la sonda instala `pokemon-showdown@0.11.11` ahÃ­ si no se le pasa `SD_CACHE`).

## Datos del juego (v0, `game/CellZero/Data/`)

Generados por `game/tools/build_data/build_data.mjs` desde `pokemon-showdown@0.11.11` (mecÃ¡nicas,
Dex `gen9`) y los CSV de PokeAPI (nombres oficiales ES). Regenerar y validar:

```powershell
node game/tools/build_data/build_data.mjs
node game/tools/build_data/check_data.mjs
```

- 19 tipos (tabla de daÃ±o ya convertida a multiplicadores), **1.416 especies** (sin CAP/Custom;
  `nfe: true` en las 489 que pueden evolucionar, para Mineral EvoluciÃ³n),
  **951 movimientos** (con `sideCondition` en las 15 trampas/pantallas, `weather` en los 6 movimientos de
  clima, `terrain` en los 4 de terreno, `selfSwitch` en 9 y `breaksScreens` en Brick Break/Psychic Fangs/
  Raging Bull; el motor modela las 4 trampas, las 3 pantallas, los 5 climas, los 4 terrenos y Chilly
  Reception), **317 habilidades**,
  **25 naturalezas**, **581 objetos**, **1.152 learnsets**.
- Nombres EN + ES en todo; `meta.json` lleva `esFallbacks`: 0 especies base sin ES, 47 formas
  compuestas (base + forma), 33 movimientos G-Max sin nombre ES en PokeAPI (se quedan en EN),
  4 habilidades y 18 objetos sin ES en PokeAPI.
- La cachÃ© (`.cache/` con la npm de Showdown y los CSV) estÃ¡ ignorada por git.

## Medidas M0 (21/12/2026, este PC: RTX 4070 Laptop, 16 GB RAM, 16 hilos)

**MCP en `CellZero`** (editor abierto con `-nosplash -unattended`, luego cerrado):
- Puerto MCP 8000 escuchando a los **8 s** de lanzar.
- `list_toolsets` â†’ **162 lÃ­neas** de toolsets disponibles (EditorActor, UMG, FileSystem, ConsoleSubsystem,
  SceneCapture, AutomationTest, Perf, SlateInspector, Blueprint, Shellâ€¦), solo con `ModelContextProtocol`
  en el `.uproject` (no hace falta `AllToolsets`).
- `describe_toolsets(["Engine.ConsoleSubsystem"])` â†’ 5 herramientas reales (Get/SetCVarValue, SearchCVars,
  SearchConsoleCommands, RunConsoleCommand).
- Editor en reposo (mapa Entry): **Working Set 3.441 MB / Privado 3.813 MB**, CPU 39,5 s; al cerrarlo
  la RAM libre del sistema pasÃ³ de 2,6 GB a 6,1 GB.

**Arena `-game` (sin cocinar; modo desarrollo, no es el juego final):**
- **DX12 (SM6)**: funciona; ventana en ~8 s; captura `-arenashot` en 68,7 s de reloj en frÃ­o (incluye
  compilaciÃ³n de shaders en el worktree); en rÃ©gimen Working Set ~2,6 GB / Privado ~3,1 GB.
- **Vulkan (`-vulkan`)**: el motor avisa que este proyecto no tiene datos Vulkan SM6
  (Â«User requested RHI 'Vulkan' but that is not supported by this project's data. Defaulting to
  Feature Level 'SM5'Â»), carga `VulkanRHI` (Async Compute y Wave Ops OK en la RTX 4070) pero se queda
  colgado tras Â«Running DelayedAutoRegister Phase ShaderTypesReadyÂ» mÃ¡s de 4 minutos sin abrir ventana
  ni sacar captura (se matÃ³ a los 240 s).
- **DecisiÃ³n: DX12 SM6 por defecto** (la ruta que funciona y la principal de Unreal en Windows). Vulkan
  no aporta y ademÃ¡s pierde SM6; se puede revisar mÃ¡s adelante si interesa.

## Notas de esta mÃ¡quina

- Faltaba el Windows SDK; se instalÃ³ `Microsoft.WindowsSDK.10.0.26100` con winget.
- El UHT de UE 5.9 fallaba con Â«Two headers with the same name is not allowedÂ» por dos cabeceras
  `CustomizableObjectSkeletalMesh.h` dentro del plugin Mutable del motor (pasaba hasta con la
  plantilla `TP_Blank`). Se renombrÃ³ la interna de `MutableRuntime` a
  `CustomizableObjectSkeletalMeshInternal.h` (e includes actualizados) en
  `Engine\Plugins\Mutable\Source`; copia del original en `%TEMP%\opencode\ue59_workaround\`.
  Es reversible y no afecta a CellZero (no usamos Mutable).
- `CellZero.uproject` activa `ModelContextProtocol` (MCP) y desactiva `Mutable`/`MutableAgentSkills`.
