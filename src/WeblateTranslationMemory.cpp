#include "WeblateTranslationMemory.h"
#include "HttpJson.h"

#include <cctype>


WeblateTranslationMemory::WeblateTranslationMemory(const BString& serverUrl,
	const BString& apiToken)
	:
	fServerUrl(serverUrl),
	fApiToken(apiToken)
{
	if (fServerUrl.EndsWith("/"))
		fServerUrl.Truncate(fServerUrl.Length() - 1);
}


// Weblate's /api/memory/lookup/ action isn't a paginated list view, so
// its response is most likely a bare JSON array - but to be safe this
// also accepts a DRF-style {"results": [...]} wrapper, in case a given
// Weblate version wraps it after all.
static std::vector<BString>
ExtractMatchObjects(const BString& response)
{
	std::vector<BString> objects = ExtractJsonArrayObjects(response, "results");
	if (!objects.empty())
		return objects;

	int32 i = 0;
	while (i < response.Length() && isspace((unsigned char)response[i]))
		i++;
	if (i < response.Length() && response[i] == '[') {
		BString wrapped("{\"all\":");
		wrapped << response << "}";
		return ExtractJsonArrayObjects(wrapped, "all");
	}
	return objects;
}


bool
WeblateTranslationMemory::Search(const BString& sourceText, const BString& sourceLang,
	const BString& targetLang, int32 maxResults, std::vector<TMMatch>& outMatches,
	BString& outError)
{
	outMatches.clear();

	if (fServerUrl.IsEmpty() || fApiToken.IsEmpty()) {
		outError = "No Weblate server/token configured (Settings > Translation memory).";
		return false;
	}
	if (sourceText.IsEmpty())
		return true;

	BString body("{\"source_language\":\"");
	body << JsonEscape(sourceLang) << "\",\"target_language\":\"" << JsonEscape(targetLang)
		<< "\",\"text\":\"" << JsonEscape(sourceText) << "\"}";

	BString url(fServerUrl);
	url << "/api/memory/lookup/";

	std::vector<BString> headers;
	BString auth("Authorization: Token ");
	auth << fApiToken;
	headers.push_back(auth);

	BString response;
	status_t err = HttpRequestJson("POST", url, headers, body, response, outError, 20);
	if (err != B_OK)
		return false;

	BString rawDetail;
	if (ExtractJsonStringField(response, "detail", rawDetail)) {
		outError = JsonUnescape(rawDetail);
		return false;
	}

	std::vector<BString> objects = ExtractMatchObjects(response);
	for (size_t i = 0; i < objects.size() && (int32)outMatches.size() < maxResults; i++) {
		BString rawSource, rawTarget;
		if (!ExtractJsonStringField(objects[i], "source", rawSource))
			continue;
		if (!ExtractJsonStringField(objects[i], "target", rawTarget))
			continue;

		TMMatch match;
		match.source = JsonUnescape(rawSource);
		match.target = JsonUnescape(rawTarget);

		double quality = 0.0;
		match.score = ExtractJsonNumberField(objects[i], "quality", quality)
			? (float)quality : (match.source == sourceText ? 100.0f : 75.0f);
		outMatches.push_back(match);
	}

	return true;
}


bool
WeblateTranslationMemory::Store(const BString& sourceText, const BString& targetText,
	const BString& sourceLang, const BString& targetLang, BString& outError)
{
	(void)sourceText;
	(void)targetText;
	(void)sourceLang;
	(void)targetLang;
	outError = "Weblate doesn't expose a documented endpoint for adding a translation memory "
		"entry directly - its memory fills in automatically as translations are saved through "
		"Weblate itself.";
	return false;
}


bool
WeblateTranslationMemory::Delete(const BString& sourceText, const BString& sourceLang,
	const BString& targetLang, BString& outError)
{
	(void)sourceText;
	(void)sourceLang;
	(void)targetLang;
	outError = "Weblate doesn't expose a documented endpoint for deleting a translation memory "
		"entry remotely - remove it from Weblate's own memory management UI instead.";
	return false;
}
