// NNUE: 768 innganger -> 2 x N (én side hver) -> 8 utganger etter antall brikker.
// Første lag oppdateres trinnvis: et trekk endrer bare 2-4 innganger, så vi legger til og trekker fra kolonner.
#pragma once
#include "sjakk.h"
#include <cstdio>
#include <algorithm>
#include <immintrin.h>
#ifndef SKJULT
#define SKJULT 512
#endif
#ifndef SPEIL
#define SPEIL 1
#endif
constexpr int N = SKJULT, QA = 255, QB = 64, SKALA = 400;
struct alignas(64) Akk { int16_t v[2][N]; };
struct alignas(64) Nett { int16_t w1[768][N], b1[N], w2[8][2 * N]; int32_t b2[8]; };
inline Nett NN; inline bool harNett = false;

inline bool lastNett(const std::string& sti) {
    FILE* f = fopen(sti.c_str(), "rb"); if (!f) return false;
    bool ok = fread(NN.w1, sizeof NN.w1, 1, f) == 1 && fread(NN.b1, sizeof NN.b1, 1, f) == 1
           && fread(NN.w2, sizeof NN.w2, 1, f) == 1 && fread(NN.b2, sizeof NN.b2, 1, f) == 1 && fgetc(f) == EOF;
    fclose(f); return harNett = ok;
}
// Hver side ser brettet fra sin egen kant. Med SPEIL vendes det også sidelengs når egen konge står på e-h,
// så nettet slipper å lære høyre og venstre hver for seg.
inline int vend(int side, int konge) { return (side ? 56 : 0) ^ (SPEIL && (konge & 4) ? 7 : 0); }
inline int idx(int side, int farge, int type, int felt, int v) { return (farge != side) * 384 + type * 64 + (felt ^ v); }

inline void oppdater(const int16_t* a, int16_t* u, int s, int v, const Endring& d) {
    const int16_t* k[4];
    for (int i = 0; i < d.n; i++) k[i] = NN.w1[idx(s, d.e[i].farge, d.e[i].type, d.e[i].felt, v)];
    // rekkefølgen i Endring er alltid (-slag) -fra +til (-tårn +tårn)
    if (d.n == 2) for (int i = 0; i < N; i++) u[i] = a[i] - k[0][i] + k[1][i];
    else if (d.n == 3) for (int i = 0; i < N; i++) u[i] = a[i] - k[0][i] - k[1][i] + k[2][i];
    else if (d.n == 4) for (int i = 0; i < N; i++) u[i] = a[i] - k[0][i] + k[1][i] - k[2][i] + k[3][i];
    else memcpy(u, a, N * sizeof *u);
}
inline void nullstill(const Brett& b, int16_t* u, int s) {
    int v = vend(s, b.kongefelt(s)); memcpy(u, NN.b1, sizeof NN.b1);
    for (int c = 0; c < 2; c++) for (int t = 0; t < 6; t++) for (U64 x = b.bb[c][t]; x;) {
        const int16_t* k = NN.w1[idx(s, c, t, popp(x), v)];
        for (int i = 0; i < N; i++) u[i] += k[i];
    }
}
// Akkumulatorer per dybde. Regnes ut først når en vurdering trengs (mange noder kuttes før det).
struct Stabel {
    Akk a[132]; Endring d[132]; bool ok[132][2], snudd[132][2];
    void rot(const Brett& b) { for (int s : {0, 1}) { nullstill(b, a[0].v[s], s); ok[0][s] = true; } }
    void trekk(int ply, const Brett& for_, const Brett& etter, const Endring& e) {
        d[ply] = e;
        for (int s : {0, 1}) { ok[ply][s] = false; snudd[ply][s] = vend(s, for_.kongefelt(s)) != vend(s, etter.kongefelt(s)); }
    }
    const Akk& hent(const Brett& b, int ply) {
        for (int s : {0, 1}) {
            int p = ply; while (!ok[p][s] && !snudd[p][s]) p--;
            if (!ok[p][s]) { nullstill(b, a[ply].v[s], s); ok[ply][s] = true; continue; }
            for (int v = vend(s, b.kongefelt(s)); p < ply; p++) { oppdater(a[p].v[s], a[p + 1].v[s], s, v, d[p + 1]); ok[p + 1][s] = true; }
        }
        return a[ply];
    }
};
inline int nnue(const Brett& b, const Akk& a) {
    int bk = std::min(7, (ant(b.alle()) - 1) / 4); int64_t sum = 0;
#ifdef __AVX2__
    __m256i acc = _mm256_setzero_si256(), nul = acc, mx = _mm256_set1_epi16(QA);
#endif
    for (int h = 0; h < 2; h++) {
        const int16_t *v = a.v[h ? !b.tur : b.tur], *w = NN.w2[bk] + h * N;
#ifdef __AVX2__
        for (int i = 0; i < N; i += 16) {
            __m256i x = _mm256_min_epi16(_mm256_max_epi16(_mm256_loadu_si256((const __m256i*)(v + i)), nul), mx);
            acc = _mm256_add_epi32(acc, _mm256_madd_epi16(x, _mm256_mullo_epi16(x, _mm256_loadu_si256((const __m256i*)(w + i)))));
        }
#else
        for (int i = 0; i < N; i++) { int x = std::clamp<int>(v[i], 0, QA); sum += x * x * w[i]; }
#endif
    }
#ifdef __AVX2__
    alignas(32) int32_t t[8]; _mm256_storeu_si256((__m256i*)t, acc); for (int x : t) sum += x;
#endif
    return int((sum / QA + NN.b2[bk]) * SKALA / (QA * QB));
}
// Reservevurdering før nettet finnes: materiell + sentralisering.
inline int enkel(const Brett& b) {
    static const int V[6] = {100, 320, 330, 500, 950, 0}, S[6] = {2, 8, 5, 1, 2, -6}; int r = 0;
    for (int c = 0; c < 2; c++) for (int t = 0; t < 6; t++) for (U64 x = b.bb[c][t]; x;) {
        int s = popp(x), f = s % 8, k = s / 8, sent = std::min(f, 7 - f) + std::min(k, 7 - k);
        int v = V[t] + S[t] * sent; if (t == BONDE) v += 4 * (c ? 6 - k : k - 1);
        r += c == b.tur ? v : -v;
    }
    return r + 10;
}
