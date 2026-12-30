# MBStudio91 Giovane6

Synth polifonico analogico in stile MBStudio91 per Mac, Windows e Linux (VST3, AU su Mac, app autonoma).

Giovane6 segue lo schema dei polifonici Roland del 1982 a un oscillatore per voce. Ogni voce ha un DCO, un filtro passa-alto, un filtro a 4 poli, un VCA e un inviluppo. In comune ci sono l'LFO con ritardo, il chorus e l'arpeggio. Il motore, i suoni e il pannello sono scritti da zero e non usano codice, campioni o grafica di altri.

## Scaricare

Le versioni compilate le prepara GitHub a ogni aggiornamento, nella pagina [Releases](../../releases/latest).

| File | Cosa contiene |
|---|---|
| Giovane6-VST3-mac.zip | plugin VST3 per Mac (Apple Silicon e Intel) |
| Giovane6-AU-mac.zip | plugin Audio Unit per Mac |
| Giovane6-App-mac.zip | versione autonoma per Mac |
| Giovane6-VST3-win.zip | plugin VST3 per Windows 64 bit |
| Giovane6-App-win.zip | versione autonoma per Windows |
| Giovane6-VST3-linux.zip / Giovane6-App-linux.zip | Linux 64 bit |

Su Mac il plugin non è firmato da Apple. Dopo averlo copiato, nel Terminale:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Giovane6.vst3 ~/Library/Audio/Plug-Ins/Components/Giovane6.component /Applications/Giovane6.app
```

## Il pannello

Da sinistra a destra, come sullo strumento di riferimento:

- **ARPEGGIO**: ON, HOLD, modo UP, U&D o DOWN, 1, 2 o 3 ottave, velocità libera o a tempo con la DAW (SYNC e divisione).
- **LFO**: triangolare, con velocità e ritardo. In AUTO entra piano a ogni nuovo accordo, in MANUALE parte solo tenendo premuto TRIGGER. Il LED rosso segue l'LFO.
- **DCO**: ottava 16', 8' o 4', modulazione dall'LFO, larghezza dell'impulso (PWM) mossa dall'LFO, a mano o dall'inviluppo, PULSE e SAW accendibili insieme, sub oscillatore un'ottava sotto, rumore.
- **HPF**: passa-alto continuo.
- **VCF**: passa-basso a 4 poli che fischia da solo con la risonanza al massimo, con quantità d'inviluppo (ENV - la inverte), LFO e inseguimento della tastiera.
- **VCA**: livello; GATE salta l'inviluppo e fa suonare le note come un organo.
- **ENV**: un ADSR per filtro, VCA e PWM.
- **CHORUS**: I, II e I+II insieme, con il fruscio regolabile.

## Carattere P8 (dalla 0.2)

Il selettore **CARATTERE** sceglie tra DCO 82, il suono di partenza, e **VCO P8**, sul modello del Behringer POLYEIGHT e del Korg Polysix da cui deriva. Con DCO 82 i suoni e i progetti della 0.1 restano identici, campione per campione.

| Parte | Come è fatta | Da dove viene |
|---|---|---|
| VCO | un oscillatore per voce con intonazione che si muove piano, rampa e impulso imprecisi quanto dice ANALOG | manuale POLYEIGHT (VCO discreti, Drift) |
| SUB | una o due ottave sotto | manuale POLYEIGHT |
| PWM GEN | generatore dedicato al PWM, fino a 20 Hz | note di servizio Polysix |
| VCF | 4 celle che saturano ognuna per conto suo, calcolate a frequenza doppia; la risonanza toglie bassi e l'oscillazione parte da 8 | scheda SSI2144/SSM2044, manuale POLYEIGHT |
| Taratura VCF | CUTOFF da 17 Hz a 21,5 kHz, EG fino a 10 ottave, tastiera fino al 150% | note di servizio Polysix (10-25 Hz, 19-24 kHz), manuale POLYEIGHT |
| ENV | da 1 ms a 15 s | manuale POLYEIGHT |
| LFO | da un ciclo ogni 30 s a 50 Hz, sei onde, ritardo fino a 10 s, anche sul volume (LFO > VCA) | manuale POLYEIGHT |
| EFFETTO BBD | CHORUS, PHASE, ENSEMBLE con linee da 512 celle; i ritardi seguono i periodi di clock di taratura | note di servizio Polysix |
| MODO VOCI | POLY, DOUBLE (due voci scordate per nota), UNISON con DETUNE; GLIDE fino a 5 s | manuale POLYEIGHT |
| TOUCH VCF | aftertouch di canale e polifonico sul filtro | manuale POLYEIGHT |

Il banco P8 (25 suoni, da P8 BASE a P8 TREMOLO CALDO) è originale: non copia i programmi di fabbrica di nessuno strumento.

Limiti. Il carattere è stato tarato sui documenti, non su registrazioni: non c'è stato un confronto a orecchio con un POLYEIGHT vero. Le velocità dei generatori di chorus, phase ed ensemble non sono pubblicate, quindi sono una scelta. Il DOUBLE dello strumento sovrappone due programmi diversi; qui sovrappone due voci dello stesso suono. L'uscita dello strumento è mono: per averla così metti WIDTH a 0.

Rispetto allo strumento di riferimento ci sono in più:

- 20 suoni di fabbrica originali e i propri salvabili come file `.g6` (lo strumento del 1982 non aveva memorie);
- 6, 8 o 12 voci;
- dinamica sul filtro e sul volume;
- ANALOG, che dà a ogni voce una piccola differenza di intonazione e filtro;
- arpeggio a tempo con la DAW;
- rotella di modulazione per il vibrato;
- tasto PANIC.

## Fonti

Dati controllati l'1 dicembre 2026:

- scheda tecnica ufficiale Roland del JUNO-6, con l'elenco dei controlli di ogni sezione ([support.roland.com](https://support.roland.com/hc/en-us/articles/201927199-Juno-6-Technical-Specifications));
- voce Wikipedia sul Juno-6, per l'anno (1982), le velocità del chorus (0,4 e 0,6 Hz) e l'assenza di memorie ([en.wikipedia.org](https://en.wikipedia.org/wiki/Roland_Juno-6)).

Per il carattere P8, dati controllati il 30 dicembre 2026:

- manuale utente del POLYEIGHT, revisione 3 del 25 agosto 2026, dalla [pagina del prodotto](https://www.behringer.com/en/products/0722-ABA);
- note di servizio del Korg Polysix, valori di taratura ([archive.org](https://archive.org/stream/synthmanual-korg-polysix-service-notes/korgpolysixservicenotes_djvu.txt), testo da OCR);
- scheda tecnica SSI2144, stesso circuito dell'SSM2044 ([soundsemiconductor.com](https://www.soundsemiconductor.com/downloads/ssi2144datasheet.pdf)).

Behringer e POLYEIGHT, Korg e Polysix sono marchi dei rispettivi proprietari. Giovane6 non è collegato a loro.

Roland e JUNO sono marchi di Roland Corporation. Giovane6 non è collegato a Roland.

## Compilare in locale

Serve CMake 3.22 o successivo; JUCE 9.0.5 viene scaricato da solo.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Giovane6_VST3 Giovane6_Standalone
```

`giovane6_render` prova il motore senza JUCE: accordi, basso, arpeggio, risonanza al massimo e dodici voci insieme, scritti in WAV.

L'icona delle app la genera `Assets/brand/make_icon.py` (Python con Pillow).

## Licenza

GPL v3. Font del kit MBStudioUI con le rispettive licenze libere nella cartella `MBStudioUI`.
