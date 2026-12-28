"""Lager gambit.bin (polyglot-bok) av Lichess' åpningsliste.

Bare trekkene til den som ofrer tas med, og bare gambiter der Stockfish mener offeret er forsvarlig.
  python lag_gambitbok.py <chess-openings-mappe> <stockfish> gambit.bin
"""
import collections, csv, glob, re, struct, sys
import chess, chess.engine, chess.polyglot
opn, sf, ut = sys.argv[1:4]
GRENSE = -60      # laveste godtatte vurdering for gambitspilleren, i hundredels bønder
V = {1: 1, 2: 3, 3: 3, 4: 5, 5: 9}
mat = lambda b: sum(v * (len(b.pieces(p, True)) - len(b.pieces(p, False))) for p, v in V.items())
bok, navn = collections.Counter(), set()
with chess.engine.SimpleEngine.popen_uci(sf) as e:
    for f in sorted(glob.glob(opn + '/?.tsv')):
        for r in csv.DictReader(open(f, encoding='utf-8'), delimiter='\t'):
            if not re.search('gambit', r['name'], re.I) or re.search('Declined|Refused', r['name']): continue
            b = chess.Board(); trekk = []
            for s in re.sub(r'\d+\.', '', r['pgn']).split(): m = b.parse_san(s); trekk.append(m); b.push(m)
            i = e.analyse(b, chess.engine.Limit(depth=18)); c = b.copy()
            for m in i['pv'][:4]: c.push(m)
            if not mat(b) or not mat(c) or (mat(b) < 0) != (mat(c) < 0): continue      # offeret må bestå
            side = mat(b) < 0
            if i['score'].pov(side).score(mate_score=9999) < GRENSE: continue
            navn.add(r['name']); b = chess.Board()
            for m in trekk:
                if b.turn == side: bok[chess.polyglot.zobrist_hash(b), b.fen(), m] += 1
                b.push(m)
def kode(b, m):
    t = m.to_square
    if b.is_castling(m): t = chess.square(7 if chess.square_file(t) == 6 else 0, chess.square_rank(t))
    return t | m.from_square << 6 | ((m.promotion - 1) if m.promotion else 0) << 12
samlet = collections.Counter()
for (k, fen, m), n in bok.items(): samlet[k, kode(chess.Board(fen), m)] += n
with open(ut, 'wb') as f:
    for (k, m), n in sorted(samlet.items(), key=lambda x: (x[0][0], -x[1])): f.write(struct.pack('>QHHI', k, m, min(n, 65535), 0))
print(len(navn), 'gambitlinjer,', len(samlet), 'boktrekk')
b = chess.Board()
with chess.polyglot.open_reader(ut) as r:
    print('fra start:', [(b.san(x.move), x.weight) for x in r.find_all(b)])
    for s in ('e4', 'e5'): b.push_san(s)
    print('etter 1.e4 e5:', [(b.san(x.move), x.weight) for x in r.find_all(b)])
