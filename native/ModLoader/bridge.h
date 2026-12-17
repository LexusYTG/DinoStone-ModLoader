// Puente Lua <-> .so de cada mod (usar solo desde el hilo del juego)
// En el .so, ambas exportadas con extern "C" y opcionales:
//   const char* ark_mod_call(const char* fn, const char* arg);  Lua -> .so
//   void ark_mod_bind(const char* (*lua)(const char* fn, const char* arg));  .so -> Lua
#pragma once
#include <string>
typedef const char* (*ArkModCall)(const char*, const char*);
typedef const char* (*ArkLuaCall)(const char*, const char*);
typedef void (*ArkModBind)(ArkLuaCall);
static lua_State* g_bridge_L = nullptr;
static struct { std::string id; ArkModCall call; } g_bridge[32];
static int g_bridge_n = 0;

static const char* bridge_to_lua(const char* fn, const char* arg) {
    static std::string out;
    lua_State* L = g_bridge_L;
    if (!L || !fn) return nullptr;
    int top = lua_gettop(L);
    lua_getglobal(L, fn);
    if (!lua_isfunction(L, -1)) { lua_settop(L, top); return nullptr; }
    lua_pushstring(L, arg ? arg : "");
    if (lua_pcall(L, 1, 1, 0) != 0) {
        const char* e = lua_tostring(L, -1);
        __android_log_print(ANDROID_LOG_ERROR, "ModLoader", "puente %s: %s", fn, e ? e : "?");
        lua_settop(L, top);
        return nullptr;
    }
    const char* r = lua_tostring(L, -1);
    out = r ? r : "";
    lua_settop(L, top);
    return out.c_str();
}

static void ark_bridge_attach(lua_State* L, void* so, const char* id) {
    if (!so || !id) return;
    g_bridge_L = L;
    ArkModBind bind = (ArkModBind)dlsym(so, "ark_mod_bind");
    if (bind) bind(bridge_to_lua);
    int i = 0;
    while (i < g_bridge_n && g_bridge[i].id != id) i++;
    if (i >= 32) return;
    g_bridge[i].id = id;
    g_bridge[i].call = (ArkModCall)dlsym(so, "ark_mod_call");
    if (i == g_bridge_n) g_bridge_n++;
}

// ark.native("idmod", "funcion" [, "arg"]) -> string
static int l_native(lua_State* L) {
    const char* id = luaL_checkstring(L, 1);
    const char* fn = luaL_checkstring(L, 2);
    const char* arg = luaL_optstring(L, 3, "");
    for (int i = 0; i < g_bridge_n; i++) {
        if (g_bridge[i].id != id || !g_bridge[i].call) continue;
        const char* r = g_bridge[i].call(fn, arg);
        if (r) lua_pushstring(L, r); else lua_pushnil(L);
        return 1;
    }
    return luaL_error(L, "native: el mod %s no exporta ark_mod_call", id);
}
