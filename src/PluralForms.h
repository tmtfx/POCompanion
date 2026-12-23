#ifndef POCOMPANION_PLURALFORMS_H
#define POCOMPANION_PLURALFORMS_H

#include <String.h>
#include <SupportDefs.h>
#include <vector>

// One row of data/plural_forms.txt: a Plural-Forms rule shared by a set of
// languages, e.g. "nplurals=2; plural=(n != 1);" for en/de/it/...
struct PluralRule {
	int32 nplurals;
	BString expression;
	std::vector<BString> languages;

	BString Header() const
	{
		BString header;
		header << "nplurals=" << nplurals << "; plural=" << expression << ";";
		return header;
	}
};

class PluralForms {
public:
	status_t LoadFromFile(const char* path);

	const PluralRule* FindForLanguage(const BString& languageCode) const;
	const std::vector<PluralRule>& Rules() const { return fRules; }

	static PluralRule DefaultRule();

private:
	std::vector<PluralRule> fRules;
};

#endif // POCOMPANION_PLURALFORMS_H
