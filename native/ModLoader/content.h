// Hito 1: mod.json, ark.content y plugins nativos
#pragma once
#include <deque>
#include <string>
#include <cstring>
#include <dlfcn.h>
extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
#include "ark_api.h"
#include "spawn.h"

static void mlog(const char* fmt, ...);
static void ark_extra(lua_State*);
static ArkAPI ark_make_api(const char*);
static void ark_collect_models(lua_State*);
static void ark_bridge_attach(lua_State*, void*, const char*);

static void api_log(const char* s) { mlog("[native] %s", s); }
static void* api_sym(const char* n) {
    void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
    return ue ? dlsym(ue, n) : nullptr;
}
static int32_t api_ri32(const void* p, int32_t o) { int32_t v; memcpy(&v, (const char*)p + o, 4); return v; }
static float   api_rf32(const void* p, int32_t o) { float v; memcpy(&v, (const char*)p + o, 4); return v; }
static int64_t api_ri64(const void* p, int32_t o) { int64_t v; memcpy(&v, (const char*)p + o, 8); return v; }
static void api_wi32(void* p, int32_t o, int32_t v) { memcpy((char*)p + o, &v, 4); }
static void api_wf32(void* p, int32_t o, float v) { memcpy((char*)p + o, &v, 4); }

static const char* ARK_LOADER = R"L(
local MOD = ...
local function read(p)
  local f = io.open(p, "rb"); if not f then return nil end
  local d = f:read("a"); f:close(); return d
end
local esc = {n="\n", t="\t", r="\r", b="\b", f="\f", ["/"]="/", ["\\"]="\\", ['"']='"'}
local function json(s)
  local i = 1
  local val
  local function ws() i = s:find("%S", i) or #s + 1 end
  local function str()
    local out = {}
    i = i + 1
    while true do
      local c = s:sub(i, i)
      if c == "" then error("json: string sin cerrar") end
      if c == '"' then i = i + 1; break end
      if c == "\\" then
        local n = s:sub(i + 1, i + 1)
        if n == "u" then out[#out + 1] = utf8.char(tonumber(s:sub(i + 2, i + 5), 16)); i = i + 6
        else out[#out + 1] = esc[n] or n; i = i + 2 end
      else out[#out + 1] = c; i = i + 1 end
    end
    return table.concat(out)
  end
  function val()
    ws()
    local c = s:sub(i, i)
    if c == "{" then
      local t = {}; i = i + 1; ws()
      if s:sub(i, i) == "}" then i = i + 1; return t end
      while true do
        ws()
        if s:sub(i, i) ~= '"' then error("json: se esperaba clave en pos " .. i) end
        local k = str(); ws()
        if s:sub(i, i) ~= ":" then error("json: falta ':' en pos " .. i) end
        i = i + 1; t[k] = val(); ws()
        local d = s:sub(i, i); i = i + 1
        if d == "}" then return t end
        if d ~= "," then error("json: se esperaba ',' en pos " .. (i - 1)) end
      end
    elseif c == "[" then
      local t = {}; i = i + 1; ws()
      if s:sub(i, i) == "]" then i = i + 1; return t end
      while true do
        t[#t + 1] = val(); ws()
        local d = s:sub(i, i); i = i + 1
        if d == "]" then return t end
        if d ~= "," then error("json: se esperaba ',' en pos " .. (i - 1)) end
      end
    elseif c == '"' then return str()
    elseif s:find("^true", i) then i = i + 4; return true
    elseif s:find("^false", i) then i = i + 5; return false
    elseif s:find("^null", i) then i = i + 4; return nil
    else
      local n = s:match("^-?%d+%.?%d*[eE]?[+-]?%d*", i)
      if not n then error("json: valor invalido en pos " .. i) end
      i = i + #n; return tonumber(n)
    end
  end
  local r = val(); ws()
  if i <= #s then error("json: basura al final (pos " .. i .. ")") end
  return r
end

ark.content = {data = {}, by_id = {}, textures = {}, models = {}, dir = MOD}
local raw = read(MOD .. "/mod.json")
if not raw then return MOD .. "/main.lua", nil end
local m = json(raw)
if type(m) ~= "table" then error("mod.json invalido") end
if m.api ~= 1 then error("api " .. tostring(m.api) .. " no soportada (loader: 1)") end
local function safe(rel)
  if type(rel) ~= "string" or rel == "" or rel:find("\\", 1, true)
     or rel:sub(1, 1) == "/" or ("/" .. rel .. "/"):find("/%.%./") then
    error("ruta no permitida en mod.json: " .. tostring(rel))
  end
  return MOD .. "/" .. rel
end
ark.content.mod = m
package.path = MOD .. "/bin/?.lua;" .. MOD .. "/?.lua;" .. package.path
for _, rel in ipairs(m.data or {}) do
  local txt = read(safe(rel)) or error("no existe " .. rel)
  local ok, d = pcall(json, txt)
  if not ok then error(rel .. ": " .. tostring(d)) end
  ark.content.data[rel] = d
  local list = (type(d) == "table" and d[1]) and d or {d}
  for _, e in ipairs(list) do
    if type(e) == "table" and e.id then ark.content.by_id[e.id] = e end
  end
end
for k, rel in pairs(m.textures or {}) do ark.content.textures[k] = safe(rel) end
for k, rel in pairs(m.models or {}) do ark.content.models[k] = safe(rel) end
function ark.get(id) return ark.content.by_id[id] end
ark._scripts = {}
for _, s in ipairs(m.scripts or {}) do ark._scripts[#ark._scripts + 1] = safe(s) end
local nat = m.native and safe(m.native) or nil
if nat and not nat:find("%.so$") then error("native debe ser .so") end
return safe(m.main or "main.lua"), nat
)L";

static int ark_load_mod(lua_State* L, const std::string& mod) {
    // deque: los plugins guardan punteros a su dir y su API
    static std::deque<std::string> dirs;
    static std::deque<ArkAPI> apis;
    dirs.push_back("/data/data/com.studiowildcard.wardrumstudios.ark/files/mods/" + mod);
    const std::string& dir = dirs.back();
    if (luaL_loadstring(L, ARK_LOADER) != LUA_OK) return LUA_ERRSYNTAX;
    lua_pushstring(L, dir.c_str());
    if (lua_pcall(L, 1, 2, 0) != LUA_OK) return LUA_ERRRUN;
    const char* a = lua_tostring(L, -2);
    const char* b = lua_tostring(L, -1);
    std::string mainp = a ? a : "";
    std::string nat = b ? b : "";
    lua_pop(L, 2);
    ark_collect_models(L);
    if (!nat.empty()) {
        apis.push_back(ark_make_api(dir.c_str()));
        void* h = dlopen(nat.c_str(), RTLD_NOW);
        if (!h) {
            lua_pushfstring(L, "native: %s", dlerror());
            return LUA_ERRRUN;
        }
        ark_bridge_attach(L, h, dir.substr(dir.rfind('/') + 1).c_str());
        auto init = reinterpret_cast<int (*)(const ArkAPI*)>(dlsym(h, "ark_mod_init"));
        if (!init) {
            lua_pushstring(L, "native: falta ark_mod_init");
            return LUA_ERRRUN;
        }
        int r = init(&apis.back());
        mlog("native %s init=%d", nat.c_str(), r);
        if (r != 0) {
            lua_pushfstring(L, "native: ark_mod_init devolvio %d", r);
            return LUA_ERRRUN;
        }
    }
    if (luaL_dostring(L, "for _, p in ipairs(ark._scripts or {}) do dofile(p) end") != 0) return LUA_ERRRUN;
    return luaL_dofile(L, mainp.c_str());
}
