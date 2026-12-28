"""Lager åpningsbøker av Lichess' åpningsliste (github.com/lichess-org/chess-openings).

trening.fen : gambitstillinger (x3) og vanlige åpninger. Ingen linjer fra testfamiliene.
test.csv    : gambitstillinger fra familier som er holdt HELT utenfor treningen.
"""
import csv, glob, hashlib, random, re, sys
import chess, chess.engine

opn, stockfish, ut = sys.argv[1:4]
random.seed(1)

def familie(navn):
    for d in re.split(r'[:,]', navn):
        if re.search('gambit', d, re.I) and not re.search('Declined|Refused', d):
            return re.sub(r'\s*Accepted.*$', '', d.strip())

def er_test(fam):   # stabil tilfeldig deling: ca. en tredel av familiene
    return int(hashlib.md5(fam.encode()).hexdigest(), 16) % 3 == 0

V = {1: 1, 2: 3, 3: 3, 4: 5, 5: 9}
mat = lambda b: sum(v * (len(b.pieces(p, True)) - len(b.pieces(p, False))) for p, v in V.items())

gambit, vanlig, test = set(), set(), {}
testnokler = set()
rader = [r for f in sorted(glob.glob(opn + '/?.tsv')) for r in csv.DictReader(open(f), delimiter='\t')]
for r in rader:
    b = chess.Board()
    for san in re.sub(r'\d+\.', '', r['pgn']).split(): b.push_san(san)
    fam = familie(r['name'])
    if fam and er_test(fam):
        testnokler.add(b.epd())
        if abs(mat(b)) >= 1 and not b.is_check(): test[b.epd()] = (b.fen(), fam)
    elif fam: gambit.add(b.fen())
    else: vanlig.add(b.fen())

treningsfen = [f for f in list(gambit) * 3 + list(vanlig) if chess.Board(f).epd() not in testnokler]
random.shuffle(treningsfen)
open(ut + '/trening.fen', 'w').write('\n'.join(treningsfen) + '\n')

# Behold teststillinger der offeret er reelt (ikke bare et bytte underveis) og ikke rent tap.
n = 0
with chess.engine.SimpleEngine.popen_uci(stockfish) as e, open(ut + '/test.csv', 'w', newline='') as f:
    w = csv.writer(f); w.writerow(['fen', 'familie', 'gambitspiller', 'cp_gambitspiller'])
    per = {}
    for fen, fam in sorted(test.values()):
        b = chess.Board(fen); side = mat(b) < 0
        i = e.analyse(b, chess.engine.Limit(depth=16)); cp = i['score'].pov(side).score(mate_score=10000)
        c = b.copy(); [c.push(m) for m in i['pv'][:4]]
        nede = (mat(c) < 0) == side and mat(c) != 0
        if nede and -120 <= cp <= 120 and per.get(fam, 0) < 5:
            per[fam] = per.get(fam, 0) + 1; w.writerow([fen, fam, 'hvit' if side else 'svart', cp]); n += 1
print(len(gambit), 'gambitstillinger og', len(vanlig), 'vanlige til trening;', n, 'teststillinger fra', len(per), 'familier')
print(per)
