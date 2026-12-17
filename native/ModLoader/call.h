// ark.scale, ark.command, ark.ui y ark.spawn_content
#pragma once

// FString del motor. El destructor vacio hace que se devuelva como en UE4 (registro x8)
struct ArkFStr {
    const wchar_t* data = nullptr;
    int num = 0;
    int max = 0;
    ~ArkFStr() {}
};

#include "ui.h"

static int l_scale(lua_State* l) {
    void* obj = (void*)(intptr_t)luaL_checkinteger(l, 1);
    float p[16] = {0};
    p[0] = (float)luaL_checknumber(l, 2); p[1] = (float)luaL_checknumber(l, 3); p[2] = (float)luaL_checknumber(l, 4);
    static void* fn = nullptr;
    if (!fn) {
        void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
        FindObjFn find = ue ? (FindObjFn)dlsym(ue, B_StaticFindObject) : nullptr;
        if (find) fn = find(nullptr, nullptr, L"/Script/Engine.Actor:SetActorScale3D", false);
    }
    if (!fn) return luaL_error(l, "scale: no encuentro SetActorScale3D");
    g_original(obj, fn, p);
    return 0;
}

// ark.command("God") -> respuesta del juego (puede ser vacia)
static int l_command(lua_State* l) {
    const char* c = luaL_checkstring(l, 1);
    void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
    if (!ue) return luaL_error(l, "command: sin libUE4");
    auto getPC = (void* (*)(const void*, int))dlsym(ue, B_UGameplayStatics__GetPlayerController);
    auto addCheats = (void (*)(void*, bool))dlsym(ue, B_APlayerController__AddCheats);
    auto run = (ArkFStr (*)(void*, const ArkFStr&, bool))dlsym(ue, B_AShooterPlayerController__ConsoleCommand);
    if (!getPC || !addCheats || !run) return luaL_error(l, "command: faltan simbolos");
    void* pc = g_ctx ? getPC(g_ctx, 0) : nullptr;
    if (!pc) return luaL_error(l, "command: sin jugador");

    std::wstring w;
    for (const char* p = c; *p; p++) w += (wchar_t)(unsigned char)*p;
    ArkFStr in;
    in.data = w.c_str();
    in.num = in.max = (int)w.size() + 1;

    addCheats(pc, true);
    ArkFStr out = run(pc, in, true);
    std::string r;
    for (int i = 0; out.data && i < out.num && out.data[i]; i++) r += out.data[i] < 128 ? (char)out.data[i] : '?';
    lua_pushstring(l, r.c_str());
    return 1;
}

static void ark_extra(lua_State* L) {
    lua_getglobal(L, "ark");
    lua_pushcfunction(L, l_command);
    lua_setfield(L, -2, "command");
    lua_pop(L, 1);
    ui_register(L);
    luaL_dostring(L, R"L(
        function ark.spawn_content(id, x, y, z, yaw)
            local c = ark.get(id)
            if not c then return nil, "id desconocido: " .. tostring(id) end
            if not c.base then return nil, "el contenido no tiene 'base'" end
            local a, err = ark.spawn(c.base, x, y, z, yaw)
            if not a then return nil, err end
            if c.scale then ark.scale(a, c.scale, c.scale, c.scale) end
            return a
        end
    )L");
}
