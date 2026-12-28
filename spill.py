"""Spill mot motoren i terminalen, fra en gambitstilling eller vanlig start.

  python spill.py                      du er hvit, vanlig start
  python spill.py --gambit "King's"    tilfeldig kongegambit, motoren er gambitspiller
"""
import argparse, csv, os, random
import chess, chess.engine
her = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser(); ap.add_argument('--gambit'); ap.add_argument('--svart', action='store_true'); ap.add_argument('--sekunder', type=float, default=1)
a = ap.parse_args(); b, jeg = chess.Board(), not a.svart
if a.gambit:
    v = [r for r in csv.DictReader(open(her + '/test/gambiter.csv')) if a.gambit.lower() in r['familie'].lower()]
    if not v: raise SystemExit('Fant ingen gambit med det navnet i test/gambiter.csv')
    r = random.choice(v); b = chess.Board(r['fen']); jeg = r['gambitspiller'] != 'hvit'; print(r['familie'])
with chess.engine.SimpleEngine.popen_uci(her + '/motor/gambitsjakk') as m:
    while not b.is_game_over(claim_draw=True):
        if b.turn == jeg:
            print('\n' + b.unicode(orientation=jeg, invert_color=True, borders=True)); s = input('Ditt trekk (f.eks. Nf3, "slutt"): ').strip()
            if s == 'slutt': break
            try: b.push_san(s)
            except ValueError: print('Ikke et lovlig trekk')
        else:
            r = m.play(b, chess.engine.Limit(time=a.sekunder), info=chess.engine.INFO_SCORE)
            print('Motoren:', b.san(r.move), ' vurdering:', r.info['score'].pov(not jeg)); b.push(r.move)
print(b.result(claim_draw=True))
