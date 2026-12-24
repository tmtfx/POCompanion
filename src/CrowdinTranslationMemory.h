#ifndef POCOMPANION_CROWDINTRANSLATIONMEMORY_H
#define POCOMPANION_CROWDINTRANSLATIONMEMORY_H

#include "TranslationMemory.h"

// Remote TM backend for Crowdin, via its API v2 (Bearer personal access
// token, no OAuth needed):
//   - Search: POST /api/v2/tms/concordance (account-wide concordance
//     search across the configured TM ids).
//   - Store: POST /api/v2/tms/{tmId}/segments (adds a new segment with
//     source+target language records to a specific TM).
// NOTE: the concordance search request/response field names below are
// POCompanion's best reconstruction of Crowdin's documented shape, not
// something verified against a live account from this environment -
// treat Search() as needing a first real-world check against an actual
// Crowdin token/TM before trusting its results.
class CrowdinTranslationMemory : public TranslationMemory {
public:
	// tmIds: comma-separated TM ids to search across.
	// writeTmId: the single TM id Store() adds new segments to.
	CrowdinTranslationMemory(const BString& apiToken, const BString& tmIds,
		const BString& writeTmId);

	virtual const char* Id() const { return "crowdin"; }
	virtual const char* DisplayName() const { return "Crowdin"; }

	virtual bool Search(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, int32 maxResults, std::vector<TMMatch>& outMatches,
		BString& outError);
	virtual bool Store(const BString& sourceText, const BString& targetText,
		const BString& sourceLang, const BString& targetLang, BString& outError);
	virtual bool Delete(const BString& sourceText, const BString& sourceLang,
		const BString& targetLang, BString& outError);

private:
	BString fApiToken;
	BString fTmIds;
	BString fWriteTmId;
};

#endif // POCOMPANION_CROWDINTRANSLATIONMEMORY_H
