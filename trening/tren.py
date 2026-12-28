"""Trener NNUE-nettet (768 -> 2x512 -> 8 bøtter, speilet etter kongen) og skriver det kvantisert til motoren.

Fasit = LAMBDA * Stockfish-vurdering + (1 - LAMBDA) * partiresultat, begge som forventet score 0-1.
"""
import argparse, glob, math, time
import numpy as np, torch, torch.nn as nn

ap = argparse.ArgumentParser()
ap.add_argument('data', nargs='+'); ap.add_argument('--ut', default='motor/gambit.nnue')
ap.add_argument('--epoker', type=int, default=8); ap.add_argument('--batch', type=int, default=16384)
ap.add_argument('--lr', type=float, default=1e-3); ap.add_argument('--lam', type=float, default=0.85)
ap.add_argument('--start', default=None); ap.add_argument('--skjult', type=int, default=512)
a = ap.parse_args()
N, QA, QB, SKALA, K = a.skjult, 255, 64, 400, 160
torch.manual_seed(0); rng = np.random.default_rng(0)

deler = [np.memmap(f, dtype=np.int16, mode='r').reshape(-1, 34) for p in a.data for f in sorted(glob.glob(p))]
# Siste 1 % av hver fil til validering. Partier ligger samlet i fila, så nesten ingen parti deles i to.
val = np.concatenate([d[-len(d) // 100:] for d in deler]); deler = [d[:-len(d) // 100] for d in deler]
D = np.concatenate(deler); del deler
print(f'{len(D):,} til trening, {len(val):,} til validering', flush=True)

def speil(x):
    """Vender brettet sidelengs når egen konge (indeks 320-383) står på e-h."""
    k = (((x >= 320) & (x < 384)).int() * (x & 4)).sum(1, keepdim=True)
    return torch.where((k > 0) & (x < 768), x ^ 7, x)

class Nett(nn.Module):
    def __init__(s):
        super().__init__()
        s.f = nn.EmbeddingBag(769, N, mode='sum', padding_idx=768); s.b1 = nn.Parameter(torch.full((N,), 0.1))
        s.o = nn.Parameter(torch.randn(8, 2 * N) * 0.03); s.b2 = nn.Parameter(torch.zeros(8))
        nn.init.normal_(s.f.weight, std=0.04); s.f.weight.data[768] = 0
    def forward(s, x):
        x = x.int(); tom = x == 768
        y = torch.where(tom, x, ((x // 384) ^ 1) * 384 + ((x % 384) ^ 56))      # samme brett fra motstanderens side
        x, y = speil(x), speil(y)
        h = torch.cat([s.f(x), s.f(y)], 1) + s.b1.repeat(2)
        h = h.clamp(0, 1) ** 2
        bk = ((32 - tom.sum(1) - 1) // 4).clamp(max=7)
        return (h * s.o[bk]).sum(1) + s.b2[bk]

def tap(ut, d):
    m = a.lam * torch.sigmoid(d[:, 32].float() / K) + (1 - a.lam) * d[:, 33].float() / 2
    return (torch.sigmoid(ut * SKALA / K) - m).abs().pow(2.5).mean()

net = Nett()
if a.start: net.load_state_dict(torch.load(a.start))
opt = torch.optim.Adam(net.parameters(), lr=a.lr)
steg = a.epoker * (len(D) // a.batch); sch = torch.optim.lr_scheduler.OneCycleLR(opt, a.lr, total_steps=steg, pct_start=0.05, final_div_factor=100)
V = torch.from_numpy(val[rng.permutation(len(val))[:200_000]]); t0 = time.time(); n = 0
for e in range(a.epoker):
    perm = rng.permutation(len(D)).astype(np.int32); s = 0.
    for i in range(len(D) // a.batch):
        d = torch.from_numpy(D[np.sort(perm[i * a.batch:(i + 1) * a.batch])])
        l = tap(net(d[:, :32]), d); opt.zero_grad(); l.backward(); opt.step(); sch.step()
        with torch.no_grad(): net.o.clamp_(-1.98, 1.98); net.f.weight.clamp_(-1.98, 1.98)
        s += l.item(); n += a.batch
        if i % 100 == 0 and i: print(f'  {i} tap {s/(i+1):.5f} {n/(time.time()-t0)/1e3:.0f}k/s', end='\r', flush=True)
    with torch.no_grad():
        ut = net(V[:, :32]); v = tap(ut, V).item(); feil = (ut * SKALA - V[:, 32]).abs()[V[:, 32].abs() < 300].mean()
    print(f'epoke {e+1}/{a.epoker}  tren {s/(len(D)//a.batch):.5f}  val {v:.5f}  snittavvik {feil:.0f} cp  {(time.time()-t0)/60:.1f} min', flush=True)

torch.save(net.state_dict(), a.ut + '.pt')
q = lambda t, s, typ: (t.detach() * s).round().numpy().astype(typ).tobytes()
with open(a.ut, 'wb') as f:
    f.write(q(net.f.weight[:768], QA, np.int16)); f.write(q(net.b1, QA, np.int16))
    f.write(q(net.o, QB, np.int16)); f.write(q(net.b2, QA * QB, np.int32))
print('skrev', a.ut)
