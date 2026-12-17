// Consola: comando, resultados, print y errores van a modloader.log
#pragma once
#include <string>
static void console_lines(const char* pre, const char* s) {
    std::string t = s ? s : "nil";
    size_t a = 0;
    while (a <= t.size()) {
        size_t b = t.find('\n', a);
        if (b == std::string::npos) b = t.size();
        LOG("%s%s", pre, t.substr(a, b - a).c_str());
        a = b + 1;
    }
}
static void console_exec(lua_State* L, const char* c) {
    console_lines("> ", c);
    luaL_dostring(L, "print = function(...) local t = {} for i = 1, select('#', ...) do t[i] = tostring((select(i, ...))) end ark.log(table.concat(t, ' ')) end");
    int top = lua_gettop(L);
    std::string r = std::string("return ") + c;
    int st = luaL_loadstring(L, r.c_str());
    if (st != LUA_OK) { lua_settop(L, top); st = luaL_loadstring(L, c); }
    if (st == LUA_OK) st = lua_pcall(L, 0, LUA_MULTRET, 0);
    if (st != LUA_OK) console_lines("error: ", lua_tostring(L, -1));
    else for (int i = top + 1, n = lua_gettop(L); i <= n; i++) {
        console_lines("= ", luaL_tolstring(L, i, nullptr));
        lua_pop(L, 1);
    }
    lua_settop(L, top);
}
