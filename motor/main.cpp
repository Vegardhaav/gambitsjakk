// UCI-grensesnitt, perft og generering av treningsdata.
#include "sok.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
static const char* START = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
U64 perft(const Brett& b, int d) {
    Liste l; b.trekk(l, false); U64 n = 0;
    for (int i = 0; i < l.n; i++) { Brett c = b; Endring e; if (c.gjor(l.m[i], e)) n += d == 1 ? 1 : perft(c, d - 1); }
    return n;
}
int tester() {
    struct { const char* f; int d; U64 n; } P[] = {{START, 5, 4865609},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603},
        {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 6, 11030083},
        {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
        {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487}};
    int feil = 0;
    for (auto& p : P) {
        Brett b; b.lesFen(p.f); U64 n = perft(b, p.d); feil += n != p.n;
        printf("perft %d %llu %s\n", p.d, (unsigned long long)n, n == p.n ? "OK" : "FEIL");
    }
    // Trinnvis oppdatert akkumulator og nøkkel skal være lik full utregning.
    std::mt19937 r(1); int sjekket = 0; auto st = std::make_unique<Stabel>();
    for (int g = 0; g < 300; g++) {
        Brett b; b.lesFen(g % 2 ? P[1].f : P[3].f); st->rot(b);
        for (int i = 1; i <= 80; i++) {
            Liste l; b.lovlige(l); if (!l.n || b.femti > 95) break;
            Endring d; Brett n = b; n.gjor(l.m[r() % l.n], d); st->trekk(i, b, n, d); b = n;
            Brett c; c.lesFen(b.fen()); if (c.nokkel != b.nokkel || c.fen() != b.fen()) feil++;
            if (r() % 3) continue;                       // av og til flere trekk mellom hver utregning
            Akk full; for (int s : {0, 1}) nullstill(b, full.v[s], s);
            if (memcmp(&st->hent(b, i), &full, sizeof full)) feil++;
            sjekket++;
        }
    }
    printf("akkumulator, nokkel og FEN: %d stillinger, %d feil totalt\n", sjekket, feil);
    return feil;
}
// Selvspill med grunt søk fra åpningsstillinger. Skriver rolige stillinger: "fen|resultat for hvit".
void datagen(const char* bok, U64 antall, int fro, int noder, const char* ut) {
    std::ifstream f(bok); std::vector<std::string> st; std::string l; while (std::getline(f, l)) st.push_back(l);
    std::ofstream o(ut); std::mt19937 r(fro); auto s = std::make_unique<Soker>(8); U64 n = 0;
    while (n < antall) {
        Brett b; b.lesFen(st[r() % st.size()]); s->hn = 0; s->hist[s->hn++] = b.nokkel; s->ny();
        std::vector<std::string> v; int res = 0, tilf = r() % 5, stor = 0;
        for (int i = 0; i < 300; i++) {
            Liste lv; b.lovlige(lv); bool sj = b.sjakk();
            if (!lv.n) { res = sj ? (b.tur ? 1 : -1) : 0; break; }
            if (b.femti >= 100 || s->tomt(b) || s->gjentatt(b)) break;
            Trekk m;
            if (i < tilf || r() % 24 == 0) m = lv.m[r() % lv.n];
            else {
                m = s->finn(b, 20, 1e9, 1e9, noder, false); int x = s->rotverdi;
                bool rolig = b.felt[til(m)] == TOM && flagg(m) == VANLIG && !sj;
                if (rolig && std::abs(x) < 2500 && s->qsRolig(b)) v.push_back(b.fen());
                stor = std::abs(x) > 2000 ? stor + 1 : 0;
                if (stor >= 6) { res = (x > 0) == !b.tur ? 1 : -1; break; }
            }
            Endring d; b.gjor(m, d); s->hist[s->hn++] = b.nokkel;
        }
        for (auto& x : v) o << x << '|' << res << '\n';
        n += v.size();
    }
}
// "fen|resultat|cp" -> binært: 32 inngangsindekser (sett fra trekkeren, 768 = tom), cp, resultat 0/1/2.
void pakk(const char* inn, const char* ut) {
    std::ifstream f(inn); FILE* o = fopen(ut, "wb"); std::string l; U64 n = 0;
    while (std::getline(f, l)) {
        size_t a = l.find('|'), b = l.find('|', a + 1); int res = atoi(l.c_str() + a + 1), cp = atoi(l.c_str() + b + 1);
        if (std::abs(cp) > 3000) continue;
        Brett p; p.lesFen(l.substr(0, a)); int16_t r[34]; std::fill(r, r + 32, 768); int k = 0;
        for (int c = 0; c < 2; c++) for (int t = 0; t < 6; t++) for (U64 x = p.bb[c][t]; x;) r[k++] = (c != p.tur) * 384 + t * 64 + (popp(x) ^ (p.tur ? 56 : 0));
        r[32] = cp; r[33] = (p.tur ? -res : res) + 1; fwrite(r, 2, 34, o); n++;
    }
    fclose(o); printf("%llu stillinger\n", (unsigned long long)n);
}
int main(int c, char** v) {
    std::string sti = v[0]; sti = sti.substr(0, sti.find_last_of("/\\") + 1) + "gambit.nnue";
    if (!lastNett(sti)) fprintf(stderr, "Advarsel: fant ikke et gyldig nett i %s, bruker enkel vurdering\n", sti.c_str());
    if (c > 1 && std::string(v[1]) == "test") return tester();
    if (c > 6 && std::string(v[1]) == "datagen") { datagen(v[2], atoll(v[3]), atoi(v[4]), atoi(v[5]), v[6]); return 0; }
    if (c > 3 && std::string(v[1]) == "pakk") { pakk(v[2], v[3]); return 0; }
    auto s = std::make_unique<Soker>(64); Brett b; b.lesFen(START); s->hist[s->hn++] = b.nokkel; std::string l;
    while (std::getline(std::cin, l)) {
        std::istringstream is(l); std::string t; is >> t;
        if (t == "uci") printf("id name Gambitsjakk\nid author Vegard Haavin\noption name Hash type spin default 64 min 1 max 4096\noption name EvalFile type string default gambit.nnue\nuciok\n");
        else if (t == "isready") puts("readyok");
        else if (t == "ucinewgame") s->ny();
        else if (t == "setoption") { std::string n, x; is >> t >> n >> t >> x; if (n == "Hash") s->hash(atoi(x.c_str())); if (n == "EvalFile" && !lastNett(x)) puts("info string fant ikke nettet"); }
        else if (t == "position") {
            is >> t; std::string f;
            if (t == "startpos") { f = START; is >> t; } else while (is >> t && t != "moves") f += t + " ";
            b.lesFen(f); s->hn = 0; s->hist[s->hn++] = b.nokkel;
            while (is >> t) { Liste lv; b.lovlige(lv); for (int i = 0; i < lv.n; i++) if (uci(lv.m[i]) == t) { Endring d; b.gjor(lv.m[i], d); break; }
                if (b.femti == 0) s->hn = 0; if (s->hn > 1000) s->hn = 0; s->hist[s->hn++] = b.nokkel; }
        } else if (t == "go") {
            double tid[2] = {0, 0}, ink[2] = {0, 0}, mt = 0; int d = 100, mtg = 0; U64 n = ~0ULL;
            while (is >> t) { if (t == "wtime") is >> tid[0]; else if (t == "btime") is >> tid[1]; else if (t == "winc") is >> ink[0]; else if (t == "binc") is >> ink[1];
                else if (t == "movetime") is >> mt; else if (t == "depth") is >> d; else if (t == "nodes") is >> n; else if (t == "movestogo") is >> mtg; }
            double my = 1e9, hd = 1e9;
            if (mt) my = 1e9, hd = std::max(1.0, mt - 5);
            else if (tid[(int)b.tur] > 0) { double q = std::max(1.0, tid[(int)b.tur] - 30), i = ink[(int)b.tur]; my = std::min(q * 0.5, q / (mtg ? std::min(mtg, 25) : 25) + i * 0.7) * 0.8; hd = std::min(q * 0.6, my * 4); }
            Trekk m = s->finn(b, d, my, hd, n, true); printf("bestmove %s\n", uci(m).c_str());
        } else if (t == "eval") { s->st.rot(b); printf("%d\n", s->eval(b, 0)); }
        else if (t == "fen") puts(b.fen().c_str());
        else if (t == "quit") break;
        fflush(stdout);
    }
}
