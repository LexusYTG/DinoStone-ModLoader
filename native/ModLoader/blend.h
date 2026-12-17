// blend.h: .blend (Blender 3.6 a 5.x, con o sin zstd) -> ArkModel. Usa zmin y el DNA1 del archivo.
#pragma once
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <initializer_list>
#include <string>
#include <vector>
#include <map>
#include "ark_api.h"
#include "zmin.h"

static void mlog(const char* fmt, ...);

namespace blend {
struct Blk { uint64_t old; size_t off; int64_t len; char code[5]; };
struct Lay { std::string name; const uint8_t* p; int64_t bytes; };
struct File {
    std::vector<uint8_t> raw;
    std::vector<Blk> blks;
    std::map<uint64_t, int> byOld;
    std::vector<std::string> names, types;
    std::vector<int> tlen;
    std::map<std::string, std::map<std::string, std::pair<int, int>>> fld;
    std::map<std::string, int> ssize;
};
static inline uint16_t u16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint32_t u32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint64_t u64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline float f32(const uint8_t* p, size_t i) { float v; memcpy(&v, p + i * 4, 4); return v; }
static inline int32_t i32(const uint8_t* p, size_t i) { int32_t v; memcpy(&v, p + i * 4, 4); return v; }

static bool readDna(File& F, const uint8_t* s, size_t n) {
    size_t p = 0;
    auto al = [&] { p = (p + 3) & ~(size_t)3; };
    auto strs = [&](std::vector<std::string>& out) -> bool {
        if (p + 4 > n) return false;
        uint32_t c = u32(s + p); p += 4;
        for (uint32_t i = 0; i < c; i++) {
            size_t q = p; while (q < n && s[q]) q++;
            if (q >= n) return false;
            out.emplace_back((const char*)s + p, q - p); p = q + 1;
        }
        al(); return true;
    };
    if (n < 16 || memcmp(s, "SDNA", 4) || memcmp(s + 4, "NAME", 4)) return false;
    p = 8;
    if (!strs(F.names)) return false;
    if (p + 4 > n || memcmp(s + p, "TYPE", 4)) return false;
    p += 4; if (!strs(F.types)) return false;
    if (p + 4 > n || memcmp(s + p, "TLEN", 4)) return false;
    p += 4; size_t nt = F.types.size();
    if (p + nt * 2 > n) return false;
    for (size_t i = 0; i < nt; i++) F.tlen.push_back(u16(s + p + i * 2));
    p += nt * 2; al();
    if (p + 8 > n || memcmp(s + p, "STRC", 4)) return false;
    p += 4; uint32_t ns = u32(s + p); p += 4;
    for (uint32_t i = 0; i < ns; i++) {
        if (p + 4 > n) return false;
        int ty = u16(s + p), nf = u16(s + p + 2); p += 4;
        if (ty >= (int)nt || p + (size_t)nf * 4 > n) return false;
        auto& m = F.fld[F.types[ty]];
        F.ssize[F.types[ty]] = F.tlen[ty];
        int off = 0;
        for (int k = 0; k < nf; k++, p += 4) {
            int ft = u16(s + p), fn = u16(s + p + 2);
            if (ft >= (int)nt || fn >= (int)F.names.size()) return false;
            const std::string& nm = F.names[fn];
            if (nm.empty()) continue;
            int sz = (nm[0] == '*' || nm[0] == '(') ? 8 : F.tlen[ft];
            int mul = 1;
            for (size_t q = nm.find('['); q != std::string::npos; q = nm.find('[', q + 1)) mul *= atoi(nm.c_str() + q + 1);
            size_t a = nm.find_first_not_of('*');
            std::string key = a == std::string::npos ? nm : nm.substr(a);
            size_t b = key.find('['); if (b != std::string::npos) key.resize(b);
            m[key] = {off, sz * mul};
            off += sz * mul;
        }
    }
    return true;
}

static bool parse(File& F) {
    const uint8_t* d = F.raw.data(); size_t n = F.raw.size(), p, hdr;
    if (n < 17 || memcmp(d, "BLENDER", 7)) { mlog("blend: cabecera invalida"); return false; }
    bool nh = d[7] >= '0' && d[7] <= '9';
    if (nh) {
        char h[3] = {(char)d[7], (char)d[8], 0}; p = atoi(h);
        if (d[9] != '-' || d[12] != 'v') { mlog("blend: solo 64 bits little endian"); return false; }
        hdr = 32;
    } else {
        p = 12;
        if (d[7] != '-' || d[8] != 'v') { mlog("blend: solo 64 bits little endian"); return false; }
        hdr = 24;
    }
    bool haveDna = false;
    while (p + hdr <= n) {
        Blk b; memcpy(b.code, d + p, 4); b.code[4] = 0;
        b.old = u64(d + p + 8);
        int64_t len = nh ? (int64_t)u64(d + p + 16) : (int64_t)u32(d + p + 4);
        if (len < 0 || p + hdr + (uint64_t)len > n) { mlog("blend: bloque truncado"); return false; }
        b.off = p + hdr; b.len = len;
        if (!strcmp(b.code, "ENDB")) break;
        if (!strcmp(b.code, "DNA1")) {
            if (!readDna(F, d + b.off, (size_t)len)) { mlog("blend: DNA1 invalido"); return false; }
            haveDna = true;
        }
        if (b.old) F.byOld[b.old] = (int)F.blks.size();
        F.blks.push_back(b);
        p = b.off + (size_t)len;
    }
    if (!haveDna) { mlog("blend: sin DNA1"); return false; }
    return true;
}

static bool open(File& F, const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { mlog("blend: no abre %s", path); return false; }
    std::vector<uint8_t> in; uint8_t b[65536]; size_t k;
    while ((k = fread(b, 1, sizeof b, f)) > 0) in.insert(in.end(), b, b + k);
    fclose(f);
    if (in.size() > 4 && in[0] == 0x28 && in[1] == 0xB5 && in[2] == 0x2F && in[3] == 0xFD) {
        zmin::Buf o;
        if (!zmin::decompress(in.data(), in.size(), o)) { mlog("blend: zstd fallo"); return false; }
        F.raw.assign(o.data(), o.data() + o.size());
    } else F.raw.swap(in);
    return parse(F);
}

static const uint8_t* res(File& F, uint64_t ptr, int64_t* bytes) {
    if (!ptr) return nullptr;
    auto it = F.byOld.find(ptr); if (it == F.byOld.end()) return nullptr;
    const Blk& b = F.blks[it->second];
    if (bytes) *bytes = b.len;
    return F.raw.data() + b.off;
}

static bool fo(File& F, const char* st, std::initializer_list<const char*> ks, int& off) {
    auto it = F.fld.find(st); if (it == F.fld.end()) return false;
    for (auto k : ks) { auto f = it->second.find(k); if (f != it->second.end()) { off = f->second.first; return true; } }
    return false;
}

static void dump(File& F, const char* st) {
    auto it = F.fld.find(st);
    if (it == F.fld.end()) { mlog("blend: DNA sin struct %s", st); return; }
    std::string s; for (auto& e : it->second) { s += e.first; s += ' '; }
    mlog("blend: campos de %s: %.900s", st, s.c_str());
}

static std::vector<Lay> layers(File& F, const uint8_t* cd) {
    std::vector<Lay> r; int oL, oT, oN, oD;
    if (!fo(F, "CustomData", {"layers"}, oL) || !fo(F, "CustomData", {"totlayer"}, oT) ||
        !fo(F, "CustomDataLayer", {"name"}, oN) || !fo(F, "CustomDataLayer", {"data"}, oD)) return r;
    int ls = F.ssize["CustomDataLayer"], tot = (int)u32(cd + oT);
    int64_t lb = 0; const uint8_t* la = res(F, u64(cd + oL), &lb);
    if (!la || ls <= 0) return r;
    for (int i = 0; i < tot && (int64_t)(i + 1) * ls <= lb; i++) {
        const uint8_t* e = la + (size_t)i * ls; Lay y;
        y.name.assign((const char*)e + oN, strnlen((const char*)e + oN, 68));
        y.bytes = 0; y.p = res(F, u64(e + oD), &y.bytes);
        if (y.p) r.push_back(y);
    }
    return r;
}

static void storageLayers(File& F, const uint8_t* mb, std::vector<Lay>& vl, std::vector<Lay>& cl) {
    int oS, oA, oN2, oN, oDt, oDom, oD, oAD, oAS;
    if (!fo(F, "Mesh", {"attribute_storage"}, oS) || !fo(F, "AttributeStorage", {"dna_attributes"}, oA) ||
        !fo(F, "AttributeStorage", {"dna_attributes_num"}, oN2) || !fo(F, "Attribute", {"name"}, oN) ||
        !fo(F, "Attribute", {"domain"}, oDom) || !fo(F, "Attribute", {"data"}, oD) ||
        !fo(F, "AttributeArray", {"data"}, oAD) || !fo(F, "AttributeArray", {"is_single"}, oAS)) return;
    (void)oDt;
    const uint8_t* st = mb + oS;
    int num = i32(st + oN2, 0), as = F.ssize["Attribute"];
    int64_t ab = 0; const uint8_t* arr = res(F, u64(st + oA), &ab);
    if (!arr || as <= 0) return;
    for (int i = 0; i < num && (int64_t)(i + 1) * as <= ab; i++) {
        const uint8_t* a = arr + (size_t)i * as;
        int64_t nb = 0; const uint8_t* np = res(F, u64(a + oN), &nb);
        if (!np) continue;
        Lay y; y.name.assign((const char*)np, strnlen((const char*)np, (size_t)nb));
        int dom = a[oDom];
        int64_t ab2 = 0; const uint8_t* ar = res(F, u64(a + oD), &ab2);
        if (!ar || ar[oAS]) continue;
        y.bytes = 0; y.p = res(F, u64(ar + oAD), &y.bytes);
        if (!y.p) continue;
        if (dom == 0) vl.push_back(y); else if (dom == 3) cl.push_back(y);
    }
}
static ArkModel* loadMesh(File& F, float sc) {
    int oV, oF, oC, oVD, oCD, oFO = 0;
    if (!fo(F, "Mesh", {"verts_num", "totvert"}, oV) || !fo(F, "Mesh", {"faces_num", "totpoly", "totface"}, oF) ||
        !fo(F, "Mesh", {"corners_num", "totloop"}, oC) || !fo(F, "Mesh", {"vert_data", "vdata"}, oVD) ||
        !fo(F, "Mesh", {"corner_data", "ldata"}, oCD)) { dump(F, "Mesh"); return nullptr; }
    int mx = oV; if (oF > mx) mx = oF; if (oC > mx) mx = oC;
    const Blk* best = nullptr; int bv = 0;
    for (auto& b : F.blks) {
        if (strcmp(b.code, "ME") || b.len < (int64_t)mx + 4) continue;
        int nv = i32(F.raw.data() + b.off + oV, 0);
        if (nv > bv) { bv = nv; best = &b; }
    }
    if (!best) { mlog("blend: no hay mallas"); return nullptr; }
    const uint8_t* mb = F.raw.data() + best->off;
    int nv = i32(mb + oV, 0), nf = i32(mb + oF, 0), nl = i32(mb + oC, 0);
    std::vector<Lay> vl = layers(F, mb + oVD), cl = layers(F, mb + oCD);
    storageLayers(F, mb, vl, cl);
    const uint8_t *pos = nullptr, *cv = nullptr, *uv = nullptr, *fof = nullptr;
    for (auto& y : vl) if (y.name == "position" && y.bytes >= (int64_t)nv * 12) pos = y.p;
    for (auto& y : cl) if (y.name == ".corner_vert" && y.bytes >= (int64_t)nl * 4) cv = y.p;
    for (int pass = 0; pass < 2 && !uv; pass++)
        for (auto& y : cl) {
            if (y.name.empty() || y.name[0] == '.') continue;
            if (pass == 0 && (y.bytes < (int64_t)nl * 8 || (y.name.find("UV") == std::string::npos && y.name.find("uv") == std::string::npos))) continue;
            if (pass == 1 && y.bytes != (int64_t)nl * 8) continue;
            uv = y.p; break;
        }
    if (!pos || !cv) {
        std::string s; for (auto& y : vl) s += y.name + " "; s += "| ";
        for (auto& y : cl) s += y.name + " ";
        mlog("blend: faltan position/.corner_vert; capas: %s", s.c_str());
        return nullptr;
    }
    if (fo(F, "Mesh", {"face_offset_indices", "poly_offset_indices"}, oFO)) {
        int64_t fb = 0; fof = res(F, u64(mb + oFO), &fb);
        if (fof && fb < (int64_t)(nf + 1) * 4) fof = nullptr;
    }
    if (!fof && !(nl % 3 == 0 && nf == nl / 3)) { mlog("blend: sin face_offset_indices"); dump(F, "Mesh"); return nullptr; }
    for (int c = 0; c < nl; c++) { int v = i32(cv, c); if (v < 0 || v >= nv) { mlog("blend: corner_vert fuera de rango"); return nullptr; } }
    std::vector<int32_t> tri;
    for (int f = 0; f < nf; f++) {
        int s = fof ? i32(fof, f) : f * 3, e = fof ? i32(fof, f + 1) : s + 3;
        if (s < 0 || e > nl || e - s < 3) continue;
        for (int k = s + 1; k + 1 < e; k++) { tri.push_back(s); tri.push_back(k); tri.push_back(k + 1); }
    }
    if (tri.empty()) { mlog("blend: sin triangulos"); return nullptr; }
    std::vector<float> vn((size_t)nv * 3, 0.f);
    for (size_t t = 0; t + 2 < tri.size(); t += 3) {
        int v[3] = {i32(cv, tri[t]), i32(cv, tri[t + 1]), i32(cv, tri[t + 2])};
        float a[3], b[3], c[3], n[3];
        for (int i = 0; i < 3; i++) { a[i] = f32(pos, (size_t)v[1] * 3 + i) - f32(pos, (size_t)v[0] * 3 + i); b[i] = f32(pos, (size_t)v[2] * 3 + i) - f32(pos, (size_t)v[0] * 3 + i); }
        c[0] = a[1] * b[2] - a[2] * b[1]; c[1] = a[2] * b[0] - a[0] * b[2]; c[2] = a[0] * b[1] - a[1] * b[0];
        for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) vn[(size_t)v[j] * 3 + i] += c[i];
        (void)n;
    }
    ArkModel* m = (ArkModel*)calloc(1, sizeof(ArkModel));
    m->nv = nl; m->ni = (int32_t)tri.size();
    m->pos = (float*)malloc(sizeof(float) * nl * 3); m->nrm = (float*)malloc(sizeof(float) * nl * 3);
    m->uv = (float*)malloc(sizeof(float) * nl * 2); m->idx = (int32_t*)malloc(sizeof(int32_t) * tri.size());
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (int c = 0; c < nl; c++) {
        int v = i32(cv, c);
        float x = f32(pos, (size_t)v * 3) * sc, y = -f32(pos, (size_t)v * 3 + 1) * sc, z = f32(pos, (size_t)v * 3 + 2) * sc;
        m->pos[c * 3] = x; m->pos[c * 3 + 1] = y; m->pos[c * 3 + 2] = z;
        float nx = vn[(size_t)v * 3], ny = -vn[(size_t)v * 3 + 1], nz = vn[(size_t)v * 3 + 2];
        float l = sqrtf(nx * nx + ny * ny + nz * nz);
        if (l > 1e-12f) { nx /= l; ny /= l; nz /= l; } else { nx = 0; ny = 0; nz = 1; }
        m->nrm[c * 3] = nx; m->nrm[c * 3 + 1] = ny; m->nrm[c * 3 + 2] = nz;
        m->uv[c * 2] = uv ? f32(uv, (size_t)c * 2) : 0.f;
        m->uv[c * 2 + 1] = uv ? 1.f - f32(uv, (size_t)c * 2 + 1) : 0.f;
        float q[3] = {x, y, z};
        for (int i = 0; i < 3; i++) { if (q[i] < lo[i]) lo[i] = q[i]; if (q[i] > hi[i]) hi[i] = q[i]; }
    }
    memcpy(m->idx, tri.data(), sizeof(int32_t) * tri.size());
    mlog("blend: nv=%d ni=%d uv=%d bbox=%.1f x %.1f x %.1f", m->nv, m->ni, uv ? 1 : 0, hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]);
    return m;
}

static inline bool isBlend(const std::string& p) { size_t n = p.size(); return n > 6 && !strcasecmp(p.c_str() + n - 6, ".blend"); }
static ArkModel* load(const char* path, float scale) {
    File F; if (!open(F, path)) return nullptr;
    return loadMesh(F, scale);
}
}  // namespace blend

static inline bool blend_is(const std::string& p) { return blend::isBlend(p); }
static ArkModel* blend_model_load(const char* path, float scale) { return blend::load(path, scale); }
