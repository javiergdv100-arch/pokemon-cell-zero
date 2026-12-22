#include "CcProgress.h"
#include "CcJson.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace cc {

namespace {

int ClampLevel(int level) {
    if (level < 1) return 1;
    if (level > 100) return 100;
    return level;
}

// Redondeo "mitad hacia abajo" (0,5 -> abajo), como el redondeo estandar de Pokemon Gen V+.
long long RoundHalfDown(double x) {
    return static_cast<long long>(std::ceil(x - 0.5));
}

} // namespace

GrowthRate GrowthRateFromId(const std::string& id) {
    if (id == "erratic") return GrowthRate::Erratic;
    if (id == "fast") return GrowthRate::Fast;
    if (id == "mediumfast") return GrowthRate::MediumFast;
    if (id == "mediumslow") return GrowthRate::MediumSlow;
    if (id == "slow") return GrowthRate::Slow;
    if (id == "fluctuating") return GrowthRate::Fluctuating;
    throw std::invalid_argument("GrowthRate desconocido: " + id);
}

const char* GrowthRateId(GrowthRate g) {
    switch (g) {
        case GrowthRate::Erratic: return "erratic";
        case GrowthRate::Fast: return "fast";
        case GrowthRate::MediumFast: return "mediumfast";
        case GrowthRate::MediumSlow: return "mediumslow";
        case GrowthRate::Slow: return "slow";
        case GrowthRate::Fluctuating: return "fluctuating";
    }
    return "";
}

int ExpForLevel(GrowthRate g, int level) {
    const int n = ClampLevel(level);
    if (n == 1) return 0;
    const long long x = n;
    const long long x2 = x * x;
    const long long x3 = x2 * x;
    long long v = 0;
    switch (g) {
        case GrowthRate::Erratic:
            if (n < 50) {
                v = x3 * (100 - x) / 50;
            } else if (n < 68) {
                v = x3 * (150 - x) / 100;
            } else if (n <= 98) {
                const long long r = n % 3;
                v = x3 * (1274 + r * r - 9 * r - 20 * (n / 3)) / 1000;
            } else {
                v = x3 * (160 - x) / 100;
            }
            break;
        case GrowthRate::Fast:
            v = x3 * 4 / 5;
            break;
        case GrowthRate::MediumFast:
            v = x3;
            break;
        case GrowthRate::MediumSlow:
            v = (6 * x3 - 75 * x2 + 500 * x - 700) / 5;
            if (v < 0) v = 0;
            break;
        case GrowthRate::Slow:
            v = x3 * 5 / 4;
            break;
        case GrowthRate::Fluctuating:
            if (n < 15) {
                v = x3 * (24 + (n + 1) / 3) / 50;
            } else if (n < 36) {
                v = x3 * (n + 14) / 50;
            } else {
                v = x3 * (32 + n / 2) / 50;
            }
            break;
    }
    return static_cast<int>(v);
}

int LevelForExp(GrowthRate g, int exp) {
    if (exp <= 0) return 1;
    if (exp >= ExpForLevel(g, 100)) return 100;
    int lo = 1;
    int hi = 100;
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (ExpForLevel(g, mid) <= exp) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    return lo;
}

int ExpToNextLevel(GrowthRate g, int level) {
    const int n = ClampLevel(level);
    if (n >= 100) return 0;
    return ExpForLevel(g, n + 1) - ExpForLevel(g, n);
}

int ExpGain(int defeatedBaseExp, int defeatedLevel, int winnerLevel) {
    if (defeatedBaseExp <= 0) return 0;
    const int l = ClampLevel(defeatedLevel);
    const int lp = ClampLevel(winnerLevel);
    const long long base = static_cast<long long>(defeatedBaseExp) * l / 5;
    const double ratio = static_cast<double>(2 * l + 10) / static_cast<double>(l + lp + 10);
    const double scaled = static_cast<double>(base) * std::pow(ratio, 2.5) + 1.0;
    return static_cast<int>(RoundHalfDown(scaled));
}

int ExpGainFlat(int defeatedBaseExp, int defeatedLevel, int participants, bool isTrainer) {
    if (defeatedBaseExp <= 0) return 0;
    const int l = ClampLevel(defeatedLevel);
    const int parts = participants < 1 ? 1 : participants;
    const long long base = static_cast<long long>(defeatedBaseExp) * l / 7;
    long long share = base / parts;
    if (isTrainer) share = share * 3 / 2;
    return static_cast<int>(share);
}

LearnsetTable LearnsetTable::Load(const std::string& dataDir) {
    LearnsetTable table;

    const Json lsRoot = ParseJson(ReadTextFile(dataDir + "/learnsets.json"));
    if (!lsRoot.IsObject()) throw std::runtime_error("learnsets.json: se esperaba un objeto");
    for (const auto& kv : lsRoot.obj) {
        if (!kv.second.IsArray()) throw std::runtime_error("learnsets.json: " + kv.first + " no es un array");
        std::vector<std::string> moves;
        moves.reserve(kv.second.arr.size());
        for (const Json& m : kv.second.arr) {
            if (!m.IsString()) throw std::runtime_error("learnsets.json: movimiento no string en " + kv.first);
            moves.push_back(m.str);
        }
        std::sort(moves.begin(), moves.end());
        moves.erase(std::unique(moves.begin(), moves.end()), moves.end());
        table.learnsets_[kv.first] = std::move(moves);
    }

    const Json lvRoot = ParseJson(ReadTextFile(dataDir + "/learnLevels.json"));
    if (!lvRoot.IsObject()) throw std::runtime_error("learnLevels.json: se esperaba un objeto");
    for (const auto& kv : lvRoot.obj) {
        if (!kv.second.IsObject()) throw std::runtime_error("learnLevels.json: " + kv.first + " no es un objeto");
        auto& levels = table.levels_[kv.first];
        for (const auto& mk : kv.second.obj) {
            const Json& lv = mk.second;
            if (!lv.IsNumber()) {
                throw std::runtime_error("learnLevels.json: nivel no numerico en " + kv.first + "." + mk.first);
            }
            const double num = lv.num;
            if (num < 0.0 || num > 100.0 || std::floor(num) != num) {
                throw std::runtime_error("learnLevels.json: nivel fuera de rango en " + kv.first + "." + mk.first);
            }
            levels[mk.first] = static_cast<int>(num);
        }
    }

    return table;
}

bool LearnsetTable::HasSpecies(const std::string& speciesId) const {
    return learnsets_.find(speciesId) != learnsets_.end();
}

bool LearnsetTable::CanLearn(const std::string& speciesId, const std::string& moveId) const {
    auto it = learnsets_.find(speciesId);
    if (it == learnsets_.end()) return false;
    return std::binary_search(it->second.begin(), it->second.end(), moveId);
}

int LearnsetTable::LearnLevel(const std::string& speciesId, const std::string& moveId) const {
    auto sit = levels_.find(speciesId);
    if (sit == levels_.end()) return -1;
    auto mit = sit->second.find(moveId);
    return mit == sit->second.end() ? -1 : mit->second;
}

std::vector<std::string> LearnsetTable::MovesLearnedAtLevel(const std::string& speciesId, int level) const {
    std::vector<std::string> out;
    auto sit = levels_.find(speciesId);
    if (sit == levels_.end()) return out;
    for (const auto& kv : sit->second) {
        if (kv.second == level) out.push_back(kv.first);
    }
    return out;
}

std::vector<std::pair<int, std::string>> LearnsetTable::MovesLearnedBetween(const std::string& speciesId, int fromLevel, int toLevel) const {
    std::vector<std::pair<int, std::string>> out;
    auto sit = levels_.find(speciesId);
    if (sit == levels_.end() || fromLevel > toLevel) return out;
    for (const auto& kv : sit->second) {
        if (kv.second >= fromLevel && kv.second <= toLevel) out.emplace_back(kv.second, kv.first);
    }
    std::sort(out.begin(), out.end());
    return out;
}

} // namespace cc
