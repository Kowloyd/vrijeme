# VRIJEME…  — fiftyONE³

Time-warp efekat inspirisan pedalom Red Panda Tensor: traka (speed/reverse/stop), pitch bez promjene vremena,
time-stretch bez promjene visine, HOLD petlja i RANDOM glitch. Formati: **VST3, AU (macOS), Standalone**.

![VRIJEME](screenshot.png)

## Kontrole

| Kontrola | Opseg | Šta radi |
|---|---|---|
| SPEED | REV 2x … STOP … 2x | Brzina "trake". Visina prati brzinu (kao kaseta). Negativno = unazad, sredina = tape stop |
| PITCH | −24 … +24 st | Promjena visine bez promjene vremena |
| TIME | 1:4 … 4:1 | Rastezanje/sabijanje vremena bez promjene visine |
| LENGTH | 50 ms … 4.7 s | Dužina segmenta (live) i dužina petlje (HOLD) |
| RANDOM | 0 … 100 % | Nisko: rijetki "CD skip" ispadi i stutteri. Visoko: pitch skokovi, reverse rezovi, haos |
| BLEND | 0 … 100 % | Dry/wet (equal-power) |
| DIRECTION | FWD / ALT / REV | Smjer petlje; ALT = klatno (naprijed–nazad) |
| MIX MODE | DRY / KILL | KILL = uvijek bez dry signala (za paralelne kanale) |
| BYPASS | nožni prekidač | Bafer i dalje "sluša" – uključivanje odmah može u reverse |
| HOLD | nožni prekidač | Zamrzava zadnjih LENGTH sekundi u petlju bez klika na spoju |

Dupli klik na knob = vraća na default. Vrijednost se prikazuje u oblačiću dok vrtiš knob.

## MIDI

- **MIDI Learn:** desni klik na bilo koji knob, prekidač ili nožni prekidač → *MIDI Learn* → pomjeri kontrolu na kontroleru.
  Dok čeka, kontrola trepće bakarno. U istom meniju: *Ukloni MIDI mapiranje* / *Ukloni sva MIDI mapiranja*.
  Mapiranja se čuvaju u projektu (DAW sesiji).
- **CC 64 (sustain pedala)** = HOLD (ako CC 64 nije naučen za nešto drugo).
- **Note On** = retrigger petlje + transpozicija u odnosu na C3 (nota 60). Bez HOLD-a nota premotava na "sada".
- **CC 120 / 123** = poništava transpoziciju.
- **Program Change 0–8** = fabrički preseti: Init, Pola brzine, Unazad, Oktava gore, Rastegnuto vrijeme, CD skip, Klatno, Reverse oktava, Haos.
- MIDI LED na pedali treperi kad stiže MIDI.

> U većini DAW-ova MIDI se šalje efektu tako što MIDI traku usmjeriš na VRIJEME (npr. u Abletonu: MIDI To → traka sa pluginom → VRIJEME).

## Kvalitet zvuka i potrošnja

- 4-tačkasta Hermite interpolacija, sin² grain prozori sa 50% preklopom (suma = 1 → bez amplitudskih "talasa").
- U neutralnom položaju (SPEED 1x, PITCH 0, TIME 1:1) izlaz je **bit-tačna kopija ulaza** (7 uzoraka kašnjenja) – nema granularnih artefakata.
- Spoj HOLD petlje se pretapa sa zakonom koji se prilagođava korelaciji signala → konstantna glasnoća, bez klika.
- Svi parametri su izglađeni (bez "zipper" šuma).
- CPU: ~0.3 % jednog jezgra (izmjereno, 48 kHz, stereo). U bypass-u samo puni bafer.
- RAM: ~4 MB po instanci na 48 kHz (bafer ~6 s stereo, kao original).

## Logo i font

- `Resources/logo.png`: fiftyONE³ logo, providan (crno → providno, bijelo/sivo → crno). `logo_full.png` je verzija u punoj rezoluciji.
  Za drugi logo samo zamijeni `logo.png` (ili ubaci `logo.svg`) i ponovo pokreni CMake.
- Font: **Syne** (Bold / ExtraBold), ugrađen u plugin, sa zbijenim razmakom slova. Licenca: SIL Open Font License (`Resources/Syne-OFL.txt`).
- Boje: kućište morska borovina #0A9396, sav tekst i oznake bijeli, crni knobovi. Bakarna je samo trojka u fiftyONE³.

## Gotove verzije za Windows, macOS i Linux (GitHub Actions)

Projekat ima spreman workflow (`.github/workflows/build.yml`) koji na GitHub-ovim serverima pravi sve tri verzije:

| Platforma | Šta dobiješ |
|---|---|
| Windows x64 | `VRIJEME.vst3`, `VRIJEME.exe` (standalone) |
| macOS Universal (M1/M2/M3/M4 + Intel) | `VRIJEME.vst3`, `VRIJEME.component` (AU), `VRIJEME.app` |
| Linux x64 | `VRIJEME.vst3`, `VRIJEME-standalone` |

1. Napravi (privatni) repozitorijum na github.com i ubaci cijeli folder VRIJEME (sa skrivenim folderom `.github`).
2. Otvori karticu **Actions**, pa build krene sam. Traje oko 10–15 minuta.
3. Kad završi, na dnu stranice tog builda su tri zip fajla (Artifacts) za preuzimanje.
4. Ako napraviš tag `v1.0.0`, sve tri verzije se automatski objave kao GitHub Release.

### Instalacija
- **Windows:** `VRIJEME.vst3` → `C:\Program Files\Common Files\VST3\`
- **macOS:** `VRIJEME.vst3` → `~/Library/Audio/Plug-Ins/VST3/`, `VRIJEME.component` → `~/Library/Audio/Plug-Ins/Components/`
  Plugin nije potpisan Apple Developer sertifikatom, pa ga macOS prvi put može blokirati. Riješi se jednom komandom u Terminalu:
  `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/VRIJEME.vst3 ~/Library/Audio/Plug-Ins/Components/VRIJEME.component`
- **Linux:** `VRIJEME.vst3` → `~/.vst3/`

## Build

Potrebno: CMake ≥ 3.22 i C++17 kompajler (Xcode na macOS-u, Visual Studio 2022 na Windowsu). JUCE 8 se preuzima automatski.

**macOS (VST3 + AU, Universal):**
```bash
cmake -B build -G Xcode
cmake --build build --config Release
```

**Windows:**
```bash
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

**Linux:**
```bash
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype6-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
```

Gotov plugin: `build/Vrijeme_artefacts/Release/VST3/VRIJEME.vst3` (i `AU/VRIJEME.component` na macOS-u).
Kopiraj ga u:
- macOS: `~/Library/Audio/Plug-Ins/VST3/` (AU: `~/Library/Audio/Plug-Ins/Components/`)
- Windows: `C:\Program Files\Common Files\VST3\`

Ako već imaš JUCE lokalno: `cmake -B build -DJUCE_DIR=/putanja/do/JUCE`.

## Struktura

```
Source/TensorEngine.h       DSP jezgro (nezavisno od JUCE-a, testirano)
Source/PluginProcessor.*    parametri, MIDI learn, MIDI funkcije, preseti, stanje
Source/PluginEditor.*       GUI pedale
Source/PedalLookAndFeel.h   boje, Syne font, knobovi
tests/engine_test.cpp       test DSP-a: g++ -O2 -std=c++17 -ISource tests/engine_test.cpp
```

Napomena: VRIJEME je nezavisna emulacija inspirisana Tensor pedalom; nije povezan sa Red Panda LLC.
