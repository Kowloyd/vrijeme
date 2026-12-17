# VRIJEME... - izvjestaj o verifikaciji

Generisano: 17 Dec 2026 4:12:54pm  
Platforma: Linux / Intel(R) Xeon(R) Processor @ 2.30GHz  
Rezultat: **SVE PROSLO**

## Verifikacija parametara

| Control | DSP Parameter | GUI Connection | Audio Response | Automation | Status |
|---|---|---|---|---|---|
| speed | Speed | PASS | PASS (razlika 0.1417) | PASS (peak 0.62) | PASS |
| pitch | Pitch | PASS | PASS (razlika 0.1381) | PASS (peak 0.63) | PASS |
| time | Time | PASS | PASS (razlika 0.1299) | PASS (peak 0.50) | PASS |
| length | Length | PASS | PASS (razlika 0.1333) | PASS (peak 0.63) | PASS |
| lengthdiv | Length Sync | PASS | PASS (razlika 0.1320) | PASS (peak 0.62) | PASS |
| random | Random | PASS | PASS (razlika 0.1331) | PASS (peak 0.67) | PASS |
| blend | Blend | PASS | PASS (razlika 0.0666) | PASS (peak 0.65) | PASS |
| direction | Direction | PASS | PASS (razlika 0.1418) | PASS (peak 0.61) | PASS |
| hold | Hold | PASS | PASS (razlika 0.2606) | PASS (peak 0.56) | PASS |
| bypass | Bypass | PASS | PASS (razlika 0.1012, bypass = ulaz (0.0000000)) | PASS (peak 0.53) | PASS |
| killdry | Kill Dry | PASS | PASS (razlika 0.1035) | PASS (peak 0.66) | PASS |
| tapestop | Tape Stop | PASS | PASS (razlika 0.1035) | PASS (peak 0.61) | PASS |
| stoptime | Stop Time | PASS | PASS (razlika 0.1166) | PASS (peak 0.44) | PASS |
| stopdiv | Stop Time Sync | PASS | PASS (razlika 0.0342) | PASS (peak 0.45) | PASS |
| locut | Lo Cut | PASS | PASS (razlika 0.1720) | PASS (peak 0.45) | PASS |
| hicut | Hi Cut | PASS | PASS (razlika 0.0645) | PASS (peak 0.50) | PASS |
| mono | Mono | PASS | PASS (razlika 0.1433, L == R) | PASS (peak 0.69) | PASS |
| sync | Sync | PASS | PASS (razlika 0.1585) | PASS (peak 0.65) | PASS |

## Svi testovi

```
PASS  jedinstven ID: speed
PASS  speed opseg -2 .. 2
PASS  speed default u opsegu: 1.00x
PASS  speed prikaz min/max: REV 2.00x / 2.00x
PASS  jedinstven ID: tapestop
PASS  tapestop opseg 0 .. 1
PASS  tapestop default u opsegu: Off
PASS  tapestop prikaz min/max: Off / On
PASS  jedinstven ID: stoptime
PASS  stoptime opseg 0.05 .. 4
PASS  stoptime default u opsegu: 800 ms
PASS  stoptime prikaz min/max: 50 ms / 4.00 s
PASS  jedinstven ID: stopdiv
PASS  stopdiv opseg 0 .. 12
PASS  stopdiv default u opsegu: 1/2
PASS  stopdiv prikaz min/max: 1/32 / 2 BARS
PASS  jedinstven ID: pitch
PASS  pitch opseg -24 .. 24
PASS  pitch default u opsegu: 0 st
PASS  pitch prikaz min/max: -24 st / +24 st
PASS  jedinstven ID: random
PASS  random opseg 0 .. 1
PASS  random default u opsegu: 0 %
PASS  random prikaz min/max: 0 % / 100 %
PASS  jedinstven ID: time
PASS  time opseg 0.25 .. 4
PASS  time default u opsegu: 1:1
PASS  time prikaz min/max: 1:4.00 / 4.00:1
PASS  jedinstven ID: length
PASS  length opseg 0.05 .. 4.7
PASS  length default u opsegu: 1.00 s
PASS  length prikaz min/max: 50 ms / 4.70 s
PASS  jedinstven ID: lengthdiv
PASS  lengthdiv opseg 0 .. 12
PASS  lengthdiv default u opsegu: 1/4
PASS  lengthdiv prikaz min/max: 1/32 / 2 BARS
PASS  jedinstven ID: direction
PASS  direction opseg 0 .. 2
PASS  direction default u opsegu: FWD
PASS  direction prikaz min/max: FWD / REV
PASS  jedinstven ID: locut
PASS  locut opseg 20 .. 2000
PASS  locut default u opsegu: OFF
PASS  locut prikaz min/max: OFF / 2.00 kHz
PASS  jedinstven ID: hicut
PASS  hicut opseg 1000 .. 20000
PASS  hicut default u opsegu: OFF
PASS  hicut prikaz min/max: 1.00 kHz / OFF
PASS  jedinstven ID: blend
PASS  blend opseg 0 .. 1
PASS  blend default u opsegu: 50 %
PASS  blend prikaz min/max: 0 % / 100 %
PASS  jedinstven ID: killdry
PASS  killdry opseg 0 .. 1
PASS  killdry default u opsegu: Off
PASS  killdry prikaz min/max: Off / On
PASS  jedinstven ID: hold
PASS  hold opseg 0 .. 1
PASS  hold default u opsegu: Off
PASS  hold prikaz min/max: Off / On
PASS  jedinstven ID: bypass
PASS  bypass opseg 0 .. 1
PASS  bypass default u opsegu: Off
PASS  bypass prikaz min/max: Off / On
PASS  jedinstven ID: mono
PASS  mono opseg 0 .. 1
PASS  mono default u opsegu: Off
PASS  mono prikaz min/max: Off / On
PASS  jedinstven ID: sync
PASS  sync opseg 0 .. 1
PASS  sync default u opsegu: Off
PASS  sync prikaz min/max: Off / On
PASS  broj parametara = 18 (18)
PASS  MIDI learn lista pokriva parametar speed
PASS  MIDI learn lista pokriva parametar pitch
PASS  MIDI learn lista pokriva parametar time
PASS  MIDI learn lista pokriva parametar length
PASS  MIDI learn lista pokriva parametar lengthdiv
PASS  MIDI learn lista pokriva parametar random
PASS  MIDI learn lista pokriva parametar blend
PASS  MIDI learn lista pokriva parametar direction
PASS  MIDI learn lista pokriva parametar hold
PASS  MIDI learn lista pokriva parametar bypass
PASS  MIDI learn lista pokriva parametar killdry
PASS  MIDI learn lista pokriva parametar tapestop
PASS  MIDI learn lista pokriva parametar stoptime
PASS  MIDI learn lista pokriva parametar stopdiv
PASS  MIDI learn lista pokriva parametar locut
PASS  MIDI learn lista pokriva parametar hicut
PASS  MIDI learn lista pokriva parametar mono
PASS  MIDI learn lista pokriva parametar sync
PASS  GUI: 11 knobova (11)
PASS  GUI: 5 metalnih prekidaca - DIRECTION, MIX MODE, SYNC, MONO/STEREO, MIDI LEARN (5)
PASS  parametar speed: GUI PASS, audio PASS (razlika 0.1417), automatizacija PASS (peak 0.62)
PASS  parametar pitch: GUI PASS, audio PASS (razlika 0.1381), automatizacija PASS (peak 0.63)
PASS  parametar time: GUI PASS, audio PASS (razlika 0.1299), automatizacija PASS (peak 0.50)
PASS  parametar length: GUI PASS, audio PASS (razlika 0.1333), automatizacija PASS (peak 0.63)
PASS  parametar lengthdiv: GUI PASS, audio PASS (razlika 0.1320), automatizacija PASS (peak 0.62)
PASS  parametar random: GUI PASS, audio PASS (razlika 0.1331), automatizacija PASS (peak 0.67)
PASS  parametar blend: GUI PASS, audio PASS (razlika 0.0666), automatizacija PASS (peak 0.65)
PASS  parametar direction: GUI PASS, audio PASS (razlika 0.1418), automatizacija PASS (peak 0.61)
PASS  parametar hold: GUI PASS, audio PASS (razlika 0.2606), automatizacija PASS (peak 0.56)
PASS  parametar bypass: GUI PASS, audio PASS (razlika 0.1012, bypass = ulaz (0.0000000)), automatizacija PASS (peak 0.53)
PASS  parametar killdry: GUI PASS, audio PASS (razlika 0.1035), automatizacija PASS (peak 0.66)
PASS  parametar tapestop: GUI PASS, audio PASS (razlika 0.1035), automatizacija PASS (peak 0.61)
PASS  parametar stoptime: GUI PASS, audio PASS (razlika 0.1166), automatizacija PASS (peak 0.44)
PASS  parametar stopdiv: GUI PASS, audio PASS (razlika 0.0342), automatizacija PASS (peak 0.45)
PASS  parametar locut: GUI PASS, audio PASS (razlika 0.1720), automatizacija PASS (peak 0.45)
PASS  parametar hicut: GUI PASS, audio PASS (razlika 0.0645), automatizacija PASS (peak 0.50)
PASS  parametar mono: GUI PASS, audio PASS (razlika 0.1433, L == R), automatizacija PASS (peak 0.69)
PASS  parametar sync: GUI PASS, audio PASS (razlika 0.1585), automatizacija PASS (peak 0.65)
PASS  tape stop/start svakih 300 ms: bez klikova (maxStep 0.0145, sinus sam ima 0.0144)
PASS  automatizacija speed na sinusu: max korak 0.0264 (bez tvrdih klikova)
PASS  automatizacija pitch na sinusu: max korak 0.0508 (bez tvrdih klikova)
PASS  automatizacija time na sinusu: max korak 0.0204 (bez tvrdih klikova)
PASS  automatizacija length na sinusu: max korak 0.0203 (bez tvrdih klikova)
PASS  automatizacija blend na sinusu: max korak 0.0203 (bez tvrdih klikova)
PASS  automatizacija locut na sinusu: max korak 0.0200 (bez tvrdih klikova)
PASS  automatizacija hicut na sinusu: max korak 0.0204 (bez tvrdih klikova)
PASS  automatizacija stoptime na sinusu: max korak 0.0203 (bez tvrdih klikova)
PASS  promjena preseta tokom sviranja (svakih ~210 ms): stabilno, peak 0.61
PASS  SR 44100 / blok 16: rms 0.143
PASS  SR 44100 / blok 333: rms 0.143
PASS  SR 44100 / blok 1024: rms 0.143
PASS  SR 44100 / blok 4096: rms 0.143
PASS  SR 48000 / blok 16: rms 0.143
PASS  SR 48000 / blok 333: rms 0.143
PASS  SR 48000 / blok 1024: rms 0.143
PASS  SR 48000 / blok 4096: rms 0.143
PASS  SR 88200 / blok 16: rms 0.143
PASS  SR 88200 / blok 333: rms 0.143
PASS  SR 88200 / blok 1024: rms 0.143
PASS  SR 88200 / blok 4096: rms 0.143
PASS  SR 96000 / blok 16: rms 0.143
PASS  SR 96000 / blok 333: rms 0.143
PASS  SR 96000 / blok 1024: rms 0.143
PASS  SR 96000 / blok 4096: rms 0.143
PASS  SR 192000 / blok 16: rms 0.143
PASS  SR 192000 / blok 333: rms 0.143
PASS  SR 192000 / blok 1024: rms 0.143
PASS  SR 192000 / blok 4096: rms 0.143
PASS  blok veci od najavljenog (128 -> 2048): radi
PASS  raspored 1 in -> 1 out: radi
PASS  raspored 1 in -> 2 out: radi, oba kanala ista
PASS  raspored 2 in -> 2 out: radi
PASS  neutralno (100 % wet): stereo kopija ulaza, 7 uzoraka kasnjenja, greska 0.0000000
PASS  SYNC 1/4 @120 BPM: segment prati takt, max odstupanje faze 0.0 uzoraka
PASS  promjena tempa 90 -> 150 BPM: duzina 1/8 = 0.333 s -> 0.200 s
PASS  skok transporta: segment se odmah poravnava (faza 0.011)
PASS  SYNC + transport stoji: radi samostalno uz tempo hosta (1/4 @100 = 0.6 s)
PASS  SYNC bez tempa hosta (standalone): koristi LENGTH u sekundama
PASS  SYNC OFF: ne zavisi od tempa hosta
PASS  20 fabrickih preseta
PASS  preset 01 "Init": ucitan tacno, zvuk ok (rms 0.199)
PASS  preset 02 "Tape Stop - Slow": ucitan tacno, zvuk ok (rms 0.149)
PASS  preset 03 "Tape Stop - 1/2 Sync": ucitan tacno, zvuk ok (rms 0.146)
PASS  preset 04 "Tape Stop - Quick Brake": ucitan tacno, zvuk ok (rms 0.146)
PASS  preset 05 "Reverse Swell": ucitan tacno, zvuk ok (rms 0.154)
PASS  preset 06 "Reverse Octave Down": ucitan tacno, zvuk ok (rms 0.127)
PASS  preset 07 "Reverse Slices 1/8": ucitan tacno, zvuk ok (rms 0.130)
PASS  preset 08 "Half-Speed Echo": ucitan tacno, zvuk ok (rms 0.145)
PASS  preset 09 "Octave Up Shimmer": ucitan tacno, zvuk ok (rms 0.137)
PASS  preset 10 "Sub Octave": ucitan tacno, zvuk ok (rms 0.133)
PASS  preset 11 "Fifth Harmony": ucitan tacno, zvuk ok (rms 0.140)
PASS  preset 12 "Freeze Stretch 4:1": ucitan tacno, zvuk ok (rms 0.162)
PASS  preset 13 "Time Compress": ucitan tacno, zvuk ok (rms 0.129)
PASS  preset 14 "Glacial Pad": ucitan tacno, zvuk ok (rms 0.134)
PASS  preset 15 "Pendulum 1/4": ucitan tacno, zvuk ok (rms 0.170)
PASS  preset 16 "Stutter 1/16": ucitan tacno, zvuk ok (rms 0.144)
PASS  preset 17 "CD Skip": ucitan tacno, zvuk ok (rms 0.133)
PASS  preset 18 "Glitch Machine": ucitan tacno, zvuk ok (rms 0.121)
PASS  preset 19 "Dusty Reverse Tape": ucitan tacno, zvuk ok (rms 0.109)
PASS  preset 20 "Ghost": ucitan tacno, zvuk ok (rms 0.145)
PASS  svi fabricki preseti vracaju tacne vrijednosti parametara
PASS  svih 20 preseta su medjusobno razliciti
PASS  izmjena parametra -> preset oznacen kao izmijenjen (*)
PASS  Save As: novi korisnicki preset
PASS  Save As: izabran, nije izmijenjen
PASS  Save: prepisuje korisnicki preset
PASS  ucitavanje korisnickog preseta vraca sve vrijednosti
PASS  Rename
PASS  Rename: fajl i izbor azurirani
PASS  korisnicki preset je trajan (vidi ga nova instanca plugina)
PASS  Delete
PASS  Save na fabrickom presetu je zabranjen (koristi se Save As)
PASS  stanje: svih 18 parametara vraceno
PASS  stanje: MIDI learn mape vracene
PASS  stanje: MIDI IN/OUT kanali, THRU, CC OUT i ZOOM vraceni
PASS  MIDI Learn: CC 21 dodijeljen PITCH-u
PASS  MIDI CC 21 = 127 -> PITCH +24
PASS  MIDI CC 21 = 0 -> PITCH -24
PASS  ponovno ucenje istog CC-a: prebacuje se, bez duplih mapa
PASS  uklanjanje MIDI mape
PASS  MIDI CC na prekidacu (HOLD): >= 64 = ON
PASS  MIDI IN kanal 5: poruka na kanalu 2 se ignorise
PASS  MIDI OUT: promjena naucenog parametra salje CC 80 na kanalu 7 (feedback za kontroler)
PASS  MIDI THRU: nota prolazi na izlaz
PASS  MIDI Program Change 6 -> preset 07 "Reverse Slices 1/8"
PASS  sustain pedala (CC 64) -> HOLD
PASS  10 minuta sviranja uz nasumicnu automatizaciju: stabilno, peak 0.60
PASS  CPU (10 min, 48 kHz stereo, sa generisanjem test signala): 0.50 % jednog jezgra
PASS  prosjecno vrijeme bloka 25.1 us od 10666.7 us budzeta (0.24 %), najgori 104.014 us
PASS  RAM: audio bafer 4.0 MB po instanci na 48 kHz (6 s stereo, potencija dvojke)
SKIP  zoom 50 %: nema ekrana u test okruzenju (host ogranicava velicinu)
SKIP  zoom 75 %: nema ekrana u test okruzenju (host ogranicava velicinu)
SKIP  zoom 100 %: nema ekrana u test okruzenju (host ogranicava velicinu)
SKIP  zoom 125 %: nema ekrana u test okruzenju (host ogranicava velicinu)
SKIP  zoom 150 %: nema ekrana u test okruzenju (host ogranicava velicinu)
PASS  GUI: sve kontrole unutar 1100 x 760
PASS  GUI: nijedna vidljiva kontrola se ne preklapa sa drugom
PASS  GUI: knobovi bez tooltipa i popup oblacica (setPopupDisplayEnabled false) - nema teksta iznad knoba pri vucenju
```
