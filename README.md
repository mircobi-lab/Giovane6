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

Rispetto allo strumento di riferimento ci sono in più:

- 20 suoni di fabbrica originali e i propri salvabili come file `.g6` (lo strumento del 1982 non aveva memorie);
- 6 o 12 voci;
- dinamica sul filtro e sul volume;
- ANALOG, che dà a ogni voce una piccola differenza di intonazione e filtro;
- arpeggio a tempo con la DAW;
- rotella di modulazione per il vibrato;
- tasto PANIC.

## Fonti

Dati controllati l'1 dicembre 2026:

- scheda tecnica ufficiale Roland del JUNO-6, con l'elenco dei controlli di ogni sezione ([support.roland.com](https://support.roland.com/hc/en-us/articles/201927199-Juno-6-Technical-Specifications));
- voce Wikipedia sul Juno-6, per l'anno (1982), le velocità del chorus (0,4 e 0,6 Hz) e l'assenza di memorie ([en.wikipedia.org](https://en.wikipedia.org/wiki/Roland_Juno-6)).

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
