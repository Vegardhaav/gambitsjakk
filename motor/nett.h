// NNUE: 768 innganger -> 2 x N (én side hver) -> 8 utganger etter antall brikker.
// Første lag oppdateres trinnvis: et trekk endrer bare 2-4 innganger, så vi legger til og trekker fra kolonner.
#pragma once
#include "sjakk.h"
#include <cstdio>
#include <algorithm>
#include <immintrin.h>
constexpr int N = 256, QA = 255, QB = 64, SKALA = 400;
struct alignas(64) Akk { int16_t v[2][N]; };
struct alignas(64) Nett { int16_t w1[768][N], b1[N], w2[8][2 * N]; int32_t b2[8]; };
inline Nett NN; inline bool harNett = false;

inline bool lastNett(const std::string& sti) {
    FILE* f = fopen(sti.c_str(), "rb"); if (!f) return false;
    bool ok = fread(NN.w1, sizeof NN.w1, 1, f) == 1 && fread(NN.b1, sizeof NN.b1, 1, f) == 1
           && fread(NN.w2, sizeof NN.w2, 1, f) == 1 && fread(NN.b2, sizeof NN.b2, 1, f) == 1;
    fclose(f); return harNett = ok;
}
// Hver side ser brettet fra sin egen kant, så nettet slipper å lære alt to ganger.
inline int idx(int side, int farge, int type, int felt) { return (farge != side) * 384 + type * 64 + (side ? felt ^ 56 : felt); }

inline void oppdater(const Akk& inn, Akk& ut, const Endring& d) {
    for (int s = 0; s < 2; s++) {
        const int16_t* k[4];
        for (int i = 0; i < d.n; i++) k[i] = NN.w1[idx(s, d.e[i].farge, d.e[i].type, d.e[i].felt)];
        // rekkefølgen i Endring er alltid (-slag) -fra +til (-tårn +tårn)
        const int16_t* a = inn.v[s]; int16_t* u = ut.v[s];
        if (d.n == 2) for (int i = 0; i < N; i++) u[i] = a[i] - k[0][i] + k[1][i];
        else if (d.n == 3) for (int i = 0; i < N; i++) u[i] = a[i] - k[0][i] - k[1][i] + k[2][i];
        else if (d.n == 4) for (int i = 0; i < N; i++) u[i] = a[i] - k[0][i] + k[1][i] - k[2][i] + k[3][i];
    }
}
inline void nullstill(const Brett& b, Akk& u) {
    for (int s = 0; s < 2; s++) {
        memcpy(u.v[s], NN.b1, sizeof NN.b1);
        for (int c = 0; c < 2; c++) for (int t = 0; t < 6; t++) for (U64 x = b.bb[c][t]; x;) {
            const int16_t* k = NN.w1[idx(s, c, t, popp(x))];
            for (int i = 0; i < N; i++) u.v[s][i] += k[i];
        }
    }
}
inline int nnue(const Brett& b, const Akk& a) {
    int bk = std::min(7, (ant(b.alle()) - 1) / 4); int64_t sum = 0;
#ifdef __AVX2__
    __m256i acc = _mm256_setzero_si256(), nul = acc, mx = _mm256_set1_epi16(QA);
#endif
    for (int h = 0; h < 2; h++) {
        const int16_t *v = a.v[h ? !b.tur : b.tur], *w = NN.w2[bk] + h * N;
#ifdef __AVX2__
        for (int i = 0; i < N; i += 16) {
            __m256i x = _mm256_min_epi16(_mm256_max_epi16(_mm256_load_si256((const __m256i*)(v + i)), nul), mx);
            acc = _mm256_add_epi32(acc, _mm256_madd_epi16(x, _mm256_mullo_epi16(x, _mm256_loadu_si256((const __m256i*)(w + i)))));
        }
#else
        for (int i = 0; i < N; i++) { int x = std::clamp<int>(v[i], 0, QA); sum += x * x * w[i]; }
#endif
    }
#ifdef __AVX2__
    alignas(32) int32_t t[8]; _mm256_store_si256((__m256i*)t, acc); for (int x : t) sum += x;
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
