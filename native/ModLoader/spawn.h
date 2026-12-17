static void mlog(const char* fmt, ...);
// ark.spawn(path, x, y, z [, yaw]) -> puntero del actor o nil
#pragma once
#include <string>
#include <cmath>
static void* g_ctx = nullptr;  // obj del último ProcessEvent (hilo de juego)

struct alignas(16) ArkXform { float rot[4]; float pos[4]; float scl[4]; };
using LoadClassFn = void* (*)(void*, void*, const wchar_t*, const wchar_t*, unsigned, void*);
using FindObjFn   = void* (*)(void*, void*, const wchar_t*, bool);
using BeginFn     = void* (*)(const void*, void*, const ArkXform&, int, void*);
using FinishFn    = void* (*)(void*, const ArkXform&);

static int l_spawn(lua_State* L) {
    static LoadClassFn load; static FindObjFn find; static BeginFn begin; static FinishFn fin;
    static void* actorCls;
    if (!load) {
        void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
        if (ue) {
            load  = (LoadClassFn)dlsym(ue, B_StaticLoadClass);
            find  = (FindObjFn)dlsym(ue, B_StaticFindObject);
            begin = (BeginFn)dlsym(ue, B_UGameplayStatics__BeginDeferredActorSpawnFromClass);
            fin   = (FinishFn)dlsym(ue, B_UGameplayStatics__FinishSpawningActor);
        }
    }
    if (!load || !find || !begin || !fin) return luaL_error(L, "spawn: faltan simbolos");
    if (!g_ctx) { lua_pushnil(L); lua_pushstring(L, "sin contexto de mundo todavia"); return 2; }
    const char* path = luaL_checkstring(L, 1);
    float x = (float)luaL_checknumber(L, 2), y = (float)luaL_checknumber(L, 3), z = (float)luaL_checknumber(L, 4);
    float yaw = (float)luaL_optnumber(L, 5, 0) * 3.14159265f / 180.f;
    if (!actorCls) actorCls = find(nullptr, nullptr, L"/Script/Engine.Actor", false);
    if (!actorCls) { lua_pushnil(L); lua_pushstring(L, "no encuentro AActor"); return 2; }
    std::wstring w; for (const char* c = path; *c; ++c) w += (wchar_t)(unsigned char)*c;
    void* cls = load(actorCls, nullptr, w.c_str(), nullptr, 0, nullptr);
    if (!cls) { lua_pushnil(L); lua_pushstring(L, "clase no cargada"); return 2; }
    ArkXform t = {{0, 0, sinf(yaw / 2), cosf(yaw / 2)}, {x, y, z, 0}, {1, 1, 1, 0}};
    void* a = begin(g_ctx, cls, t, 1, nullptr);
    if (!a) { lua_pushnil(L); lua_pushstring(L, "BeginDeferred devolvio null"); return 2; }
    fin(a, t);
    lua_pushinteger(L, (lua_Integer)(intptr_t)a);
    return 1;
}
static int l_model(lua_State* L);
static void ark_register_spawn(lua_State* L) {
    lua_getglobal(L, "ark"); if (lua_istable(L, -1)) { lua_pushcfunction(L, l_model); lua_setfield(L, -2, "model"); } lua_pop(L, 1);
    lua_getglobal(L, "ark");
    lua_pushcfunction(L, l_spawn);
    lua_setfield(L, -2, "spawn");
    lua_pop(L, 1);
}

static void* api_spawn_model(const char*, float, float, float, float);
static void* api_find_fn(const char*);
static void api_call_fn(void*, void*, void*);
// ark.model(key [, escala, x, y, z, solido])
static bool g_solid = false;
static int l_model(lua_State* L) {
    const char* key = luaL_checkstring(L, 1);
    float sc = (float)luaL_optnumber(L, 2, 100);
    float x, y, z;
    if (lua_gettop(L) >= 5) {
        x = (float)luaL_checknumber(L, 3); y = (float)luaL_checknumber(L, 4); z = (float)luaL_checknumber(L, 5);
    } else {
        if (!g_ctx) return luaL_error(L, "sin contexto de juego todavia");
        void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
        auto gp = (void* (*)(const void*, int))(ue ? dlsym(ue, B_UGameplayStatics__GetPlayerPawn) : nullptr);
        void* pawn = gp ? gp(g_ctx, 0) : nullptr;
        if (!pawn) return luaL_error(L, "sin pawn: pasa x,y,z");
        void* fn = api_find_fn("/Script/Engine.Actor:K2_GetActorLocation");
        if (!fn) fn = api_find_fn("/Script/Engine.Actor.K2_GetActorLocation");
        if (!fn) return luaL_error(L, "falta K2_GetActorLocation: pasa x,y,z");
        float p[3] = {0, 0, 0};
        api_call_fn(pawn, fn, p);
        x = p[0] + 300; y = p[1]; z = p[2] + 50;
    }
    g_solid = lua_toboolean(L, 6);
    void* a = api_spawn_model(key, sc, x, y, z);
    g_solid = false;
    mlog("ark.model '%s' en %.0f %.0f %.0f actor=%p", key, x, y, z, a);
    if (a) lua_pushinteger(L, (lua_Integer)(intptr_t)a); else lua_pushnil(L);
    return 1;
}
