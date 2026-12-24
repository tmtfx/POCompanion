#ifndef POCOMPANION_HTTPJSON_H
#define POCOMPANION_HTTPJSON_H

#include <String.h>
#include <SupportDefs.h>
#include <vector>

// Small shared helpers for talking to simple JSON REST APIs via curl
// (shelled out with popen(), same pattern already used for msgfmt
// elsewhere in this codebase - no HTTP client library or JSON parser
// dependency). Good enough for the flat/shallow response shapes used by
// LibreTranslate, Weblate's memory API and Crowdin's TM API; not a
// general-purpose JSON library.

BString JsonEscape(const BString& s);
BString JsonUnescape(const BString& s);

// Finds "fieldName":"value" and returns the raw (still-escaped) value.
bool ExtractJsonStringField(const BString& json, const char* fieldName, BString& outRaw);

// Finds "fieldName": 12.5 (unquoted number) and returns its value.
bool ExtractJsonNumberField(const BString& json, const char* fieldName, double& outValue);

// Finds "fieldName":[ {...}, {...} ] and returns each top-level object's
// raw source text, so callers can run ExtractJsonStringField/
// ExtractJsonNumberField on each in turn.
std::vector<BString> ExtractJsonArrayObjects(const BString& json, const char* fieldName);

BString UniqueTempFilePath(const char* label);

// Shells out to curl. jsonBody may be empty (e.g. for GET). headers are
// passed verbatim as additional "-H" arguments (e.g. "Authorization:
// Bearer xyz"). Returns B_OK with outResponse set to curl's stdout+stderr
// on invocation success (the HTTP status itself isn't inspected here -
// callers are expected to look at the JSON body, same as LibreTranslate).
status_t HttpRequestJson(const char* method, const BString& url,
	const std::vector<BString>& headers, const BString& jsonBody, BString& outResponse,
	BString& outError, int32 timeoutSeconds = 20);

#endif // POCOMPANION_HTTPJSON_H
