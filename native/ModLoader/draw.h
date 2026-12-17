#include <functional>
#include <map>
#include <array>
#include <vector>
#include <algorithm>
// spawn_model: dibuja un .obj de mod.json como UProceduralMeshComponent en un actor vacio
#pragma once
struct ArkArr { void* data; int32_t num, max; };
using ConstructFn = void* (*)(void*, void*, uint64_t, uint32_t, void*, bool, void*);
using ClsFn = void* (*)();
using SectionFn = void (*)(void*, int, const ArkArr&, const ArkArr&, const ArkArr&, const ArkArr&, const ArkArr&, const ArkArr&, bool);
using CompFn = void (*)(void*);
using RootFn = void (*)(void*, void*);


// Colision automatica: una caja convexa por pieza conectada del modelo
static void auto_collision(void* ue, void* comp, ArkModel* m) {
    auto add = (void (*)(void*, ArkArr*))dlsym(ue, B_UProceduralMeshComponent__AddCollisionConvexMesh);
    auto upd = (void (*)(void*))dlsym(ue, B_UProceduralMeshComponent__UpdateCollision);
    if (!add || !upd) { mlog("colision auto: faltan simbolos"); return; }
    const float* P = (const float*)m->pos;
    int n = 0;
    for (int i = 0; i + 2 < m->ni; i += 3) {
        int id[3] = {(int)m->idx[i], (int)m->idx[i+1], (int)m->idx[i+2]};
        if (id[0] >= m->nv || id[1] >= m->nv || id[2] >= m->nv) continue;
        float a[3], b[3], v[18];
        for (int k = 0; k < 3; k++) { a[k] = P[id[1]*3+k] - P[id[0]*3+k]; b[k] = P[id[2]*3+k] - P[id[0]*3+k]; }
        float N[3] = {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
        float len = __builtin_sqrtf(N[0]*N[0] + N[1]*N[1] + N[2]*N[2]);
        if (len < 1e-4f) continue;
        for (int c = 0; c < 6; c++) for (int k = 0; k < 3; k++) v[c*3+k] = P[id[c%3]*3+k] + (c < 3 ? 1.f : -1.f) * N[k] / len;
        ArkArr box{v, 6, 6}; add(comp, &box); n++;
    }
    upd(comp);
    mlog("colision exacta: %d triangulos", n);
    mlog("colision auto: %d cajas", n);
}

static void* api_spawn_model(const char* key, float scale, float x, float y, float z) {
    void* ue = dlopen("libUE4.so", RTLD_NOW | RTLD_NOLOAD);
    if (!ue) return nullptr;
    auto construct = (ConstructFn)dlsym(ue, B_StaticConstructObject);
    auto cls = (ClsFn)dlsym(ue, B_UProceduralMeshComponent__StaticClass);
    auto section = (SectionFn)dlsym(ue, B_UProceduralMeshComponent__CreateMeshSection);
    auto reg = (CompFn)dlsym(ue, B_UActorComponent__RegisterComponent);
    auto setroot = (RootFn)dlsym(ue, B_AActor__SetRootComponent);
    if (!construct || !cls || !section || !reg || !setroot) { mlog("spawn_model: faltan simbolos"); return nullptr; }
    ArkModel* m = api_model_load(key, scale);
    if (!m) return nullptr;
    void* actor = api_spawn("/Script/Engine.Actor", x, y, z, 0);
    if (!actor) { mlog("spawn_model: no se pudo crear el actor"); return nullptr; }
    void* comp = construct(cls(), actor, 0, 0, nullptr, false, nullptr);
    if (!comp) { mlog("spawn_model: no se pudo crear el componente"); return nullptr; }
    *((unsigned char*)comp + 0x978) = 0;  // bUseComplexAsSimpleCollision
    *((unsigned char*)comp + 0x978) = 0;  // bUseComplexAsSimpleCollision
    ArkArr v = {m->pos, m->nv, m->nv}, t = {m->idx, m->ni, m->ni}, n = {m->nrm, m->nv, m->nv},
           u = {m->uv, m->nv, m->nv}, e = {nullptr, 0, 0};
    section(comp, 0, v, t, n, u, e, e, g_solid);
    setroot(actor, comp);
    reg(comp);
    auto ce = (void (*)(void*, int))dlsym(ue, B_UPrimitiveComponent__SetCollisionEnabled);
    auto cr = (void (*)(void*, int))dlsym(ue, B_UPrimitiveComponent__SetCollisionResponseToAllChannels);
    if (ce) ce(comp, 3);
    if (cr) cr(comp, 2);
    mlog("colision: solid=%d ce=%d cr=%d", g_solid, !!ce, !!cr);
    if (g_solid) section(comp, 0, v, t, n, u, e, e, true);
    auto setloc = (bool (*)(void*, const float*, bool, void*, int))dlsym(ue, B_AActor__SetActorLocation);
    if (setloc) { float p3[3] = {x, y, z}; setloc(actor, p3, false, nullptr, 0); } else mlog("spawn_model: falta SetActorLocation");
    mlog("spawn_model: '%s' actor=%p comp=%p nv=%d", key, actor, comp, m->nv);
    if (g_solid) auto_collision(ue, comp, m);
    free(m->pos); free(m->nrm); free(m->uv); free(m->idx); free(m);
    return actor;
}
