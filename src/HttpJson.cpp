#include "HttpJson.h"

#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <OS.h>
#include <Path.h>

#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <ctime>


BString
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


BString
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
				default: out.Append(n, 1); break; // \uXXXX left as-is - uncommon in these APIs
			}
			i++;
		} else {
			out.Append(c, 1);
		}
	}
	return out;
}


bool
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


bool
ExtractJsonNumberField(const BString& json, const char* fieldName, double& outValue)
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
	while (i < len && isspace((unsigned char)json[i]))
		i++;
	int32 start = i;
	while (i < len && (isdigit((unsigned char)json[i]) || json[i] == '-' || json[i] == '+'
			|| json[i] == '.' || json[i] == 'e' || json[i] == 'E'))
		i++;
	if (i == start)
		return false;

	BString number(json.String() + start, i - start);
	outValue = atof(number.String());
	return true;
}


std::vector<BString>
ExtractJsonArrayObjects(const BString& json, const char* fieldName)
{
	std::vector<BString> result;

	BString needle;
	needle << "\"" << fieldName << "\"";
	int32 keyPos = json.FindFirst(needle);
	if (keyPos < 0)
		return result;

	int32 colon = json.FindFirst(':', keyPos + needle.Length());
	if (colon < 0)
		return result;

	int32 i = colon + 1;
	int32 len = json.Length();
	while (i < len && isspace((unsigned char)json[i]))
		i++;
	if (i >= len || json[i] != '[')
		return result;
	i++;

	while (i < len && json[i] != ']') {
		while (i < len && (isspace((unsigned char)json[i]) || json[i] == ','))
			i++;
		if (i >= len || json[i] == ']')
			break;
		if (json[i] != '{') {
			i++;
			continue;
		}

		int32 start = i;
		int32 depth = 0;
		bool inString = false;
		for (; i < len; i++) {
			char c = json[i];
			if (inString) {
				if (c == '\\') {
					i++;
					continue;
				}
				if (c == '"')
					inString = false;
				continue;
			}
			if (c == '"') {
				inString = true;
				continue;
			}
			if (c == '{') {
				depth++;
			} else if (c == '}') {
				depth--;
				if (depth == 0) {
					i++;
					break;
				}
			}
		}
		result.push_back(BString(json.String() + start, i - start));
	}

	return result;
}


BString
UniqueTempFilePath(const char* label)
{
	BPath path;
	find_directory(B_SYSTEM_TEMP_DIRECTORY, &path);
	BString result(path.Path());
	result << "/pocompanion_" << label << "_" << find_thread(NULL) << "_" << (int32)time(NULL);
	return result;
}


static BString
ShellSingleQuote(const BString& s)
{
	BString out(s);
	out.ReplaceAll("'", "'\\''");
	return out;
}


status_t
HttpRequestJson(const char* method, const BString& url, const std::vector<BString>& headers,
	const BString& jsonBody, BString& outResponse, BString& outError, int32 timeoutSeconds)
{
	BString bodyPath;
	bool hasBody = !jsonBody.IsEmpty();
	if (hasBody) {
		bodyPath = UniqueTempFilePath("http");
		BFile bodyFile(bodyPath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
		if (bodyFile.InitCheck() != B_OK) {
			outError = "Could not write temporary request file.";
			return bodyFile.InitCheck();
		}
		bodyFile.Write(jsonBody.String(), jsonBody.Length());
		bodyFile.Unset();
	}

	BString cmd("curl -s --max-time ");
	cmd << timeoutSeconds << " -X " << method << " '" << ShellSingleQuote(url) << "'";
	cmd << " -H 'Content-Type: application/json'";
	for (size_t i = 0; i < headers.size(); i++)
		cmd << " -H '" << ShellSingleQuote(headers[i]) << "'";
	if (hasBody)
		cmd << " -d @'" << ShellSingleQuote(bodyPath) << "'";
	cmd << " 2>&1";

	BString response;
	FILE* p = popen(cmd.String(), "r");
	if (p != NULL) {
		char buf[1024];
		size_t r;
		while ((r = fread(buf, 1, sizeof(buf), p)) > 0)
			response.Append(buf, r);
		pclose(p);
	}

	if (hasBody)
		BEntry(bodyPath.String()).Remove();

	if (response.IsEmpty()) {
		outError = "No response (check the server URL and that it's reachable).";
		return B_ERROR;
	}

	outResponse = response;
	return B_OK;
}
