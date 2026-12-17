// ABI de plugins nativos. El mod exporta: int ark_mod_init(const ArkAPI*); 0 = OK. Solo arm64-v8a.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct ArkModel {
    int32_t nv, ni;     // vertices, indices
    float* pos;         // nv*3, ya en ejes y unidades de UE (x, z, y del obj, por scale)
    float* nrm;         // nv*3
    float* uv;          // nv*2 (v invertida)
    int32_t* idx;       // ni
} ArkModel;
typedef struct ArkAPI {
    uint32_t version;                  // 2
    const char* mod_dir;
    void (*log)(const char*);
    void* (*ue_sym)(const char*);
    int32_t (*read_i32)(const void*, int32_t off);
    float   (*read_f32)(const void*, int32_t off);
    int64_t (*read_i64)(const void*, int32_t off);
    void (*write_i32)(void*, int32_t off, int32_t v);
    void (*write_f32)(void*, int32_t off, float v);
    // --- v2 ---
    void* (*spawn)(const char* class_path, float x, float y, float z, float yaw); // hilo de juego
    void* (*find_fn)(const char* path);                  // StaticFindObject (UFunction/UClass)
    void  (*call_fn)(void* obj, void* fn, void* params); // ProcessEvent
    int   (*on_event)(const char* name, void (*cb)(void* obj, void* params)); // antes del evento
    const char* (*name_of)(void* obj);
    ArkModel* (*model_load)(const char* key, float scale); // key de "models" en mod.json
    void* (*spawn_model)(const char* key, float scale, float x, float y, float z); // dibuja un .obj del mod
} ArkAPI;
#ifdef __cplusplus
}
#endif
