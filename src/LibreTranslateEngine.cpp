#include "LibreTranslateEngine.h"
#include "HttpJson.h"


LibreTranslateEngine::LibreTranslateEngine(const BString& serverUrl, const BString& apiKey)
	:
	fServerUrl(serverUrl),
	fApiKey(apiKey)
{
	// tolerate a trailing slash in the configured server URL
	if (fServerUrl.EndsWith("/"))
		fServerUrl.Truncate(fServerUrl.Length() - 1);
}


status_t
LibreTranslateEngine::Translate(const BString& text, const BString& sourceLanguage,
	const BString& targetLanguage, BString& outResult, BString& outError)
{
	if (fServerUrl.IsEmpty()) {
		outError = "No LibreTranslate server configured (Settings > Translation).";
		return B_BAD_VALUE;
	}

	BString body("{\"q\":\"");
	body << JsonEscape(text) << "\",\"source\":\"" << JsonEscape(sourceLanguage)
		<< "\",\"target\":\"" << JsonEscape(targetLanguage) << "\",\"format\":\"text\"";
	if (!fApiKey.IsEmpty())
		body << ",\"api_key\":\"" << JsonEscape(fApiKey) << "\"";
	body << "}";

	BString url(fServerUrl);
	url << "/translate";

	BString response;
	std::vector<BString> headers;
	status_t err = HttpRequestJson("POST", url, headers, body, response, outError, 20);
	if (err != B_OK)
		return err;

	BString rawError;
	if (ExtractJsonStringField(response, "error", rawError)) {
		outError = JsonUnescape(rawError);
		return B_ERROR;
	}

	BString rawResult;
	if (!ExtractJsonStringField(response, "translatedText", rawResult)) {
		outError = "Unexpected response from the translation server:\n";
		outError << response;
		return B_ERROR;
	}

	outResult = JsonUnescape(rawResult);
	return B_OK;
}
