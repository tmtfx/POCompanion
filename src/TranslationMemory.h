#ifndef POCOMPANION_TRANSLATIONMEMORY_H
#define POCOMPANION_TRANSLATIONMEMORY_H

#include <String.h>
#include <vector>

// A single fuzzy/exact match returned by a TranslationMemory provider.
struct TMMatch {
	BString source;
	BString target;
	float score;	// 0..100, 100 = exact match
};

// Abstract translation-memory backend. Mirrors TranslationEngine's modular
// pattern: the local SQLite store (SqliteTranslationMemory) is always
// available, remote providers (Weblate, Crowdin, ...) are optional and
// plug in the same way without MainWindow or the settings window needing
// to know about every provider in advance.
class TranslationMemory {
public:
	virtual ~TranslationMemory() {}

	virtual const char* Id() const = 0;
	virtual const char* DisplayName() const = 0;

	// Returns up to maxResults matches for sourceText, best score first.
	virtual bool Search(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, int32 maxResults, std::vector<TMMatch>& outMatches,
		BString& outError) = 0;

	// Records a translated unit. Local storage always succeeds quickly;
	// remote providers may not support writing at all (return false with
	// a clear outError in that case - this must never block saving the PO
	// file itself).
	virtual bool Store(const BString& sourceText, const BString& targetText,
		const BString& sourceLang, const BString& targetLang, BString& outError) = 0;

	// Removes a unit by its source text. As with Store(), a remote
	// provider may not support this (return false with a clear outError).
	virtual bool Delete(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, BString& outError) = 0;
};

#endif // POCOMPANION_TRANSLATIONMEMORY_H
