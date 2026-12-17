// ark.obj(ruta), ark.hide(actor [,bool]), ark.attach(hijo, padre)
#pragma once
static void* dino_find(const char* s) {
    static FindObjFn find = nullptr;
    if (!find) {
        void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
        if (ue) find = (FindObjFn)dlsym(ue, B_StaticFindObject);
    }
    if (!find) return nullptr;
    wchar_t w[256]; int i = 0;
    for (; s[i] && i < 255; i++) w[i] = (unsigned char)s[i];
    w[i] = 0;
    return find(nullptr, nullptr, w, false);
}
static int l_obj(lua_State* l) {
    void* o = dino_find(luaL_checkstring(l, 1));
    if (o) lua_pushinteger(l, (lua_Integer)(intptr_t)o); else lua_pushnil(l);
    return 1;
}
static int l_hide(lua_State* l) {
    void* obj = (void*)(intptr_t)luaL_checkinteger(l, 1);
    void* fn = dino_find("/Script/Engine.Actor:SetActorHiddenInGame");
    if (!obj || !fn) return luaL_error(l, "hide: falta actor o funcion");
    unsigned char p[16] = {0};
    p[0] = lua_isnoneornil(l, 2) ? 1 : lua_toboolean(l, 2);
    g_original(obj, fn, p);
    return 0;
}
static int l_attach(lua_State* l) {
    void* child = (void*)(intptr_t)luaL_checkinteger(l, 1);
    void* parent = (void*)(intptr_t)luaL_checkinteger(l, 2);
    void* fn = dino_find("/Script/Engine.Actor:K2_AttachToActor");
    if (!child || !parent || !fn) return luaL_error(l, "attach: falta actor o funcion");
    alignas(8) unsigned char p[64] = {0};
    memcpy(p, &parent, sizeof parent);
    p[16] = 2; p[17] = 2; p[18] = 1;
    g_original(child, fn, p);
    return 0;
}
