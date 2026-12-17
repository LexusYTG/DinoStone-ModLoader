#include "blend.h"
// API nativa v2: spawn, hooks, UFunctions y modelos .obj para plugins .so
#pragma once
#include <vector>
#include <map>
#include <array>
#include <string>
#include <unordered_map>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static std::unordered_map<std::string, void (*)(void*, void*)> g_native_ev;

static void ark_collect_models(lua_State* L) {
    lua_getglobal(L, "ark");
    lua_getfield(L, -1, "content");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "models");
        if (lua_istable(L, -1)) {
            lua_pushnil(L);
            while (lua_next(L, -2)) {
                if (lua_type(L, -2) == LUA_TSTRING && lua_type(L, -1) == LUA_TSTRING)
                    g_models[lua_tostring(L, -2)] = lua_tostring(L, -1);
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 2);
}

static void* api_spawn(const char* path, float x, float y, float z, float yaw) {
    if (!L) return nullptr;
    lua_getglobal(L, "ark");
    lua_getfield(L, -1, "spawn");
    lua_pushstring(L, path);
    lua_pushnumber(L, x); lua_pushnumber(L, y); lua_pushnumber(L, z); lua_pushnumber(L, yaw);
    void* r = nullptr;
    if (lua_pcall(L, 5, 2, 0) == LUA_OK) {
        if (lua_isinteger(L, -2)) r = (void*)(intptr_t)lua_tointeger(L, -2);
        else mlog("spawn: %s", lua_tostring(L, -1) ? lua_tostring(L, -1) : "?");
        lua_pop(L, 2);
    } else { mlog("spawn error: %s", lua_tostring(L, -1)); lua_pop(L, 1); }
    lua_pop(L, 1);
    return r;
}

static void* api_find_fn(const char* p) {
    static FindObjFn f;
    if (!f) {
        void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
        f = ue ? (FindObjFn)dlsym(ue, B_StaticFindObject) : nullptr;
    }
    if (!f) return nullptr;
    std::wstring w; for (const char* c = p; *c; ++c) w += (wchar_t)(unsigned char)*c;
    return f(nullptr, nullptr, w.c_str(), false);
}
static void api_call_fn(void* o, void* f, void* p) { g_original(o, f, p); }
static int api_on_event(const char* n, void (*cb)(void*, void*)) { g_native_ev[n] = cb; return 0; }
static const char* api_name_of(void* o) { static std::string s; s = nameOf(o); return s.c_str(); }

static ArkModel* api_model_load(const char* key, float scale) {
    if (key[0] == 47) g_models[key] = key;
    auto it = g_models.find(key ? key : "");
    if (it == g_models.end()) { mlog("model_load: '%s' no esta en mod.json", key ? key : "?"); return nullptr; }
    if (blend_is(it->second)) return blend_model_load(it->second.c_str(), scale);
    FILE* f = fopen(it->second.c_str(), "r");
    if (!f) { mlog("model_load: no abre %s", it->second.c_str()); return nullptr; }
    std::vector<float> P, T, N, op, ot, on;
    std::vector<int32_t> oi;
    std::vector<char> need;
    std::map<std::array<int, 3>, int> seen;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        float x, y, z;
        if (!strncmp(line, "v ", 2)) {
            if (sscanf(line + 2, "%f %f %f", &x, &y, &z) == 3) { P.push_back(x); P.push_back(y); P.push_back(z); }
        } else if (!strncmp(line, "vt ", 3)) {
            if (sscanf(line + 3, "%f %f", &x, &y) == 2) { T.push_back(x); T.push_back(y); }
        } else if (!strncmp(line, "vn ", 3)) {
            if (sscanf(line + 3, "%f %f %f", &x, &y, &z) == 3) { N.push_back(x); N.push_back(y); N.push_back(z); }
        } else if (!strncmp(line, "f ", 2)) {
            std::vector<int> ids;
            for (char* tok = strtok(line + 2, " \t\r\n"); tok; tok = strtok(nullptr, " \t\r\n")) {
                int v = 0, t = 0, n = 0;
                if (sscanf(tok, "%d/%d/%d", &v, &t, &n) != 3) {
                    t = n = 0;
                    if (sscanf(tok, "%d//%d", &v, &n) != 2) {
                        n = 0;
                        if (sscanf(tok, "%d/%d", &v, &t) != 2) { t = 0; v = 0; sscanf(tok, "%d", &v); }
                    }
                }
                int nv = (int)P.size() / 3, nt = (int)T.size() / 2, nn = (int)N.size() / 3;
                v = v < 0 ? nv + v : v - 1;
                t = t < 0 ? nt + t : t - 1;
                n = n < 0 ? nn + n : n - 1;
                if (v < 0 || v >= nv) continue;
                if (t < 0 || t >= nt) t = -1;
                if (n < 0 || n >= nn) n = -1;
                std::array<int, 3> k3 = {v, t, n};
                auto s = seen.find(k3);
                int id;
                if (s == seen.end()) {
                    id = (int)op.size() / 3;
                    seen[k3] = id;
                    op.push_back(P[v * 3] * scale); op.push_back(P[v * 3 + 2] * scale); op.push_back(P[v * 3 + 1] * scale);
                    ot.push_back(t >= 0 ? T[t * 2] : 0.f); ot.push_back(t >= 0 ? 1.f - T[t * 2 + 1] : 0.f);
                    if (n >= 0) { on.push_back(N[n * 3]); on.push_back(N[n * 3 + 2]); on.push_back(N[n * 3 + 1]); need.push_back(0); }
                    else { on.push_back(0); on.push_back(0); on.push_back(0); need.push_back(1); }
                } else id = s->second;
                ids.push_back(id);
            }
            for (size_t i = 1; i + 1 < ids.size(); i++) { oi.push_back(ids[0]); oi.push_back(ids[i]); oi.push_back(ids[i + 1]); }
        }
    }
    fclose(f);
    if (oi.empty()) { mlog("model_load: %s sin caras", it->second.c_str()); return nullptr; }
    for (size_t i = 0; i + 2 < oi.size(); i += 3) {
        int a = oi[i], b = oi[i + 1], c = oi[i + 2];
        float u[3], w[3];
        for (int k = 0; k < 3; k++) { u[k] = op[c * 3 + k] - op[a * 3 + k]; w[k] = op[b * 3 + k] - op[a * 3 + k]; }
        float nx = u[1] * w[2] - u[2] * w[1], ny = u[2] * w[0] - u[0] * w[2], nz = u[0] * w[1] - u[1] * w[0];
        int tri[3] = {a, b, c};
        for (int id : tri) if (need[id]) { on[id * 3] += nx; on[id * 3 + 1] += ny; on[id * 3 + 2] += nz; }
    }
    for (size_t i = 0; i < need.size(); i++) if (need[i]) {
        float* n = &on[i * 3];
        float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l > 1e-9f) { n[0] /= l; n[1] /= l; n[2] /= l; } else n[2] = 1;
    }
    ArkModel* m = (ArkModel*)calloc(1, sizeof(ArkModel));
    m->nv = (int32_t)(op.size() / 3); m->ni = (int32_t)oi.size();
    m->pos = (float*)malloc(op.size() * 4); memcpy(m->pos, op.data(), op.size() * 4);
    m->nrm = (float*)malloc(on.size() * 4); memcpy(m->nrm, on.data(), on.size() * 4);
    m->uv = (float*)malloc(ot.size() * 4);  memcpy(m->uv, ot.data(), ot.size() * 4);
    m->idx = (int32_t*)malloc(oi.size() * 4); memcpy(m->idx, oi.data(), oi.size() * 4);
    return m;
}

#include "draw.h"
static ArkAPI ark_make_api(const char* dir) {
    ArkAPI a = {2, dir, api_log, api_sym, api_ri32, api_rf32, api_ri64, api_wi32, api_wf32,
                api_spawn, api_find_fn, api_call_fn, api_on_event, api_name_of, api_model_load, api_spawn_model};
    return a;
}

static void native_pre(void* obj, void* func, void* params) {
    static bool in = false;
    if (in || g_native_ev.empty()) return;
    auto it = g_native_ev.find(nameOf(func));
    if (it == g_native_ev.end()) return;
    in = true; it->second(obj, params); in = false;
}
