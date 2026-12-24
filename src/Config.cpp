#include "Config.h"
#include "Constants.h"

#include <File.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Directory.h>

#include <algorithm>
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


Config::Config()
{
}


BString
Config::SettingsFilePath()
{
	BPath path;
	find_directory(B_USER_NONPACKAGED_DATA_DIRECTORY, &path);
	path.Append(kSettingsDirName);
	create_directory(path.Path(), 0755);
	path.Append(kSettingsFileName);
	return BString(path.Path());
}


std::vector<Config::Section>::iterator
Config::_FindOrCreateSection(const char* name)
{
	for (std::vector<Section>::iterator it = fSections.begin(); it != fSections.end(); ++it) {
		if (it->name == name)
			return it;
	}
	Section section;
	section.name = name;
	fSections.push_back(section);
	return fSections.end() - 1;
}


status_t
Config::Load()
{
	fSections.clear();

	BString path = SettingsFilePath();
	BFile file(path.String(), B_READ_ONLY);
	if (file.InitCheck() != B_OK) {
		// first run: start with sensible defaults and persist them
		SetSort(0);
		SetTranslationMemoryEnabled(false);
		SetModifierKey(4100);
		SetSpellCheckingEnabled(false);
		SetMimeCheckEnabled(true);
		SetCheckLangEnabled(true);
		SetCompileMoOnSave(false);
		SetShowFuzzy(true);
		SetShowUntranslated(true);
		SetShowTranslated(true);
		SetShowObsolete(false);
		return Save();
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

	std::vector<Section>::iterator current = _FindOrCreateSection("General");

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
		if (line.IsEmpty() || line[0] == ';' || line[0] == '#')
			continue;
		if (line[0] == '[' && line[line.Length() - 1] == ']') {
			BString name(line.String() + 1, line.Length() - 2);
			current = _FindOrCreateSection(name.String());
			continue;
		}
		int32 eq = line.FindFirst('=');
		if (eq < 0)
			continue;
		BString key = TrimStr(BString(line.String(), eq));
		BString value = TrimStr(BString(line.String() + eq + 1, line.Length() - eq - 1));
		current->entries.push_back(std::make_pair(key, value));
	}

	return B_OK;
}


status_t
Config::Save()
{
	BString path = SettingsFilePath();
	BFile file(path.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t err = file.InitCheck();
	if (err != B_OK)
		return err;

	BString out;
	for (size_t s = 0; s < fSections.size(); s++) {
		out << "[" << fSections[s].name << "]\n";
		for (size_t e = 0; e < fSections[s].entries.size(); e++) {
			out << fSections[s].entries[e].first << " = "
				<< fSections[s].entries[e].second << "\n";
		}
		out << "\n";
	}

	file.Write(out.String(), out.Length());
	return B_OK;
}


BString
Config::_Get(const char* section, const char* key, const char* def) const
{
	for (size_t s = 0; s < fSections.size(); s++) {
		if (fSections[s].name != section)
			continue;
		for (size_t e = 0; e < fSections[s].entries.size(); e++) {
			if (fSections[s].entries[e].first == key)
				return fSections[s].entries[e].second;
		}
	}
	return BString(def);
}


void
Config::_Set(const char* section, const char* key, const char* value)
{
	std::vector<Section>::iterator it = _FindOrCreateSection(section);
	for (size_t e = 0; e < it->entries.size(); e++) {
		if (it->entries[e].first == key) {
			it->entries[e].second = value;
			return;
		}
	}
	it->entries.push_back(std::make_pair(BString(key), BString(value)));
}


bool
Config::_GetBool(const char* section, const char* key, bool def) const
{
	BString value = _Get(section, key, def ? "true" : "false");
	value.ToLower();
	return value == "true" || value == "1" || value == "yes";
}


void
Config::_SetBool(const char* section, const char* key, bool value)
{
	_Set(section, key, value ? "true" : "false");
}


int32
Config::_GetInt(const char* section, const char* key, int32 def) const
{
	BString value = _Get(section, key, "");
	if (value.IsEmpty())
		return def;
	return atoi(value.String());
}


void
Config::_SetInt(const char* section, const char* key, int32 value)
{
	BString text;
	text << value;
	_Set(section, key, text.String());
}


// ---------------------------------------------------------------------
// [General]
// ---------------------------------------------------------------------

int32 Config::Sort() const { return _GetInt("General", "sort", 0); }
void Config::SetSort(int32 value) { _SetInt("General", "sort", value); }

bool Config::TranslationMemoryEnabled() const { return _GetBool("General", "tm", false); }
void Config::SetTranslationMemoryEnabled(bool value) { _SetBool("General", "tm", value); }

int32 Config::ModifierKey() const { return _GetInt("General", "modifierkey", 4100); }
void Config::SetModifierKey(int32 value) { _SetInt("General", "modifierkey", value); }

bool Config::SpellCheckingEnabled() const { return _GetBool("General", "spellchecking", false); }
void Config::SetSpellCheckingEnabled(bool value) { _SetBool("General", "spellchecking", value); }

BString Config::SpellDictionary() const { return _Get("Translator", "spell_dictionary", ""); }
void Config::SetSpellDictionary(const BString& value) { _Set("Translator", "spell_dictionary", value.String()); }

bool Config::MimeCheckEnabled() const { return _GetBool("General", "mimecheck", true); }
void Config::SetMimeCheckEnabled(bool value) { _SetBool("General", "mimecheck", value); }

bool Config::CheckLangEnabled() const { return _GetBool("General", "checklang", true); }
void Config::SetCheckLangEnabled(bool value) { _SetBool("General", "checklang", value); }

bool Config::CompileMoOnSave() const { return _GetBool("General", "compilemo", false); }
void Config::SetCompileMoOnSave(bool value) { _SetBool("General", "compilemo", value); }

// ---------------------------------------------------------------------
// [Listing]
// ---------------------------------------------------------------------

bool Config::ShowFuzzy() const { return _GetBool("Listing", "fuzzy", true); }
void Config::SetShowFuzzy(bool value) { _SetBool("Listing", "fuzzy", value); }

bool Config::ShowUntranslated() const { return _GetBool("Listing", "untranslated", true); }
void Config::SetShowUntranslated(bool value) { _SetBool("Listing", "untranslated", value); }

bool Config::ShowTranslated() const { return _GetBool("Listing", "translated", true); }
void Config::SetShowTranslated(bool value) { _SetBool("Listing", "translated", value); }

bool Config::ShowObsolete() const { return _GetBool("Listing", "obsolete", false); }
void Config::SetShowObsolete(bool value) { _SetBool("Listing", "obsolete", value); }

static const char*
StateName(POEntryState state)
{
	switch (state) {
		case kStateUntranslated: return "Untranslated";
		case kStateFuzzy: return "Fuzzy";
		case kStateTranslated: return "Translated";
		case kStateObsolete: return "Obsolete";
	}
	return "Untranslated";
}


static bool
StateFromName(const BString& name, POEntryState& state)
{
	if (name == "Untranslated") { state = kStateUntranslated; return true; }
	if (name == "Fuzzy") { state = kStateFuzzy; return true; }
	if (name == "Translated") { state = kStateTranslated; return true; }
	if (name == "Obsolete") { state = kStateObsolete; return true; }
	return false;
}


bool Config::SortByStateEnabled() const { return _GetBool("Listing", "sortenabled", false); }
void Config::SetSortByStateEnabled(bool value) { _SetBool("Listing", "sortenabled", value); }


std::vector<POEntryState>
Config::SortStateOrder() const
{
	std::vector<POEntryState> order;
	BString csv = _Get("Listing", "sortorder", "Untranslated,Fuzzy,Translated,Obsolete");

	int32 start = 0;
	int32 len = csv.Length();
	for (int32 i = 0; i <= len; i++) {
		if (i == len || csv[i] == ',') {
			BString token(csv.String() + start, i - start);
			POEntryState state;
			if (StateFromName(token, state)
					&& std::find(order.begin(), order.end(), state) == order.end()) {
				order.push_back(state);
			}
			start = i + 1;
		}
	}

	// make sure every state is present even if the stored value was
	// malformed or incomplete, so callers always get a total order
	static const POEntryState kAll[] =
		{ kStateUntranslated, kStateFuzzy, kStateTranslated, kStateObsolete };
	for (size_t i = 0; i < 4; i++) {
		if (std::find(order.begin(), order.end(), kAll[i]) == order.end())
			order.push_back(kAll[i]);
	}

	return order;
}


void
Config::SetSortStateOrder(const std::vector<POEntryState>& order)
{
	BString csv;
	for (size_t i = 0; i < order.size(); i++) {
		if (i > 0)
			csv << ",";
		csv << StateName(order[i]);
	}
	_Set("Listing", "sortorder", csv.String());
}

// ---------------------------------------------------------------------
// [Translator]
// ---------------------------------------------------------------------

BString Config::TranslatorName() const { return _Get("Translator", "name", ""); }
void Config::SetTranslatorName(const BString& value) { _Set("Translator", "name", value.String()); }

BString Config::TranslatorMail() const { return _Get("Translator", "mail", ""); }
void Config::SetTranslatorMail(const BString& value) { _Set("Translator", "mail", value.String()); }

BString Config::TranslatorTeam() const { return _Get("Translator", "team", ""); }
void Config::SetTranslatorTeam(const BString& value) { _Set("Translator", "team", value.String()); }

BString Config::TranslatorTeamMail() const { return _Get("Translator", "ltmail", ""); }
void Config::SetTranslatorTeamMail(const BString& value) { _Set("Translator", "ltmail", value.String()); }

BString Config::AcceptedLanguages() const { return _Get("Translator", "langs", ""); }
void Config::SetAcceptedLanguages(const BString& value) { _Set("Translator", "langs", value.String()); }

bool
Config::HasTranslatorProfile() const
{
	return !TranslatorName().IsEmpty() && !TranslatorMail().IsEmpty();
}

// ---------------------------------------------------------------------
// [MachineTranslation]
// ---------------------------------------------------------------------

BString
Config::TranslationEngineId() const
{
	return _Get("MachineTranslation", "engine", "libretranslate");
}

void
Config::SetTranslationEngineId(const BString& value)
{
	_Set("MachineTranslation", "engine", value.String());
}

BString
Config::TranslationSourceLanguage() const
{
	return _Get("MachineTranslation", "src_lang", "en");
}

void
Config::SetTranslationSourceLanguage(const BString& value)
{
	_Set("MachineTranslation", "src_lang", value.String());
}

BString
Config::TranslationTargetLanguage() const
{
	return _Get("MachineTranslation", "trg_lang", "");
}

void
Config::SetTranslationTargetLanguage(const BString& value)
{
	_Set("MachineTranslation", "trg_lang", value.String());
}

BString
Config::EngineSetting(const BString& engineId, const char* key, const char* defaultValue) const
{
	BString fullKey(engineId);
	fullKey << "_" << key;
	return _Get("MachineTranslation", fullKey.String(), defaultValue);
}

void
Config::SetEngineSetting(const BString& engineId, const char* key, const BString& value)
{
	BString fullKey(engineId);
	fullKey << "_" << key;
	_Set("MachineTranslation", fullKey.String(), value.String());
}

// ---------------------------------------------------------------------
// [TranslationMemory]
// ---------------------------------------------------------------------

BString
Config::TMSourceLanguage() const
{
	return _Get("TranslationMemory", "src_lang", "en");
}

void
Config::SetTMSourceLanguage(const BString& value)
{
	_Set("TranslationMemory", "src_lang", value.String());
}

int32
Config::TMMatchThreshold() const
{
	return _GetInt("TranslationMemory", "threshold", 70);
}

void
Config::SetTMMatchThreshold(int32 value)
{
	_SetInt("TranslationMemory", "threshold", value);
}

BString
Config::TMProviderId() const
{
	return _Get("TranslationMemory", "provider", "none");
}

void
Config::SetTMProviderId(const BString& value)
{
	_Set("TranslationMemory", "provider", value.String());
}

BString
Config::TMProviderSetting(const BString& providerId, const char* key,
	const char* defaultValue) const
{
	BString fullKey(providerId);
	fullKey << "_" << key;
	return _Get("TranslationMemory", fullKey.String(), defaultValue);
}

void
Config::SetTMProviderSetting(const BString& providerId, const char* key, const BString& value)
{
	BString fullKey(providerId);
	fullKey << "_" << key;
	_Set("TranslationMemory", fullKey.String(), value.String());
}
