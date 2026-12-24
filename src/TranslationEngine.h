#ifndef POCOMPANION_TRANSLATIONENGINE_H
#define POCOMPANION_TRANSLATIONENGINE_H

#include <String.h>
#include <SupportDefs.h>

// A machine-translation backend for the sliding translation panel
// (View/Translation menu, Ctrl+Shift+T). New engines are added by
// subclassing this and registering them where MainWindow builds its
// engine list - the translation panel and its settings window don't
// know about any specific engine, only this interface.
class TranslationEngine {
public:
	virtual ~TranslationEngine() {}

	// Stable key stored in config (e.g. "libretranslate") - never shown to
	// the user and never changed once released, so saved settings keep
	// working across upgrades.
	virtual const char* Id() const = 0;

	// What the user sees in the engine picker (e.g. "LibreTranslate").
	virtual const char* DisplayName() const = 0;

	// Blocking call - the caller is expected to run this off the UI thread.
	// Returns B_OK and fills outResult, or returns an error and fills
	// outError with a message fit to show the user directly.
	virtual status_t Translate(const BString& text, const BString& sourceLanguage,
		const BString& targetLanguage, BString& outResult, BString& outError) = 0;
};

#endif // POCOMPANION_TRANSLATIONENGINE_H
