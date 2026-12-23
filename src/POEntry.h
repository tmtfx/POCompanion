#ifndef POCOMPANION_POENTRY_H
#define POCOMPANION_POENTRY_H

#include <String.h>
#include <vector>
#include <algorithm>

// Visible state of an entry in the entry list, mirrors HaiPO's
// MsgStrItem.state (0 untranslated / 1 translated / 2 fuzzy / 3 obsolete).
enum POEntryState {
	kStateUntranslated = 0,
	kStateTranslated = 1,
	kStateFuzzy = 2,
	kStateObsolete = 3
};

// A single PO entry (translation unit). msgstr holds one string for a
// singular entry, or nplurals strings (msgstr[0..n]) for a plural entry.
// Unlike polib's msgstr_plural (a sparse {int: str} dict - a polib quirk),
// this is always a densely indexed vector.
struct POEntry {
	BString msgctxt;
	BString msgid;
	BString msgidPlural;		// empty when the entry has no plural form
	std::vector<BString> msgstr;

	BString comment;			// extracted comments, "#." lines
	BString tcomment;			// translator comments, "#" lines
	std::vector<BString> references;	// occurrences, "#:" lines
	std::vector<BString> flags;		// "#," line, e.g. "fuzzy", "c-format"

	// The "#|" previous-original block, present on fuzzy entries that were
	// updated by msgmerge.
	BString previousMsgctxt;
	BString previousMsgid;
	BString previousMsgidPlural;

	bool obsolete = false;		// entry was commented out with "#~"
	int32 lineNumber = 0;		// 1-based line where the entry starts in the file

	bool HasPlural() const { return !msgidPlural.IsEmpty(); }

	bool IsFuzzy() const
	{
		return std::find(flags.begin(), flags.end(), "fuzzy") != flags.end();
	}

	void SetFuzzy(bool fuzzy)
	{
		bool has = IsFuzzy();
		if (fuzzy && !has)
			flags.push_back("fuzzy");
		else if (!fuzzy && has)
			flags.erase(std::remove(flags.begin(), flags.end(), "fuzzy"), flags.end());
	}

	bool HasFlag(const char* flag) const
	{
		return std::find(flags.begin(), flags.end(), flag) != flags.end();
	}

	// An entry is "translated" when every msgstr slot is non-empty.
	bool IsTranslated() const
	{
		if (msgstr.empty())
			return false;
		for (size_t i = 0; i < msgstr.size(); i++) {
			if (msgstr[i].IsEmpty())
				return false;
		}
		return true;
	}

	POEntryState State() const
	{
		if (obsolete)
			return kStateObsolete;
		if (IsFuzzy())
			return kStateFuzzy;
		if (IsTranslated())
			return kStateTranslated;
		return kStateUntranslated;
	}
};

#endif // POCOMPANION_POENTRY_H
