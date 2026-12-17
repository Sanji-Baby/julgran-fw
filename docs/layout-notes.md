# Julgran-PCB — layoutbeslut (2026-11-22, granskning uppdaterad 2026-11-27 16:30 — klar för provbeställning)

Kompletterar `design-notes.md` (komponent-/kretsbeslut). Det här dokumentet gäller PCB-layouten.

## Produktionsfil-granskning 2026-12-02 (JLC 6851840A_Y32)
- **Panel:** trädet ligger i en fräst ram (137,38 × 181,27 mm, rails vänster/höger) med **14 mouse-bite-flikar** (5 × 0,55 mm hål vardera). Stjärnspetsen och stammens botten ligger i panelkanten. 4 st 2,05 mm verktygshål och SMT-QR-kod bara på ramen. Ingen ordermärkning eller UL på kortet.
- **Ytbehandling:** JLC:s fil säger 无铅喷锡 = **blyfri HASL**, ordern säger HASL med bly. Godkänt: blyfri är bättre för en julklapp.
- **Vior:** 过孔塞树脂 = resinfyllda och täckta, som i ordern. Alla 527 vior finns kvar, liksom båda 3,2 mm distanshålen (3,25 mm borr), 3,0 mm upphängningshålet (3,05 mm) och USB-C:s pinnar och skärmslitsar.
- **JLC har tagit bort koppar runt brythålen i alla 4 lager.** Kvarvarande koppar ligger 0,17–0,28 mm från hålkanten, så inga plan blir exponerade.
- **Flik vid USB-C (stammens högra snedkant):** börjar vid kontaktens nedre hörn, och närmaste bottenpad ligger 0,7 mm bort. Fila resten av fliken plant med kanten och provsätt en kabel, annars kan kontakten ta i den innan den går in helt.
- **Flikar nära komponenter:** högra grenen vid ca 126 mm höjd ligger 1,9 mm från en pad på baksidan, och vid ca 79 mm höjd 2,7 mm. Klipp flikarna med avbitare medan kortet ligger plant. Böj inte loss dem, eftersom det kan spräcka 0402-kondensatorer.
- Om depaneling inte är köpt behöver 14 flikar per kort brytas och slipas.

## Beställning JLCPCB 2026-12-01
- **25 kort**, dubbelsidig Standard PCBA. Edge rails 5 mm på två sidor (panel 137,4 × 181,3 mm) — JLC:s depaneling-tjänst övervägd.
- **Ingen order-nummer-markering** (JLC lade ner "JLCJLCJLCJLC" maj 2026). UL-märkning: välj "No" så den inte hamnar i konsten.
- **Confirm Parts Placement** vald (ca $0,45) — JLC-ingenjör kontrollerar placering/orientering mot silkscreen innan produktion. Inget funktionstest. Strömsätt ETT kort först när de kommer.
- **Bytt till basic-delar** (bara nytt LCSC-nummer, samma footprint): 100 nF 0402 C1525, 1 µF 0603 C15849, 4,7 µF 1206 C29823, 10 µF 0805 C15850, 5,1 kΩ 0402 C25905, 10 kΩ 0603 C25804, 0 Ω 0603 C21189, 510 Ω 0402 C25123. Kvar 12 extended-rader (≈ $36 avgift).
- **SK6805-EC15 (C2890035) slut** (behov 1755 st). Ersatt med **TONYU DY-S1515065/RGBC/6805-5T, C524053** — samma pinout som EC15 (1 DIN, 2 VDD, 3 DOUT, 4 GND), 1515, 5 mA/kanal, VIH 0,7·VDD, ljusstarkare. Bara Supplier Part ändrad i BOM, inte symbol/footprint. JLC:s bibliotek har annan 0°-orientering → **180° rotation i JLC-preview** (rätt: liten fyrkant/kantmarkering uppe till höger = DOUT, "+" nere höger = VDD, "−" uppe vänster = GND). Tillverkarens kantmarkering sitter vid pin 3 (DOUT), inte pin 1.
- MAINSTAR: WS2812B-B/W **C114586** (ersätter utsålda C2761795). Alternativ vid behov: XINGLIGHT XL-5050RGBC-2812B C2843785 (standard WS2812B-pinout).
- Ej drop-in (för framtida referens): XINGLIGHT XL-1515RGBC-2812B (1 DO, 2 GND, 3 DI, 4 VDD = 180° rotation), MEIHUA MHP1515ICRGBDT (speglad pinout, går ej).

## Lärdom: rotation på baksidan (EasyEDA → JLC)
- JLC:s preview tolkar EasyEDA:s vinklar för bottenkomponenter som **180° − vinkel**: delar på 0/180° blir vända 180° (pin-1-prick fel på U1, D1–D3, LDO1 m.fl.), 90/270° påverkas inte, snedställda kondensatorer längs grenarna blir speglade.
- Åtgärdat manuellt i JLC-preview 2026-12-01. Alternativ nästa gång: sätt rotation = (180 − vinkel) mod 360 för alla bottenrader i CPL-filen före uppladdning. OBS: ny CPL-uppladdning nollställer manuella justeringar.
- JLC:s bottenvy visas underifrån (spegelvänd vänster/höger mot EasyEDA:s vy uppifrån); upp/ner (mot trädets fot) är samma i båda.

## Lageruppbyggnad (stackup)
- **L1:** signal (spår, komponenter). Refererar mot L2 GND.
- **L2:** solid GND-plan. Ska INTE delas eller routas i.
- **L3:** 5V-plan (VCC/LED-skena).
- **L4:** signal, i övrigt fylld med GND-pour. Spår på L4 refererar mot L3 (5V), inte GND.
- JLC:s standard-4-lager 1,6 mm har tunn prepreg ytterst och tjock kärna (~1 mm) mellan L2 och L3, så kapacitansen mellan planen är försumbar. Avkopplingen sköts helt av de lokala kondensatorerna.
- Innerlagrens koppar kan vara 0,5 oz som standard. Det räcker för ett helt 5V-plan, men matningen från USB-C/säkringen ner i L3 bör ha flera vior (4–6 st 0,3 mm), inte en enda.

## Vior
- Standard 0,3 mm borr / 0,45 mm diameter. Vior placeras intill pad-kanten, inte i paden (se design-notes).
- JLC:s DFM-analys flaggar dessa vior som "annular ring 0,07 mm (Danger)" eftersom verktyget behandlar vior som hålpads. Ignoreras: 0,45/0,3 mm är en standardvia hos JLC. Att gå upp till 0,5 mm skulle krympa kopparavstånden runt LED:arna.
- **Avkoppling per pixel:** VCC-via och GND-via sida vid sida mellan kondensatorn och LED-padsen, för BÅDA pixeltyperna (kulor och stjärnor).
- **Avstånd VCC↔GND-via (olika nät):** JLCPCB kräver min 0,5 mm mellan hålkanter → ~0,8 mm centrum–centrum med 0,3 mm borr. Samma nät: min 0,254 mm.
- L4 GND-pour stitchas till L2 med vior i rutnät (~5–10 mm) och längs kanterna.

## Silkscreen
- JLC tar automatiskt bort silkscreen över pads; inget att åtgärda för tillverkningen. Följder: granlinjerna får små avbrott vid LED-padsen, och silkscreen mellan padsen under LED-kropparna ligger kvar (kan ge lätt lutande 1,5 mm-LED:ar). Kontrollera på provkorten.

## Arbetsflöde före Gerber-export (lärdom 2026-11-27)
- Bygg om alla kopparytor (Shift+B).
- Kör full DRC: Design Manager → **DRC Errors** längst ner → uppdatera. Realtime DRC kollar bara det man ritar/flyttar just då.
- DRC-regler i EasyEDA: Track 0,15 / Clearance 0,15 / Via 0,45 / Drill 0,3 mm. Kryssa i "Check Object to Board Outline" (0,3 mm).
- EasyEDA kontrollerar INTE hål–hål mellan olika nät (JLC 0,5 mm) eller via-hål–spår (JLC 0,254 mm). Kör JLC:s DFM-analys på Gerbern.
- Koordinater från SVG-analysen stämmer inte med EasyEDA:s nollpunkt — beskriv platser relativt komponenter eller kortkanter.

## Datalinjer (LED)
- Bredd 0,2–0,25 mm (0,15 mm i trånga lägen). Ingen impedansstyrning behövs.
- Håll datalinjerna på L1 (över solid GND på L2). Undvik lagerbyten.
- Seriemotståndet placeras direkt vid nivåskiftarens utgång (källterminering).
- De tre datalinjerna parallellt: ≥3× spårbredd mellanrum, annars GND-spår/via-rad emellan.

## Bulk-kondensator och stöd (beslut 2026-11-27)
- **De två 470 µF THT-kondensatorerna är borttagna.** De var tänkta som fötter, men 940 µF gav stor inrush mot USB-porten och behövdes inte med 5V-planet + 100 nF per LED.
- **Ersatt med en 100 µF 50 V SMD-elektrolyt** på baksidan i basen. + (VCC) till höger, polaritet stämmer med silk. 3 vior per pad. Burken ~8 mm i diameter och sticker ut ~10 mm från baksidan, ~4 mm ovanför kortets nederkant.
- Stödet löses separat (träkloss med spår, PCB-fot med slits, 3D-printad fot, eller hängning i 3 mm-hålet). Spåret får vara högst ~3 mm djupt om kondensatorn ska gå fri, och foten måste lämna USB-C och antennslitsen fria.
- Valfritt: 3–4 × 10 µF 0805 (samma GRM21BR61E106KA73L som vid ESP32) utspridda längs 5V-planet.

## Status efter export 2026-11-27 16:30 — KLAR FÖR PROVBESTÄLLNING
- **Inga kortslutningar.** Inga främmande vior i någon pour (L1/L3/L4), inga spår–via-överlapp.
- **Alla viapar ≥ 0,5 mm hål–hål** (de 4 vid 74AHCT125:ans övre benrad utspridda).
- Nätkontinuitet verifierad: IO4, 4Y, IO09, RESET, LINE1-START (16:30); IO2, U2_22, LINE2/STARS/STATUS-LED-START, GPIO18/19, CC1/CC2 (08:00).
- BOOT- och RESET-silkscreen vid knapparna.
### Kvar (kosmetiskt/kontrollera i JLC)
- Pour-pullback 0,25 mm mot kortkant och 0,26 mm mot upphängningshålet (över JLC:s minimum 0,2 mm).
- L2-planets kontur = kortkontur i SVG-exporten → kontrollera Inner1 i JLC:s Gerber-visare.
- 3 små kopparöar (~0,1 mm²) på L2 vid säkringen.

## Historik
- 2026-11-27 natt: 16 av 21 täta viapar flyttade, LINE3-LED13-vian, via–spår vid STAR2-4, "CraftProfessional.com"-texten borttagen. BOOT/RESET tillagda: två LXW-TS-6X6X43-SMD (C53447019) på baksidan i nedre grenarna. Pull-ups R10 IO8, R11 IO9, R12 IO2 (10 kΩ). Knapparna använder pin 1 (GND) och pin 3 (signal). Verifiera med multimeter på första kortet.
- 2026-11-27 morgon: L3 5V-planet ombyggt, IO9–GND-kortslutning åtgärdad.
- 2026-11-27 eftermiddag: 470 µF THT ersatta med 100 µF SMD; sista viaparen åtgärdade.
- Kortets verkliga kontur är **127,4 × 181,2 mm** (~11 270 mm²).
- OK: 74AHCT125 + 4 seriemotstånd + SRV05-4 i stamhalsen, ordning buffer → R → ESD → linje. Alla 4 kanaler använda.
- OK: kantstitchning ~4,8 mm median. Kantvior ≥0,53 mm från kant. Upphängningshål 3,0 mm NPTH. Antennslits 2 mm luft per sida. USB-C ~0,5 mm utanför kant, 4 THT-skärmben.
- ESP32-modulens inre GND-pads 0,30 mm från slitskanten (OK, GND).
- GND-vior vid pixlar: minsta koppar–koppar mot annat nät 0,175 mm (godkänt). Alla 101 pixlar har VCC- och GND-via inom ~1,5 mm. Säkringens VCC-sida 8 vior ner i L3.
- Komponenter på båda sidor → dubbelsidig PCBA hos JLC.

## Schema-granskning 2026-11-26
- Kedjor: IO4 → LINE1 (12) → LINE2 (28) = 40. IO5 → "LINE2-START" → LINE3 (29) → MAINSTAR (WS2812B) = 30. IO7 → 6 stjärnor × 5 = 30 SK6805-EC3210R. IO6 → STATUS-LED. Totalt 101 pixlar.
- Stjärnorna SK6805-EC3210R (5 mA, C5378735), pinout verifierad. 70 %-gränsen behövs inte om BOM:en är denna del.
- R6–R9 "500" Ω: välj 470/510 Ω i BOM:en (blev 510 Ω, C25123).
