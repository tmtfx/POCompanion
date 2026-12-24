#ifndef POCOMPANION_WEBLATETRANSLATIONMEMORY_H
#define POCOMPANION_WEBLATETRANSLATIONMEMORY_H

#include "TranslationMemory.h"

// Read-only remote TM backend for a Weblate instance (self-hosted or
// weblate.org), via its documented POST /api/memory/lookup/ endpoint
// (token auth, no OAuth needed). Weblate populates its own memory as
// translators save strings through its own UI/workflow - there is no
// confirmed public endpoint for inserting an arbitrary source/target
// pair directly, so Store() always fails with a clear explanation rather
// than guessing at an endpoint that might silently do the wrong thing.
class WeblateTranslationMemory : public TranslationMemory {
public:
	WeblateTranslationMemory(const BString& serverUrl, const BString& apiToken);

	virtual const char* Id() const { return "weblate"; }
	virtual const char* DisplayName() const { return "Weblate"; }

	virtual bool Search(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, int32 maxResults, std::vector<TMMatch>& outMatches,
		BString& outError);
	virtual bool Store(const BString& sourceText, const BString& targetText,
		const BString& sourceLang, const BString& targetLang, BString& outError);
	virtual bool Delete(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, BString& outError);

private:
	BString fServerUrl;
	BString fApiToken;
};

#endif // POCOMPANION_WEBLATETRANSLATIONMEMORY_H
