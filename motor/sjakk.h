// Brett, trekkgenerering og regler. Felt 0 = a1, 63 = h8.
#pragma once
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>
#ifdef __BMI2__
#include <immintrin.h>
#endif
using U64 = uint64_t;
using Trekk = uint16_t;  // fra | til<<6 | flagg<<12
enum { HVIT, SVART };
enum { BONDE, SPRINGER, LOPER, TARN, DRONNING, KONGE, TOM };
enum { VANLIG = 0, PASSANT = 1, ROKADE = 2, FORV = 4 };  // FORV + 0..3 = S, L, T, D

inline int lsb(U64 b) { return __builtin_ctzll(b); }
inline int ant(U64 b) { return __builtin_popcountll(b); }
inline int popp(U64& b) { int s = lsb(b); b &= b - 1; return s; }
inline int fra(Trekk m) { return m & 63; }
inline int til(Trekk m) { return (m >> 6) & 63; }
inline int flagg(Trekk m) { return m >> 12; }
inline Trekk lag(int f, int t, int fl = 0) { return f | t << 6 | fl << 12; }

inline U64 pext64(U64 v, U64 m) {
#ifdef __BMI2__
    return _pext_u64(v, m);
#else
    U64 r = 0;
    for (U64 b = 1; m; b <<= 1, m &= m - 1) if (v & m & -m) r |= b;
    return r;
#endif
}

struct Tabeller {
    U64 springer[64], konge[64], bonde[2][64];
    U64 lmaske[64], tmaske[64];
    std::vector<U64> loper[64], tarn[64];
    U64 z[2][6][64], zrok[16], zep[8], zsvart;
    int rokmaske[64];
    static U64 stråle(int s, U64 occ, bool diag, bool maske) {
        static const int D[2][4][2] = {{{0, 1}, {0, -1}, {1, 0}, {-1, 0}}, {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};
        U64 r = 0;
        for (auto& d : D[diag]) {
            int f = s % 8 + d[0], k = s / 8 + d[1];
            while (f >= 0 && f < 8 && k >= 0 && k < 8) {
                int nf = f + d[0], nk = k + d[1];
                if (maske && (nf < 0 || nf > 7 || nk < 0 || nk > 7)) break;
                U64 b = 1ULL << (k * 8 + f);
                r |= b;
                if (occ & b) break;
                f = nf; k = nk;
            }
        }
        return r;
    }
    Tabeller() {
        U64 x = 0x9E3779B97F4A7C15ULL;
        auto rnd = [&] { x ^= x >> 12; x ^= x << 25; x ^= x >> 27; return x * 0x2545F4914F6CDD1DULL; };
        for (auto& a : z) for (auto& b : a) for (auto& c : b) c = rnd();
        for (auto& a : zrok) a = rnd();
        for (auto& a : zep) a = rnd();
        zsvart = rnd();
        for (int s = 0; s < 64; s++) {
            int f = s % 8, r = s / 8;
            springer[s] = konge[s] = bonde[0][s] = bonde[1][s] = 0;
            for (int dr = -2; dr <= 2; dr++) for (int df = -2; df <= 2; df++) {
                int a = f + df, b = r + dr;
                if (a < 0 || a > 7 || b < 0 || b > 7 || (!df && !dr)) continue;
                U64 m = 1ULL << (b * 8 + a);
                if (df * df + dr * dr == 5) springer[s] |= m;
                if (df * df <= 1 && dr * dr <= 1) konge[s] |= m;
                if (df * df == 1 && dr == 1) bonde[HVIT][s] |= m;
                if (df * df == 1 && dr == -1) bonde[SVART][s] |= m;
            }
            for (int d = 0; d < 2; d++) {
                U64 m = stråle(s, 0, d, true);
                (d ? lmaske : tmaske)[s] = m;
                auto& v = (d ? loper : tarn)[s];
                v.resize(1ULL << ant(m));
                U64 sub = 0;
                do { v[pext64(sub, m)] = stråle(s, sub, d, false); sub = (sub - m) & m; } while (sub);
            }
            rokmaske[s] = 15;
        }
        rokmaske[4] = 12; rokmaske[7] = 14; rokmaske[0] = 13;
        rokmaske[60] = 3; rokmaske[63] = 11; rokmaske[56] = 7;
    }
};
inline const Tabeller T;
inline U64 loperAng(int s, U64 occ) { return T.loper[s][pext64(occ, T.lmaske[s])]; }
inline U64 tarnAng(int s, U64 occ) { return T.tarn[s][pext64(occ, T.tmaske[s])]; }

struct Endring { int n = 0; struct { uint8_t farge, type, felt; int8_t fortegn; } e[4]; 
    void f(int c, int t, int s, int sg) { e[n++] = {(uint8_t)c, (uint8_t)t, (uint8_t)s, (int8_t)sg}; } };
struct Liste { Trekk m[256]; int n = 0; void legg(Trekk t) { m[n++] = t; } };

struct Brett {
    U64 bb[2][6], occ[2], nokkel;
    uint8_t felt[64];
    int8_t tur, rok, ep, femti;

    U64 alle() const { return occ[0] | occ[1]; }
    int kongefelt(int c) const { return lsb(bb[c][KONGE]); }
    U64 angripere(int s, U64 o) const {
        return (T.bonde[SVART][s] & bb[HVIT][BONDE]) | (T.bonde[HVIT][s] & bb[SVART][BONDE])
             | (T.springer[s] & (bb[0][SPRINGER] | bb[1][SPRINGER])) | (T.konge[s] & (bb[0][KONGE] | bb[1][KONGE]))
             | (loperAng(s, o) & (bb[0][LOPER] | bb[1][LOPER] | bb[0][DRONNING] | bb[1][DRONNING]))
             | (tarnAng(s, o) & (bb[0][TARN] | bb[1][TARN] | bb[0][DRONNING] | bb[1][DRONNING]));
    }
    bool angrepet(int s, int av) const { return angripere(s, alle()) & occ[av]; }
    bool sjakk() const { return angrepet(kongefelt(tur), !tur); }
    bool offiserer(int c) const { return occ[c] & ~(bb[c][BONDE] | bb[c][KONGE]); }

    void sett(int c, int t, int s) { U64 b = 1ULL << s; bb[c][t] |= b; occ[c] |= b; felt[s] = t; nokkel ^= T.z[c][t][s]; }
    void fjern(int c, int t, int s) { U64 b = 1ULL << s; bb[c][t] ^= b; occ[c] ^= b; felt[s] = TOM; nokkel ^= T.z[c][t][s]; }

    // Utfører trekket. Returnerer false hvis egen konge blir stående i sjakk.
    bool gjor(Trekk m, Endring& d) {
        int f = fra(m), t = til(m), fl = flagg(m), c = tur, p = felt[f], o = !c;
        if (ep >= 0) nokkel ^= T.zep[ep & 7];
        ep = -1; femti++;
        int sf = fl == PASSANT ? t ^ 8 : t;
        if (fl != ROKADE && felt[sf] != TOM) { d.f(o, felt[sf], sf, -1); fjern(o, felt[sf], sf); femti = 0; }
        d.f(c, p, f, -1); fjern(c, p, f);
        int np = fl >= FORV ? SPRINGER + (fl - FORV) : p;
        d.f(c, np, t, 1); sett(c, np, t);
        if (fl == ROKADE) {
            int a = t > f ? t + 1 : t - 2, b = t > f ? t - 1 : t + 1;
            d.f(c, TARN, a, -1); fjern(c, TARN, a); d.f(c, TARN, b, 1); sett(c, TARN, b);
        }
        if (p == BONDE) {
            femti = 0;
            if ((f ^ t) == 16 && (T.bonde[c][(f + t) / 2] & bb[o][BONDE])) { ep = (f + t) / 2; nokkel ^= T.zep[ep & 7]; }
        }
        nokkel ^= T.zrok[(int)rok]; rok &= T.rokmaske[f] & T.rokmaske[t]; nokkel ^= T.zrok[(int)rok];
        tur = o; nokkel ^= T.zsvart;
        return !angrepet(kongefelt(c), o);
    }
    void nulltrekk() {
        if (ep >= 0) nokkel ^= T.zep[ep & 7];
        ep = -1; femti++; tur = !tur; nokkel ^= T.zsvart;
    }
    void trekk(Liste& l, bool kunSlag) const {
        int c = tur, o = !c; U64 al = alle(), mal = kunSlag ? occ[o] : ~occ[c];
        int opp = c == HVIT ? 8 : -8;
        U64 r7 = c == HVIT ? 0x00FF000000000000ULL : 0x000000000000FF00ULL, r2 = c == HVIT ? 0xFF00ULL : 0x00FF000000000000ULL;
        for (U64 b = bb[c][BONDE]; b;) {
            int s = popp(b); bool pr = r7 >> s & 1;
            auto legg = [&](int t) { if (pr) for (int i = 3; i >= 0; i--) l.legg(lag(s, t, FORV + i)); else l.legg(lag(s, t)); };
            for (U64 a = T.bonde[c][s] & occ[o]; a;) legg(popp(a));
            if (ep >= 0 && (T.bonde[c][s] >> ep & 1)) l.legg(lag(s, ep, PASSANT));
            int t = s + opp;
            if (!(al >> t & 1)) {
                if (pr || !kunSlag) legg(t);
                if (!kunSlag && (r2 >> s & 1) && !(al >> (t + opp) & 1)) l.legg(lag(s, t + opp));
            }
        }
        for (int p = SPRINGER; p <= KONGE; p++) for (U64 b = bb[c][p]; b;) {
            int s = popp(b);
            U64 a = p == SPRINGER ? T.springer[s] : p == KONGE ? T.konge[s] : p == LOPER ? loperAng(s, al) : p == TARN ? tarnAng(s, al) : loperAng(s, al) | tarnAng(s, al);
            for (a &= mal; a;) l.legg(lag(s, popp(a)));
        }
        if (!kunSlag) {
            int k = c == HVIT ? 4 : 60, r = c == HVIT ? rok & 3 : rok >> 2;
            if (r && !angrepet(k, o)) {
                if ((r & 1) && !(al & (3ULL << (k + 1))) && !angrepet(k + 1, o)) l.legg(lag(k, k + 2, ROKADE));
                if ((r & 2) && !(al & (7ULL << (k - 3))) && !angrepet(k - 1, o)) l.legg(lag(k, k - 2, ROKADE));
            }
        }
    }
    void lovlige(Liste& ut) const {
        Liste l; trekk(l, false);
        for (int i = 0; i < l.n; i++) { Brett b = *this; Endring d; if (b.gjor(l.m[i], d)) ut.legg(l.m[i]); }
    }
    // Er byttet på til-feltet verdt minst `grense`? (static exchange evaluation)
    bool see(Trekk m, int grense) const {
        static const int V[7] = {100, 320, 330, 500, 950, 20000, 0};
        int f = fra(m), t = til(m), fl = flagg(m);
        if (fl == ROKADE) return grense <= 0;
        int bal = (fl == PASSANT ? V[BONDE] : V[felt[t]]) - grense;
        if (bal < 0) return false;
        int neste = felt[f];
        bal -= V[neste];
        if (bal >= 0) return true;
        U64 o = (alle() ^ (1ULL << f)) | 1ULL << t;
        if (fl == PASSANT) o ^= 1ULL << (t ^ 8);
        U64 dg = bb[0][LOPER] | bb[1][LOPER] | bb[0][DRONNING] | bb[1][DRONNING], rt = bb[0][TARN] | bb[1][TARN] | bb[0][DRONNING] | bb[1][DRONNING];
        U64 a = angripere(t, o) & o; int c = !tur;
        while (true) {
            U64 mine = a & occ[c];
            if (!mine) break;
            int p = BONDE; while (!(mine & bb[c][p])) p++;
            c = !c; bal = -bal - 1 - V[p];
            if (bal >= 0) { if (p == KONGE && (a & occ[c])) c = !c; break; }
            o ^= 1ULL << lsb(mine & bb[!c][p]);
            if (p == BONDE || p == LOPER || p == DRONNING) a |= loperAng(t, o) & dg;
            if (p == TARN || p == DRONNING) a |= tarnAng(t, o) & rt;
            a &= o;
        }
        return c != tur;
    }
    int materiale() const {  // hvit minus svart, i bønder
        static const int V[5] = {1, 3, 3, 5, 9}; int r = 0;
        for (int i = 0; i < 5; i++) r += V[i] * (ant(bb[0][i]) - ant(bb[1][i]));
        return r;
    }
    void lesFen(const std::string& fen) {
        memset(this, 0, sizeof *this); memset(felt, TOM, 64);
        std::istringstream is(fen); std::string p, t, r, e; int h = 0; is >> p >> t >> r >> e >> h;
        int s = 56;
        for (char c : p) {
            if (c == '/') s -= 16; else if (c >= '1' && c <= '8') s += c - '0';
            else { static const std::string B = "PNBRQKpnbrqk"; int i = B.find(c); sett(i / 6, i % 6, s++); }
        }
        tur = t == "b"; if (tur) nokkel ^= T.zsvart;
        for (char c : r) rok |= c == 'K' ? 1 : c == 'Q' ? 2 : c == 'k' ? 4 : c == 'q' ? 8 : 0;
        nokkel ^= T.zrok[(int)rok];
        ep = -1;
        if (e.size() == 2) { int x = e[0] - 'a' + 8 * (e[1] - '1'); if (T.bonde[!tur][x] & bb[(int)tur][BONDE]) { ep = x; nokkel ^= T.zep[x & 7]; } }
        femti = h > 100 ? 100 : h;
    }
    std::string fen() const {
        std::string s;
        for (int r = 7; r >= 0; r--) {
            int t = 0;
            for (int f = 0; f < 8; f++) {
                int q = r * 8 + f;
                if (felt[q] == TOM) { t++; continue; }
                if (t) s += char('0' + t), t = 0;
                s += (occ[0] >> q & 1 ? "PNBRQK" : "pnbrqk")[felt[q]];
            }
            if (t) s += char('0' + t);
            if (r) s += '/';
        }
        s += tur ? " b " : " w ";
        if (!rok) s += '-'; for (int i = 0; i < 4; i++) if (rok >> i & 1) s += "KQkq"[i];
        s += ' '; if (ep < 0) s += '-'; else { s += char('a' + ep % 8); s += char('1' + ep / 8); }
        return s + " " + std::to_string(femti) + " 1";
    }
};
inline std::string uci(Trekk m) {
    if (!m) return "0000";
    std::string s; for (int q : {fra(m), til(m)}) { s += char('a' + q % 8); s += char('1' + q / 8); }
    if (flagg(m) >= FORV) s += "nbrq"[flagg(m) - FORV];
    return s;
}
