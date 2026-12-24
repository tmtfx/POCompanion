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

Traduzione automatica assistita (pannello a scomparsa, Ctrl+Shift+T) con motore
modulare, di default LibreTranslate via rete.

Memoria di traduzione (Translation Memory): archivio locale SQLite con
matching fuzzy (Levenshtein), import/export TMX, e provider remoti opzionali
(Weblate in sola lettura, Crowdin in lettura/scrittura, import bulk una-tantum
da Pontoon). Transifex non è supportato: l'endpoint esatto della sua API per
la TM non è stato possibile verificarlo dalla documentazione pubblica.

Non ancora implementato: server TM proprio, localizzazione dell'app stessa.

## Licenza

MIT, vedi [LICENSE](LICENSE).

## Build

```
make
./bin/POCompanion
```

Richiede `libbe`, `libtracker` (BFilePanel), `libtranslation` (bitmap/icone) e
`g++` con supporto C++17 — tutti presenti di default su Haiku.
