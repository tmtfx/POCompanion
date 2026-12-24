#include "CrowdinTranslationMemory.h"
#include "HttpJson.h"


static const char* kCrowdinApiBase = "https://api.crowdin.com/api/v2";


CrowdinTranslationMemory::CrowdinTranslationMemory(const BString& apiToken,
	const BString& tmIds, const BString& writeTmId)
	:
	fApiToken(apiToken),
	fTmIds(tmIds),
	fWriteTmId(writeTmId)
{
}


static bool
TryExtractCrowdinError(const BString& response, BString& outError)
{
	BString raw;
	if (ExtractJsonStringField(response, "message", raw)) {
		outError = JsonUnescape(raw);
		return true;
	}
	return false;
}


bool
CrowdinTranslationMemory::Search(const BString& sourceText, const BString& sourceLang,
	const BString& targetLang, int32 maxResults, std::vector<TMMatch>& outMatches,
	BString& outError)
{
	outMatches.clear();

	if (fApiToken.IsEmpty() || fTmIds.IsEmpty()) {
		outError = "No Crowdin token/TM id configured (Settings > Translation memory).";
		return false;
	}
	if (sourceText.IsEmpty())
		return true;

	BString body("{\"sourceLanguageId\":\"");
	body << JsonEscape(sourceLang) << "\",\"targetLanguageId\":\"" << JsonEscape(targetLang)
		<< "\",\"tmIds\":[" << fTmIds << "],\"expressions\":[\"" << JsonEscape(sourceText)
		<< "\"]}";

	BString url(kCrowdinApiBase);
	url << "/tms/concordance";

	std::vector<BString> headers;
	BString auth("Authorization: Bearer ");
	auth << fApiToken;
	headers.push_back(auth);

	BString response;
	status_t err = HttpRequestJson("POST", url, headers, body, response, outError, 20);
	if (err != B_OK)
		return false;

	if (TryExtractCrowdinError(response, outError))
		return false;

	std::vector<BString> entries = ExtractJsonArrayObjects(response, "data");
	for (size_t i = 0; i < entries.size() && (int32)outMatches.size() < maxResults; i++) {
		// each entry is {"data": {...actual fields...}} - unwrap one level
		BString inner = entries[i];
		BString wrapped("{\"data\":[");
		wrapped << inner << "]}";
		std::vector<BString> nested = ExtractJsonArrayObjects(wrapped, "data");
		BString record = nested.empty() ? inner : nested[0];

		BString rawSource, rawTarget;
		bool haveSource = ExtractJsonStringField(record, "source", rawSource);
		bool haveTarget = ExtractJsonStringField(record, "target", rawTarget);
		if (!haveSource || !haveTarget)
			continue;

		TMMatch match;
		match.source = JsonUnescape(rawSource);
		match.target = JsonUnescape(rawTarget);
		match.score = (match.source == sourceText) ? 100.0f : 80.0f;
		outMatches.push_back(match);
	}

	return true;
}


bool
CrowdinTranslationMemory::Store(const BString& sourceText, const BString& targetText,
	const BString& sourceLang, const BString& targetLang, BString& outError)
{
	if (fApiToken.IsEmpty() || fWriteTmId.IsEmpty()) {
		outError = "No Crowdin token/write TM id configured (Settings > Translation memory).";
		return false;
	}
	if (sourceText.IsEmpty() || targetText.IsEmpty())
		return true;

	BString body("{\"records\":[{\"languageId\":\"");
	body << JsonEscape(sourceLang) << "\",\"text\":\"" << JsonEscape(sourceText) << "\"},"
		<< "{\"languageId\":\"" << JsonEscape(targetLang) << "\",\"text\":\""
		<< JsonEscape(targetText) << "\"}]}";

	BString url(kCrowdinApiBase);
	url << "/tms/" << fWriteTmId << "/segments";

	std::vector<BString> headers;
	BString auth("Authorization: Bearer ");
	auth << fApiToken;
	headers.push_back(auth);

	BString response;
	status_t err = HttpRequestJson("POST", url, headers, body, response, outError, 20);
	if (err != B_OK)
		return false;

	if (TryExtractCrowdinError(response, outError))
		return false;

	return true;
}


bool
CrowdinTranslationMemory::Delete(const BString& sourceText, const BString& sourceLang,
	const BString& targetLang, BString& outError)
{
	(void)sourceText;
	(void)sourceLang;
	(void)targetLang;
	// Crowdin's segment-delete endpoint (DELETE /api/v2/tms/{tmId}/segments/{segmentId})
	// addresses a segment by its numeric id, which the concordance search
	// response isn't currently parsed for - without it there's no safe
	// way to know *which* remote segment to remove. Flagging this clearly
	// rather than guessing at a different endpoint shape.
	outError = "Deleting from Crowdin's TM isn't supported yet - it requires tracking the "
		"segment id from search results, remove it in Crowdin directly for now.";
	return false;
}
