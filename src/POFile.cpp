#include "POFile.h"
#include "Constants.h"

#include <File.h>
#include <NodeInfo.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <ctime>

// ---------------------------------------------------------------------
// small string helpers (no dependency on BString::Trim() across versions)
// ---------------------------------------------------------------------

static BString
Trim(const BString& s)
{
	int32 start = 0;
	int32 end = s.Length();
	while (start < end && isspace((unsigned char)s[start]))
		start++;
	while (end > start && isspace((unsigned char)s[end - 1]))
		end--;
	return BString(s.String() + start, end - start);
}


static bool
IsBlankLine(const BString& line)
{
	return Trim(line).IsEmpty();
}


static bool
StartsWithWord(const BString& line, const char* word)
{
	size_t wlen = strlen(word);
	if ((size_t)line.Length() < wlen)
		return false;
	if (strncmp(line.String(), word, wlen) != 0)
		return false;
	char next = (line.Length() > (int32)wlen) ? line[(int32)wlen] : '\0';
	return next == '\0' || next == ' ' || next == '\t';
}


static std::vector<BString>
SplitLines(const BString& content)
{
	std::vector<BString> lines;
	int32 start = 0;
	int32 len = content.Length();
	while (start <= len) {
		int32 idx = content.FindFirst('\n', start);
		if (idx < 0) {
			if (start < len)
				lines.push_back(BString(content.String() + start, len - start));
			break;
		}
		int32 lineLen = idx - start;
		BString line(content.String() + start, lineLen);
		if (line.Length() > 0 && line[line.Length() - 1] == '\r')
			line.Truncate(line.Length() - 1);
		lines.push_back(line);
		start = idx + 1;
	}
	return lines;
}


// splits a plain (already-unescaped) string on real newline characters,
// without keeping the separator, dropping a trailing empty element (i.e.
// a final "\n" terminator doesn't produce a spurious empty last line) -
// used for metadata, where each "Key: Value\n" line is a terminator
static std::vector<BString>
SplitOnNewline(const BString& s)
{
	std::vector<BString> parts;
	int32 start = 0;
	int32 len = s.Length();
	for (int32 i = 0; i <= len; i++) {
		if (i == len || s[i] == '\n') {
			parts.push_back(BString(s.String() + start, i - start));
			start = i + 1;
		}
	}
	if (!parts.empty() && parts.back().IsEmpty())
		parts.pop_back();
	return parts;
}


// same as SplitOnNewline() but keeps a trailing empty element - used for
// comment blocks, where a blank trailing "#" line is meaningful content,
// not just a terminator
static std::vector<BString>
SplitOnNewlineKeepTrailing(const BString& s)
{
	std::vector<BString> parts;
	int32 start = 0;
	int32 len = s.Length();
	for (int32 i = 0; i <= len; i++) {
		if (i == len || s[i] == '\n') {
			parts.push_back(BString(s.String() + start, i - start));
			start = i + 1;
		}
	}
	return parts;
}


// splits a plain string on newlines, keeping the '\n' attached to every
// segment except (possibly) the last one - used by the writer so that
// "a\nb" round-trips as two quoted lines and "a\nb\n" as two as well.
static std::vector<BString>
SplitKeepNewline(const BString& value)
{
	std::vector<BString> segs;
	int32 start = 0;
	int32 len = value.Length();
	for (int32 i = 0; i < len; i++) {
		if (value[i] == '\n') {
			segs.push_back(BString(value.String() + start, i - start + 1));
			start = i + 1;
		}
	}
	if (start < len)
		segs.push_back(BString(value.String() + start, len - start));
	return segs;
}


static BString
UnescapeCString(const BString& raw)
{
	BString out;
	int32 len = raw.Length();
	for (int32 i = 0; i < len; i++) {
		char c = raw[i];
		if (c == '\\' && i + 1 < len) {
			char n = raw[i + 1];
			switch (n) {
				case 'n': out.Append('\n', 1); break;
				case 't': out.Append('\t', 1); break;
				case 'r': out.Append('\r', 1); break;
				case '\\': out.Append('\\', 1); break;
				case '"': out.Append('"', 1); break;
				case 'a': out.Append('\a', 1); break;
				default: out.Append(n, 1); break;
			}
			i++;
		} else {
			out.Append(c, 1);
		}
	}
	return out;
}


static BString
EscapeCString(const BString& s)
{
	BString out;
	int32 len = s.Length();
	for (int32 i = 0; i < len; i++) {
		char c = s[i];
		switch (c) {
			case '\\': out << "\\\\"; break;
			case '"': out << "\\\""; break;
			case '\n': out << "\\n"; break;
			case '\t': out << "\\t"; break;
			case '\r': out << "\\r"; break;
			default: out.Append(c, 1);
		}
	}
	return out;
}


// extracts the raw (still-escaped) content of the first "..." literal found
// at or after startSearch; returns the index just past the closing quote in
// outEndIndex (not currently needed by callers, kept for clarity/future use)
static BString
ExtractQuotedLiteral(const BString& line, int32 startSearch, int32& outEndIndex)
{
	const char* s = line.String();
	int32 len = line.Length();
	int32 i = startSearch;
	while (i < len && s[i] != '"')
		i++;
	if (i >= len) {
		outEndIndex = len;
		return BString();
	}
	i++; // skip opening quote
	BString raw;
	while (i < len) {
		char c = s[i];
		if (c == '\\' && i + 1 < len) {
			raw.Append(s + i, 2);
			i += 2;
			continue;
		}
		if (c == '"') {
			i++;
			break;
		}
		raw.Append(c, 1);
		i++;
	}
	outEndIndex = i;
	return raw;
}


static void
AppendCommentLine(BString& target, const BString& text)
{
	if (!target.IsEmpty())
		target << "\n";
	target << text;
}


static BString
ShellQuote(const char* path)
{
	BString quoted("'");
	BString p(path);
	p.ReplaceAll("'", "'\\''");
	quoted << p << "'";
	return quoted;
}


// ---------------------------------------------------------------------
// parsing
// ---------------------------------------------------------------------

// target selector shared by the main content parser and the "#|" previous-
// block parser: at most one of fSingle/fMsgstr is active at a time.
struct AppendTarget {
	BString* fSingle;
	std::vector<BString>* fMsgstr;
	int32 fMsgstrIndex;

	AppendTarget() : fSingle(NULL), fMsgstr(NULL), fMsgstrIndex(-1) {}

	void SetSingle(BString* s) { fSingle = s; fMsgstr = NULL; fMsgstrIndex = -1; }
	void SetMsgstr(std::vector<BString>* v, int32 idx) { fSingle = NULL; fMsgstr = v; fMsgstrIndex = idx; }
	void Clear() { fSingle = NULL; fMsgstr = NULL; fMsgstrIndex = -1; }

	void Append(const BString& text)
	{
		if (fSingle != NULL)
			*fSingle << text;
		else if (fMsgstr != NULL && fMsgstrIndex >= 0 && fMsgstrIndex < (int32)fMsgstr->size())
			(*fMsgstr)[fMsgstrIndex] << text;
	}
};


static void
DispatchContentLine(const BString& line, POEntry& entry, AppendTarget& target)
{
	int32 endIdx;

	if (StartsWithWord(line, "msgctxt")) {
		entry.msgctxt = UnescapeCString(ExtractQuotedLiteral(line, 7, endIdx));
		target.SetSingle(&entry.msgctxt);
	} else if (StartsWithWord(line, "msgid_plural")) {
		entry.msgidPlural = UnescapeCString(ExtractQuotedLiteral(line, 12, endIdx));
		target.SetSingle(&entry.msgidPlural);
	} else if (StartsWithWord(line, "msgid")) {
		entry.msgid = UnescapeCString(ExtractQuotedLiteral(line, 5, endIdx));
		target.SetSingle(&entry.msgid);
	} else if (line.StartsWith("msgstr[")) {
		int32 br = line.FindFirst('[');
		int32 idx = atoi(line.String() + br + 1);
		if ((int32)entry.msgstr.size() <= idx)
			entry.msgstr.resize(idx + 1);
		entry.msgstr[idx] = UnescapeCString(ExtractQuotedLiteral(line, br, endIdx));
		target.SetMsgstr(&entry.msgstr, idx);
	} else if (StartsWithWord(line, "msgstr")) {
		if (entry.msgstr.empty())
			entry.msgstr.resize(1);
		entry.msgstr[0] = UnescapeCString(ExtractQuotedLiteral(line, 6, endIdx));
		target.SetMsgstr(&entry.msgstr, 0);
	} else {
		BString trimmed = Trim(line);
		if (!trimmed.IsEmpty() && trimmed[0] == '"')
			target.Append(UnescapeCString(ExtractQuotedLiteral(trimmed, 0, endIdx)));
		// else: unrecognized line, ignore
	}
}


static void
DispatchPreviousLine(const BString& line, POEntry& entry, AppendTarget& target)
{
	int32 endIdx;

	if (StartsWithWord(line, "msgctxt")) {
		entry.previousMsgctxt = UnescapeCString(ExtractQuotedLiteral(line, 7, endIdx));
		target.SetSingle(&entry.previousMsgctxt);
	} else if (StartsWithWord(line, "msgid_plural")) {
		entry.previousMsgidPlural = UnescapeCString(ExtractQuotedLiteral(line, 12, endIdx));
		target.SetSingle(&entry.previousMsgidPlural);
	} else if (StartsWithWord(line, "msgid")) {
		entry.previousMsgid = UnescapeCString(ExtractQuotedLiteral(line, 5, endIdx));
		target.SetSingle(&entry.previousMsgid);
	} else {
		BString trimmed = Trim(line);
		if (!trimmed.IsEmpty() && trimmed[0] == '"')
			target.Append(UnescapeCString(ExtractQuotedLiteral(trimmed, 0, endIdx)));
	}
}


void
POFile::_ParseParagraph(const std::vector<BString>& lines, size_t start, size_t end,
	POEntry& entry)
{
	AppendTarget contentTarget;
	AppendTarget previousTarget;

	for (size_t i = start; i < end; i++) {
		const BString& raw = lines[i];
		BString line = Trim(raw);
		if (line.IsEmpty())
			continue;

		if (line.StartsWith("#~")) {
			entry.obsolete = true;
			BString stripped(line.String() + 2, line.Length() - 2);
			stripped = Trim(stripped);
			DispatchContentLine(stripped, entry, contentTarget);
		} else if (line.StartsWith("#|")) {
			BString stripped(line.String() + 2, line.Length() - 2);
			stripped = Trim(stripped);
			DispatchPreviousLine(stripped, entry, previousTarget);
		} else if (line.StartsWith("#.")) {
			AppendCommentLine(entry.comment, Trim(BString(line.String() + 2, line.Length() - 2)));
			contentTarget.Clear();
			previousTarget.Clear();
		} else if (line.StartsWith("#:")) {
			entry.references.push_back(Trim(BString(line.String() + 2, line.Length() - 2)));
			contentTarget.Clear();
			previousTarget.Clear();
		} else if (line.StartsWith("#,")) {
			BString flagsStr = Trim(BString(line.String() + 2, line.Length() - 2));
			int32 pos = 0;
			while (pos < flagsStr.Length()) {
				int32 comma = flagsStr.FindFirst(',', pos);
				BString flag = (comma < 0)
					? BString(flagsStr.String() + pos, flagsStr.Length() - pos)
					: BString(flagsStr.String() + pos, comma - pos);
				flag = Trim(flag);
				if (!flag.IsEmpty())
					entry.flags.push_back(flag);
				if (comma < 0)
					break;
				pos = comma + 1;
			}
			contentTarget.Clear();
			previousTarget.Clear();
		} else if (line.StartsWith("#")) {
			BString text(line.String() + 1, line.Length() - 1);
			text = Trim(text);
			AppendCommentLine(entry.tcomment, text);
			contentTarget.Clear();
			previousTarget.Clear();
		} else {
			DispatchContentLine(line, entry, contentTarget);
		}
	}

	if (entry.msgstr.empty())
		entry.msgstr.resize(1);
}


void
POFile::_ParseAllEntries(const std::vector<BString>& lines)
{
	size_t i = 0;
	size_t n = lines.size();
	bool firstParagraph = true;

	while (i < n) {
		while (i < n && IsBlankLine(lines[i]))
			i++;
		if (i >= n)
			break;

		size_t start = i;
		while (i < n && !IsBlankLine(lines[i]))
			i++;

		POEntry entry;
		entry.lineNumber = (int32)start + 1;
		_ParseParagraph(lines, start, i, entry);

		if (firstParagraph && entry.msgid.IsEmpty() && entry.msgctxt.IsEmpty()
				&& !entry.obsolete) {
			_ExtractHeaderFromEntry(entry);
			firstParagraph = false;
			continue;
		}
		firstParagraph = false;
		fEntries.push_back(entry);
	}
}


void
POFile::_ExtractHeaderFromEntry(const POEntry& entry)
{
	fHeaderComment = !entry.tcomment.IsEmpty() ? entry.tcomment : entry.comment;

	BString text = entry.msgstr.empty() ? BString() : entry.msgstr[0];
	std::vector<BString> metaLines = SplitOnNewline(text);
	for (size_t i = 0; i < metaLines.size(); i++) {
		BString line = metaLines[i];
		if (line.IsEmpty())
			continue;
		int32 colon = line.FindFirst(':');
		if (colon < 0)
			continue;
		BString key(line.String(), colon);
		BString value(line.String() + colon + 1, line.Length() - colon - 1);
		fMetadata.push_back(std::make_pair(Trim(key), Trim(value)));
	}
}


void
POFile::_ParseNPlurals()
{
	fNPlurals = 2;
	BString pf = MetadataValue("Plural-Forms");
	int32 idx = pf.FindFirst("nplurals");
	if (idx < 0)
		return;
	int32 eq = pf.FindFirst('=', idx);
	if (eq < 0)
		return;
	int32 j = eq + 1;
	BString digits;
	while (j < pf.Length() && isdigit((unsigned char)pf[j])) {
		digits.Append(pf[j], 1);
		j++;
	}
	if (!digits.IsEmpty())
		fNPlurals = atoi(digits.String());
}


// ---------------------------------------------------------------------
// writing
// ---------------------------------------------------------------------

static void
WriteCommentBlock(BString& out, const char* marker, const BString& text)
{
	if (text.IsEmpty())
		return;
	std::vector<BString> lines = SplitOnNewlineKeepTrailing(text);
	for (size_t i = 0; i < lines.size(); i++) {
		out << marker;
		if (!lines[i].IsEmpty())
			out << " " << lines[i];
		out << "\n";
	}
}


static void
WriteQuoted(BString& out, const char* prefix, const char* keyword, const BString& value)
{
	std::vector<BString> segs = SplitKeepNewline(value);
	if (segs.size() <= 1) {
		out << prefix << keyword << " \"" << EscapeCString(value) << "\"\n";
	} else {
		out << prefix << keyword << " \"\"\n";
		for (size_t i = 0; i < segs.size(); i++)
			out << prefix << "\"" << EscapeCString(segs[i]) << "\"\n";
	}
}


void
POFile::_WriteEntry(BString& out, const POEntry& entry) const
{
	WriteCommentBlock(out, "#", entry.tcomment);
	WriteCommentBlock(out, "#.", entry.comment);
	for (size_t i = 0; i < entry.references.size(); i++)
		out << "#: " << entry.references[i] << "\n";
	if (!entry.flags.empty()) {
		out << "#,";
		for (size_t i = 0; i < entry.flags.size(); i++) {
			out << " " << entry.flags[i];
			if (i + 1 < entry.flags.size())
				out << ",";
		}
		out << "\n";
	}
	if (!entry.previousMsgctxt.IsEmpty())
		WriteQuoted(out, "#| ", "msgctxt", entry.previousMsgctxt);
	if (!entry.previousMsgid.IsEmpty())
		WriteQuoted(out, "#| ", "msgid", entry.previousMsgid);
	if (!entry.previousMsgidPlural.IsEmpty())
		WriteQuoted(out, "#| ", "msgid_plural", entry.previousMsgidPlural);

	const char* prefix = entry.obsolete ? "#~ " : "";

	if (!entry.msgctxt.IsEmpty())
		WriteQuoted(out, prefix, "msgctxt", entry.msgctxt);
	WriteQuoted(out, prefix, "msgid", entry.msgid);
	if (entry.HasPlural()) {
		WriteQuoted(out, prefix, "msgid_plural", entry.msgidPlural);
		for (size_t i = 0; i < entry.msgstr.size(); i++) {
			BString kw("msgstr[");
			kw << (int32)i << "]";
			WriteQuoted(out, prefix, kw.String(), entry.msgstr[i]);
		}
	} else {
		WriteQuoted(out, prefix, "msgstr", entry.msgstr.empty() ? BString() : entry.msgstr[0]);
	}
}


BString
POFile::Serialize() const
{
	BString out;

	WriteCommentBlock(out, "#", fHeaderComment);
	out << "msgid \"\"\n";
	out << "msgstr \"\"\n";
	for (size_t i = 0; i < fMetadata.size(); i++) {
		BString line(fMetadata[i].first);
		line << ": " << fMetadata[i].second << "\n";
		out << "\"" << EscapeCString(line) << "\"\n";
	}

	for (size_t i = 0; i < fEntries.size(); i++) {
		out << "\n";
		_WriteEntry(out, fEntries[i]);
	}

	return out;
}


// ---------------------------------------------------------------------
// POFile
// ---------------------------------------------------------------------

POFile::POFile()
	:
	fNPlurals(2),
	fIsPot(false)
{
}


status_t
POFile::Load(const char* path, BString& errorMessage)
{
	fEntries.clear();
	fMetadata.clear();
	fHeaderComment = "";

	BString pathStr(path);
	pathStr.ToLower();
	fIsPot = pathStr.EndsWith(".pot");

	BFile file(path, B_READ_ONLY);
	status_t err = file.InitCheck();
	if (err != B_OK) {
		errorMessage = strerror(err);
		return err;
	}

	off_t size = 0;
	file.GetSize(&size);

	BString content;
	char* buf = content.LockBuffer((int32)size + 1);
	ssize_t bytesRead = file.Read(buf, (size_t)size);
	if (bytesRead < 0)
		bytesRead = 0;
	buf[bytesRead] = '\0';
	content.UnlockBuffer(bytesRead);

	std::vector<BString> lines = SplitLines(content);
	_ParseAllEntries(lines);
	_ParseNPlurals();

	return B_OK;
}


status_t
POFile::Save(const char* path, BString& errorMessage)
{
	BString data = Serialize();

	BFile file(path, B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t err = file.InitCheck();
	if (err != B_OK) {
		errorMessage = strerror(err);
		return err;
	}

	ssize_t written = file.Write(data.String(), data.Length());
	if (written < 0) {
		errorMessage = strerror((status_t)written);
		return (status_t)written;
	}

	BNodeInfo info(&file);
	if (info.InitCheck() == B_OK)
		info.SetType(fIsPot ? kPotMimeType : kPoMimeType);

	return B_OK;
}


BString
POFile::MetadataValue(const char* key, const char* defaultValue) const
{
	for (size_t i = 0; i < fMetadata.size(); i++) {
		if (fMetadata[i].first == key)
			return fMetadata[i].second;
	}
	return BString(defaultValue);
}


void
POFile::SetMetadataValue(const char* key, const char* value)
{
	for (size_t i = 0; i < fMetadata.size(); i++) {
		if (fMetadata[i].first == key) {
			fMetadata[i].second = value;
			return;
		}
	}
	fMetadata.push_back(std::make_pair(BString(key), BString(value)));
}


BString
POFile::Charset() const
{
	BString contentType = MetadataValue("Content-Type");
	int32 idx = contentType.FindFirst("charset=");
	if (idx < 0)
		return "UTF-8";
	BString charset(contentType.String() + idx + 8, contentType.Length() - idx - 8);
	return Trim(charset);
}


int32
POFile::CountByState(POEntryState state) const
{
	int32 count = 0;
	for (size_t i = 0; i < fEntries.size(); i++) {
		if (fEntries[i].State() == state)
			count++;
	}
	return count;
}


float
POFile::PercentTranslated() const
{
	int32 total = 0;
	int32 translated = 0;
	for (size_t i = 0; i < fEntries.size(); i++) {
		if (fEntries[i].obsolete)
			continue;
		total++;
		if (fEntries[i].State() == kStateTranslated)
			translated++;
	}
	if (total == 0)
		return 0.0f;
	return 100.0f * translated / total;
}


void
POFile::ResetTranslationsForLanguage(const BString& language, int32 nplurals,
	const BString& pluralFormsExpr, const BString& charset)
{
	fIsPot = false;
	fNPlurals = nplurals;

	SetMetadataValue("Language", language.String());
	SetMetadataValue("Plural-Forms", pluralFormsExpr.String());
	BString contentType("text/plain; charset=");
	contentType << charset;
	SetMetadataValue("Content-Type", contentType.String());
	SetMetadataValue("PO-Revision-Date", CurrentPoTimestamp().String());

	BString generator(kAppName);
	generator << " " << kAppVersion;
	SetMetadataValue("X-Generator", generator.String());

	for (size_t i = 0; i < fEntries.size(); i++) {
		POEntry& entry = fEntries[i];
		int32 count = entry.HasPlural() ? nplurals : 1;
		entry.msgstr.assign(count, BString());
	}
}


BString
POFile::CurrentPoTimestamp()
{
	time_t now = time(NULL);
	struct tm localTmBuf;
	struct tm gmTmBuf;
	localtime_r(&now, &localTmBuf);
	gmtime_r(&now, &gmTmBuf);

	char buf[32];
	strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &localTmBuf);

	time_t localSecs = mktime(&localTmBuf);
	time_t utcSecs = mktime(&gmTmBuf);
	long offsetMinutes = (long)((localSecs - utcSecs) / 60);
	char sign = offsetMinutes >= 0 ? '+' : '-';
	if (offsetMinutes < 0)
		offsetMinutes = -offsetMinutes;

	char offBuf[16];
	int hours = (int)((offsetMinutes / 60) % 100);
	int mins = (int)(offsetMinutes % 60);
	snprintf(offBuf, sizeof(offBuf), "%c%02d%02d", sign, hours, mins);

	BString result(buf);
	result << offBuf;
	return result;
}


bool
POFile::ValidateFile(const char* path, BString& report)
{
	BString cmd("msgfmt -c -o /dev/null ");
	cmd << ShellQuote(path) << " 2>&1";

	report = "";
	FILE* p = popen(cmd.String(), "r");
	if (p == NULL) {
		report = "impossibile eseguire msgfmt";
		return false;
	}
	char buf[512];
	size_t r;
	while ((r = fread(buf, 1, sizeof(buf), p)) > 0)
		report.Append(buf, r);
	int rc = pclose(p);
	return rc == 0;
}


bool
POFile::CompileMo(const char* path, const char* moPath, BString& report)
{
	BString cmd("msgfmt -o ");
	cmd << ShellQuote(moPath) << " " << ShellQuote(path) << " 2>&1";

	report = "";
	FILE* p = popen(cmd.String(), "r");
	if (p == NULL) {
		report = "impossibile eseguire msgfmt";
		return false;
	}
	char buf[512];
	size_t r;
	while ((r = fread(buf, 1, sizeof(buf), p)) > 0)
		report.Append(buf, r);
	int rc = pclose(p);
	return rc == 0;
}
