#ifndef POCOMPANION_POFILE_H
#define POCOMPANION_POFILE_H

#include <String.h>
#include <SupportDefs.h>
#include <vector>
#include <utility>

#include "POEntry.h"

// Parses and serializes GNU gettext .po/.pot files. Written from scratch
// (no polib/libgettextpo dependency) so comments, flags, previous-* blocks,
// obsolete entries and plural msgstr[n] round-trip losslessly through
// Load()/Serialize(). Assumes UTF-8 content, which covers the overwhelming
// majority of real-world PO files (unlike polib, this does not attempt
// charset auto-detection/transcoding).
class POFile {
public:
	POFile();

	status_t Load(const char* path, BString& errorMessage);
	status_t Save(const char* path, BString& errorMessage);

	BString Serialize() const;

	// Metadata (the PO header's "Key: Value" lines), order preserved.
	BString MetadataValue(const char* key, const char* defaultValue = "") const;
	void SetMetadataValue(const char* key, const char* value);
	const std::vector<std::pair<BString, BString> >& Metadata() const { return fMetadata; }

	BString HeaderComment() const { return fHeaderComment; }
	void SetHeaderComment(const BString& comment) { fHeaderComment = comment; }

	int32 NPlurals() const { return fNPlurals; }
	BString Charset() const;

	bool IsPot() const { return fIsPot; }

	std::vector<POEntry>& Entries() { return fEntries; }
	const std::vector<POEntry>& Entries() const { return fEntries; }

	int32 CountByState(POEntryState state) const;
	float PercentTranslated() const;

	// Turns a loaded .pot template into a fresh, empty .po for a given
	// language: resets msgstr slots (sized for nplurals on plural entries),
	// and sets Language/Plural-Forms/Content-Type/PO-Revision-Date metadata.
	void ResetTranslationsForLanguage(const BString& language, int32 nplurals,
		const BString& pluralFormsExpr, const BString& charset);

	static BString CurrentPoTimestamp();

	// Shells out to the system's msgfmt. report gets combined stdout+stderr.
	static bool ValidateFile(const char* path, BString& report);
	static bool CompileMo(const char* path, const char* moPath, BString& report);

private:
	void _ParseAllEntries(const std::vector<BString>& lines);
	void _ParseParagraph(const std::vector<BString>& lines, size_t start, size_t end,
		POEntry& entry);
	void _ExtractHeaderFromEntry(const POEntry& entry);
	void _ParseNPlurals();
	void _WriteEntry(BString& out, const POEntry& entry) const;

	std::vector<std::pair<BString, BString> > fMetadata;
	BString fHeaderComment;
	std::vector<POEntry> fEntries;
	int32 fNPlurals;
	bool fIsPot;
};

#endif // POCOMPANION_POFILE_H
