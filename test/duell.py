"""Rask A/B-test av to motorversjoner under utvikling. Bruker gambiter fra TRENINGSsettet,
slik at teststillingene i gambiter.csv aldri brukes til å velge mellom versjoner.

  python test/duell.py <ny> <gammel> [par] [sekunder]
"""
import math, os, sys, time
from multiprocessing import Pool
import chess, chess.engine
A, B = sys.argv[1:3]; PAR = int(sys.argv[3]) if len(sys.argv) > 3 else 300; TID = float(sys.argv[4]) if len(sys.argv) > 4 else 0.5
FEN = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'utvikling.fen')).read().split('\n')[:-1]
M = {}
def start():
    for n in (A, B): M[n] = chess.engine.SimpleEngine.popen_uci(n); M[n].configure({'Hash': 16})
def parti(fen, a_hvit, nr):
    b = chess.Board(fen); kl = [TID, TID]; vinn = [0, 0]
    while not b.is_game_over() and not b.is_repetition(3) and b.halfmove_clock < 100:
        n = A if b.turn == a_hvit else B; t = time.time()
        r = M[n].play(b, chess.engine.Limit(white_clock=kl[1], black_clock=kl[0], white_inc=TID/50, black_inc=TID/50), game=(nr, a_hvit), info=chess.engine.INFO_SCORE)
        kl[b.turn] = max(0.02, kl[b.turn] + TID/50 - (time.time() - t))
        s = r.info.get('score'); v = s.white().score(mate_score=30000) if s else 0
        b.push(r.move)
        vinn = [vinn[0] + 1 if v > 1000 else 0, vinn[1] + 1 if v < -1000 else 0]     # begge enige tre ganger hver
        if max(vinn) >= 6: return float((vinn[0] >= 6) == a_hvit)
    o = b.outcome(); return 0.5 if not o or o.winner is None else float(o.winner == a_hvit)
def par(nr): f = FEN[nr % len(FEN)]; return parti(f, True, nr) + parti(f, False, nr)
if __name__ == '__main__':
    r = []
    with Pool(os.cpu_count(), start) as p:
        for x in p.imap_unordered(par, range(PAR)): r.append(x / 2)
        s = sum(r) / len(r); u = 1.96 * (sum((x - s) ** 2 for x in r) / (len(r) - 1) / len(r)) ** .5
        e = lambda x: -400 * math.log10(1 / min(max(x, .001), .999) - 1)
        print(f'{2*len(r)} partier: {s:.1%}  {e(s):+.0f} Elo  (95 %: {e(s-u):+.0f} til {e(s+u):+.0f})'); sys.stdout.flush()
        p.terminate()
