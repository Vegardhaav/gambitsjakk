"""Spiller et helt parti gjennom lichess-bot sin egen Lichess-simulator (ingen konto trengs).

Kjøres fra lichess-bot-mappa:  python ../sjekk_oppsett.py [motornavn]
"""
import os, random, sys, types
sys.path.insert(0, os.getcwd())
import yaml
sys.modules.setdefault('pytest', types.SimpleNamespace(mark=types.SimpleNamespace(parametrize=lambda *a, **k: lambda f: f)))
import chess
from lib.timer import Timer, seconds
import test_bot.test_bot as tb

def simulator(move_queue, board_queue, clock_queue, results):
    """Hvit spiller tilfeldige trekk, men begynner med 1.d4."""
    rng, b, w, s, ink = random.Random(1), chess.Board(), seconds(60), seconds(60), seconds(1)
    while not b.is_game_over():
        if b.turn == chess.WHITE:
            b.push(chess.Move.from_uci('d2d4') if b.ply() == 0 else rng.choice(list(b.legal_moves)))
            board_queue.put(b); clock_queue.put((w, s, ink))
        else:
            t = Timer()
            while (m := move_queue.get()) is None:
                board_queue.put(b); clock_queue.put((w, s, ink)); move_queue.task_done()
            assert m in b.legal_moves
            b.push(m); move_queue.task_done()
            if b.ply() > 2: s += ink - t.time_since_reset()
    board_queue.put(b); clock_queue.put((w, s, ink))
    print('PARTI:', chess.Board().variation_san(b.move_stack), b.result(), flush=True)
    results.put(b.outcome().winner == chess.BLACK)

if __name__ == '__main__':
    tb.lichess_org_simulator = simulator
    c = yaml.safe_load(open('../config.yml', encoding='utf-8'))
    c['matchmaking']['allow_matchmaking'] = False
    if len(sys.argv) > 1: c['engine']['name'] = sys.argv[1]
    ok = tb.run_bot(c, 20); print('OPPSETT OK' if ok else 'FEILET', flush=True); sys.exit(not ok)
