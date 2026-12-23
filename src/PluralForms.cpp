#include "PluralForms.h"

#include <File.h>

#include <cstdlib>
#include <cctype>


static BString
TrimStr(const BString& s)
{
	int32 start = 0;
	int32 end = s.Length();
	while (start < end && isspace((unsigned char)s[start]))
		start++;
	while (end > start && isspace((unsigned char)s[end - 1]))
		end--;
	return BString(s.String() + start, end - start);
}


status_t
PluralForms::LoadFromFile(const char* path)
{
	fRules.clear();

	BFile file(path, B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return file.InitCheck();

	off_t size = 0;
	file.GetSize(&size);
	BString content;
	char* buf = content.LockBuffer((int32)size + 1);
	ssize_t bytesRead = file.Read(buf, (size_t)size);
	if (bytesRead < 0)
		bytesRead = 0;
	buf[bytesRead] = '\0';
	content.UnlockBuffer(bytesRead);

	int32 start = 0;
	int32 len = content.Length();
	while (start <= len) {
		int32 idx = content.FindFirst('\n', start);
		BString line;
		if (idx < 0) {
			if (start < len)
				line.SetTo(content.String() + start, len - start);
			start = len + 1;
		} else {
			line.SetTo(content.String() + start, idx - start);
			start = idx + 1;
		}
		line = TrimStr(line);
		if (line.IsEmpty())
			continue;

		int32 hash = line.FindFirst('#');
		if (hash < 0)
			continue;
		BString ruleText(line.String(), hash);
		BString langsText(line.String() + hash + 1, line.Length() - hash - 1);

		PluralRule rule;
		rule.nplurals = 2;

		int32 npIdx = ruleText.FindFirst("nplurals");
		if (npIdx >= 0) {
			int32 eq = ruleText.FindFirst('=', npIdx);
			if (eq >= 0) {
				int32 j = eq + 1;
				BString digits;
				while (j < ruleText.Length() && isdigit((unsigned char)ruleText[j])) {
					digits.Append(ruleText[j], 1);
					j++;
				}
				if (!digits.IsEmpty())
					rule.nplurals = atoi(digits.String());
			}
		}

		int32 plIdx = ruleText.FindFirst("plural=");
		if (plIdx >= 0) {
			BString expr(ruleText.String() + plIdx + 7, ruleText.Length() - plIdx - 7);
			expr = TrimStr(expr);
			if (!expr.IsEmpty() && expr[expr.Length() - 1] == ';')
				expr.Truncate(expr.Length() - 1);
			rule.expression = expr;
		}

		int32 langStart = 0;
		int32 langLen = langsText.Length();
		for (int32 i = 0; i <= langLen; i++) {
			if (i == langLen || langsText[i] == '/') {
				BString lang(langsText.String() + langStart, i - langStart);
				lang = TrimStr(lang);
				if (!lang.IsEmpty())
					rule.languages.push_back(lang);
				langStart = i + 1;
			}
		}

		fRules.push_back(rule);
	}

	return B_OK;
}


const PluralRule*
PluralForms::FindForLanguage(const BString& languageCode) const
{
	for (size_t i = 0; i < fRules.size(); i++) {
		const std::vector<BString>& langs = fRules[i].languages;
		for (size_t j = 0; j < langs.size(); j++) {
			if (langs[j] == languageCode)
				return &fRules[i];
		}
	}
	return NULL;
}


PluralRule
PluralForms::DefaultRule()
{
	PluralRule rule;
	rule.nplurals = 2;
	rule.expression = "(n != 1)";
	return rule;
}
