// ark.ui: interfaces propias dibujadas sobre el HUD (generico, para cualquier mod)
#pragma once
#include <string>
#include <vector>

struct UiColor { float r, g, b, a; };
struct UiWin { std::string title; int ref; bool open; bool dead; };

static std::vector<UiWin> g_uiWins;
static lua_State* g_uiL = nullptr;
static void (*g_hudOrig)(void*) = nullptr;
static void (*g_uiRect)(void*, UiColor, float, float, float, float) = nullptr;
static void (*g_uiText)(void*, const ArkFStr&, UiColor, float, float, void*, float, bool) = nullptr;
static void* (*g_uiPC)(const void*, int) = nullptr;
static void (*g_uiTouch)(const void*, int, float&, float&, bool&) = nullptr;
static void* g_uiHud = nullptr;
static float g_uiScale = 2.0f, g_uiY = 0, g_uiTx = 0, g_uiTy = 0;
static bool g_uiTap = false, g_uiDown = false;

// Dibuja una fila y devuelve true si la tocaron en este cuadro
static bool ui_row(const char* s, UiColor bg, bool clickable) {
    float x = 30 * g_uiScale, w = 220 * g_uiScale, h = 32 * g_uiScale;
    float y = g_uiY;
    g_uiY += h + 3 * g_uiScale;
    g_uiRect(g_uiHud, bg, x, y, w, h);
    std::wstring t;
    for (const char* p = s; *p; p++) t += (wchar_t)(unsigned char)*p;
    ArkFStr f;
    f.data = t.c_str();
    f.num = f.max = (int)t.size() + 1;
    g_uiText(g_uiHud, f, UiColor{1, 1, 1, 1}, x + 8 * g_uiScale, y + 8 * g_uiScale, nullptr, g_uiScale, false);
    bool hit = clickable && g_uiTap && g_uiTx >= x && g_uiTx <= x + w && g_uiTy >= y && g_uiTy <= y + h;
    if (hit) g_uiTap = false;
    return hit;
}

static int l_ui_label(lua_State* l) {
    const char* s = luaL_checkstring(l, 1);
    if (g_uiHud) ui_row(s, UiColor{0, 0, 0, 0.6f}, false);
    return 0;
}
static int l_ui_button(lua_State* l) {
    const char* s = luaL_checkstring(l, 1);
    lua_pushboolean(l, g_uiHud && ui_row(s, UiColor{0.1f, 0.2f, 0.4f, 0.85f}, true));
    return 1;
}
// ui.toggle(texto, valor) -> valor nuevo
static int l_ui_toggle(lua_State* l) {
    std::string s = luaL_checkstring(l, 1);
    bool v = lua_toboolean(l, 2);
    s += v ? "  [SI]" : "  [NO]";
    UiColor c = v ? UiColor{0.1f, 0.4f, 0.1f, 0.85f} : UiColor{0.25f, 0.25f, 0.25f, 0.85f};
    if (g_uiHud && ui_row(s.c_str(), c, true)) v = !v;
    lua_pushboolean(l, v);
    return 1;
}

static void ui_frame(void* hud) {
    if (g_uiWins.empty() || !g_ctx) return;
    void* pc = g_uiPC(g_ctx, 0);
    if (!pc) return;
    float x = 0, y = 0;
    bool down = false;
    g_uiTouch(pc, 0, x, y, down);
    g_uiTap = down && !g_uiDown;
    g_uiDown = down;
    if (down) { g_uiTx = x; g_uiTy = y; }

    g_uiHud = hud;
    g_uiY = 80 * g_uiScale;
    lua_State* L = g_uiL;
    for (size_t i = 0; i < g_uiWins.size(); i++) {
        if (g_uiWins[i].dead) continue;
        if (ui_row(g_uiWins[i].title.c_str(), UiColor{0, 0, 0, 0.85f}, true)) g_uiWins[i].open = !g_uiWins[i].open;
        if (!g_uiWins[i].open) continue;
        int top = lua_gettop(L);
        lua_rawgeti(L, LUA_REGISTRYINDEX, g_uiWins[i].ref);
        lua_getglobal(L, "ark");
        lua_getfield(L, -1, "ui");
        lua_remove(L, -2);
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
            const char* e = lua_tostring(L, -1);
            mlog("ui '%s': %s", g_uiWins[i].title.c_str(), e ? e : "?");
            g_uiWins[i].open = false;
        }
        lua_settop(L, top);
    }
    g_uiHud = nullptr;
}

static void ui_hud(void* hud) {
    g_hudOrig(hud);
    ui_frame(hud);
}

static bool ui_hook() {
    if (g_hudOrig) return true;
    void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
    if (!ue) return false;
    void* draw = dlsym(ue, B_AShooterHUD__DrawHUD);
    g_uiRect = (decltype(g_uiRect))dlsym(ue, B_AHUD__DrawRect);
    g_uiText = (decltype(g_uiText))dlsym(ue, B_AHUD__DrawText);
    g_uiPC = (decltype(g_uiPC))dlsym(ue, B_UGameplayStatics__GetPlayerController);
    g_uiTouch = (decltype(g_uiTouch))dlsym(ue, B_APlayerController__GetInputTouchState);
    if (!draw || !g_uiRect || !g_uiText || !g_uiPC || !g_uiTouch) {
        mlog("ui: faltan simbolos draw=%d rect=%d text=%d pc=%d touch=%d", !!draw, !!g_uiRect, !!g_uiText, !!g_uiPC, !!g_uiTouch);
        return false;
    }
    if (!shadowhook_hook_func_addr(draw, reinterpret_cast<void*>(ui_hud), reinterpret_cast<void**>(&g_hudOrig))) {
        mlog("ui: fallo el hook de DrawHUD");
        return false;
    }
    return true;
}

// ark.ui.window(titulo, function(ui) ... end); el mismo titulo reemplaza la ventana
static int l_ui_window(lua_State* l) {
    const char* title = luaL_checkstring(l, 1);
    luaL_checktype(l, 2, LUA_TFUNCTION);
    if (!ui_hook()) return luaL_error(l, "ui: no se pudo enganchar el HUD (ver log)");
    lua_pushvalue(l, 2);
    int ref = luaL_ref(l, LUA_REGISTRYINDEX);
    for (auto& w : g_uiWins)
        if (w.title == title) { w.ref = ref; w.dead = false; return 0; }
    g_uiWins.push_back({title, ref, false, false});
    return 0;
}
static int l_ui_remove(lua_State* l) {
    const char* title = luaL_checkstring(l, 1);
    for (auto& w : g_uiWins)
        if (w.title == title) w.dead = true;
    return 0;
}
static int l_ui_scale(lua_State* l) {
    g_uiScale = (float)luaL_checknumber(l, 1);
    return 0;
}

static void ui_register(lua_State* L) {
    g_uiL = L;
    static const luaL_Reg fns[] = {
        {"window", l_ui_window}, {"remove", l_ui_remove}, {"scale", l_ui_scale},
        {"label", l_ui_label}, {"button", l_ui_button}, {"toggle", l_ui_toggle}, {nullptr, nullptr}};
    lua_getglobal(L, "ark");
    lua_newtable(L);
    luaL_setfuncs(L, fns, 0);
    lua_setfield(L, -2, "ui");
    lua_pop(L, 1);
}
