#ifndef POCOMPANION_PONTOONTMXFETCH_H
#define POCOMPANION_PONTOONTMXFETCH_H

#include <String.h>
#include <SupportDefs.h>

// Pontoon (Mozilla's localization tool) has no public API for live TM
// search/submit usable by a third-party desktop tool - it's an internal
// tool for Mozilla locale teams. What it does offer is a static, public,
// per-locale TMX dump of all its projects' translations, which is a
// genuinely useful one-shot bulk import into POCompanion's own local TM.
// This downloads that dump to destPath; the caller then feeds it through
// SqliteTranslationMemory::ImportTmx().
status_t FetchPontoonTmx(const BString& locale, const BString& destPath, BString& outError);

#endif // POCOMPANION_PONTOONTMXFETCH_H
