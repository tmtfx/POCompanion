#include "SqliteTranslationMemory.h"
#include "Constants.h"

#include <FindDirectory.h>
#include <Path.h>
#include <Directory.h>
#include <File.h>

#include <sqlite3.h>

#include <algorithm>
#include <vector>
#include <cctype>


BString
SqliteTranslationMemory::DatabasePath(const BString& sourceLang, const BString& targetLang)
{
	BPath path;
	find_directory(B_USER_NONPACKAGED_DATA_DIRECTORY, &path);
	path.Append(kSettingsDirName);
	create_directory(path.Path(), 0755);

	BString fileName("tm_");
	fileName << sourceLang << "_" << targetLang << ".sqlite";
	path.Append(fileName.String());
	return BString(path.Path());
}


SqliteTranslationMemory::SqliteTranslationMemory(int32 matchThreshold)
	:
	fMatchThreshold(matchThreshold)
{
}


SqliteTranslationMemory::~SqliteTranslationMemory()
{
	for (std::map<BString, sqlite3*>::iterator it = fHandles.begin(); it != fHandles.end(); ++it)
		sqlite3_close(it->second);
}


sqlite3*
SqliteTranslationMemory::_OpenFor(const BString& sourceLang, const BString& targetLang,
	BString& outError)
{
	BString key(sourceLang);
	key << "|" << targetLang;

	std::map<BString, sqlite3*>::iterator it = fHandles.find(key);
	if (it != fHandles.end())
		return it->second;

	BString path = DatabasePath(sourceLang, targetLang);
	sqlite3* db = NULL;
	if (sqlite3_open(path.String(), &db) != SQLITE_OK) {
		outError = "Could not open translation memory database: ";
		outError << (db != NULL ? sqlite3_errmsg(db) : "unknown error");
		if (db != NULL)
			sqlite3_close(db);
		return NULL;
	}

	const char* schema =
		"CREATE TABLE IF NOT EXISTS translation_units ("
		"	id INTEGER PRIMARY KEY AUTOINCREMENT,"
		"	source TEXT NOT NULL,"
		"	target TEXT NOT NULL,"
		"	source_lang TEXT NOT NULL,"
		"	target_lang TEXT NOT NULL,"
		"	context TEXT NOT NULL DEFAULT '',"
		"	updated_at INTEGER NOT NULL,"
		"	UNIQUE(source, source_lang, target_lang, context)"
		");"
		"CREATE INDEX IF NOT EXISTS idx_tu_lang ON translation_units(source_lang, target_lang);";

	char* errMsg = NULL;
	if (sqlite3_exec(db, schema, NULL, NULL, &errMsg) != SQLITE_OK) {
		outError = "Could not initialize translation memory schema: ";
		outError << (errMsg != NULL ? errMsg : "unknown error");
		sqlite3_free(errMsg);
		sqlite3_close(db);
		return NULL;
	}

	fHandles[key] = db;
	return db;
}


// ---------------------------------------------------------------------
// Fuzzy matching: a fast exact-match lookup, then a coarse word-overlap
// SQL prefilter (bound parameters, not string concatenation - sourceText
// is arbitrary user-typed text) to shrink the candidate set, then real
// Levenshtein distance scoring on just those candidates.
// ---------------------------------------------------------------------

static int32
LevenshteinDistance(const BString& a, const BString& b)
{
	int32 la = a.Length();
	int32 lb = b.Length();
	std::vector<int32> prev(lb + 1), cur(lb + 1);
	for (int32 j = 0; j <= lb; j++)
		prev[j] = j;

	for (int32 i = 1; i <= la; i++) {
		cur[0] = i;
		for (int32 j = 1; j <= lb; j++) {
			int32 cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
			int32 deletion = prev[j] + 1;
			int32 insertion = cur[j - 1] + 1;
			int32 substitution = prev[j - 1] + cost;
			cur[j] = std::min(std::min(deletion, insertion), substitution);
		}
		std::swap(prev, cur);
	}
	return prev[lb];
}


static float
SimilarityScore(const BString& a, const BString& b)
{
	int32 maxLen = std::max(a.Length(), b.Length());
	if (maxLen == 0)
		return 100.0f;
	int32 distance = LevenshteinDistance(a, b);
	float score = 100.0f * (1.0f - (float)distance / (float)maxLen);
	return score < 0.0f ? 0.0f : score;
}


// Splits text into lowercase "significant" words (length >= 3) for the
// coarse SQL prefilter. Capped so a very long string doesn't build an
// unreasonably large OR clause.
static std::vector<BString>
SignificantWords(const BString& text)
{
	std::vector<BString> words;
	BString lower(text);
	lower.ToLower();

	BString current;
	for (int32 i = 0; i < lower.Length(); i++) {
		char c = lower[i];
		if (isalnum((unsigned char)c)) {
			current << c;
		} else if (!current.IsEmpty()) {
			if (current.Length() >= 3)
				words.push_back(current);
			current = "";
		}
	}
	if (!current.IsEmpty() && current.Length() >= 3)
		words.push_back(current);

	if (words.size() > 8)
		words.resize(8);
	return words;
}


bool
SqliteTranslationMemory::Search(const BString& sourceText, const BString& sourceLang,
	const BString& targetLang, int32 maxResults, std::vector<TMMatch>& outMatches,
	BString& outError)
{
	outMatches.clear();

	if (sourceText.IsEmpty())
		return true;

	sqlite3* db = _OpenFor(sourceLang, targetLang, outError);
	if (db == NULL)
		return false;

	std::vector<BString> words = SignificantWords(sourceText);

	BString sql =
		"SELECT source, target FROM translation_units "
		"WHERE source_lang = ?1 AND target_lang = ?2";
	if (!words.empty()) {
		sql << " AND (";
		for (size_t i = 0; i < words.size(); i++) {
			if (i > 0)
				sql << " OR ";
			sql << "source LIKE ?" << (int32)(i + 3);
		}
		sql << ")";
	}
	sql << " LIMIT 400;";

	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db, sql.String(), -1, &stmt, NULL) != SQLITE_OK) {
		outError = "Translation memory query failed: ";
		outError << sqlite3_errmsg(db);
		return false;
	}

	sqlite3_bind_text(stmt, 1, sourceLang.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(stmt, 2, targetLang.String(), -1, SQLITE_TRANSIENT);
	for (size_t i = 0; i < words.size(); i++) {
		BString pattern("%");
		pattern << words[i] << "%";
		sqlite3_bind_text(stmt, (int32)(i + 3), pattern.String(), -1, SQLITE_TRANSIENT);
	}

	std::vector<TMMatch> candidates;
	while (sqlite3_step(stmt) == SQLITE_ROW) {
		TMMatch match;
		match.source = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
		match.target = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
		match.score = SimilarityScore(sourceText, match.source);
		if (match.score >= (float)fMatchThreshold)
			candidates.push_back(match);
	}
	sqlite3_finalize(stmt);

	std::sort(candidates.begin(), candidates.end(),
		[](const TMMatch& a, const TMMatch& b) { return a.score > b.score; });

	if ((int32)candidates.size() > maxResults)
		candidates.resize(maxResults);
	outMatches = candidates;
	return true;
}


bool
SqliteTranslationMemory::Store(const BString& sourceText, const BString& targetText,
	const BString& sourceLang, const BString& targetLang, BString& outError)
{
	if (sourceText.IsEmpty() || targetText.IsEmpty())
		return true;

	sqlite3* db = _OpenFor(sourceLang, targetLang, outError);
	if (db == NULL)
		return false;

	const char* sql =
		"INSERT INTO translation_units(source, target, source_lang, target_lang, context, updated_at) "
		"VALUES(?1, ?2, ?3, ?4, '', ?5) "
		"ON CONFLICT(source, source_lang, target_lang, context) "
		"DO UPDATE SET target = excluded.target, updated_at = excluded.updated_at;";

	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
		outError = "Translation memory insert failed: ";
		outError << sqlite3_errmsg(db);
		return false;
	}

	sqlite3_bind_text(stmt, 1, sourceText.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(stmt, 2, targetText.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(stmt, 3, sourceLang.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(stmt, 4, targetLang.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_int64(stmt, 5, (int64)time(NULL));

	bool ok = sqlite3_step(stmt) == SQLITE_DONE;
	if (!ok) {
		outError = "Translation memory insert failed: ";
		outError << sqlite3_errmsg(db);
	}
	sqlite3_finalize(stmt);
	return ok;
}


bool
SqliteTranslationMemory::Delete(const BString& sourceText, const BString& sourceLang,
	const BString& targetLang, BString& outError)
{
	sqlite3* db = _OpenFor(sourceLang, targetLang, outError);
	if (db == NULL)
		return false;

	const char* sql =
		"DELETE FROM translation_units WHERE source = ?1 AND source_lang = ?2 "
		"AND target_lang = ?3;";

	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
		outError = "Translation memory delete failed: ";
		outError << sqlite3_errmsg(db);
		return false;
	}

	sqlite3_bind_text(stmt, 1, sourceText.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(stmt, 2, sourceLang.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(stmt, 3, targetLang.String(), -1, SQLITE_TRANSIENT);

	bool ok = sqlite3_step(stmt) == SQLITE_DONE;
	if (!ok) {
		outError = "Translation memory delete failed: ";
		outError << sqlite3_errmsg(db);
	}
	sqlite3_finalize(stmt);
	return ok;
}


// ---------------------------------------------------------------------
// TMX 1.4 import/export. Export only ever writes the small, well-formed
// subset we produce ourselves, so it needs no real XML writer. Import
// uses a small tolerant tag scanner (not a full XML parser) that
// understands nested elements, quoted attributes and entity decoding,
// and simply flattens unknown inline tags (<bpt>/<ept>/<ph>/<hi>/<it>,
// which TMX uses for inline formatting codes) to their text content -
// adequate for carrying translation text in and out, not for preserving
// rich inline markup.
// ---------------------------------------------------------------------

static void
XmlEscapeInto(BString& out, const BString& text)
{
	for (int32 i = 0; i < text.Length(); i++) {
		char c = text[i];
		switch (c) {
			case '&': out << "&amp;"; break;
			case '<': out << "&lt;"; break;
			case '>': out << "&gt;"; break;
			case '"': out << "&quot;"; break;
			default: out << c; break;
		}
	}
}


static BString
XmlUnescape(const BString& text)
{
	BString out;
	for (int32 i = 0; i < text.Length(); i++) {
		if (text[i] == '&') {
			int32 semi = text.FindFirst(';', i);
			if (semi > i && semi - i <= 10) {
				BString entity(text.String() + i + 1, semi - i - 1);
				if (entity == "amp") { out << '&'; i = semi; continue; }
				if (entity == "lt") { out << '<'; i = semi; continue; }
				if (entity == "gt") { out << '>'; i = semi; continue; }
				if (entity == "quot") { out << '"'; i = semi; continue; }
				if (entity == "apos") { out << '\''; i = semi; continue; }
				if (entity.Length() > 1 && entity[0] == '#') {
					int32 code = (entity.Length() > 2 && (entity[1] == 'x' || entity[1] == 'X'))
						? strtol(entity.String() + 2, NULL, 16)
						: atoi(entity.String() + 1);
					BString utf8;
					char buf[5] = { 0, 0, 0, 0, 0 };
					if (code < 0x80) {
						buf[0] = (char)code;
					} else if (code < 0x800) {
						buf[0] = (char)(0xC0 | (code >> 6));
						buf[1] = (char)(0x80 | (code & 0x3F));
					} else if (code < 0x10000) {
						buf[0] = (char)(0xE0 | (code >> 12));
						buf[1] = (char)(0x80 | ((code >> 6) & 0x3F));
						buf[2] = (char)(0x80 | (code & 0x3F));
					} else {
						buf[0] = (char)(0xF0 | (code >> 18));
						buf[1] = (char)(0x80 | ((code >> 12) & 0x3F));
						buf[2] = (char)(0x80 | ((code >> 6) & 0x3F));
						buf[3] = (char)(0x80 | (code & 0x3F));
					}
					out << buf;
					i = semi;
					continue;
				}
			}
		}
		out << text[i];
	}
	return out;
}


bool
SqliteTranslationMemory::ExportTmx(const char* path, const BString& sourceLang,
	const BString& targetLang, BString& outError)
{
	sqlite3* db = _OpenFor(sourceLang, targetLang, outError);
	if (db == NULL)
		return false;

	const char* sql = "SELECT source, target FROM translation_units "
		"WHERE source_lang = ?1 AND target_lang = ?2;";
	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
		outError = "TMX export query failed: ";
		outError << sqlite3_errmsg(db);
		return false;
	}
	sqlite3_bind_text(stmt, 1, sourceLang.String(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(stmt, 2, targetLang.String(), -1, SQLITE_TRANSIENT);

	BString out;
	out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	out << "<tmx version=\"1.4\">\n";
	out << "<header creationtool=\"POCompanion\" creationtoolversion=\"1.0\" "
		"segtype=\"sentence\" o-tmf=\"POCompanion\" adminlang=\"en\" srclang=\""
		<< sourceLang << "\" datatype=\"plaintext\"/>\n";
	out << "<body>\n";

	while (sqlite3_step(stmt) == SQLITE_ROW) {
		BString source(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));
		BString target(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1)));
		out << "<tu>\n";
		out << "<tuv xml:lang=\"" << sourceLang << "\"><seg>";
		XmlEscapeInto(out, source);
		out << "</seg></tuv>\n";
		out << "<tuv xml:lang=\"" << targetLang << "\"><seg>";
		XmlEscapeInto(out, target);
		out << "</seg></tuv>\n";
		out << "</tu>\n";
	}
	sqlite3_finalize(stmt);

	out << "</body>\n</tmx>\n";

	BFile file(path, B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK) {
		outError = "Could not write TMX file.";
		return false;
	}
	file.Write(out.String(), out.Length());
	return true;
}


// Minimal tolerant tag scanner used only by ImportTmx(). Understands
// "<tag attr=\"v\">", "</tag>", "<tag/>" and text content; strips any
// other XML construct found between tags.
namespace {

struct XmlToken {
	bool isOpenTag;
	bool isCloseTag;
	bool selfClosing;
	BString name;
	BString attrLang;	// xml:lang value if present, else empty
	BString text;		// only set for text tokens
};

class SimpleTmxScanner {
public:
	SimpleTmxScanner(const BString& xml) : fXml(xml), fPos(0) {}

	bool Next(XmlToken& token)
	{
		if (fPos >= fXml.Length())
			return false;

		if (fXml[fPos] == '<') {
			int32 end = fXml.FindFirst('>', fPos);
			if (end < 0) {
				fPos = fXml.Length();
				return false;
			}
			BString tag(fXml.String() + fPos + 1, end - fPos - 1);
			fPos = end + 1;

			token = XmlToken();
			if (tag.StartsWith("?") || tag.StartsWith("!")) {
				// processing instruction / comment / doctype - skip and
				// recurse for the next real token
				return Next(token);
			}
			if (tag.StartsWith("/")) {
				token.isCloseTag = true;
				token.name = _FirstWord(BString(tag.String() + 1, tag.Length() - 1));
				return true;
			}
			if (tag.EndsWith("/"))
				token.selfClosing = true;
			token.isOpenTag = true;
			token.name = _FirstWord(tag);
			token.attrLang = _ExtractAttr(tag, "xml:lang");
			return true;
		}

		int32 next = fXml.FindFirst('<', fPos);
		if (next < 0)
			next = fXml.Length();
		BString raw(fXml.String() + fPos, next - fPos);
		fPos = next;
		token = XmlToken();
		token.text = XmlUnescape(raw);
		return true;
	}

private:
	static BString _FirstWord(const BString& s)
	{
		int32 i = 0;
		while (i < s.Length() && !isspace((unsigned char)s[i]) && s[i] != '/')
			i++;
		return BString(s.String(), i);
	}

	static BString _ExtractAttr(const BString& tag, const char* attr)
	{
		BString needle(attr);
		needle << "=";
		int32 pos = tag.FindFirst(needle.String());
		if (pos < 0)
			return BString();
		int32 i = pos + needle.Length();
		if (i >= tag.Length() || (tag[i] != '"' && tag[i] != '\''))
			return BString();
		char quote = tag[i];
		i++;
		int32 end = tag.FindFirst(quote, i);
		if (end < 0)
			return BString();
		return BString(tag.String() + i, end - i);
	}

	BString fXml;
	int32 fPos;
};

}	// namespace


bool
SqliteTranslationMemory::ImportTmx(const char* path, const BString& sourceLang,
	const BString& targetLang, int32& outImported, BString& outError)
{
	outImported = 0;

	BFile file(path, B_READ_ONLY);
	if (file.InitCheck() != B_OK) {
		outError = "Could not open TMX file.";
		return false;
	}
	off_t size = 0;
	file.GetSize(&size);
	BString xml;
	char* buf = xml.LockBuffer((int32)size + 1);
	ssize_t bytesRead = file.Read(buf, (size_t)size);
	if (bytesRead < 0)
		bytesRead = 0;
	buf[bytesRead] = '\0';
	xml.UnlockBuffer(bytesRead);

	sqlite3* db = _OpenFor(sourceLang, targetLang, outError);
	if (db == NULL)
		return false;

	SimpleTmxScanner scanner(xml);
	XmlToken token;

	std::vector<BString> tagStack;
	BString currentTuvLang;
	BString currentSegText;
	bool inSeg = false;
	BString pendingSourceText, pendingTargetText;
	bool havePendingSource = false, havePendingTarget = false;

	while (scanner.Next(token)) {
		if (!token.text.IsEmpty() || (token.text.IsEmpty() && !token.isOpenTag && !token.isCloseTag)) {
			if (inSeg)
				currentSegText << token.text;
			continue;
		}
		if (token.isOpenTag) {
			tagStack.push_back(token.name);
			if (token.name == "tu") {
				havePendingSource = havePendingTarget = false;
				pendingSourceText = pendingTargetText = "";
			} else if (token.name == "tuv") {
				currentTuvLang = token.attrLang;
			} else if (token.name == "seg") {
				inSeg = true;
				currentSegText = "";
			}
			if (token.selfClosing && !tagStack.empty())
				tagStack.pop_back();
		} else if (token.isCloseTag) {
			if (token.name == "seg") {
				inSeg = false;
				if (currentTuvLang == sourceLang) {
					pendingSourceText = currentSegText;
					havePendingSource = true;
				} else if (currentTuvLang == targetLang) {
					pendingTargetText = currentSegText;
					havePendingTarget = true;
				}
			} else if (token.name == "tu") {
				if (havePendingSource && havePendingTarget
						&& !pendingSourceText.IsEmpty() && !pendingTargetText.IsEmpty()) {
					BString storeError;
					if (Store(pendingSourceText, pendingTargetText, sourceLang, targetLang,
							storeError)) {
						outImported++;
					}
				}
			}
			if (!tagStack.empty())
				tagStack.pop_back();
		}
	}

	return true;
}
