#include "bindings.gen.h"
// libmodloader.so (arm64). Dependencias: Lua 5.4 y ShadowHook.
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>
#include <cstdint>
#include <algorithm>
#include <map>
#include <string>
#include <thread>
#include <vector>
#include <unordered_map>
#include "shadowhook.h"
extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "modloader", __VA_ARGS__)

// Ruta del mod activo (debe coincidir con la que use el launcher)
#include <cstdio>
#include <cstring>
static int g_curOrder = 1 << 30;  // turno del mod que se esta cargando (consola: al final)
// "priority" del primer nivel de mod.json; menor corre primero
static double json_priority(const std::string& s) {
    int depth = 0;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c == '{' || c == '[') depth++;
        else if (c == '}' || c == ']') depth--;
        else if (c == '"') {
            size_t a = ++i;
            while (i < s.size() && s[i] != '"') i += s[i] == '\\' ? 2 : 1;
            if (depth != 1 || i >= s.size() || s.compare(a, i - a, "priority") != 0) continue;
            size_t k = s.find_first_not_of(" \t\r\n", i + 1);
            if (k != std::string::npos && s[k] == ':') return strtod(s.c_str() + k + 1, nullptr);
        }
    }
    return 100;
}
static double mod_priority(const std::string& mod) {
    std::string path = "/data/data/com.studiowildcard.wardrumstudios.ark/files/mods/" + mod + "/mod.json", text;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        char buf[1024];
        for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) text.append(buf, n);
        fclose(f);
    }
    return json_priority(text);
}
static std::vector<std::string> active_mods() {
    std::vector<std::string> out;
    FILE* f = fopen("/data/data/com.studiowildcard.wardrumstudios.ark/files/active_mod.txt", "r");
    if (!f) return out;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0]) out.push_back(line);
    }
    fclose(f);
    std::sort(out.begin(), out.end());
    std::vector<std::pair<double, std::string>> ranked;
    for (auto& m : out) ranked.push_back({mod_priority(m), m});
    std::sort(ranked.begin(), ranked.end());
    out.clear();
    for (auto& r : ranked) out.push_back(r.second);
    return out;
}
#include "content.h"
static int l_scale(lua_State*);
static int l_find(lua_State*);
static int l_native(lua_State*);
static int l_obj(lua_State*);
static int l_hide(lua_State*);
static int l_attach(lua_State*);
static void ark_bridge_attach(lua_State*, void*, const char*);
static int l_debug(lua_State*);
#include <cstdarg>
#include <ctime>
#include <sys/stat.h>
static void mlog(const char* fmt, ...) {
    static bool first = true;
    const char* dir = "/sdcard/Android/media/com.studiowildcard.wardrumstudios.ark";
    mkdir(dir, 0775);
    char path[256];
    snprintf(path, sizeof path, "%s/modloader.log", dir);
    FILE* f = fopen(path, first ? "w" : "a");
    if (!f) return;
    first = false;
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    fprintf(f, "%02d:%02d ", t.tm_hour, t.tm_min);
    va_list a;
    va_start(a, fmt);
    vfprintf(f, fmt, a);
    va_end(a);
    fputc('\n', f);
    fclose(f);
}
#undef LOG
#define LOG(...) mlog(__VA_ARGS__)

struct FString { void* data; int32_t num; int32_t max; };
using ToStringFn = void (*)(const void*, FString*);
using ProcessEventFn = void (*)(void*, void*, void*);

static ToStringFn g_toString;
static ProcessEventFn g_original;
static lua_State* L;
static pid_t g_gameThread;
static std::unordered_map<uint64_t, std::string> g_names;
using Cbs = std::unordered_map<std::string, std::map<int, int>>;  // evento -> turno -> ref
static Cbs g_callbacks;
static Cbs g_after;
static bool g_spyOn = false; static std::unordered_map<std::string, int> g_seen;

// Lectura/escritura que devuelve error en vez de cerrar el juego
static bool mem(uintptr_t addr, void* buf, size_t n, bool write) {
    iovec local{buf, n}, remote{reinterpret_cast<void*>(addr), n};
    long r = syscall(write ? __NR_process_vm_writev : __NR_process_vm_readv,
                     getpid(), &local, 1, &remote, 1, 0);
    return r == static_cast<long>(n);
}

// UObject: el FName está en +0x18 (verificar en el juego)
#include <time.h>
static const std::string& nameOf(const void* obj) {
    static const std::string empty;
    static time_t t0 = 0;
    static int okc = 0;
    if (!t0) t0 = time(nullptr);
    if (!obj || time(nullptr) - t0 < 45) return empty;
    const char* fname = static_cast<const char*>(obj) + 0x18;
    uint64_t key = *reinterpret_cast<const uint64_t*>(fname);
    auto it = g_names.find(key);
    if (it != g_names.end()) return it->second;
    static FString s{};
    s.data = nullptr; s.num = 0; s.max = 0;
    g_toString(fname, &s);
    std::string out;
    if (s.data && s.num > 1) {
        bool wide = static_cast<uint16_t*>(s.data)[1] == 0;
        for (int i = 0; i < s.num - 1; i++) {
            uint32_t c = wide ? static_cast<uint32_t*>(s.data)[i]
                              : static_cast<uint16_t*>(s.data)[i];
            out += c < 128 ? static_cast<char>(c) : '?';
        }
    }
    if (okc++ < 8) LOG("nameOf ok: %s", out.c_str());
    return g_names.emplace(key, out).first->second;
}

template <typename T>
static int l_read(lua_State* l) {
    T v{};
    if (!mem(luaL_checkinteger(l, 1), &v, sizeof v, false)) return 0;  // nil
    if (static_cast<T>(0.5) != static_cast<T>(0)) lua_pushnumber(l, v);
    else lua_pushinteger(l, static_cast<lua_Integer>(v));
    return 1;
}

template <typename T>
static int l_write(lua_State* l) {
    T v = static_cast<T>(luaL_checknumber(l, 2));
    lua_pushboolean(l, mem(luaL_checkinteger(l, 1), &v, sizeof v, true));
    return 1;
}

// ark.on("NombreFuncion", function(obj, params) ... end)
static int l_on(lua_State* l) {
    const char* name = luaL_checkstring(l, 1);
    luaL_checktype(l, 2, LUA_TFUNCTION);
    lua_pushvalue(l, 2);
    g_callbacks[name][g_curOrder] = luaL_ref(l, LUA_REGISTRYINDEX);
    return 0;
}

static int l_name(lua_State* l) {
    uintptr_t obj = luaL_checkinteger(l, 1);
    uint64_t probe;
    if (!mem(obj + 0x18, &probe, sizeof probe, false)) return 0;
    lua_pushstring(l, nameOf(reinterpret_cast<void*>(obj)).c_str());
    return 1;
}

static int l_log(lua_State* l) {
    LOG("%s", luaL_checkstring(l, 1));
    return 0;
}

static int l_after(lua_State* l) { const char* n = luaL_checkstring(l, 1); luaL_checktype(l, 2, LUA_TFUNCTION); lua_pushvalue(l, 2); g_after[n][g_curOrder] = luaL_ref(l, LUA_REGISTRYINDEX); return 0; }

static int l_spy(lua_State* l) { g_spyOn = lua_toboolean(l, 1); g_seen.clear(); return 0; }
static void mob_register(lua_State*);
static void ark_move(lua_State*);
static std::map<std::string, std::string> g_models;
static void mob_update(void*, const std::string&);
static void startLua() {
    L = luaL_newstate();
    luaL_openlibs(L);
    const luaL_Reg api[] = {
        {"on", l_on}, {"scale", l_scale}, {"find", l_find}, {"native", l_native}, {"obj", l_obj}, {"hide", l_hide}, {"attach", l_attach}, {"debug", l_debug}, {"after", l_after}, {"spy", l_spy}, {"name", l_name}, {"log", l_log},
        {"read_int", l_read<int32_t>}, {"write_int", l_write<int32_t>},
        {"read_float", l_read<float>}, {"write_float", l_write<float>},
        {"read_ptr", l_read<int64_t>}, {nullptr, nullptr}};
    luaL_newlib(L, api);
    lua_setglobal(L, "ark");
    luaL_dostring(L, R"L(
        tabla = {}
        function guardar(k, v) tabla[k] = v; ark.log("guardado " .. k) end
        function exportar()
            local f = assert(io.open("/sdcard/Android/media/com.studiowildcard.wardrumstudios.ark/functions.lua", "w"))
            f:write("return {\n")
            for k, v in pairs(tabla) do f:write(string.format("  [%q] = %q,\n", k, v)) end
            f:write("}\n"); f:close(); ark.log("exportado")
        end
    )L");
    mob_register(L); ark_move(L);
    ark_register_spawn(L);
    ark_extra(L);
    g_models.clear();
    int order = 0;
    for (const std::string& mod : active_mods()) {
        g_curOrder = order++;
        LOG("mod %d: %s", order, mod.c_str());
        if (ark_load_mod(L, mod) != LUA_OK) {
            LOG("error en mod %s: %s", mod.c_str(), lua_tostring(L, -1));
        }
        lua_settop(L, 0);
    }
    g_curOrder = 1 << 30;
}

#include <mutex>
#include <atomic>
static std::mutex g_cmdLock;
static std::string g_cmd;
static std::atomic<bool> g_hasCmd{false};
#include "console.h"
static void runConsole() {
    if (!g_hasCmd.exchange(false)) return;
    std::string c;
    { std::lock_guard<std::mutex> k(g_cmdLock); c.swap(g_cmd); }
    console_exec(L, c.c_str());
}
#include "debug.h"
#include "call.h"
#include "find.h"
#include <android/log.h>
#include "bridge.h"
#include "dino.h"
#include "native.h"
#include "mob.h"
static void run_callbacks(Cbs& map, const std::string& ev, void* obj, void* params) {
    auto it = map.find(ev);
    if (it == map.end()) return;
    std::vector<int> refs;
    for (auto& kv : it->second) refs.push_back(kv.second);
    for (int ref : refs) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        lua_pushinteger(L, reinterpret_cast<lua_Integer>(obj));
        lua_pushinteger(L, reinterpret_cast<lua_Integer>(params));
        if (lua_pcall(L, 2, 1, 0) != LUA_OK) {
            LOG("error en callback: %s", lua_tostring(L, -1));
            lua_pop(L, 1);
            continue;
        }
        bool stop = lua_isboolean(L, -1) && lua_toboolean(L, -1);
        lua_pop(L, 1);
        if (stop) break;  // return true: los siguientes no reciben el evento
    }
}
static void hooked(void* obj, void* func, void* params) {
    // Se asume que el primer hilo que pasa por aquí es el del juego
    if (!g_gameThread) g_gameThread = gettid();
    static bool busy = false;
    if (gettid() == g_gameThread && !busy) {
        busy = true;
        if (!L) startLua();
        runConsole();
        const std::string& n = nameOf(func); if (g_spyOn && g_seen.emplace(n, 0).second) LOG("fn: %s", n.c_str());
        run_callbacks(g_callbacks, n, obj, params);
        busy = false;
    }
    g_ctx = obj;
    if (gettid() == g_gameThread) dbg_tick(obj, func);
    if (gettid() == g_gameThread) native_pre(obj, func, params);
    if (L && gettid() == g_gameThread && !busy) {
        busy = true;
        mob_update(obj, nameOf(func));
        busy = false;
    }
    g_original(obj, func, params);
    if (L && gettid() == g_gameThread && !busy) {
        busy = true;
        run_callbacks(g_after, nameOf(func), obj, params);
        busy = false;
    }
}

static void install() {
    void* ue;
    while (!(ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD))) usleep(100000);
    g_toString = reinterpret_cast<ToStringFn>(dlsym(ue, B_FName__ToString));
    void* pe = dlsym(ue, B_UObject__ProcessEvent);
    if (!g_toString || !pe) { LOG("faltan simbolos"); return; }
    shadowhook_init(SHADOWHOOK_MODE_UNIQUE, false);
    if (!shadowhook_hook_func_addr(pe, reinterpret_cast<void*>(hooked),
                                   reinterpret_cast<void**>(&g_original)))
        LOG("hook fallido: %d", shadowhook_get_errno());
    else
        LOG("hook instalado");
}

extern "C" JNIEXPORT jint JNI_OnLoad(JavaVM*, void*) {
    std::thread(install).detach();
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL Java_ark_modloader_Console_send(JNIEnv* env, jclass, jstring s) {
    const char* c = env->GetStringUTFChars(s, nullptr);
    if (!c) return;
    { std::lock_guard<std::mutex> k(g_cmdLock); g_cmd += c; g_cmd += '\n'; }
    g_hasCmd = true;
    env->ReleaseStringUTFChars(s, c);
}
