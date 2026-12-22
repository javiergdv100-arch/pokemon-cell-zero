#pragma once

// Progresion pura de CellZeroCore (M1n): experiencia, niveles y learnsets.
// Sin estado de partida ni evolucion: funciones puras y carga de datos.

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace cc {

enum class GrowthRate { Erratic, Fast, MediumFast, MediumSlow, Slow, Fluctuating };

// ids canonicos (species.json): "erratic", "fast", "mediumfast", "mediumslow", "slow", "fluctuating".
// GrowthRateFromId lanza std::invalid_argument si el id no es uno de los seis.
GrowthRate GrowthRateFromId(const std::string& id);
const char* GrowthRateId(GrowthRate g);

// EXP total acumulada al alcanzar `level` (se limita a 1..100; nivel 1 = 0).
// Formulas Gen V+ (identicas en Gen 9), con division entera truncando hacia abajo:
//   Erratic:     n<50: n^3(100-n)/50; n<68: n^3(150-n)/100;
//                n<=98: n^3(1274 + r^2 - 9r - 20*floor(n/3))/1000 (r = n mod 3);
//                n>98: n^3(160-n)/100
//   Fast:        4n^3/5
//   MediumFast:  n^3
//   MediumSlow:  (6n^3 - 75n^2 + 500n - 700)/5   (max(0, ...); nivel 1 = 0)
//   Slow:        5n^3/4
//   Fluctuating: n<15: n^3(24 + floor((n+1)/3))/50; n<36: n^3(n+14)/50;
//                n>=36: n^3(32 + floor(n/2))/50
int ExpForLevel(GrowthRate g, int level);

// Nivel (1..100) para una EXP total dada: el mayor L con ExpForLevel(g, L) <= exp.
// exp < 0 -> 1; exp >= ExpForLevel(g, 100) -> 100.
int LevelForExp(GrowthRate g, int exp);

// EXP que falta para el siguiente nivel. 0 en nivel >= 100; `level` se limita a 1..100.
int ExpToNextLevel(GrowthRate g, int level);

// EXP ganada al debilitar a un Pokemon en Gen IX (formula oficial escalada de Gen VII-IX,
// Bulbapedia "Experience" § Gain formula):
//   ΔEXP = round_half_down( floor(b * L / 5) * ((2L + 10) / (L + Lp + 10))^2.5 + 1 )
// con b = defeatedBaseExp, L = defeatedLevel (debilitado) y Lp = winnerLevel (ganador),
// niveles limitados a 1..100. Redondeo mitad hacia abajo (0,5 -> abajo).
// Supone ganador participante y propio del OT (s = 1, t = 1), sin Huevo Suerte (e = 1),
// sin amistad/afecto altos (f = 1), sin Caramelo/Poder Exp (p = 1) y sin bonus por nivel
// de evolucion (v = 1). En Gen VII+ no hay x1.5 por combate de entrenador ni reparto
// entre participantes: cada participante recibe el importe completo (Exp. Share da 1/2
// a los no participantes, fuera de esta funcion). Devuelve 0 si defeatedBaseExp <= 0.
int ExpGain(int defeatedBaseExp, int defeatedLevel, int winnerLevel);

// Formula plana historica (Gen I-IV con reparto; Gen VI sin reparto). NO es la formula
// oficial de Gen 9; se conserva como alternativa simplificada:
//   base = floor(b * L / 7); parte = floor(base / max(1, participants));
//   x1.5 si isTrainer: parte * 3 / 2 (truncado).
// Sin minimo artificial por participante (puede dar 0 si se reparte entre demasiados).
int ExpGainFlat(int defeatedBaseExp, int defeatedLevel, int participants = 1, bool isTrainer = false);

// Tabla de learnsets cargada de dataDir:
//   learnsets.json   {speciesId: [moveId, ...]}  (set completo; cualquier gen/metodo)
//   learnLevels.json {speciesId: {moveId: nivel}} (subida de nivel; 0 = movimiento de
//                     evolucion; generacion mas alta disponible por especie)
// Load lanza std::runtime_error si falta un fichero o esta mal formado.
class LearnsetTable {
public:
    static LearnsetTable Load(const std::string& dataDir);

    bool HasSpecies(const std::string& speciesId) const;
    bool CanLearn(const std::string& speciesId, const std::string& moveId) const;

    // Nivel al que la especie aprende moveId por subida de nivel (0 = evolucion),
    // o -1 si no es un movimiento de nivel de esa especie.
    int LearnLevel(const std::string& speciesId, const std::string& moveId) const;

    // Movimientos aprendidos exactamente en `level` (0 = evolucion), orden alfabetico.
    std::vector<std::string> MovesLearnedAtLevel(const std::string& speciesId, int level) const;

    // Movimientos con fromLevel <= nivel <= toLevel, ordenados por (nivel, id).
    std::vector<std::pair<int, std::string>> MovesLearnedBetween(const std::string& speciesId, int fromLevel, int toLevel) const;

private:
    std::map<std::string, std::vector<std::string>> learnsets_; // listas ordenadas sin duplicados
    std::map<std::string, std::map<std::string, int>> levels_;  // speciesId -> moveId -> nivel
};

} // namespace cc
