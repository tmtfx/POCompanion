#ifndef POCOMPANION_SQLITETRANSLATIONMEMORY_H
#define POCOMPANION_SQLITETRANSLATIONMEMORY_H

#include "TranslationMemory.h"

#include <map>

struct sqlite3;

// Local, always-available TM backend. One SQLite file per (sourceLang,
// targetLang) pair under B_USER_NONPACKAGED_DATA_DIRECTORY/POCompanion/,
// e.g. tm_en_fur.sqlite - mirrors HaiPO's tmserver2.py one-db-per-language
// model, but as a single table with a language-pair index instead of a
// separate socket server. Matching is: fast exact lookup via an indexed
// query, then a coarse word-overlap prefilter (keeps the candidate set
// small) followed by real Levenshtein distance scoring on just those
// candidates - scanning every row with Levenshtein for every keystroke
// would not scale once the TM has thousands of entries.
class SqliteTranslationMemory : public TranslationMemory {
public:
	SqliteTranslationMemory(int32 matchThreshold = 70);
	virtual ~SqliteTranslationMemory();

	virtual const char* Id() const { return "local"; }
	virtual const char* DisplayName() const { return "Local (SQLite)"; }

	virtual bool Search(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, int32 maxResults, std::vector<TMMatch>& outMatches,
		BString& outError);
	virtual bool Store(const BString& sourceText, const BString& targetText,
		const BString& sourceLang, const BString& targetLang, BString& outError);
	virtual bool Delete(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, BString& outError);

	// Direct TMX 1.4 interchange against the on-disk store for a language
	// pair - used by the "Import/Export TMX" settings actions.
	bool ImportTmx(const char* path, const BString& sourceLang, const BString& targetLang,
		int32& outImported, BString& outError);
	bool ExportTmx(const char* path, const BString& sourceLang, const BString& targetLang,
		BString& outError);

	static BString DatabasePath(const BString& sourceLang, const BString& targetLang);

private:
	sqlite3* _OpenFor(const BString& sourceLang, const BString& targetLang, BString& outError);

	std::map<BString, sqlite3*> fHandles;	// keyed by "sourceLang|targetLang"
	int32 fMatchThreshold;
};

#endif // POCOMPANION_SQLITETRANSLATIONMEMORY_H
