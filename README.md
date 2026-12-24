# POCompanion

Editor nativo C++ per file PO (gettext) su Haiku, ispirato a [HaiPO](https://codeberg.org/tmtfx/HaiPO)
ma riscritto da zero usando direttamente l'API nativa di Haiku (Interface Kit),
senza dipendere da Python o da librerie Python come polib/babel/translate-toolkit.

## Stato

Nucleo editor: apertura/modifica/salvataggio di file `.po`/`.pot`, gestione
fuzzy/plurali/obsolete, filtri di stato, ordinamento per stato configurabile,
find/replace, metadata ed header PO, backup automatico e recovery, validazione
e compilazione `.mo` tramite `msgfmt` esterno, profilo traduttore, generazione
PO da POT. Correzione ortografica live (libenchant/hunspell) con suggerimenti
al tasto destro.

Non ancora implementato: Translation Memory, traduzione automatica via rete,
server TM, localizzazione dell'app stessa.

## Licenza

MIT, vedi [LICENSE](LICENSE).

## Build

```
make
./bin/POCompanion
```

Richiede `libbe`, `libtracker` (BFilePanel), `libtranslation` (bitmap/icone) e
`g++` con supporto C++17 — tutti presenti di default su Haiku.
