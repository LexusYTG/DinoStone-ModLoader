// ark.find("texto" [, max]): busca objetos cargados por ruta
#pragma once
struct UArr { void* data; int num; int max; };
static int l_find(lua_State* L) {
    const char* q = luaL_checkstring(L, 1);
    int lim = (int)luaL_optinteger(L, 2, 20);
    typedef void (*ObjsFn)(void*, UArr*, bool, int, int);
    typedef void (*PathFn)(const void*, const void*, UArr*);
    static ObjsFn objs = nullptr; static PathFn path = nullptr; static void* cls = nullptr;
    if (!cls) {
        void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
        if (!ue) return luaL_error(L, "find: no hay libUE4.so");
        FindObjFn fo = (FindObjFn)dlsym(ue, B_StaticFindObject);
        objs = (ObjsFn)dlsym(ue, B_GetObjectsOfClass);
        path = (PathFn)dlsym(ue, B_UObjectBaseUtility__GetPathName);
        if (!fo || !objs || !path) return luaL_error(L, "find: falta un simbolo");
        cls = fo(nullptr, nullptr, L"/Script/CoreUObject.Object", false);
        if (!cls) return luaL_error(L, "find: no encuentro UObject");
    }
    static UArr all = {nullptr, 0, 0}, name = {nullptr, 0, 0};
    all.num = 0;
    objs(cls, &all, true, 0, 0);
    char low[128]; size_t n = 0;
    for (; q[n] && n < 127; n++) low[n] = (q[n] >= 'A' && q[n] <= 'Z') ? q[n] + 32 : q[n];
    low[n] = 0;
    luaL_Buffer b; luaL_buffinit(L, &b);
    int hits = 0, used = 0;
    for (int i = 0; i < all.num; i++) {
        void* o = ((void**)all.data)[i];
        if (!o) continue;
        name.num = 0;
        path(o, nullptr, &name);
        char s[192], l[192]; int k = 0;
        const wchar_t* w = (const wchar_t*)name.data;
        for (; k < name.num && k < 191 && w[k]; k++) {
            s[k] = w[k] < 128 ? (char)w[k] : '?';
            l[k] = (s[k] >= 'A' && s[k] <= 'Z') ? s[k] + 32 : s[k];
        }
        s[k] = l[k] = 0;
        if (!strstr(l, low)) continue;
        hits++;
        if (hits <= lim && used + k < 1700) { luaL_addstring(&b, s); luaL_addchar(&b, '\n'); used += k + 1; }
    }
    char t[64]; snprintf(t, sizeof t, "total: %d de %d", hits, all.num);
    luaL_addstring(&b, t);
    luaL_pushresult(&b);
    return 1;
}
