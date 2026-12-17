// ark.debug(bool): escribe stats 1 vez por segundo para el overlay Java
#pragma once
#include <atomic>
#include <ctime>
#include <cstdio>
static std::atomic<bool> g_dbg{false};
static int l_debug(lua_State* l) {
    g_dbg = lua_toboolean(l, 1);
    LOG("debug %s", g_dbg ? "on" : "off");
    return 0;
}
static double dbg_now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void dbg_tick(void* obj, void* func) {
    if (!g_dbg.load()) return;
    static const char* OUT = "/data/data/com.studiowildcard.wardrumstudios.ark/files/debug_stats.txt";
    static const char* TMP = "/data/data/com.studiowildcard.wardrumstudios.ark/files/debug_stats.tmp";
    static unsigned long ev = 0;
    static double t0 = 0, tpos = 0;
    static float pos[3] = {0, 0, 0};
    static void* getLoc = nullptr; static void* guo = nullptr;
    static bool tried = false, logged = false;
    ev++;
    double t = dbg_now();
    if (!tried) {
        tried = true; t0 = t;
        void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
        FindObjFn find = ue ? (FindObjFn)dlsym(ue, B_StaticFindObject) : nullptr;
        if (find) getLoc = find(nullptr, nullptr, L"/Script/Engine.Actor:K2_GetActorLocation", false);
        if (ue) guo = dlsym(ue, "GUObjectArray");
        LOG("debug: getLoc=%p guo=%p", getLoc, guo);
        if (guo) {
            char b[200]; int o = 0; int32_t v;
            for (int i = 0; i < 12; i++) { v = 0; mem((uintptr_t)guo + i * 4, &v, 4, false); o += snprintf(b + o, sizeof b - o, "%x ", v); }
            LOG("debug: GUObjectArray words: %s", b);
        }
    }
    if (getLoc && t - tpos > 0.2 && nameOf(func) == "BPModifyFOV") {
        tpos = t;
        if (!logged) { logged = true; LOG("debug: pos desde %s", nameOf(obj).c_str()); }
        float p[4] = {0, 0, 0, 0};
        g_original(obj, getLoc, p);
        pos[0] = p[0]; pos[1] = p[1]; pos[2] = p[2];
    }
    if (t - t0 >= 1.0) {
        unsigned long rate = (unsigned long)(ev / (t - t0));
        ev = 0; t0 = t;
        int32_t n = -1;
        if (guo) mem((uintptr_t)guo + 36, &n, 4, false);
        if (n < 1000 || n > 20000000) n = -1;
        FILE* f = fopen(TMP, "w");
        if (f) {
            fprintf(f, "%.0f %.0f %.0f\n%d\n%lu\n", pos[0], pos[1], pos[2], n, rate);
            fclose(f);
            rename(TMP, OUT);
        }
    }
}
