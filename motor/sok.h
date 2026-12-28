// Alfa-beta-søk med transposisjonstabell og de vanlige beskjæringene.
#pragma once
#include "nett.h"
#include <chrono>
#include <cmath>
#ifndef P_KUTT   // justerbare søkeparametre, kan overstyres med -D ved A/B-testing
#define P_KUTT 1
#endif
#ifndef P_LMR
#define P_LMR 2.2
#endif
#ifndef P_RFP
#define P_RFP 75
#endif
#ifndef P_FUT
#define P_FUT 90
#endif
#ifndef P_ENKEL
#define P_ENKEL 2
#endif
constexpr int MATT = 30000, UEND = 32000, MAKSPLY = 120;
inline double naa() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct TTpost { uint32_t k; Trekk m; int16_t v, e; uint8_t d; uint8_t t; };  // t: 1 nedre, 2 øvre, 3 eksakt
struct Soker {
    std::vector<TTpost> tt; U64 ttn;
    Stabel st; U64 hist[1200]; int hn = 0;
    int sthist[2][64][64], forts[2][6 * 64 + 1][6 * 64]; Trekk killer[MAKSPLY + 8][2]; int ev[MAKSPLY + 8]; int flyttet[MAKSPLY + 8];
    int slaghist[6][64][7]; int korrB[2][16384], korrM[2][16384];  // hvor mye nettet pleier å bomme for denne bonde-/brikkestrukturen
    U64 noder, maksNoder; double slutt; bool stopp; int lmr[64][64]; Trekk rot; int rotverdi;
    U64 rotnoder[4096];
    Soker(int mb = 64) { hash(mb); for (int d = 1; d < 64; d++) for (int n = 1; n < 64; n++) lmr[d][n] = int(0.8 + log(d) * log(n) / P_LMR); ny(); }
    void hash(int mb) { ttn = (U64)mb * 1024 * 1024 / sizeof(TTpost); tt.assign(ttn, {}); }
    void ny() { std::fill(tt.begin(), tt.end(), TTpost{}); memset(sthist, 0, sizeof sthist); memset(forts, 0, sizeof forts); memset(slaghist, 0, sizeof slaghist); memset(korrB, 0, sizeof korrB); memset(korrM, 0, sizeof korrM); }
    TTpost& post(U64 k) { return tt[(U64)(((unsigned __int128)k * ttn) >> 64)]; }
    int eval(const Brett& b, int ply) { return std::clamp(harNett ? nnue(b, st.hent(b, ply)) : enkel(b), -20000, 20000); }
#ifdef MED_KORR  // ga ikke målbar gevinst, derfor av som standard
    static int bn(const Brett& b) { return (b.bb[0][BONDE] * 0x9E3779B97F4A7C15ULL ^ b.bb[1][BONDE] * 0xC2B2AE3D27D4EB4FULL) >> 50; }
    static int mn(const Brett& b) { U64 x = 0; for (int c = 0; c < 2; c++) for (int t = 1; t < 6; t++) x = (x ^ b.bb[c][t]) * 0x9E3779B97F4A7C15ULL, x ^= x >> 32; return x >> 50; }
    int korr(const Brett& b, int e) { return std::clamp(e + (korrB[(int)b.tur][bn(b)] + korrM[(int)b.tur][mn(b)]) / 512, -20000, 20000); }
    void laerKorr(const Brett& b, int d, int avvik) {
        int v = std::min(16, d + 1), x = std::clamp(avvik, -128, 128) * 256;
        for (int* h : {&korrB[(int)b.tur][bn(b)], &korrM[(int)b.tur][mn(b)]}) *h = std::clamp((*h * (256 - v) + x * v) / 256, -16384, 16384);
    }
#else
    int korr(const Brett&, int e) { return e; }
    void laerKorr(const Brett&, int, int) {}
#endif
    bool gjor(const Brett& b, Brett& n, Trekk m, int ply) {
        n = b; Endring d; if (!n.gjor(m, d)) return false;
        if (harNett) st.trekk(ply + 1, b, n, d);
        return true;
    }
    bool gjentatt(const Brett& b) const { for (int i = hn - 3, l = std::max(0, hn - 1 - b.femti); i >= l; i -= 2) if (hist[i] == b.nokkel) return true; return false; }
    bool tomt(const Brett& b) const {
        return !(b.bb[0][BONDE] | b.bb[1][BONDE] | b.bb[0][TARN] | b.bb[1][TARN] | b.bb[0][DRONNING] | b.bb[1][DRONNING]) && ant(b.alle()) <= 3;
    }
    void sjekkTid() { if (noder >= maksNoder || ((noder & 1023) == 0 && naa() > slutt)) stopp = true; }

    int qs(const Brett& b, int a, int be, int ply) {
        noder++; sjekkTid(); if (stopp) return 0;
        if (ply >= MAKSPLY) return eval(b, ply);
        bool sj = b.sjakk();
        TTpost& p = post(b.nokkel); bool treff = p.k == (uint32_t)b.nokkel && p.t;
        if (treff && be - a == 1) { int v = fraTT(p.v, ply); if (p.t == 3 || (p.t == 1 && v >= be) || (p.t == 2 && v <= a)) return v; }
        int best = -UEND, ro = 0;
        if (!sj) { best = ro = korr(b, eval(b, ply)); if (best >= be) return best; a = std::max(a, best); }
        Liste l; b.trekk(l, !sj); int sc[256];
        for (int i = 0; i < l.n; i++) sc[i] = treff && l.m[i] == p.m ? 1 << 30 : slagverdi(b, l.m[i]);
        Trekk bm = 0; int gjorde = 0, a0 = a;
        for (int i = 0; i < l.n; i++) {
            velg(l, sc, i); Trekk m = l.m[i];
            if (!sj) { if (ro + 200 <= a && !b.see(m, 1)) continue; if (!b.see(m, 0)) continue; }
            else if (gjorde && best > -MATT + 200 && b.felt[til(m)] == TOM) continue;
            Brett n; if (!gjor(b, n, m, ply)) continue;
            gjorde++;
            int v = -qs(n, -be, -a, ply + 1);
            if (stopp) return 0;
            if (v > best) { best = v; if (v > a) { a = v; bm = m; if (v >= be) break; } }
        }
        if (sj && !gjorde) return -MATT + ply;
        p = {(uint32_t)b.nokkel, bm, (int16_t)tilTT(best, ply), 0, 0, (uint8_t)(best >= be ? 1 : best > a0 ? 3 : 2)};
        return best;
    }
    static int tilTT(int v, int ply) { return v > MATT - 200 ? v + ply : v < -MATT + 200 ? v - ply : v; }
    static int fraTT(int v, int ply) { return v > MATT - 200 ? v - ply : v < -MATT + 200 ? v + ply : v; }
    int slagverdi(const Brett& b, Trekk m) {
        static const int V[7] = {100, 320, 330, 500, 950, 0, 0};
        int o = flagg(m) == PASSANT ? BONDE : b.felt[til(m)];
        return V[o] * 16 + (flagg(m) == FORV + 3 ? 15000 : 0) + slaghist[b.felt[fra(m)]][til(m)][o] / 8;
    }
    static void velg(Liste& l, int* s, int i) { int j = i; for (int k = i + 1; k < l.n; k++) if (s[k] > s[j]) j = k; std::swap(l.m[i], l.m[j]); std::swap(s[i], s[j]); }
    static void bonus(int& h, int b) { h += b - h * std::abs(b) / 16384; }

    int sok(const Brett& b, int d, int a, int be, int ply, bool kutt, Trekk utelatt = 0) {
        bool pv = be - a > 1, rotn = ply == 0;
        if (d <= 0) return qs(b, a, be, ply);
        noder++; sjekkTid(); if (stopp) return 0;
        if (!rotn) {
            if (b.femti >= 100 || tomt(b) || gjentatt(b)) { if (b.femti < 100 || !b.sjakk()) return 0; }
            a = std::max(a, -MATT + ply); be = std::min(be, MATT - ply - 1); if (a >= be) return a;
            if (ply >= MAKSPLY) return eval(b, ply);
        }
        TTpost& p = post(b.nokkel); bool treff = !utelatt && p.k == (uint32_t)b.nokkel && p.t; TTpost gml = p;
        Trekk ttm = treff ? p.m : 0; int ttv = treff ? fraTT(p.v, ply) : 0;
        if (treff && !pv && gml.d >= d && (gml.t == 3 || (gml.t == 1 && ttv >= be) || (gml.t == 2 && ttv <= a))) return ttv;
        bool sj = b.sjakk();
        int raa = sj ? -UEND : eval(b, ply);  // ukorrigert, det er denne feilen måles mot
        int e = ev[ply] = sj ? -UEND : korr(b, raa);
        if (treff && !sj && (gml.t == 3 || (gml.t == 1 && ttv > e) || (gml.t == 2 && ttv < e))) e = ttv;
        bool bedre = !sj && ply >= 2 && ev[ply] > ev[ply - 2];
        killer[ply + 1][0] = killer[ply + 1][1] = 0;
        if (!pv && !sj && !utelatt && std::abs(be) < MATT - 200) {
            if (d <= 8 && e - P_RFP * (d - bedre) >= be) return e;
            if (d <= 3 && e + 250 * d < a) { int v = qs(b, a, a + 1, ply); if (v <= a) return v; }
            if (d >= 3 && e >= be && flyttet[ply] >= 0 && b.offiserer(b.tur)) {
                Brett n = b; n.nulltrekk(); if (harNett) st.trekk(ply + 1, b, n, Endring{});
                int r = 4 + d / 4 + std::min(3, (e - be) / 200);
                hist[hn++] = n.nokkel; flyttet[ply + 1] = -1;
                int v = -sok(n, d - r, -be, -be + 1, ply + 1, !kutt);
                hn--; if (stopp) return 0;
                if (v >= be) return v > MATT - 200 ? be : v;
            }
        }
        if (d >= 4 && !ttm && (pv || kutt)) d--;
        Liste l; b.trekk(l, false); int sc[256]; int fp = ply && flyttet[ply] >= 0 ? flyttet[ply] : 384;
        int fp2 = ply > 1 && flyttet[ply - 1] >= 0 ? flyttet[ply - 1] : 384;
        auto stille = [&](Trekk m) { return b.felt[til(m)] == TOM && flagg(m) != PASSANT && flagg(m) < FORV; };
        for (int i = 0; i < l.n; i++) {
            Trekk m = l.m[i]; int pf = b.felt[fra(m)] * 64 + til(m);
            if (m == ttm) sc[i] = 1 << 30;
            else if (!stille(m)) sc[i] = slagverdi(b, m) + (b.see(m, -50) ? 1 << 24 : -(1 << 24));
            else if (m == killer[ply][0]) sc[i] = (1 << 23) + 1;
            else if (m == killer[ply][1]) sc[i] = 1 << 23;
            else sc[i] = sthist[(int)b.tur][fra(m)][til(m)] + forts[0][fp][pf] + forts[1][fp2][pf];
        }
        int best = -UEND, a0 = a, nr = 0; Trekk bm = 0, qliste[64], sliste[64]; int qn = 0, sn = 0;
        for (int i = 0; i < l.n; i++) {
            velg(l, sc, i); Trekk m = l.m[i]; if (m == utelatt) continue;
            bool q = stille(m); int pf = b.felt[fra(m)] * 64 + til(m);
            if (!rotn && best > -MATT + 200 && b.offiserer(b.tur)) {
                if (q && !sj) {
                    if (nr >= (3 + d * d) / (bedre ? 1 : 2)) continue;
                    if (d <= 7 && e + 100 + P_FUT * d <= a) continue;
                    if (d <= 4 && sc[i] < -4000 * d) continue;
                }
                if (d <= 7 && !b.see(m, q ? -60 * d : -25 * d * d)) continue;
            }
            int ext = 0;
            if (!rotn && d >= 7 && m == ttm && !utelatt && (gml.t & 1) && gml.d >= d - 3 && std::abs(ttv) < MATT - 200 && ply < 2 * rotdybde) {
                int sb = ttv - P_ENKEL * d, v = sok(b, (d - 1) / 2, sb - 1, sb, ply, kutt, m);
                if (stopp) return 0;
                if (v < sb) ext = 1; else if (sb >= be) return sb; else if (ttv >= be) ext = -1;
                killer[ply + 1][0] = killer[ply + 1][1] = 0;
            }
            Brett n; if (!gjor(b, n, m, ply)) continue;
            __builtin_prefetch(&post(n.nokkel));
            nr++; U64 for_ = noder;
            hist[hn++] = n.nokkel; flyttet[ply + 1] = pf;
            bool gs = n.sjakk(); if (gs && !ext && ply < 2 * rotdybde && b.see(m, 0)) ext = 1;
            int nd = d - 1 + ext, v;
            if (nr == 1) v = -sok(n, nd, -be, -a, ply + 1, pv ? false : !kutt);
            else {
                int r = 0;
                if (d >= 3 && nr > 1 + pv) {
                    r = lmr[std::min(d, 63)][std::min(nr, 63)];
                    if (!q) r = sc[i] > 0 ? r / 2 : r - 1;
                    else { r += !pv; r += !bedre; r += P_KUTT * kutt; r -= gs; r -= sc[i] >= 1 << 23 ? 1 : std::clamp(sc[i] / 8000, -2, 2); }
                    r = std::clamp(r, 0, nd - 1 > 0 ? nd - 1 : 0);
                }
                v = -sok(n, nd - r, -a - 1, -a, ply + 1, true);
                if (v > a && r) v = -sok(n, nd, -a - 1, -a, ply + 1, !kutt);
                if (v > a && pv) v = -sok(n, nd, -be, -a, ply + 1, false);
            }
            hn--; if (stopp) return 0;
            if (rotn) rotnoder[m & 4095] += noder - for_;
            if (v > best) {
                best = v;
                if (v > a) { a = v; bm = m; if (rotn) rot = m, rotverdi = v; if (v >= be) break; }
            }
            if (q) { if (qn < 64) qliste[qn++] = m; } else if (sn < 64) sliste[sn++] = m;
        }
        if (!nr) return utelatt ? a : sj ? -MATT + ply : 0;
        if (best >= be) {
            int bo = std::min(2000, 16 * d * d + 120 * d - 80);
            auto sh = [&](Trekk m) -> int& { return slaghist[b.felt[fra(m)]][til(m)][flagg(m) == PASSANT ? (int)BONDE : (int)b.felt[til(m)]]; };
            if (stille(bm)) {
                if (killer[ply][0] != bm) killer[ply][1] = killer[ply][0], killer[ply][0] = bm;
                auto up = [&](Trekk m, int x) { int pf = b.felt[fra(m)] * 64 + til(m); bonus(sthist[(int)b.tur][fra(m)][til(m)], x); bonus(forts[0][fp][pf], x); bonus(forts[1][fp2][pf], x); };
                up(bm, bo); for (int i = 0; i < qn; i++) up(qliste[i], -bo);
            } else bonus(sh(bm), bo);
            for (int i = 0; i < sn; i++) bonus(sh(sliste[i]), -bo);
        }
        if (!utelatt && !sj && (!bm || stille(bm)) && !(best >= be && best <= ev[ply]) && !(!bm && best >= ev[ply])) laerKorr(b, d, best - raa);
        if (!utelatt) {
            TTpost& u = post(b.nokkel);
            if (u.k != (uint32_t)b.nokkel || d + 4 > u.d || best >= be)
                u = {(uint32_t)b.nokkel, bm ? bm : ttm, (int16_t)tilTT(best, ply), 0, (uint8_t)d, (uint8_t)(best >= be ? 1 : best > a0 ? 3 : 2)};
        }
        return best;
    }
    int rotdybde = 1;
    bool qsRolig(const Brett& b) {  // ingen gunstige slag for den som skal trekke
        Liste l; b.trekk(l, true);
        for (int i = 0; i < l.n; i++) if (b.see(l.m[i], 1)) { Brett n = b; Endring d; if (n.gjor(l.m[i], d)) return false; }
        return true;
    }
    // Iterativ fordypning. myk/hard er tidsgrenser i ms.
    Trekk finn(const Brett& b, int maksd, double myk, double hard, U64 nmaks, bool skriv) {
        double t0 = naa(); slutt = t0 + hard; maksNoder = nmaks; noder = 0; stopp = false; rot = 0; rotverdi = 0;
        memset(killer, 0, sizeof killer); memset(rotnoder, 0, sizeof rotnoder); flyttet[0] = 384;
        for (auto& x : sthist) for (auto& y : x) for (int& z : y) z /= 2;
        if (harNett) st.rot(b);
        Liste lv; b.lovlige(lv); if (!lv.n) return 0;
        Trekk best = lv.m[0]; int v = 0, bv = 0;
        for (int d = 1; d <= maksd; d++) {
            rotdybde = d; int del = 15, a = d >= 5 ? v - del : -UEND, be = d >= 5 ? v + del : UEND;
            while (true) {
                int x = sok(b, d, a, be, 0, false);
                if (stopp) break;
                if (x <= a) { be = (a + be) / 2; a = std::max(-UEND, x - del); } else if (x >= be) be = std::min((int)UEND, x + del); else { v = x; break; }
                del *= 2; if (del > 500) a = -UEND, be = UEND;
            }
            if (rot) { if (rot != best || !stopp) bv = rotverdi; best = rot; }
            if (stopp) break;
            double t = naa() - t0;
            if (skriv) {
                printf("info depth %d score ", d);
                if (std::abs(v) > MATT - 200) printf("mate %d", v > 0 ? (MATT - v + 1) / 2 : -(MATT + v) / 2); else printf("cp %d", v);
                printf(" nodes %llu time %d nps %llu pv %s\n", (unsigned long long)noder, (int)t, (unsigned long long)(noder / (t + 1) * 1000), uci(best).c_str()); fflush(stdout);
            }
            double andel = (double)rotnoder[best & 4095] / (noder + 1);
            if (t > myk * (d >= 7 ? 1.6 - andel : 1.0) || (lv.n == 1 && myk < 1e8)) break;
        }
        rotverdi = bv; return best;
    }
};
