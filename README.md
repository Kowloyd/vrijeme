# VRIJEME…  — fiftyONE³

**Tape stop effects | Pitch shifting | Time stretching**

Time-warp audio efekat (JUCE 8 / C++17): traka koja usporava do stopa, reverse, promjena visine bez
promjene vremena, rastezanje vremena bez promjene visine, HOLD petlja, RANDOM glitch, LO/HI CUT filteri,
sinhronizacija sa tempom DAW-a, MONO/STEREO, MIDI Learn, MIDI IN/OUT i 20 fabričkih preseta.

![VRIJEME](screenshot.png)

Formati: **VST3 + Standalone** (Windows, Linux), **AU + VST3 + Standalone** (macOS Universal: Apple Silicon + Intel).

---

## Kontrole

| Sekcija | Kontrola | Opseg | Šta radi |
|---|---|---|---|
| TAPE STOP | **SPEED** | REV 2x … STOP … 2x | Brzina trake; visina prati brzinu (kao kaseta). Negativno = unazad |
| | **STOP** (dugme) | ON/OFF | Traka usporava do potpunog stopa; isključi = traka ponovo ubrzava |
| | **STOP TIME** | 50 ms … 4 s (SYNC: 1/32 … 2 takta) | Trajanje usporavanja i ubrzavanja |
| PITCH | **PITCH** | −24 … +24 polutona | Promjena visine bez promjene vremena |
| | **RANDOM** | 0 … 100 % | Nisko: rijetki "CD skip" ispadi i stutteri. Visoko: pitch skokovi, reverse rezovi |
| TIME | **TIME** | 1:4 … 4:1 | Rastezanje/sabijanje vremena bez promjene visine |
| | **LENGTH** | 50 ms … 4.7 s (SYNC: 1/32 … 2 takta) | Dužina segmenta (LIVE) i petlje (HOLD) |
| | **DIRECTION** | FWD / ALT / REV | Smjer; ALT = klatno naprijed–nazad |
| OUTPUT | **BLEND** | 0 … 100 % | Dry/wet (equal-power) |
| | **LO CUT** | OFF (20 Hz) … 2 kHz | 12 dB/okt high-pass na obrađenom signalu, bez rezonance |
| | **HI CUT** | 1 kHz … OFF (20 kHz) | 12 dB/okt low-pass na obrađenom signalu, bez rezonance |
| | **MIX MODE** | DRY / KILL | KILL = bez suvog signala (za paralelne kanale / send) |
| Izvođenje | **HOLD** | ON/OFF | Zamrzava zadnjih LENGTH sekundi u petlju bez klika na spoju |
| | **RETRIG** | dugme | Petlja ispočetka (LIVE: premotaj na "sada") |
| | **ACTIVE** | ON/OFF | Bypass; bafer i dalje sluša, pa uključivanje odmah može u reverse |
| Globalno | **SYNC** | OFF/ON | LENGTH i STOP TIME postaju muzičke podjele; segmenti se poravnavaju sa taktom DAW-a |
| | **MONO / STEREO** | | MONO: (L+R)/2, obrada jednog kanala (pola CPU-a), isti izlaz L/R |
| | **ZOOM** | 50 … 150 % | Veličina interfejsa (ili povlačenje donjeg desnog ugla) |

Dupli klik na knob vraća default. Vrijednosti su uvijek ispisane ispod knobova; dok vučeš knob, ništa ne iskače preko njega.

### SYNC detaljno
- Tempo, takt (time signature) i pozicija se čitaju direktno iz hosta, bez internog BPM-a.
- Kad host svira, svaki segment kreće **tačno na podjeli** (1/4, 1/8T, …), na uzorak precizno, sa crossfade-om bez klika.
- Start transporta, loop u DAW-u i premotavanje odmah poravnavaju segment.
- Kad transport stoji, dužine i dalje prate tempo hosta. Bez tempa (npr. standalone) koriste se vrijednosti u sekundama.

## Preseti

- **20 fabričkih preseta:** tape stop (spori, sync 1/2, brza kočnica), reverse, reverse slices 1/8, half-speed, oktave, kvinta, freeze stretch, time compress, glacial pad, pendulum, stutter 1/16, CD skip, glitch, dusty tape, ghost.
- Na displeju: **< >** listanje, klik na naziv otvara listu (fabrički / korisnički) i komande.
- **SAVE** prepisuje izabrani korisnički preset (fabrički se ne prepisuju, tada se otvara SAVE AS). Tu su i **SAVE AS**, **RENAME** i **DELETE**.
- `*` pored naziva znači da su parametri izmijenjeni u odnosu na preset.
- Korisnički preseti: `Documents/fiftyONE3/VRIJEME/Presets/*.vrijeme`. To je čitljiv XML, isti format na svim platformama.
- Preset čuva zvuk. Ne mijenja stanje izvođenja (HOLD, STOP, ACTIVE) ni MONO/STEREO.

## MIDI

- **MIDI LEARN prekidač:** uključi ga, klikni kontrolu, pa pomjeri knob ili fader na kontroleru. Ispod svake kontrole piše njen CC.
- **Desni klik** na kontrolu: MIDI Learn, *Remove MIDI assignment*, *Remove all MIDI assignments*.
- Jedan CC upravlja jednom kontrolom; ponovno učenje istog CC-a ga premješta.
- Mapiranja i MIDI podešavanja se čuvaju u projektu DAW-a.
- Promjene preko MIDI-ja šalju se hostu kao gestovi, pa ih automatizacija (Touch/Latch) ispravno snima.
- **MIDI IN:** Omni ili kanal 1–16.
  - **CC 64** (sustain) = HOLD.
  - **Note On** = retrigger + transpozicija u odnosu na C3.
  - **Program Change 0–19** = fabrički preseti.
- **MIDI OUT:** kanal 1–16.
  - **CC OUT** šalje vrijednosti naučenih kontrola (feedback za motorizovane i LED kontrolere).
  - **THRU** prosljeđuje dolazni MIDI.
  - Izbor fabričkog preseta šalje Program Change.

## Kvalitet i performanse (izmjereno, vidi `tests/VERIFICATION_REPORT.md`)

- U neutralnom položaju izlaz je **bit-tačna stereo kopija ulaza** (7 uzoraka kašnjenja), bez faznih problema.
- 4-tačkasta Hermite interpolacija; sin² grain prozori sa 50 % preklopa (suma = 1).
- Sync restart koristi cos²/sin² pretapanje, pa je suma prozora tačno 1 i nema klika.
- Tape stop sa smoothstep rampom: bez trzaja na početku i kraju, do potpune tišine.
- TPT state-variable filteri: stabilni pri brzoj automatizaciji, potpuno transparentni na OFF.
- Zaštita od denormala, glađenje svih parametara, bez alokacija u audio thread-u.
- CPU: ~0.25 % jednog jezgra (48 kHz stereo, teška podešavanja). RAM: ~4 MB audio bafera po instanci na 48 kHz.

## Build

Potrebno: CMake ≥ 3.22 i C++17 kompajler (Xcode / Visual Studio 2022+ / GCC ili Clang). JUCE 8 se preuzima automatski.

```bash
# macOS (Universal: arm64 + x86_64)
cmake -B build -G Xcode
cmake --build build --config Release

# Windows
cmake -B build -A x64
cmake --build build --config Release

# Linux
sudo apt install libasound2-dev libjack-jackd2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
```

Testovi: `cmake -B build -DVRIJEME_BUILD_TESTS=ON`, pa pokreni `VrijemeTests izvjestaj.md`.

### GitHub Actions
Svaki push pravi Windows, macOS Universal i Linux verziju i na svakoj platformi pokreće:
1. **VrijemeTests:** kompletna verifikacija, izvještaj u artefaktu `reports-*`.
2. **pluginval** (strictness 5): nezavisna validacija VST3 plugina.
3. **auval** (macOS): Apple-ov validator Audio Unit-a, isti koji Logic Pro koristi pri skeniranju.

Tag `v*` (npr. `v1.1.0`) automatski objavljuje Release sa sva tri zip fajla.

### Instalacija
- **Windows:** `VRIJEME.vst3` → `C:\Program Files\Common Files\VST3\`
- **macOS:** `VRIJEME.vst3` → `~/Library/Audio/Plug-Ins/VST3/`, `VRIJEME.component` → `~/Library/Audio/Plug-Ins/Components/`.
  Plugin je ad-hoc potpisan (nema Apple Developer ID), pa ga treba jednom odblokirati:
  `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/VRIJEME.vst3 ~/Library/Audio/Plug-Ins/Components/VRIJEME.component`
- **Linux:** `VRIJEME.vst3` → `~/.vst3/`

AAX nije uključen: zahtijeva Avid SDK i PACE potpisivanje, a projekat nema taj ugovor.

## Struktura

```
Source/TensorEngine.h        DSP jezgro: traka, pitch, stretch, hold, random, tape stop, sync restart (bez JUCE-a)
Source/CutFilters.h          LO CUT / HI CUT (TPT SVF)
Source/PluginProcessor.*     parametri, host sync, mono/stereo, MIDI learn, MIDI IN/OUT, stanje
Source/PresetManager.*       20 fabričkih + korisnički preseti
Source/PluginEditor.*        GUI (1100 x 760, zoom 50–150 %)
Source/UiLookAndFeel.h       paleta, Montserrat, knobovi, displeji
tests/PluginTests.cpp        automatska verifikacija stvarnog plugina
tests/engine_test.cpp        brzi test DSP jezgra bez JUCE-a
Resources/                   logo, Montserrat (SIL OFL)
```

VRIJEME… je nezavisan efekat inspirisan time-warp pedalama. Nije povezan sa Red Panda LLC.
