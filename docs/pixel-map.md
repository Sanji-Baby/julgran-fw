# Julgran-PCB: pixelkarta (2026-12-14, rev 3 – klassning bekräftad)

Framtagen ur produktions-Gerbern 6851840A_Y32 (EasyEDA-Gerbers i JLC-zippen). Kopparlagren L1–L4 rastrerades och kopplades ihop via borrhålen. Kedjorna följdes sedan DOUT → DIN från startnätet i stammen. Typen (slinga, kula och så vidare) klassades först utifrån silkscreen-konsten och har sedan bekräftats och justerats av Stefan. Filer: `pixel_map.h`, `pixelkarta.csv`, `pixelkarta.png` (skickade i chatten).

## Index (gemensam `CRGB leds[101]`)
| Index | Pinne | Innehåll |
|---|---|---|
| 0–39 | GPIO4 | LINE1 (0–11) + LINE2 (12–39), 40 st 1515 |
| 40–69 | GPIO5 | LINE3 (40–68) + MAINSTAR (69, WS2812B 5050) |
| 70–99 | GPIO7 | 6 stjärnor × 5 (EC3210R), stjärna n = 70+5(n−1)…+4 |
| 100 | GPIO6 | STATUS-LED |

Kedjelängderna 40/30/30/1 stämmer med schemat. Kedjan med 40 pixlar slutar vid ca (47,6; 72,8) mm, och kedjan med 30 slutar i MAINSTAR.

## Typer
- **Ljusslingor (39 px), numrerade uppifrån och ned:**
  - 1: 62, 63, 65, 66, 67
  - 2: 51–56, 59, 60
  - 3: 23–27
  - 4: 41–44, 47
  - 5: 13, 15, 16, 17, 19
  - 6: 30–33, 36
  - 7: 9, 10
  - 8: 3, 4, 6, 7
- **Stora kulor (10):** 1, 11, 18, 29, 34, 39, 49, 57, 61, 64
- **Solokulor (20):** 0, 2, 5, 8, 12, 14, 20, 21, 22, 28, 35, 37, 38, 40, 45, 46, 48, 50, 58, 68
- **Stjärnor**, numrerade i kedjeordning (center x,y mm från konturens nedre vänstra hörn):
  - 1 (93, 44) nere höger
  - 2 (73, 56)
  - 3 (38, 68)
  - 4 (57, 79)
  - 5 (74, 102)
  - 6 (51, 114)

  Medurs ordning från toppen finns i `STARS[6][5]` i headern.
- **Toppstjärna:** 69 · **Status:** 100

## Metodnot
Gerber-filerna saknar nät- och komponentattribut, så designatorerna (LINE1-LED1 …) kunde inte läsas direkt. Indexen ovan är den fysiska kedjeordningen. LINE1/LINE2-gränsen (efter 12) antas från schemat.
