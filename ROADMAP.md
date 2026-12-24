# Roadmap

## Pianificato (prossima versione)

- **Localizzazione dell'interfaccia di POCompanion tramite catkeys.**
  Scelta deliberata rispetto a un'auto-localizzazione via PO/gettext:
  POCompanion è un'app nativa Haiku, quindi usa il meccanismo nativo di
  localizzazione (Locale Kit, `B_TRANSLATE`/`BCatalog` + file `.catkeys`)
  invece di gettext, così si integra con il lavoro della comunità di
  traduzione Haiku che già traduce le altre app native (incluse quelle di
  terze parti) con questo sistema. Il fatto che POCompanion stesso editi
  file PO per altri progetti non significa che debba auto-localizzarsi
  con lo stesso formato.
  Non incluso nella 1.0 (già taggata/pubblicata) per non riaprirne lo
  scope - richiede di avvolgere ogni stringa dell'interfaccia in
  `B_TRANSLATE()` e generare/mantenere il template `.catkeys`.
