// zmin.h: descompresor zstd minimo (RFC 8878), sin dependencias ni diccionarios
#pragma once
#include <stdint.h>
#include <string.h>
#include <vector>
namespace zmin {
typedef std::vector<uint8_t> Buf;
static inline int hib(uint32_t v) { int r = 0; while (v >>= 1) r++; return r; }

struct Rev {  // bits hacia atras
    const uint8_t* b; int64_t len, pos;
    bool init(const uint8_t* s, size_t n) {
        if (!n || !s[n - 1]) return false;
        b = s; len = (int64_t)n; int h = 7;
        while (!((s[n - 1] >> h) & 1)) h--;
        pos = (int64_t)(n - 1) * 8 + h; return true;
    }
    uint32_t peek(int n) const {
        if (!n) return 0;
        int64_t q = pos - n, k = q >> 3; uint64_t v = 0;
        for (int i = 0; i < 6; i++) { int64_t j = k + i; if (j >= 0 && j < len) v |= (uint64_t)b[j] << (8 * i); }
        return (uint32_t)((v >> (q & 7)) & ((1ull << n) - 1));
    }
    uint32_t get(int n) { uint32_t v = peek(n); pos -= n; return v; }
};
struct Fwd {  // bits hacia adelante
    const uint8_t* b; size_t n; uint64_t pos;
    uint32_t peek(int k) const {
        uint64_t v = 0; size_t by = pos >> 3;
        for (int i = 0; i < 5; i++) if (by + i < n) v |= (uint64_t)b[by + i] << (8 * i);
        return (uint32_t)((v >> (pos & 7)) & ((1u << k) - 1));
    }
    uint32_t get(int k) { uint32_t v = peek(k); pos += k; return v; }
};
struct Fse { int al = 0; uint8_t sym[512]; uint8_t nb[512]; uint16_t base[512]; };
struct Huf { int mb = 0; bool ok = false; uint8_t sym[4096]; uint8_t nb[4096]; };
struct St { Huf huf; Fse ll, of, ml; bool hl = false, ho = false, hm = false; uint32_t rep[3] = {1, 4, 8}; };

static bool build(Fse& t, const int16_t* c, int ns, int al) {
    int size = 1 << al, high = size - 1; uint16_t nx[256];
    t.al = al;
    for (int s = 0; s < ns; s++) { if (c[s] == -1) { t.sym[high--] = (uint8_t)s; nx[s] = 1; } else nx[s] = (uint16_t)c[s]; }
    int step = (size >> 1) + (size >> 3) + 3, mask = size - 1, pos = 0;
    for (int s = 0; s < ns; s++) for (int i = 0; i < c[s]; i++) {
        t.sym[pos] = (uint8_t)s;
        do pos = (pos + step) & mask; while (pos > high);
    }
    if (pos != 0) return false;
    for (int u = 0; u < size; u++) {
        int s = t.sym[u]; int x = nx[s]++; int nb = al - hib(x);
        t.nb[u] = (uint8_t)nb; t.base[u] = (uint16_t)((x << nb) - size);
    }
    return true;
}
static int readNorm(const uint8_t* s, size_t n, Fse& t, int maxSym, int maxAl) {
    Fwd r{s, n, 0};
    int al = (int)r.get(4) + 5; if (al > maxAl) return -1;
    int16_t c[256]; memset(c, 0, sizeof c);
    int rem = (1 << al) + 1, thr = 1 << al, nbb = al + 1, sym = 0; bool p0 = false;
    while (rem > 1 && sym <= maxSym) {
        if (p0) {
            for (;;) { int rp = (int)r.get(2); sym += rp; if (rp < 3) break; }
            if (sym > maxSym) return -1;
            p0 = false;
        }
        int mx = (2 * thr - 1) - rem, cnt;
        uint32_t v = r.peek(nbb);
        if ((int)(v & (thr - 1)) < mx) { cnt = v & (thr - 1); r.pos += nbb - 1; }
        else { cnt = v & (2 * thr - 1); if (cnt >= thr) cnt -= mx; r.pos += nbb; }
        cnt--; rem -= cnt < 0 ? -cnt : cnt; c[sym++] = (int16_t)cnt; p0 = (cnt == 0);
        while (rem < thr) { nbb--; thr >>= 1; }
    }
    if (rem != 1) return -1;
    if (!build(t, c, sym, al)) return -1;
    return (int)((r.pos + 7) >> 3);
}
static bool huffTree(const uint8_t* s, size_t n, Huf& h, size_t& used) {
    if (!n) return false;
    int hb = s[0]; uint8_t w[256]; int nw;
    if (hb >= 128) {
        nw = hb - 127; size_t by = (nw + 1) / 2; if (1 + by > n) return false;
        for (int i = 0; i < nw; i++) { uint8_t x = s[1 + i / 2]; w[i] = (i & 1) ? (x & 15) : (x >> 4); }
        used = 1 + by;
    } else {
        if (!hb || 1 + (size_t)hb > n) return false;
        Fse t; int c = readNorm(s + 1, hb, t, 255, 6); if (c < 0 || c > hb) return false;
        Rev r; if (!r.init(s + 1 + c, hb - c)) return false;
        int s1 = r.get(t.al), s2 = r.get(t.al); nw = 0;
        for (;;) {
            if (nw >= 254) return false;
            w[nw++] = t.sym[s1]; s1 = t.base[s1] + r.get(t.nb[s1]);
            if (r.pos < 0) { w[nw++] = t.sym[s2]; break; }
            w[nw++] = t.sym[s2]; s2 = t.base[s2] + r.get(t.nb[s2]);
            if (r.pos < 0) { w[nw++] = t.sym[s1]; break; }
        }
        used = 1 + hb;
    }
    uint32_t tot = 0;
    for (int i = 0; i < nw; i++) if (w[i]) { if (w[i] > 12) return false; tot += 1u << (w[i] - 1); }
    if (!tot) return false;
    int mb = hib(tot) + 1; uint32_t rest = (1u << mb) - tot;
    if (!rest || (rest & (rest - 1)) || mb > 11) return false;
    w[nw++] = (uint8_t)(hib(rest) + 1);
    h.mb = mb; int pos = 0;
    for (int wt = 1; wt <= mb; wt++) for (int sy = 0; sy < nw; sy++) if (w[sy] == wt) {
        int cnt = 1 << (wt - 1);
        for (int k = 0; k < cnt; k++) { h.sym[pos] = (uint8_t)sy; h.nb[pos] = (uint8_t)(mb + 1 - wt); pos++; }
    }
    return pos == (1 << mb);
}
static bool huffStream(const Huf& h, const uint8_t* s, size_t n, uint8_t* out, size_t cnt) {
    Rev r; if (!r.init(s, n)) return false;
    for (size_t i = 0; i < cnt; i++) { uint32_t v = r.peek(h.mb); out[i] = h.sym[v]; r.pos -= h.nb[v]; }
    return r.pos >= 0;
}
static void defs(int16_t* ll, int16_t* ml, int16_t* of) {
    static const int16_t L[36] = {4,3,2,2,2,2,2,2,2,2,2,2,2,1,1,1,2,2,2,2,2,2,2,2,2,3,2,1,1,1,1,1,-1,-1,-1,-1};
    memcpy(ll, L, sizeof L);
    int i = 0; ml[i++] = 1; ml[i++] = 4; ml[i++] = 3;
    for (int k = 0; k < 6; k++) ml[i++] = 2;
    while (i < 46) ml[i++] = 1;
    while (i < 53) ml[i++] = -1;
    i = 0;
    for (int k = 0; k < 6; k++) of[i++] = 1;
    for (int k = 0; k < 3; k++) of[i++] = 2;
    for (int k = 0; k < 16; k++) of[i++] = 1;
    for (int k = 0; k < 4; k++) of[i++] = -1;
}
static bool getTable(Fse& t, bool& has, int mode, const uint8_t*& p, const uint8_t* e, int maxAl, int dal, const int16_t* dn, int dns) {
    if (mode == 0) { if (!build(t, dn, dns, dal)) return false; has = true; }
    else if (mode == 1) { if (p >= e) return false; t.al = 0; t.sym[0] = *p++; t.nb[0] = 0; t.base[0] = 0; has = true; }
    else if (mode == 2) { int c = readNorm(p, e - p, t, 255, maxAl); if (c < 0) return false; p += c; has = true; }
    else if (!has) return false;
    return true;
}
static const uint32_t LB[20] = {16,18,20,22,24,28,32,40,48,64,128,256,512,1024,2048,4096,8192,16384,32768,65536};
static const uint8_t  LE[20] = {1,1,1,1,2,2,3,3,4,6,7,8,9,10,11,12,13,14,15,16};
static const uint32_t MB[21] = {35,37,39,41,43,47,51,59,67,83,99,131,259,515,1027,2051,4099,8195,16387,32771,65539};
static const uint8_t  ME[21] = {1,1,1,1,2,2,3,3,4,4,5,7,8,9,10,11,12,13,14,15,16};

static bool block(St& st, const uint8_t* s, size_t n, Buf& out) {
    if (n < 1) return false;
    int ty = s[0] & 3, sf = (s[0] >> 2) & 3; size_t hdr, reg, comp = 0;
    std::vector<uint8_t> lit;
    if (ty < 2) {
        if (sf == 0 || sf == 2) { hdr = 1; reg = s[0] >> 3; }
        else if (sf == 1) { if (n < 2) return false; hdr = 2; reg = (s[0] >> 4) | ((size_t)s[1] << 4); }
        else { if (n < 3) return false; hdr = 3; reg = (s[0] >> 4) | ((size_t)s[1] << 4) | ((size_t)s[2] << 12); }
        if (ty == 0) { if (hdr + reg > n) return false; lit.assign(s + hdr, s + hdr + reg); comp = reg; }
        else { if (hdr + 1 > n) return false; lit.assign(reg, s[hdr]); comp = 1; }
    } else {
        int k; if (sf < 2) { hdr = 3; k = 10; } else if (sf == 2) { hdr = 4; k = 14; } else { hdr = 5; k = 18; }
        if (n < hdr) return false;
        uint64_t hv = 0; for (size_t i = 0; i < hdr; i++) hv |= (uint64_t)s[i] << (8 * i);
        hv >>= 4; reg = hv & ((1u << k) - 1); comp = (hv >> k) & ((1u << k) - 1);
        if (hdr + comp > n) return false;
        const uint8_t* p = s + hdr; size_t pn = comp;
        if (ty == 2) { size_t used; if (!huffTree(p, pn, st.huf, used)) return false; st.huf.ok = true; p += used; pn -= used; }
        else if (!st.huf.ok) return false;
        lit.resize(reg);
        if (sf == 0) { if (!huffStream(st.huf, p, pn, lit.data(), reg)) return false; }
        else {
            if (pn < 6) return false;
            size_t a = p[0] | (p[1] << 8), b = p[2] | (p[3] << 8), c = p[4] | (p[5] << 8);
            if (6 + a + b + c > pn) return false;
            size_t d = pn - 6 - a - b - c, q = (reg + 3) / 4; if (3 * q > reg) return false;
            const uint8_t* x = p + 6; uint8_t* o = lit.data();
            if (!huffStream(st.huf, x, a, o, q) || !huffStream(st.huf, x + a, b, o + q, q) ||
                !huffStream(st.huf, x + a + b, c, o + 2 * q, q) ||
                !huffStream(st.huf, x + a + b + c, d, o + 3 * q, reg - 3 * q)) return false;
        }
    }
    size_t pos = hdr + comp;
    if (pos >= n) return false;
    size_t nseq; int b0 = s[pos++];
    if (b0 == 0) nseq = 0;
    else if (b0 < 128) nseq = b0;
    else if (b0 < 255) { if (pos >= n) return false; nseq = ((b0 - 128) << 8) + s[pos++]; }
    else { if (pos + 2 > n) return false; nseq = s[pos] + (s[pos + 1] << 8) + 0x7F00; pos += 2; }
    if (nseq == 0) { out.insert(out.end(), lit.begin(), lit.end()); return true; }
    if (pos >= n) return false;
    int md = s[pos++];
    const uint8_t* p = s + pos; const uint8_t* e = s + n;
    int16_t dl[36], dm[53], dof[29]; defs(dl, dm, dof);
    if (!getTable(st.ll, st.hl, md >> 6, p, e, 9, 6, dl, 36)) return false;
    if (!getTable(st.of, st.ho, (md >> 4) & 3, p, e, 8, 5, dof, 29)) return false;
    if (!getTable(st.ml, st.hm, (md >> 2) & 3, p, e, 9, 6, dm, 53)) return false;
    Rev r; if (!r.init(p, e - p)) return false;
    uint32_t sl = r.get(st.ll.al), so = r.get(st.of.al), sm = r.get(st.ml.al);
    size_t lp = 0;
    for (size_t i = 0; i < nseq; i++) {
        int oc = st.of.sym[so], mc = st.ml.sym[sm], lc = st.ll.sym[sl];
        if (oc > 31 || mc > 52 || lc > 35) return false;
        uint32_t ov = (1u << oc) + r.get(oc);
        uint32_t mlen = mc < 32 ? (uint32_t)mc + 3 : MB[mc - 32] + r.get(ME[mc - 32]);
        uint32_t llen = lc < 16 ? (uint32_t)lc : LB[lc - 16] + r.get(LE[lc - 16]);
        if (i + 1 < nseq) {
            sl = st.ll.base[sl] + r.get(st.ll.nb[sl]);
            sm = st.ml.base[sm] + r.get(st.ml.nb[sm]);
            so = st.of.base[so] + r.get(st.of.nb[so]);
        }
        if (lp + llen > lit.size()) return false;
        out.insert(out.end(), lit.begin() + lp, lit.begin() + lp + llen); lp += llen;
        uint32_t off;
        if (ov > 3) { off = ov - 3; st.rep[2] = st.rep[1]; st.rep[1] = st.rep[0]; st.rep[0] = off; }
        else {
            int idx = (int)ov - 1 + (llen == 0 ? 1 : 0);
            off = idx == 3 ? st.rep[0] - 1 : st.rep[idx];
            if (idx > 1) st.rep[2] = st.rep[1];
            if (idx > 0) st.rep[1] = st.rep[0];
            st.rep[0] = off;
        }
        if (off == 0 || off > out.size()) return false;
        size_t from = out.size() - off;
        for (uint32_t k = 0; k < mlen; k++) { uint8_t c = out[from + k]; out.push_back(c); }
    }
    out.insert(out.end(), lit.begin() + lp, lit.end());
    return true;
}
// true si todo OK (y el tamano coincide con el declarado en el frame, si lo declara)
static bool decompress(const uint8_t* s, size_t n, Buf& out) {
    size_t p = 0;
    while (p + 4 <= n) {
        uint32_t mg = s[p] | (s[p + 1] << 8) | (s[p + 2] << 16) | ((uint32_t)s[p + 3] << 24);
        if ((mg & 0xFFFFFFF0u) == 0x184D2A50u) {
            if (p + 8 > n) return false;
            uint32_t sz = s[p + 4] | (s[p + 5] << 8) | (s[p + 6] << 16) | ((uint32_t)s[p + 7] << 24);
            p += 8 + (size_t)sz; continue;
        }
        if (mg != 0xFD2FB528u) return false;
        p += 4; if (p >= n) return false;
        int f = s[p++], fcsf = f >> 6, single = (f >> 5) & 1, ck = (f >> 2) & 1, did = f & 3;
        if (did) return false;
        if (!single) p++;
        size_t fsz = fcsf == 0 ? (single ? 1 : 0) : fcsf == 1 ? 2 : fcsf == 2 ? 4 : 8;
        uint64_t fcs = 0; bool hasFcs = fsz > 0;
        if (p + fsz > n) return false;
        for (size_t i = 0; i < fsz; i++) fcs |= (uint64_t)s[p + i] << (8 * i);
        if (fcsf == 1) fcs += 256;
        p += fsz;
        size_t start = out.size();
        if (hasFcs && fcs < (1ull << 31)) out.reserve(start + (size_t)fcs);
        St st;
        for (;;) {
            if (p + 3 > n) return false;
            uint32_t bh = s[p] | (s[p + 1] << 8) | (s[p + 2] << 16); p += 3;
            int last = bh & 1, bt = (bh >> 1) & 3; size_t bs = bh >> 3;
            if (bt == 0) { if (p + bs > n) return false; out.insert(out.end(), s + p, s + p + bs); p += bs; }
            else if (bt == 1) { if (p >= n) return false; out.insert(out.end(), bs, s[p]); p++; }
            else if (bt == 2) { if (p + bs > n) return false; if (!block(st, s + p, bs, out)) return false; p += bs; }
            else return false;
            if (last) break;
        }
        if (hasFcs && out.size() - start != fcs) return false;
        if (ck) p += 4;
    }
    return !out.empty();
}
}  // namespace zmin
