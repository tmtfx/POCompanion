#include "LibreTranslateEngine.h"

#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <OS.h>
#include <Path.h>

#include <cstdio>
#include <ctime>


static BString
JsonEscape(const BString& s)
{
	BString out;
	int32 len = s.Length();
	for (int32 i = 0; i < len; i++) {
		char c = s[i];
		switch (c) {
			case '"': out << "\\\""; break;
			case '\\': out << "\\\\"; break;
			case '\n': out << "\\n"; break;
			case '\r': out << "\\r"; break;
			case '\t': out << "\\t"; break;
			default: out.Append(c, 1);
		}
	}
	return out;
}


static BString
JsonUnescape(const BString& s)
{
	BString out;
	int32 len = s.Length();
	for (int32 i = 0; i < len; i++) {
		char c = s[i];
		if (c == '\\' && i + 1 < len) {
			char n = s[i + 1];
			switch (n) {
				case '"': out << '"'; break;
				case '\\': out << '\\'; break;
				case '/': out << '/'; break;
				case 'n': out << '\n'; break;
				case 'r': out << '\r'; break;
				case 't': out << '\t'; break;
				default: out.Append(n, 1); break; // \uXXXX left as-is - uncommon in MT output
			}
			i++;
		} else {
			out.Append(c, 1);
		}
	}
	return out;
}


// Finds "fieldName":"value" in a flat JSON object and returns the raw
// (still-escaped) value. Good enough for LibreTranslate's simple, single-
// level response shapes ({"translatedText":"..."} / {"error":"..."}) -
// not a general JSON parser.
static bool
ExtractJsonStringField(const BString& json, const char* fieldName, BString& outRaw)
{
	BString needle;
	needle << "\"" << fieldName << "\"";
	int32 keyPos = json.FindFirst(needle);
	if (keyPos < 0)
		return false;

	int32 colon = json.FindFirst(':', keyPos + needle.Length());
	if (colon < 0)
		return false;

	int32 i = colon + 1;
	int32 len = json.Length();
	while (i < len && (json[i] == ' ' || json[i] == '\t'))
		i++;
	if (i >= len || json[i] != '"')
		return false;
	i++;

	BString raw;
	while (i < len) {
		char c = json[i];
		if (c == '\\' && i + 1 < len) {
			raw.Append(json.String() + i, 2);
			i += 2;
			continue;
		}
		if (c == '"')
			break;
		raw.Append(c, 1);
		i++;
	}

	outRaw = raw;
	return true;
}


static BString
UniqueTempFilePath(const char* label)
{
	BPath path;
	find_directory(B_SYSTEM_TEMP_DIRECTORY, &path);
	BString result(path.Path());
	result << "/pocompanion_" << label << "_" << find_thread(NULL) << "_" << (int32)time(NULL);
	return result;
}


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

	BString bodyPath = UniqueTempFilePath("ltreq");
	BFile bodyFile(bodyPath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (bodyFile.InitCheck() != B_OK) {
		outError = "Could not write temporary request file.";
		return bodyFile.InitCheck();
	}
	bodyFile.Write(body.String(), body.Length());
	bodyFile.Unset();

	BString url(fServerUrl);
	url << "/translate";

	BString cmd("curl -s --max-time 20 -X POST '");
	BString escapedUrl(url);
	escapedUrl.ReplaceAll("'", "'\\''");
	cmd << escapedUrl << "' -H 'Content-Type: application/json' -d @'";
	BString escapedBodyPath(bodyPath);
	escapedBodyPath.ReplaceAll("'", "'\\''");
	cmd << escapedBodyPath << "' 2>&1";

	BString response;
	FILE* p = popen(cmd.String(), "r");
	if (p != NULL) {
		char buf[1024];
		size_t r;
		while ((r = fread(buf, 1, sizeof(buf), p)) > 0)
			response.Append(buf, r);
		pclose(p);
	}

	BEntry(bodyPath.String()).Remove();

	if (response.IsEmpty()) {
		outError = "No response from the translation server (check the server URL and that "
			"it's reachable).";
		return B_ERROR;
	}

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
