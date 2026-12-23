#ifndef POCOMPANION_SPELLCHECKER_H
#define POCOMPANION_SPELLCHECKER_H

#include <String.h>
#include <SupportDefs.h>

#include <vector>
#include <utility>

namespace enchant {
	class Broker;
	class Dict;
}

// One misspelled word's byte range within a UTF-8 BString, as produced by
// FindMisspelledWords().
struct MisspelledRange {
	int32 start;	// byte offset
	int32 length;	// byte length
};

// Thin wrapper around libenchant (hunspell/myspell-backed spell checking).
// Dictionaries are requested by language tag (e.g. "en_US", "fur_IT"),
// matching the hunspell dictionaries Haiku already ships under
// /boot/system/data/hunspell.
class SpellChecker {
public:
	SpellChecker();
	~SpellChecker();

	// Returns an error message on failure, empty string on success.
	BString LoadDictionary(const BString& languageTag);
	void UnloadDictionary();

	bool IsLoaded() const { return fDict != NULL; }
	BString CurrentDictionary() const { return fCurrentTag; }

	bool Check(const BString& utf8Word) const;
	std::vector<BString> Suggestions(const BString& utf8Word) const;
	void AddToPersonalDictionary(const BString& utf8Word);

	// Byte-range spans of words in text that fail Check() - only valid
	// while a dictionary is loaded.
	std::vector<MisspelledRange> FindMisspelledWords(const BString& text) const;

	// Word (if any) covering the given byte offset into text, and whether
	// it's misspelled - used to build the right-click suggestion menu.
	bool WordAt(const BString& text, int32 byteOffset, int32& outStart, int32& outLength) const;

	static std::vector<BString> AvailableDictionaries();

private:
	enchant::Broker* fBroker;
	enchant::Dict* fDict;
	BString fCurrentTag;
};

#endif // POCOMPANION_SPELLCHECKER_H
