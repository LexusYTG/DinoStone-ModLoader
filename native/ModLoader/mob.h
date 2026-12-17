// Mobs genericos: un actor base del juego + modelo propio + vida + logica en Lua.
#pragma once
#include <map>
#include <string>
#include <vector>
#include <chrono>

struct ArkMob {
    void* actor; void* model; uint64_t fname;
    std::string type; bool character, dead; double tick, last;
};
static std::map<std::string, int> g_mobDefs;
static std::map<int, ArkMob> g_mobs;
static int g_mobNext = 1;

static double mob_now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
static void* mob_sym(const char* s) { return api_sym(s); }
static bool mob_alive_ptr(void* o, uint64_t fname) {
    uint64_t v = 0;
    return o && mem(reinterpret_cast<uintptr_t>(o) + 0x18, &v, sizeof v, false) && v == fname;
}
static uint64_t mob_fname(void* o) {
    uint64_t v = 0;
    mem(reinterpret_cast<uintptr_t>(o) + 0x18, &v, sizeof v, false);
    return v;
}
static void mob_call(void* o, const char* fn, void* params) {
    void* f = dino_find(fn);
    if (o && f) g_original(o, f, params);
    else mlog("mob: no se pudo llamar %s", fn);
}
static bool mob_location(void* actor, float* out) {
    void* f = dino_find("/Script/Engine.Actor:K2_GetActorLocation");
    if (!actor || !f) return false;
    float p[4] = {0};
    g_original(actor, f, p);
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
    return true;
}
static void* mob_player() {
    auto gp = (void* (*)(const void*, int))mob_sym(B_UGameplayStatics__GetPlayerPawn);
    return (gp && g_ctx) ? gp(g_ctx, 0) : nullptr;
}

// Campos de la tabla de definicion
static std::string mob_str(lua_State* l, int t, const char* k) {
    lua_getfield(l, t, k);
    const char* s = lua_tostring(l, -1);
    std::string r = s ? s : "";
    lua_pop(l, 1);
    return r;
}
static double mob_num(lua_State* l, int t, const char* k, double def) {
    lua_getfield(l, t, k);
    double r = lua_isnumber(l, -1) ? lua_tonumber(l, -1) : def;
    lua_pop(l, 1);
    return r;
}
static bool mob_bool(lua_State* l, int t, const char* k, bool def) {
    lua_getfield(l, t, k);
    bool r = lua_isnil(l, -1) ? def : lua_toboolean(l, -1);
    lua_pop(l, 1);
    return r;
}

static void mob_event_lua(const std::string& type, const char* ev, int id, double dt) {
    auto d = g_mobDefs.find(type);
    if (d == g_mobDefs.end()) return;
    int top = lua_gettop(L);
    lua_rawgeti(L, LUA_REGISTRYINDEX, d->second);
    lua_getfield(L, -1, ev);
    if (lua_isfunction(L, -1)) {
        lua_pushinteger(L, id);
        lua_pushnumber(L, dt);
        if (lua_pcall(L, 2, 0, 0) != LUA_OK) mlog("mob %s.%s: %s", type.c_str(), ev, lua_tostring(L, -1));
    }
    lua_settop(L, top);
}

static void mob_drop(int id) {
    auto it = g_mobs.find(id);
    if (it == g_mobs.end()) return;
    if (it->second.model) {
        unsigned char p[16] = {0};
        mob_call(it->second.model, "/Script/Engine.Actor:K2_DestroyActor", p);
    }
    g_mobs.erase(it);
}

// ark.register_mob(nombre, def)
static int l_register_mob(lua_State* l) {
    const char* name = luaL_checkstring(l, 1);
    luaL_checktype(l, 2, LUA_TTABLE);
    if (mob_str(l, 2, "base").empty()) return luaL_error(l, "register_mob: falta base");
    auto old = g_mobDefs.find(name);
    if (old != g_mobDefs.end()) luaL_unref(l, LUA_REGISTRYINDEX, old->second);
    lua_pushvalue(l, 2);
    g_mobDefs[name] = luaL_ref(l, LUA_REGISTRYINDEX);
    mlog("mob registrado: %s", name);
    return 0;
}

// ark.spawn_mob(nombre [, x, y, z [, yaw]]) -> id | nil, error
static int l_spawn_mob(lua_State* l) {
    const char* name = luaL_checkstring(l, 1);
    auto d = g_mobDefs.find(name);
    if (d == g_mobDefs.end()) return luaL_error(l, "spawn_mob: '%s' no registrado", name);
    float x, y, z, yaw = (float)luaL_optnumber(l, 5, 0);
    if (lua_gettop(l) >= 4) {
        x = (float)luaL_checknumber(l, 2); y = (float)luaL_checknumber(l, 3); z = (float)luaL_checknumber(l, 4);
    } else {
        float p[3];
        if (!mob_location(mob_player(), p)) return luaL_error(l, "spawn_mob: sin jugador, pasa x,y,z");
        x = p[0] + 500; y = p[1]; z = p[2] + 100;
    }
    lua_settop(l, 1);
    lua_rawgeti(l, LUA_REGISTRYINDEX, d->second);  // indice 2 = def
    std::string base = mob_str(l, 2, "base"), model = mob_str(l, 2, "model");

    lua_pushcfunction(l, l_spawn);
    lua_pushstring(l, base.c_str());
    lua_pushnumber(l, x); lua_pushnumber(l, y); lua_pushnumber(l, z); lua_pushnumber(l, yaw);
    lua_call(l, 5, 2);
    if (!lua_isinteger(l, -2)) {
        mlog("spawn_mob %s: %s", name, lua_tostring(l, -1) ? lua_tostring(l, -1) : "?");
        return 2;
    }
    void* actor = (void*)(intptr_t)lua_tointeger(l, -2);
    lua_pop(l, 2);

    ArkMob m = {actor, nullptr, mob_fname(actor), name,
                mob_bool(l, 2, "character", false), false, mob_num(l, 2, "tick", 0.5), mob_now()};

    if (!model.empty()) {
        m.model = api_spawn_model(model.c_str(), (float)mob_num(l, 2, "scale", 100), x, y, z);
        if (m.model) {
            unsigned char off[16] = {0};
            mob_call(m.model, "/Script/Engine.Actor:SetActorEnableCollision", off);
            alignas(8) unsigned char p[64] = {0};
            memcpy(p, &actor, sizeof actor);
            p[16] = 2; p[17] = 2; p[18] = 1;
            mob_call(m.model, "/Script/Engine.Actor:K2_AttachToActor", p);
            if (mob_bool(l, 2, "hide", true)) {
                unsigned char on[16] = {1};
                mob_call(actor, "/Script/Engine.Actor:SetActorHiddenInGame", on);
            }
        } else {
            mlog("spawn_mob %s: no se creo el modelo %s", name, model.c_str());
        }
    }

    double hp = mob_num(l, 2, "health", 0);
    if (m.character && hp > 0) {
        auto status = (void* (*)(void*))mob_sym(B_APrimalCharacter__GetCharacterStatusComponent);
        auto setMax = (void (*)(void*, int, float))mob_sym(
            B_UPrimalCharacterStatusComponent__SetMaxStatusValue);
        auto setHp = (void (*)(void*, int, float))mob_sym(B_APrimalCharacter__SetHealth);
        void* sc = status ? status(actor) : nullptr;
        if (sc && setMax && setHp) {
            setMax(sc, (int)mob_num(l, 2, "health_stat", 0), (float)hp);
            setHp(actor, 0, (float)hp);
        } else mlog("spawn_mob %s: sin simbolos de vida", name);
    }

    int id = g_mobNext++;
    g_mobs[id] = m;
    mlog("spawn_mob %s id=%d actor=%p modelo=%p en %.0f %.0f %.0f", name, id, actor, m.model, x, y, z);
    mob_event_lua(name, "on_spawn", id, 0);
    lua_pushinteger(l, id);
    return 1;
}

static ArkMob* mob_get(lua_State* l) {
    auto it = g_mobs.find((int)luaL_checkinteger(l, 1));
    if (it == g_mobs.end() || !mob_alive_ptr(it->second.actor, it->second.fname)) return nullptr;
    return &it->second;
}
// ark.mob_pos(id) -> x, y, z
static int l_mob_pos(lua_State* l) {
    ArkMob* m = mob_get(l);
    float p[3];
    if (!m || !mob_location(m->actor, p)) return 0;
    lua_pushnumber(l, p[0]); lua_pushnumber(l, p[1]); lua_pushnumber(l, p[2]);
    return 3;
}
// ark.player_pos() -> x, y, z
static int l_player_pos(lua_State* l) {
    float p[3];
    if (!mob_location(mob_player(), p)) return 0;
    lua_pushnumber(l, p[0]); lua_pushnumber(l, p[1]); lua_pushnumber(l, p[2]);
    return 3;
}
// ark.mob_move(id, x, y, z)
static int l_mob_move(lua_State* l) {
    ArkMob* m = mob_get(l);
    if (!m) { lua_pushboolean(l, 0); return 1; }
    alignas(16) unsigned char p[512] = {0};
    float v[3] = {(float)luaL_checknumber(l, 2), (float)luaL_checknumber(l, 3), (float)luaL_checknumber(l, 4)};
    memcpy(p, v, sizeof v);
    mob_call(m->actor, "/Script/Engine.Actor:K2_SetActorLocation", p);
    lua_pushboolean(l, 1);
    return 1;
}
// ark.mob_health(id) -> vida actual (solo character=true)
static int l_mob_health(lua_State* l) {
    ArkMob* m = mob_get(l);
    auto get = (float (*)(const void*, int))mob_sym(B_APrimalCharacter__GetHealth);
    if (!m || !m->character || !get) return 0;
    lua_pushnumber(l, get(m->actor, 0));
    return 1;
}
// ark.mob_remove(id): destruye actor y modelo
static int l_mob_remove(lua_State* l) {
    ArkMob* m = mob_get(l);
    if (m) {
        unsigned char p[16] = {0};
        mob_call(m->actor, "/Script/Engine.Actor:K2_DestroyActor", p);
    }
    mob_drop((int)luaL_checkinteger(l, 1));
    return 0;
}

static void mob_register(lua_State* l) {
    g_mobs.clear();
    g_mobDefs.clear();
    const luaL_Reg fns[] = {
        {"register_mob", l_register_mob}, {"spawn_mob", l_spawn_mob}, {"mob_pos", l_mob_pos},
        {"player_pos", l_player_pos}, {"mob_move", l_mob_move}, {"mob_health", l_mob_health},
        {"mob_remove", l_mob_remove}, {nullptr, nullptr}};
    lua_getglobal(l, "ark");
    luaL_setfuncs(l, fns, 0);
    lua_pop(l, 1);
}

// Llamar en el hilo del juego en cada ProcessEvent
static void mob_update(void* obj, const std::string& ev) {
    if (g_mobs.empty()) return;
    if (ev == "ReceiveDestroyed" || ev == "ReceiveEndPlay") {
        for (auto& kv : g_mobs)
            if (kv.second.actor == obj) { mob_drop(kv.first); return; }
    }
    static double prev = 0;
    double now = mob_now();
    if (now - prev < 0.1) return;
    prev = now;
    std::vector<int> ids;
    for (auto& kv : g_mobs) ids.push_back(kv.first);
    auto isDead = (bool (*)(const void*))mob_sym(B_APrimalCharacter__IsDead);
    for (int id : ids) {
        auto it = g_mobs.find(id);
        if (it == g_mobs.end()) continue;
        ArkMob& m = it->second;
        if (!mob_alive_ptr(m.actor, m.fname)) { mob_drop(id); continue; }
        if (m.dead) continue;
        std::string type = m.type;
        if (m.character && isDead && isDead(m.actor)) {
            m.dead = true;
            mob_event_lua(type, "on_death", id, 0);
            continue;
        }
        double dt = now - m.last;
        if (dt >= m.tick) {
            m.last = now;
            mob_event_lua(type, "on_tick", id, dt);
        }
    }
}
#include "movimiento.h"
