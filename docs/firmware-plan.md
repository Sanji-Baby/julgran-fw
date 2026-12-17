# Julgran-PCB: firmwareplan – WiFi-setup, knapp och OTA (2026-12-16)

## Grundprincip
1. **Granen ska fungera perfekt utan WiFi.** De flesta mottagare kommer aldrig att konfigurera något. Animationer startar direkt vid ström på, WiFi är tillval.
2. **OTA måste vara rätt redan i första firmwaren som flashas.** Allt annat (fler effekter, schema, högtalare, webb-UI) kan komma senare via OTA. Uppdateringsvägen kan inte i efterhand läggas på kort som redan delats ut, förutom via USB.
3. **USB är alltid nödutgången.** En ESP Web Tools-sida kan flasha om och konfigurera WiFi över USB-C från Chrome eller Edge, oavsett vad som gått fel.

## Rekommenderad stack
- **Arduino-ESP32 (core 3.x) via PlatformIO + FastLED**, eftersom `pixel_map.h` redan bygger på `CRGB leds[101]`. Det går snabbast med tanke på att det är 8 dagar kvar till jul. ESP-IDF API:erna (`esp_https_ota`, `esp_ota_*`, NVS) går ändå att anropa direkt under Arduino.
- **WiFiManager** (tzapu) i icke-blockerande läge för AP/captive portal.
- **Improv WiFi över seriell** (t.ex. `ImprovWiFiLibrary`) så att ESP Web Tools-sidan kan sätta WiFi över USB.
- **Egen enkel webbserver** (`WebServer`) för UI i STA-läge. HTML:en gzippas och bäddas in i firmwaren, så att UI:t uppdateras med samma OTA. Inget separat filsystem.
- **ESPmDNS**: `julgran-xxxx.local`. Android löser inte alltid `.local`, så Improv eller setup-sidan visar även IP:n.

### Partitionstabell (4 MB flash), egen `partitions.csv`
| Namn | Typ | Storlek |
|---|---|---|
| nvs | data/nvs | 20 KB |
| otadata | data/ota | 8 KB |
| app0 | app/ota_0 | 1 920 KB |
| app1 | app/ota_1 | 1 920 KB |
| coredump | data/coredump | 64 KB |

Standardschemat i Arduino ger bara cirka 1,25 MB per app. WiFi, TLS, webbserver och FastLED hamnar nära den gränsen, så välj den egna tabellen från start. **Tabellen kan inte ändras via OTA.**

## Knappen (BOOT, GPIO9, aktiv låg, pull-up R11)
GPIO9 läses som strapping-pinne bara vid reset. Efter boot är den en vanlig ingång.

| Tryck | Åtgärd | Feedback (STATUS-LED, index 100) |
|---|---|---|
| Kort (< 1 s) | Nästa animation | – |
| Håll 3 s | Öppna setup-läge (AP) i 10 min, behåller sparat WiFi | pulserar blått |
| Håll 10 s | Fabriksåterställning: rensa WiFi och inställningar, starta om | blinkar rött och sedan omstart |
| Hålls vid ström på/RESET | Download-läge (ROM) | granen tänds inte. Dra ur och sätt i igen. |

Avstudsa i mjukvara (cirka 30 ms). Visa en "laddar"-effekt på granen medan knappen hålls, så att man ser när 3 s respektive 10 s har passerats.

## WiFi-tillstånd
```
BOOT ─► LED:ar igång direkt (effekt från NVS)
  │
  ├─ har WiFi-uppgifter? ─ ja ─► STA_CONNECTING (bakgrund, 20 s)
  │                               ├─ ok ─► ONLINE (webb-UI, mDNS, OTA-kontroll)
  │                               └─ timeout ─► OFFLINE (nytt försök var 5:e min)
  │
  └─ nej ─► SETUP_AP i 5 min efter ström på ─► sedan OFFLINE (tyst)

Knapp 3 s (från alla lägen) ─► SETUP_AP i 10 min
Improv över USB (alltid aktivt) ─► spara uppgifter ─► STA_CONNECTING
```
- AP-namn: `Julgran-XXXX` (sista 4 hex i MAC), öppet nät, captive portal. Den är bara på i några minuter, så öppen AP är OK.
- AP:n stängs automatiskt så att 25 hem inte får ett evigt sändande nät.
- **Bara 2,4 GHz.** Det ska stå i instruktionen till mottagarna. ESP32-C3 klarar WPA2 och WPA3.
- AP-läge och STA-försök körs parallellt (AP+STA), så att sidan kan visa "ansluten – IP 192.168.x.x".

## OTA – rekommenderad lösning
### Hosting: GitHub Pages, inte GitHub Releases-API
- Publikt repo `julgran-fw`, Pages publicerar:
  - `stable/manifest.json` och `beta/manifest.json`
  - `fw/julgran-<build>.bin`
  - ESP Web Tools-sidan (`index.html` + `manifest-webtools.json`)
- Varför inte Releases-API:t? Rate limit (60/h per IP utan token), JSON att parsa och redirect till en annan domän för assets. Pages ger en statisk fil på samma domän.

```json
{ "build": 103, "version": "1.0.3", "url": "https://<user>.github.io/julgran-fw/fw/julgran-103.bin", "notes": "Fler effekter" }
```
Jämför ett **heltal `build`** och inte semver-strängar.

### Flöde på enheten
1. Kontrollera 60 s efter att den blivit ONLINE, sedan var 24:e h (med ±2 h slumpad jitter), plus knappen "Sök uppdatering" i webb-UI:t.
2. `build` > egen och inte i NVS-listan `bad_builds` → ladda ned med `esp_https_ota` (HTTPS, `esp_crt_bundle_attach`, följ redirects).
3. Under nedladdning sänks ljusstyrkan till cirka 20 %, och granen fylls nedifrån och upp i grönt som förloppsindikator (Y-koordinater från pixelkartan).
4. Klart → omstart till den nya appen, som är i läget `PENDING_VERIFY`.

### Rollback utan loop
- Arduino-core: överlagra `bool verifyRollbackLater() { return true; }`. Då markeras appen inte automatiskt som OK, utan vi gör det själva. **Kontrollera på första kortet att rollback faktiskt är aktiv i core-versionens bootloader.**
- Markera giltig (`esp_ota_mark_app_valid_cancel_rollback()`) efter **60 s drift utan krasch**, med enbart lokala kriterier. Kräv inte att WiFi fungerar, eftersom mottagarens router kan ligga nere.
- Kraschar den före dess → bootloadern går tillbaka till den gamla appen. Den gamla appen ser att den startats efter en rollback (`esp_ota_get_state_partition` på den andra partitionen = `INVALID`/`ABORTED`) och lägger det buildnumret i `bad_builds`, så att den inte installerar samma trasiga build igen.
- Strömavbrott mitt i nedladdningen gör inget. Den gamla appen ligger kvar tills nedladdningen är klar och verifierad.

### Manuell uppladdning (.bin) i webb-UI:t
Bra under utvecklingen. Den är **bara aktiv i 5 min efter ett knapptryck på granen** (fysisk närvaro), så att ingen på samma nät kan flasha den.

### Säkerhet, rimlig nivå
HTTPS med certifikatvalidering mot github.io räcker. Secure boot eller firmware-signering är överkurs för 25 presenter, och eFuses går inte att ångra.

## Releaseprocess
1. `git tag v1.0.3` → GitHub Action bygger, sätter `BUILD=103` som build flag, kopierar `.bin` till `fw/` och uppdaterar `beta/manifest.json`.
2. Din egen gran (och kanske ett extra kort) står på kanalen `beta` (inställning i NVS). Låt den gå ett dygn.
3. Befordra: kopiera till `stable/manifest.json`, så hämtar mottagarnas granar den inom cirka 24 h.

## Webb-UI (ONLINE), v1 minimal
- Effekt, ljusstyrka, version/build, "Sök uppdatering", auto-uppdatering på/av (standard: **på**), kanal (dold). ✅ klart 2026-12-17 (`src/web.cpp`, sidan i `ui/index.html`). Kanal, uppladdning och IP visas med `#avancerat` i adressen, t.ex. `http://julgran-xxxx.local/#avancerat`.
- Senare via OTA: schema på/av (NTP + `CET-1CEST,M3.5.0,M10.5.0/3`), fler effekter, högtalare.
- **Timer (Stefans önskemål 2026-12-17), senare via OTA:** "tänd kl. X, släck kl. Y" i webb-UI:t, sparat i NVS så att det finns kvar efter strömavbrott.
  - Kortet har ingen RTC eller backupbatteri: efter ett strömavbrott vet granen klockan först när den har fått tid via NTP, alltså bara med WiFi. Tills dess (och på granar utan WiFi) lyser den som vanligt. Den ska aldrig vara släckt för att klockan är okänd.
  - Avstängd = alla LED:ar svarta, men WiFi, webb-UI och OTA fortsätter. Ett knapptryck tänder granen fram till nästa "släck"-tid.
  - Tider över midnatt (t.ex. tänd 16:00, släck 01:00) måste fungera. Sommar- och vintertid följer TZ-strängen ovan.
- **Slumpa tända lampor (Stefans önskemål 2026-12-18), senare via OTA:** en kryssruta "Slumpa" vid reglaget "Tända lampor" (1.1.1). Utan den lyser alltid samma lampor (vid 25 % alltid lampa 1 av 4 i varje slinga). Med den byter det vilken lampa i gruppen som lyser, t.ex. 1, 4, 3, 2, 4, 1 … i stället för 1, 1, 1, 1, så att ljuset vandrar men andelen är densamma.
  - Idé: lägg en förskjutning per grupp (slinga/kulgrupp) på rangordningen i `litRank` och byt den med några sekunders mellanrum (följer hastighetsreglaget). Bytet ska gå mjukt eller snabbt, inte med långsamma toningar på låg nivå (se flimmerregeln i CLAUDE.md).
- Senare via OTA, Stefans önskemål 2026-12-17 (inställningar i webb-UI:t, kanske också ny standardeffekt):
  1. **Hastighet:** hur fort effekterna växlar och rör sig.
  2. **Täthet:** hur många LED:ar som lyser samtidigt. Alla behöver inte vara tända, t.ex. en stjärna i taget som blinkar svagt, sedan nästa, osv.

## Ljusstyrka (bekräftad på första kortet 2026-12-17)
- LED:arna är mycket ljusstarka: redan 32/255 dränker silkscreen-konsten.
- Masterljusstyrka med dubbelklick på knappen: nivåerna **8 → 16 → 32 → 64**, standard **16**. Sparas i NVS.
- Webb-UI:t har ett reglage för finare steg, **8–255**. Under ungefär 8 avrundas de mörka delarna av effekterna till 0, en färgkanal i taget (Glitters varma bas: rött släcks under 6, grönt tänds först vid 10), så färgerna skiftar och pixlar släcks.

## Övrigt att få med i v1
- `FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000)` (strömbudget ~2,5 A).
- **ESP32-C3 har bara 2 RMT TX-kanaler men vi har 4 utgångar** (IO4, IO5, IO7, IO6). FastLED delar kanalerna sekventiellt, vilket räcker för 101 pixlar, men **testa att alla 4 kedjor lyser och att inget flimrar med WiFi aktivt** (C3:s RMT saknar DMA, och WiFi-avbrott är en känd orsak till glitchar). Fallback: driv STATUS-LED:en (1 px) med bit-bang/SPI.

## Prioritering före jul
**Måste finnas i v1.0, före flashning av alla 25:**
1. LED-effekter + strömgräns + knapp (kort tryck = byt effekt, dubbelklick = ljusstyrka) ✅ klart 2026-12-17, testat på första kortet
2. WiFi-setup: AP + Improv + fabriksåterställning ✅ klart 2026-12-17
3. OTA pull från Pages + rollback + `bad_builds` ✅ klart 2026-12-17
4. ESP Web Tools-sidan uppe (nödutgång) ✅ uppe 2026-12-17, Install testad 2026-12-17 (tomt nytt kort, 1.0.4, tändes)
5. Webb-UI i STA-läge ✅ 1.0.6 (2026-12-17); hastighet, mängd och effekten Stilla i 1.1.0 (beta)

**Kan komma via OTA efter jul:** snyggare UI, schema, nya effekter, ljud.

## Testlista innan utdelning
- [ ] Ingen WiFi någonsin → granen lyser, AP försvinner efter 5 min
- [x] Fel lösenord → OFFLINE, granen påverkas inte (2026-12-17: via Improv, granen höll 62 fps)
- [x] Uppdatering v1 → v2 över WiFi fungerar (2026-12-17: 100 → 102, dev → 103 → 104, ca 16 s)
- [x] Dra ur strömmen mitt i nedladdningen → bootar gamla versionen (2026-12-17: chip-reset via USB vid 50 %; den gamla versionen startade och laddade ned igen efter 60 s. Ett riktigt strömavbrott återstår.)
- [x] Medvetet kraschande build → rollback, och den installeras inte igen (2026-12-17: build 101 kraschad med konsolkommandot `crash` före bekräftelse, hamnade i `bad_builds` och hoppades över)
- [x] Alla 4 LED-kedjor OK med WiFi aktivt (inget flimmer) (2026-12-17: stillbild med `still on` helt lugn med WiFi på; det svaga flimret på stjärnorna kom från långsamma toningar vid ljusstyrka 16, ersatta med snabba glittringar i 1.0.5)
- [ ] Improv via ESP Web Tools-sidan från en annan dator (2026-12-17: WiFi via sidan och Install fungerar från Stefans dator; annan dator återstår)
- [ ] Knapp: kort, 3 s, 10 s, samt "hålls vid ström på"
- [x] Manuell uppladdning i webb-UI:t (2026-12-17: låst utan knapptryck; -factory.bin, fil utan julgransmarkör och skadad fil nekas; rätt fil → omstart i andra slotten → bekräftad efter 60 s)
- [ ] Webb-UI:t kommer tillbaka när setup-AP:n har stängts (håll 3 s, vänta tills AP:n stängs)

## Mottagarinstruktion (utkast, kort nog för ett kort i lådan)
> Granen fungerar direkt – bara koppla in USB-C. Vill du ansluta den till WiFi för nya effekter och uppdateringar: håll knappen på baksidan i 3 sekunder tills den blinkar blått, anslut mobilen till nätet "Julgran-XXXX" och välj ditt WiFi (2,4 GHz). Kort tryck byter effekt.
