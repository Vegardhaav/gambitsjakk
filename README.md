# Gambitsjakk

Sjakkmotor med et eget nevralt nett (NNUE), trent med ekstra vekt på gambiter.

**Gambit-Elo: 3209** (95 %: 3184–3235), målt over 504 partier fra 84 gambitstillinger i 50 familier som er holdt utenfor treningen.

| Motstander (Stockfish 16, begrenset styrke) | Score | Som gambitspiller | Mot gambiten |
|---|---|---|---|
| 2600 | 97,9 % | 98,2 % | 97,6 % |
| 2900 | 80,7 % | 77,4 % | 83,9 % |
| 3190 | 56,8 % | 48,8 % | 64,9 % |

Betenkningstid 5 s + 0,05 s per trekk. 

| Versjon | Nett | Stillinger | Gambit-Elo |
|---|---|---|---|
| v1 | 2×256 | 19 mill. | 3119 (3085–3157) |
| v2 | 2×512, speilet | 35 mill. | 3209 (3184–3235) |

v1 ble også testet med 20 s + 0,2 s: 3142 (3067–3205), 56 partier. v2 er ikke testet med lang tid.

**Vanlige åpninger: 3238** (95 %: 3190–3281), 160 partier fra 40 åpninger mot Stockfish på 2900 og 3190. Åpningene kan ha vært med i treningen, så dette er en litt snillere test.

## Bruk
Krever g++, make og en x86-prosessor med AVX2.

    make -C motor test                    # bygg og sjekk reglene
    pip install chess
    python spill.py --gambit "King's"     # spill mot den

`motor/gambitsjakk` er en UCI-motor og kan legges inn i vanlige sjakkprogrammer.

## Spill på Lichess (Windows)
Trenger [Python 3.11+](https://www.python.org/downloads/). Boten er på nett så lenge vinduet er åpent.

1. Lag en **ny** konto på [lichess.org/signup](https://lichess.org/signup). Ikke spill partier på den.
2. Lag en token med tilgangen «Play games with the bot API» [her](https://lichess.org/account/oauth/token/create?scopes[]=bot:play&description=gambitsjakk).
3. Dobbeltklikk `lichess/start_bot.bat`, lim inn token og skriv `JA`. Kontoen blir da en BOT-konto for godt.

Token lagres bare lokalt i `lichess/token.txt`, som git ignorerer. Innstillinger står i `lichess/config.yml`. Broen til Lichess er [lichess-bot](https://github.com/lichess-bot-devs/lichess-bot). Boten bruker en åpningsbok med 265 gambitlinjer, så den ofrer oftere enn motoren ville gjort alene.

## Slik virker den
- **Søk** (`motor/sok.h`): alfa-beta med transposisjonstabell, nulltrekk, LMR og singulære utvidelser. Én tråd.
- **Nett** (`motor/nett.h`): 768 → 2×512 → 8 utgangsbøtter, brettet speiles etter kongen, kvantisert til heltall. Bare inngangene som endres av et trekk regnes på nytt.
- **Data** (`trening/`): 35 mill. rolige stillinger fra selvspill, omtrent 40 % av partiene startet i en gambit. Fasiten er 85 % Stockfish 16.1 sin statiske vurdering og 15 % partiresultat.
- **Første forsøk** (`colab/`): policy/value-nett med MCTS. Mye svakere.

## Test
    python test/gambit_elo.py                       # mot Stockfish
    python test/gambit_elo.py --mot <annen motor>   # head-to-head
    python test/gambit_elo.py --bok test/vanlige.csv --elo 2900 3190   # vanlige åpninger

Hver stilling spilles med begge farger. Usikkerheten er bootstrap over par av partier.

`python test/duell.py <ny> <gammel>` er en rask A/B-test for utvikling. Den bruker gambiter fra treningssettet, så testsettet ikke brukes til å velge versjon.

Prøvd uten gevinst: andre verdier for LMR, kuttnoder og futility, og korreksjonshistorikk.

## Forbehold
- 3190 er høyeste nivå Stockfish 16 kan begrenses til, så ratinger over det er mindre sikre.
- Tallet er på Stockfish sin UCI_Elo-skala. Det kan ikke sammenlignes direkte med FIDE- eller Lichess-rating.
- Nettet lærte av Stockfish og måles mot Stockfish. En test mot helt andre motorer ville vært sterkere bevis.
- Gambitfamiliene er holdt utenfor startstillingene i treningen, men selvspill kan ha nådd enkelte av de samme stillingene via andre trekkfølger.

## Trene på nytt
Bruk `trening/stockfish_merk.patch` på Stockfish `sf_16.1` og bygg den. Kjør så `lag_boker.py`, `lag_data.sh` og `tren.py`.

Åpningsliste: [lichess-org/chess-openings](https://github.com/lichess-org/chess-openings). Laget med hjelp fra Claude.
