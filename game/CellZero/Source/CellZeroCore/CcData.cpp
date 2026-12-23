#include "CcData.h"
#include "CcJson.h"

#include <stdexcept>

namespace cc {

namespace {

std::string ToLower(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

std::string ToId(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out.push_back(c);
    }
    return out;
}

std::string OptString(const Json& o, const char* key) {
    const Json* v = o.Find(key);
    return v && v->IsString() ? v->str : std::string();
}

int OptInt(const Json& o, const char* key, int def = 0) {
    const Json* v = o.Find(key);
    return v && v->IsNumber() ? static_cast<int>(v->num) : def;
}

std::vector<Json> LoadArray(const std::string& dataDir, const char* file) {
    Json root = ParseJson(ReadTextFile(dataDir + "/" + file));
    if (!root.IsArray()) throw std::runtime_error(std::string(file) + ": se esperaba un array");
    return root.AsArray();
}

} // namespace

const SpeciesData& CcData::Species(const std::string& id) const {
    auto it = species.find(id);
    if (it == species.end()) throw std::runtime_error("Especie desconocida: " + id);
    return it->second;
}

const MoveData& CcData::Move(const std::string& id) const {
    auto it = moves.find(id);
    if (it == moves.end()) throw std::runtime_error("Movimiento desconocido: " + id);
    return it->second;
}

const TypeData& CcData::Type(const std::string& id) const {
    auto it = types.find(id);
    if (it == types.end()) throw std::runtime_error("Tipo desconocido: " + id);
    return it->second;
}

const NatureData* CcData::Nature(const std::string& id) const {
    if (id.empty()) return nullptr;
    auto it = natures.find(id);
    return it == natures.end() ? nullptr : &it->second;
}

CcData LoadCcData(const std::string& dataDir) {
    CcData data;

    for (const Json& o : LoadArray(dataDir, "types.json")) {
        TypeData t;
        t.id = o.At("id").AsString();
        t.nameEn = OptString(o, "nameEn");
        t.nameEs = OptString(o, "nameEs");
        if (const Json* dt = o.Find("damageTaken")) {
            for (const auto& kv : dt->obj) t.damageTaken[ToLower(kv.first)] = kv.second.AsNumber(1.0);
        }
        data.types[t.id] = t;
    }

    for (const Json& o : LoadArray(dataDir, "species.json")) {
        SpeciesData s;
        s.id = o.At("id").AsString();
        s.num = OptInt(o, "num");
        s.nameEn = OptString(o, "nameEn");
        s.nameEs = OptString(o, "nameEs");
        if (const Json* types = o.Find("types")) {
            for (const Json& t : types->AsArray()) s.types.push_back(ToLower(t.AsString()));
        }
        if (const Json* bs = o.Find("baseStats")) {
            s.baseStats.hp = OptInt(*bs, "hp");
            s.baseStats.atk = OptInt(*bs, "atk");
            s.baseStats.def = OptInt(*bs, "def");
            s.baseStats.spa = OptInt(*bs, "spa");
            s.baseStats.spd = OptInt(*bs, "spd");
            s.baseStats.spe = OptInt(*bs, "spe");
        }
        if (const Json* ab = o.Find("abilities")) {
            for (const auto& kv : ab->obj) {
                s.abilities[kv.first] = kv.second.AsString();
                s.abilityIds[kv.first] = ToId(kv.second.AsString());
            }
        }
        if (const Json* w = o.Find("weightkg")) s.weightkg = w->AsNumber();
        if (const Json* wh = o.Find("weighthg")) s.weighthg = static_cast<int>(wh->num);
        else s.weighthg = static_cast<int>(s.weightkg * 10.0 + 0.5);
        s.gen = OptInt(o, "gen");
        if (const Json* nf = o.Find("nfe")) s.nfe = nf->AsBool();
        s.forme = OptString(o, "forme");
        s.baseSpecies = OptString(o, "baseSpecies");
        s.isNonstandard = OptString(o, "isNonstandard");
        // M1k: Mega/Primal/Ultra/G-Max/Tera-formas
        s.baseSpeciesId = OptString(o, "baseSpeciesId");
        if (s.baseSpeciesId.empty()) s.baseSpeciesId = ToId(s.baseSpecies.empty() ? s.id : s.baseSpecies);
        s.canGigantamax = ToId(OptString(o, "canGigantamax"));
        s.requiredItem = ToId(OptString(o, "requiredItem"));
        s.requiredMove = ToId(OptString(o, "requiredMove"));
        s.changesFrom = ToId(OptString(o, "changesFrom"));
        if (const Json* bo = o.Find("battleOnly")) {
            if (bo->IsArray()) {
                for (const Json& x : bo->AsArray()) s.battleOnly.push_back(ToId(x.AsString()));
            } else if (bo->IsString()) {
                s.battleOnly.push_back(ToId(bo->str));
            }
        }
        if (const Json* m = o.Find("isMega")) s.isMega = m->AsBool();
        if (const Json* p = o.Find("isPrimal")) s.isPrimal = p->AsBool();
        if (const Json* cd = o.Find("cannotDynamax")) s.cannotDynamax = cd->AsBool();
        data.species[s.id] = s;
    }

    for (const Json& o : LoadArray(dataDir, "moves.json")) {
        MoveData m;
        m.id = o.At("id").AsString();
        m.num = OptInt(o, "num");
        m.nameEn = OptString(o, "nameEn");
        m.nameEs = OptString(o, "nameEs");
        m.type = ToLower(OptString(o, "type"));
        m.category = OptString(o, "category");
        m.basePower = OptInt(o, "basePower");
        if (const Json* mh = o.Find("multihit")) {
            if (mh->IsNumber()) {
                m.multihitMin = m.multihitMax = static_cast<int>(mh->num);
            } else if (mh->IsArray() && mh->AsArray().size() == 2) {
                m.multihitMin = mh->AsArray()[0].AsInt();
                m.multihitMax = mh->AsArray()[1].AsInt();
            }
            if (m.multihitMin < 1) m.multihitMin = 1;
            if (m.multihitMax < m.multihitMin) m.multihitMax = m.multihitMin;
        }
        if (const Json* ma = o.Find("multiaccuracy")) m.multiaccuracy = ma->AsBool();
        if (const Json* ie = o.Find("ignoreEvasion")) m.ignoreEvasion = ie->AsBool();
        if (const Json* idf = o.Find("ignoreDefensive")) m.ignoreDefensive = idf->AsBool();
        if (const Json* acc = o.Find("accuracy")) {
            if (acc->IsNumber()) {
                m.hasAccuracy = true;
                m.accuracy = static_cast<int>(acc->num);
            } else {
                m.hasAccuracy = false; // true = siempre acierta
            }
        }
        m.pp = OptInt(o, "pp");
        m.priority = OptInt(o, "priority");
        m.target = OptString(o, "target");
        if (const Json* ii = o.Find("ignoreImmunity")) {
            if (ii->IsBool()) {
                m.ignoreImmunity = ii->b;
            } else if (ii->IsObject()) {
                for (const auto& kv : ii->obj) {
                    if (kv.second.AsBool()) m.ignoreImmunityTypes.push_back(ToLower(kv.first));
                }
            }
        }
        m.status = ToLower(OptString(o, "status"));
        m.volatileStatus = ToLower(OptString(o, "volatileStatus"));
        m.sideCondition = ToLower(OptString(o, "sideCondition"));
        m.weather = ToLower(OptString(o, "weather"));
        m.terrain = ToLower(OptString(o, "terrain"));
        if (const Json* ss = o.Find("selfSwitch")) {
            m.selfSwitch = ss->AsBool() || ss->AsInt() != 0 || (ss->IsString() && !ss->AsString().empty());
            if (ss->IsString() && !ss->AsString().empty()) m.selfSwitchKind = ToLower(ss->AsString());
            else if (m.selfSwitch) m.selfSwitchKind = "true";
        }
        if (const Json* fs = o.Find("forceSwitch")) m.forceSwitch = fs->AsBool() || fs->AsInt() != 0;
        m.slotCondition = ToLower(OptString(o, "slotCondition"));
        if (const Json* pc = o.Find("priorityCharge")) m.priorityCharge = pc->AsBool() || pc->AsInt() != 0;
        if (const Json* bm = o.Find("beforeMove")) m.beforeMove = bm->AsBool() || bm->AsInt() != 0;
        if (const Json* cm = o.Find("callsMove")) m.callsMove = cm->AsBool() || cm->AsInt() != 0;
        if (const Json* bs = o.Find("breaksScreens")) m.breaksScreens = bs->AsBool() || bs->AsInt() != 0;
        if (const Json* su = o.Find("sleepUsable")) m.sleepUsable = su->AsBool() || su->AsInt() != 0;
        m.selfdestruct = OptString(o, "selfdestruct");
        if (const Json* b = o.Find("boosts")) {
            for (const auto& kv : b->obj) m.boosts[ToLower(kv.first)] = static_cast<int>(kv.second.AsNumber());
        }
        if (const Json* self = o.Find("self")) {
            if (const Json* sb = self->Find("boosts"); sb && sb->IsObject()) {
                for (const auto& kv : sb->obj) m.selfBoosts[ToLower(kv.first)] = static_cast<int>(kv.second.AsNumber());
            }
            if (const Json* sc = self->Find("chance"); sc && sc->IsNumber()) m.selfChance = static_cast<int>(sc->num);
            if (const Json* sv = self->Find("volatileStatus"); sv && sv->IsString()) m.selfVolatileStatus = ToLower(sv->str);
        }
        if (const Json* sb = o.Find("selfBoost")) {
            if (const Json* b = sb->Find("boosts"); b && b->IsObject()) {
                for (const auto& kv : b->obj) m.selfBoostBoosts[ToLower(kv.first)] = static_cast<int>(kv.second.AsNumber());
            }
        }
        if (const Json* tt = o.Find("thawsTarget")) m.thawsTarget = tt->AsBool() || tt->AsInt() != 0;
        if (const Json* heal = o.Find("heal"); heal && heal->IsArray() && heal->AsArray().size() == 2) {
            m.healNum = heal->AsArray()[0].AsInt();
            m.healDen = heal->AsArray()[1].AsInt();
            if (m.healDen <= 0) {
                m.healNum = 0;
                m.healDen = 1;
            }
        }
        if (const Json* dmg = o.Find("damage")) {
            if (dmg->IsString() && dmg->str == "level") m.fixedDamage = -2;
            else if (dmg->IsNumber()) m.fixedDamage = static_cast<int>(dmg->num);
        }
        if (const Json* dr = o.Find("drain"); dr && dr->IsArray() && dr->AsArray().size() == 2) {
            m.drainNum = dr->AsArray()[0].AsInt();
            m.drainDen = dr->AsArray()[1].AsInt();
            if (m.drainDen <= 0) {
                m.drainNum = 0;
                m.drainDen = 1;
            }
        }
        if (const Json* rc = o.Find("recoil"); rc && rc->IsArray() && rc->AsArray().size() == 2) {
            m.recoilNum = rc->AsArray()[0].AsInt();
            m.recoilDen = rc->AsArray()[1].AsInt();
            if (m.recoilDen <= 0) {
                m.recoilNum = 0;
                m.recoilDen = 1;
            }
        }
        if (const Json* fl = o.Find("flags"); fl && fl->IsObject()) {
            auto flag = [&fl](const char* key) {
                const Json* f = fl->Find(key);
                return f && (f->AsBool() || f->AsInt() != 0);
            };
            if (const Json* df = fl->Find("defrost")) m.defrost = df->AsBool() || df->AsInt() != 0;
            if (const Json* ct = fl->Find("contact")) m.contact = ct->AsBool() || ct->AsInt() != 0;
            m.bullet = flag("bullet");
            m.sound = flag("sound");
            m.punch = flag("punch");
            m.bite = flag("bite");
            m.pulse = flag("pulse");
            m.slicing = flag("slicing");
            m.powder = flag("powder");
            m.wind = flag("wind");
            m.heal = flag("heal");
            m.noSleepTalk = flag("nosleeptalk");
            m.charge = flag("charge");
            m.protectFlag = flag("protect");
            m.bypassSub = flag("bypasssub");
            m.dance = flag("dance");
        }
        if (const Json* sm = o.Find("stallingMove")) m.stallingMove = sm->AsBool() || sm->AsInt() != 0;
        if (const Json* stt = o.Find("smartTarget")) m.smartTarget = stt->AsBool() || stt->AsInt() != 0;
        if (const Json* tgt = o.Find("tracksTarget")) m.tracksTarget = tgt->AsBool() || tgt->AsInt() != 0;
        if (const Json* bp = o.Find("breaksProtect")) m.breaksProtect = bp->AsBool() || bp->AsInt() != 0;
        if (const Json* fe = o.Find("flags")) {
            if (const Json* f = fe->Find("failencore")) m.failEncore = f->AsBool() || f->AsInt() != 0;
        }
        m.nonGhostTarget = ToLower(OptString(o, "nonGhostTarget"));
        m.overrideOffensiveStat = ToLower(OptString(o, "overrideOffensiveStat"));
        m.overrideDefensiveStat = ToLower(OptString(o, "overrideDefensiveStat"));
        m.overrideOffensivePokemon = ToLower(OptString(o, "overrideOffensivePokemon"));
        m.overrideDefensivePokemon = ToLower(OptString(o, "overrideDefensivePokemon"));
        if (const Json* sb = o.Find("stealsBoosts")) m.stealsBoosts = sb->AsBool() || sb->AsInt() != 0;
        m.pseudoWeather = ToLower(OptString(o, "pseudoWeather"));
        auto parseSecondary = [](const Json& sec, SecondaryData& out) {
            out.chance = OptInt(sec, "chance", 100); // sin chance en los datos = siempre (Showdown)
            out.status = ToLower(OptString(sec, "status"));
            out.volatileStatus = ToLower(OptString(sec, "volatileStatus"));
            if (const Json* sb = sec.Find("boosts"); sb && sb->IsObject()) {
                for (const auto& kv : sb->obj) out.boosts[ToLower(kv.first)] = static_cast<int>(kv.second.AsNumber());
            }
            if (const Json* sself = sec.Find("self"); sself && sself->IsObject()) {
                out.hasSelf = true;
                if (const Json* sbo = sself->Find("boosts"); sbo && sbo->IsObject()) {
                    for (const auto& kv : sbo->obj) out.selfBoosts[ToLower(kv.first)] = static_cast<int>(kv.second.AsNumber());
                }
            }
        };
        if (const Json* sec = o.Find("secondary")) {
            if (sec->IsObject()) {
                m.secondary.present = true;
                parseSecondary(*sec, m.secondary);
            }
        }
        if (const Json* secs = o.Find("secondaries")) {
            if (secs->IsArray()) {
                for (const Json& sj : secs->AsArray()) {
                    if (!sj.IsObject()) continue;
                    SecondaryData s;
                    parseSecondary(sj, s);
                    m.secondaries.push_back(s);
                }
            }
        }
        m.shortDescEn = OptString(o, "shortDescEn");
        m.isNonstandard = OptString(o, "isNonstandard");
        if (const Json* z = o.Find("isZ")) m.isZ = z->IsBool() ? z->b : !z->str.empty();
        if (const Json* mx = o.Find("isMax")) m.isMax = mx->AsBool();
        m.critRatio = OptInt(o, "critRatio", 1);
        if (const Json* wc = o.Find("willCrit")) {
            if (wc->IsBool()) m.willCrit = wc->b ? 1 : 0;
        }
        if (const Json* sd = o.Find("selfdestruct")) {
            if (sd->IsString()) m.selfdestruct = ToLower(sd->str);
        }
        if (const Json* oh = o.Find("ohko")) {
            if (oh->IsBool()) {
                if (oh->b) m.ohko = "true";
            } else if (oh->IsString()) {
                m.ohko = ToLower(oh->str);
            }
        }
        // M1k: maxMovePower, zMove (basePower/boost/effect), basePowerCallback
        m.maxMovePower = OptInt(o, "maxMovePower");
        if (const Json* bpc = o.Find("basePowerCallback")) m.basePowerCallback = bpc->AsBool() || bpc->AsInt() != 0;
        if (const Json* zm = o.Find("zMove"); zm && zm->IsObject()) {
            m.hasZMove = true;
            if (const Json* bp = zm->Find("basePower")) m.zMoveBasePower = static_cast<int>(bp->num);
            if (const Json* bo = zm->Find("boost"); bo && bo->IsObject()) {
                for (const auto& kv : bo->obj) m.zMoveBoost[ToLower(kv.first)] = static_cast<int>(kv.second.AsNumber());
            }
            if (const Json* ef = zm->Find("effect"); ef && ef->IsString()) m.zMoveEffect = ToLower(ef->str);
        }
        data.moves[m.id] = m;
    }

    for (const Json& o : LoadArray(dataDir, "natures.json")) {
        NatureData n;
        n.id = o.At("id").AsString();
        n.nameEn = OptString(o, "nameEn");
        n.nameEs = OptString(o, "nameEs");
        n.plus = ToLower(OptString(o, "plus"));
        n.minus = ToLower(OptString(o, "minus"));
        data.natures[n.id] = n;
    }

    for (const Json& o : LoadArray(dataDir, "abilities.json")) {
        AbilityData a;
        a.id = o.At("id").AsString();
        a.num = OptInt(o, "num");
        a.nameEn = OptString(o, "nameEn");
        a.nameEs = OptString(o, "nameEs");
        a.shortDescEn = OptString(o, "shortDescEn");
        a.isNonstandard = OptString(o, "isNonstandard");
        data.abilities[a.id] = a;
    }

    for (const Json& o : LoadArray(dataDir, "items.json")) {
        ItemData it;
        it.id = o.At("id").AsString();
        it.num = OptInt(o, "num");
        it.nameEn = OptString(o, "nameEn");
        it.nameEs = OptString(o, "nameEs");
        it.shortDescEn = OptString(o, "shortDescEn");
        it.isNonstandard = OptString(o, "isNonstandard");
        if (const Json* ms = o.Find("megaStone"); ms && ms->IsObject()) {
            for (const auto& kv : ms->obj) it.megaStone[ToId(kv.first)] = ToId(kv.second.AsString());
        }
        if (const Json* iu = o.Find("itemUser"); iu && iu->IsArray()) {
            for (const Json& x : iu->AsArray()) {
                if (x.IsString()) {
                    it.itemUser.push_back(x.str);       // nombre EN (Showdown / check_data de main)
                    it.itemUserIds.push_back(ToId(x.str)); // id normalizado (M1k: GetZMove)
                }
            }
        }
        if (const Json* po = o.Find("isPrimalOrb")) it.isPrimalOrb = po->AsBool();
        if (const Json* zb = o.Find("isBerry")) it.isBerry = zb->AsBool();
        if (const Json* zg = o.Find("isGem")) it.isGem = zg->AsBool();
        if (const Json* ib = o.Find("boosts"); ib && ib->IsObject()) {
            for (const auto& kv : ib->obj) it.boosts[ToLower(kv.first)] = static_cast<int>(kv.second.AsNumber());
        }
        if (const Json* z = o.Find("zMove")) {
            it.hasZMove = true;
            if (z->IsString()) {
                it.zMoveName = z->str;
                it.zMoveId = ToId(z->str);
            } else {
                it.zMoveGeneric = true;
            }
        }
        it.zMoveType = ToLower(OptString(o, "zMoveType"));
        it.zMoveFrom = OptString(o, "zMoveFrom");
        if (const Json* fl = o.Find("fling")) {
            if (fl->IsObject()) {
                it.hasFling = true;
                it.flingBasePower = OptInt(*fl, "basePower", 0);
                it.flingStatus = ToLower(OptString(*fl, "status"));
                it.flingVolatileStatus = ToLower(OptString(*fl, "volatileStatus"));
            }
        }
        if (const Json* ng = o.Find("naturalGift")) {
            if (ng->IsObject()) {
                it.hasNaturalGift = true;
                it.naturalGiftBasePower = OptInt(*ng, "basePower", 0);
                it.naturalGiftType = ToLower(OptString(*ng, "type"));
            }
        }
        it.zMoveFromId = ToId(OptString(o, "zMoveFromId"));
        if (it.zMoveFromId.empty() && !it.zMoveFrom.empty()) it.zMoveFromId = ToId(it.zMoveFrom);
        data.items[it.id] = it;
    }

    // meta.json: version de Showdown de referencia y (cuando exista, M1n-b) dataHash.
    {
        const Json meta = ParseJson(ReadTextFile(dataDir + "/meta.json"));
        if (!meta.IsObject()) throw std::runtime_error("meta.json: se esperaba un objeto");
        const Json* sd = meta.Find("showdownVersion");
        if (!sd || !sd->IsString() || sd->str.empty()) throw std::runtime_error("meta.json: falta showdownVersion");
        data.showdownVersion = sd->str;
        if (const Json* dh = meta.Find("dataHash"); dh && dh->IsString()) data.dataHash = dh->str;
    }

    return data;
}

} // namespace cc
