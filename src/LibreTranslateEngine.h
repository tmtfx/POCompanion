#ifndef POCOMPANION_LIBRETRANSLATEENGINE_H
#define POCOMPANION_LIBRETRANSLATEENGINE_H

#include "TranslationEngine.h"

// Talks to a LibreTranslate server's /translate REST endpoint via curl
// (same popen() pattern already used for msgfmt elsewhere in this
// codebase - no HTTP client library dependency). LibreTranslate is meant
// to be self-hosted (free, unlimited, e.g. "pip install libretranslate"
// or its Docker image) - the default server points at the standard local
// instance; an API key is only needed for public instances that require
// one, and is otherwise omitted from the request entirely.
class LibreTranslateEngine : public TranslationEngine {
public:
	LibreTranslateEngine(const BString& serverUrl, const BString& apiKey);

	virtual const char* Id() const { return "libretranslate"; }
	virtual const char* DisplayName() const { return "LibreTranslate"; }

	virtual status_t Translate(const BString& text, const BString& sourceLanguage,
		const BString& targetLanguage, BString& outResult, BString& outError);

private:
	BString fServerUrl;
	BString fApiKey;
};

#endif // POCOMPANION_LIBRETRANSLATEENGINE_H
