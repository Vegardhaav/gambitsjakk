"""Gambit-Elo: spiller gambitstillinger motoren aldri har trent på, mot Stockfish med kjent rating.

Hver stilling spilles to ganger med byttede farger, så det jevnes ut om gambiten er god eller dårlig.
Ratingen er den som best forklarer resultatene mot alle nivåene samlet (maksimal sannsynlighet),
og usikkerheten kommer fra bootstrap over PAR av partier.

  python test/gambit_elo.py --motor motor/gambitsjakk --tid 10 0.1 --elo 2400 2600 2800
Test en annen motor (f.eks. vennens) ved å bytte --motor. Head-to-head: --mot <motor2>
"""
import argparse, csv, json, math, os, random, sys, time
from multiprocessing import Pool
import chess, chess.engine, chess.pgn

HER = os.path.dirname(os.path.abspath(__file__))

def forventet(r, m): return 1 / (1 + 10 ** ((m - r) / 400))

def beste_rating(par):   # par: [(poeng 0-2, motstanderrating)]
    lo, hi = -2000, 4500
    for _ in range(40):
        r = (lo + hi) / 2
        if sum(2 * forventet(r, m) for _, m in par) < sum(p for p, _ in par): lo = r
        else: hi = r
    return (lo + hi) / 2

def parti(a):
    nr, fen, fam, side, hvit, elo, o = a
    b = chess.Board(fen); g = chess.engine.SimpleEngine
    x = g.popen_uci(o['motor']); y = g.popen_uci(o['mot'] or o['stockfish'])
    try:
        if not o['mot']: y.configure({'UCI_LimitStrength': True, 'UCI_Elo': elo, 'Hash': 64})
        if 'Hash' in x.options: x.configure({'Hash': 64})
        kl = {True: o['tid'][0], False: o['tid'][0]}; ink = o['tid'][1]; grunn = ''
        while not b.is_game_over(claim_draw=True) and b.ply() < 500:
            t0 = time.time(); e = x if b.turn == hvit else y
            r = e.play(b, chess.engine.Limit(white_clock=kl[True], black_clock=kl[False], white_inc=ink, black_inc=ink))
            kl[b.turn] += ink - (time.time() - t0)
            if kl[b.turn] < -0.3: grunn = 'tid'; break
            b.push(r.move)
        if grunn: res = 0.0 if b.turn == hvit else 1.0
        else:
            w = b.outcome(claim_draw=True); w = w.winner if w else None
            res = 0.5 if w is None else float(w == hvit)
        p = chess.pgn.Game.from_board(b); p.headers.update(Event='Gambit-Elo', White='Gambitsjakk' if hvit else str(elo), Black=str(elo) if hvit else 'Gambitsjakk', Opening=fam)
        p.headers['Result'] = ('1-0' if hvit else '0-1') if res == 1 else ('0-1' if hvit else '1-0') if res == 0 else '1/2-1/2'
        return dict(nr=nr, elo=elo, familie=fam, gambitspiller=hvit == (side == 'hvit'), poeng=res, grunn=grunn, pgn=str(p))
    finally: x.quit(); y.quit()

if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--motor', default='motor/gambitsjakk'); ap.add_argument('--mot'); ap.add_argument('--stockfish', default='/usr/games/stockfish')
    ap.add_argument('--elo', type=int, nargs='+', default=[2400, 2600, 2800]); ap.add_argument('--tid', type=float, nargs=2, default=[10, 0.1])
    ap.add_argument('--stillinger', type=int, default=0); ap.add_argument('--samtidig', type=int, default=os.cpu_count()); ap.add_argument('--ut'); ap.add_argument('--bok', default=HER + '/gambiter.csv')
    o = vars(ap.parse_args()); st = list(csv.DictReader(open(o['bok']))); random.Random(0).shuffle(st)
    if o['stillinger']: st = st[:o['stillinger']]
    nivaa = [0] if o['mot'] else o['elo']
    jobb = [(i * 100 + k, s['fen'], s['familie'], s['gambitspiller'], h, e, o) for i, s in enumerate(st) for k, e in enumerate(nivaa) for h in (True, False)]
    R = []
    with Pool(o['samtidig']) as p:
        for r in p.imap_unordered(parti, jobb):
            R.append(r)
            if len(R) % 20 == 0: print(f"  {len(R)}/{len(jobb)}  {sum(x['poeng'] for x in R)/len(R):.1%}", flush=True)
    d = {}
    for r in R: d.setdefault((r['nr'], r['elo']), []).append(r['poeng'])
    par = [(sum(v), k[1]) for k, v in d.items() if len(v) == 2]
    for e in nivaa:
        q = [r for r in R if r['elo'] == e]; g = [r['poeng'] for r in q if r['gambitspiller']]; f = [r['poeng'] for r in q if not r['gambitspiller']]
        s, u, t = (sum(r['poeng'] == v for r in q) for v in (1, .5, 0))
        print(f"mot {e or o['mot']}: {sum(r['poeng'] for r in q)/len(q):.1%}  (+{s} ={u} -{t})   som {'gambitspiller' if o['bok'].endswith('gambiter.csv') else 'hvit'} {sum(g)/len(g):.1%}, {'mot gambiten' if o['bok'].endswith('gambiter.csv') else 'som svart'} {sum(f)/len(f):.1%}")
    rnd = random.Random(1); bs = sorted(beste_rating(rnd.choices(par, k=len(par))) for _ in range(1000)); r = beste_rating(par)
    print(f"{'Elo-forskjell' if o['mot'] else 'GAMBIT-ELO' if o['bok'].endswith('gambiter.csv') else 'ELO, VANLIGE ÅPNINGER'}: {r:.0f}  (95 %: {bs[25]:.0f} til {bs[974]:.0f}), {len(R)} partier, {sum(x['grunn'] == 'tid' for x in R)} tapt på tid")
    if o['ut']:
        json.dump(dict(rating=round(r), lav=round(bs[25]), hoy=round(bs[974]), partier=len(R), oppsett={k: o[k] for k in ('elo', 'tid')}), open(o['ut'] + '.json', 'w'), indent=1)
        open(o['ut'] + '.pgn', 'w').write('\n\n'.join(x['pgn'] for x in R) + '\n')
