#include "SpellChecker.h"

#include <enchant++.h>

#include <algorithm>
#include <set>


namespace {

struct DecodedChar {
	int32 byteOffset;
	int32 byteLength;
	uint32_t codepoint;
};


uint32_t
DecodeUtf8(const char* s, int32 remaining, int32& outLength)
{
	unsigned char c = (unsigned char)s[0];
	if (c < 0x80) {
		outLength = 1;
		return c;
	}
	if ((c & 0xE0) == 0xC0 && remaining >= 2) {
		outLength = 2;
		return ((uint32_t)(c & 0x1F) << 6) | ((unsigned char)s[1] & 0x3F);
	}
	if ((c & 0xF0) == 0xE0 && remaining >= 3) {
		outLength = 3;
		return ((uint32_t)(c & 0x0F) << 12) | (((unsigned char)s[1] & 0x3F) << 6)
			| ((unsigned char)s[2] & 0x3F);
	}
	if ((c & 0xF8) == 0xF0 && remaining >= 4) {
		outLength = 4;
		return ((uint32_t)(c & 0x07) << 18) | (((unsigned char)s[1] & 0x3F) << 12)
			| (((unsigned char)s[2] & 0x3F) << 6) | ((unsigned char)s[3] & 0x3F);
	}
	outLength = 1; // malformed/stray continuation byte - advance by one anyway
	return c;
}


std::vector<DecodedChar>
DecodeAll(const BString& text)
{
	std::vector<DecodedChar> chars;
	const char* s = text.String();
	int32 len = text.Length();
	int32 i = 0;
	while (i < len) {
		int32 charLen;
		uint32_t cp = DecodeUtf8(s + i, len - i, charLen);
		DecodedChar dc = { i, charLen, cp };
		chars.push_back(dc);
		i += charLen;
	}
	return chars;
}


bool
IsWordChar(uint32_t codepoint, int position)
{
	return enchant_dict_is_word_character(NULL, codepoint, position) != 0;
}


void
ListDictsCallback(const char* const langTag, const char* const, const char* const,
	const char* const, void* userData)
{
	std::set<BString>* tags = static_cast<std::set<BString>*>(userData);
	tags->insert(BString(langTag));
}

} // namespace


SpellChecker::SpellChecker()
	:
	fDict(NULL)
{
	fBroker = new enchant::Broker();
}


SpellChecker::~SpellChecker()
{
	UnloadDictionary();
	delete fBroker;
}


BString
SpellChecker::LoadDictionary(const BString& languageTag)
{
	UnloadDictionary();

	if (languageTag.IsEmpty())
		return "No dictionary language specified.";

	try {
		fDict = fBroker->request_dict(languageTag.String());
		fCurrentTag = languageTag;
		return "";
	} catch (const enchant::Exception& e) {
		fDict = NULL;
		BString error("Could not load dictionary \"");
		error << languageTag << "\": " << e.what();
		return error;
	}
}


void
SpellChecker::UnloadDictionary()
{
	if (fDict != NULL) {
		delete fDict; // enchant::Dict's destructor calls enchant_broker_free_dict
		fDict = NULL;
	}
	fCurrentTag = "";
}


bool
SpellChecker::Check(const BString& utf8Word) const
{
	if (fDict == NULL)
		return true;
	try {
		return fDict->check(std::string(utf8Word.String()));
	} catch (const enchant::Exception&) {
		return true;
	}
}


std::vector<BString>
SpellChecker::Suggestions(const BString& utf8Word) const
{
	std::vector<BString> result;
	if (fDict == NULL)
		return result;
	try {
		std::vector<std::string> suggestions = fDict->suggest(std::string(utf8Word.String()));
		result.reserve(suggestions.size());
		for (size_t i = 0; i < suggestions.size(); i++)
			result.push_back(BString(suggestions[i].c_str()));
	} catch (const enchant::Exception&) {
	}
	return result;
}


void
SpellChecker::AddToPersonalDictionary(const BString& utf8Word)
{
	if (fDict == NULL)
		return;
	try {
		fDict->add(std::string(utf8Word.String()));
	} catch (const enchant::Exception&) {
	}
}


std::vector<MisspelledRange>
SpellChecker::FindMisspelledWords(const BString& text) const
{
	std::vector<MisspelledRange> result;
	if (fDict == NULL)
		return result;

	std::vector<DecodedChar> chars = DecodeAll(text);
	size_t n = chars.size();
	size_t idx = 0;

	while (idx < n) {
		if (IsWordChar(chars[idx].codepoint, 0)) {
			size_t start = idx;
			size_t end = idx + 1;
			while (end < n) {
				int position = (end + 1 == n) ? 2 : 1;
				if (!IsWordChar(chars[end].codepoint, position))
					break;
				end++;
			}

			int32 byteStart = chars[start].byteOffset;
			int32 byteEnd = chars[end - 1].byteOffset + chars[end - 1].byteLength;
			BString word(text.String() + byteStart, byteEnd - byteStart);

			if (!Check(word)) {
				MisspelledRange range = { byteStart, byteEnd - byteStart };
				result.push_back(range);
			}

			idx = end;
		} else {
			idx++;
		}
	}

	return result;
}


bool
SpellChecker::WordAt(const BString& text, int32 byteOffset, int32& outStart,
	int32& outLength) const
{
	std::vector<DecodedChar> chars = DecodeAll(text);
	size_t n = chars.size();

	size_t at = n;
	for (size_t i = 0; i < n; i++) {
		if (byteOffset >= chars[i].byteOffset && byteOffset < chars[i].byteOffset + chars[i].byteLength) {
			at = i;
			break;
		}
	}
	if (at == n)
		return false;
	if (!IsWordChar(chars[at].codepoint, 1))
		return false;

	size_t start = at;
	while (start > 0 && IsWordChar(chars[start - 1].codepoint, 1))
		start--;
	size_t end = at + 1;
	while (end < n && IsWordChar(chars[end].codepoint, 1))
		end++;

	outStart = chars[start].byteOffset;
	outLength = chars[end - 1].byteOffset + chars[end - 1].byteLength - outStart;
	return true;
}


std::vector<BString>
SpellChecker::AvailableDictionaries()
{
	enchant::Broker broker;
	std::set<BString> tags;
	broker.list_dicts(ListDictsCallback, &tags);

	std::vector<BString> result(tags.begin(), tags.end());
	std::sort(result.begin(), result.end());
	return result;
}
