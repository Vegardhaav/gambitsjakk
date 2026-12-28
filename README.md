# Gambitsjakk

Sjakkmotor med et eget nevralt nett (NNUE), trent med ekstra vekt på gambiter.

**Gambit-Elo: 3119** (95 %: 3085–3157), målt over 504 partier fra 84 gambitstillinger i 50 familier som er holdt utenfor treningen.

| Motstander (Stockfish 16, begrenset styrke) | Score | Som gambitspiller | Mot gambiten |
|---|---|---|---|
| 2600 | 93,5 % | 91,1 % | 95,8 % |
| 2900 | 67,9 % | 61,9 % | 73,8 % |
| 3190 | 51,8 % | 45,2 % | 58,3 % |

Betenkningstid 5 s + 0,05 s per trekk. Kontroll med 20 s + 0,2 s: 3142 (3067–3205), 56 partier.

## Bruk
Krever g++, make og en x86-prosessor med AVX2.

    make -C motor test                    # bygg og sjekk reglene
    pip install chess
    python spill.py --gambit "King's"     # spill mot den

`motor/gambitsjakk` er en UCI-motor og kan legges inn i vanlige sjakkprogrammer.

## Slik virker den
- **Søk** (`motor/sok.h`): alfa-beta med transposisjonstabell, nulltrekk, LMR og singulære utvidelser. Én tråd.
- **Nett** (`motor/nett.h`): 768 → 2×256 → 8 utgangsbøtter, kvantisert til heltall. Bare inngangene som endres av et trekk regnes på nytt.
- **Data** (`trening/`): 19 mill. rolige stillinger fra selvspill, omtrent 40 % av partiene startet i en gambit. Fasiten er 85 % Stockfish 16.1 sin statiske vurdering og 15 % partiresultat.
- **Første forsøk** (`colab/`): policy/value-nett med MCTS. Mye svakere.

## Test
    python test/gambit_elo.py                       # mot Stockfish
    python test/gambit_elo.py --mot <annen motor>   # head-to-head

Hver stilling spilles med begge farger. Usikkerheten er bootstrap over par av partier.

## Forbehold
- Tallet er på Stockfish sin UCI_Elo-skala. Det kan ikke sammenlignes direkte med FIDE- eller Lichess-rating.
- Nettet lærte av Stockfish og måles mot Stockfish. En test mot helt andre motorer ville vært sterkere bevis.
- Gambitfamiliene er holdt utenfor startstillingene i treningen, men selvspill kan ha nådd enkelte av de samme stillingene via andre trekkfølger.

## Trene på nytt
Bruk `trening/stockfish_merk.patch` på Stockfish `sf_16.1` og bygg den. Kjør så `lag_boker.py`, `lag_data.sh` og `tren.py`.

Åpningsliste: [lichess-org/chess-openings](https://github.com/lichess-org/chess-openings). Laget med hjelp fra Claude.
