#ifndef POCOMPANION_CONFIG_H
#define POCOMPANION_CONFIG_H

#include <String.h>
#include <SupportDefs.h>
#include <vector>
#include <utility>

#include "POEntry.h"

// Small hand-written INI reader/writer, schema-compatible with HaiPO's
// sample_config.ini ([General]/[Listing]/[Translator] sections), persisted
// under B_USER_NONPACKAGED_DATA_DIRECTORY/POCompanion/config.ini.
class Config {
public:
	Config();

	status_t Load();
	status_t Save();

	static BString SettingsFilePath();

	// [General]
	int32 Sort() const;
	void SetSort(int32 value);
	bool TranslationMemoryEnabled() const;
	void SetTranslationMemoryEnabled(bool value);
	int32 ModifierKey() const;
	void SetModifierKey(int32 value);
	bool SpellCheckingEnabled() const;
	void SetSpellCheckingEnabled(bool value);
	BString SpellDictionary() const;		// enchant language tag, e.g. "en_US"
	void SetSpellDictionary(const BString& value);
	bool MimeCheckEnabled() const;
	void SetMimeCheckEnabled(bool value);
	bool CheckLangEnabled() const;
	void SetCheckLangEnabled(bool value);
	bool CompileMoOnSave() const;
	void SetCompileMoOnSave(bool value);

	// [Listing]
	bool ShowFuzzy() const;
	void SetShowFuzzy(bool value);
	bool ShowUntranslated() const;
	void SetShowUntranslated(bool value);
	bool ShowTranslated() const;
	void SetShowTranslated(bool value);
	bool ShowObsolete() const;
	void SetShowObsolete(bool value);

	// Sort-by-status (View menu's "Sort" item + its drag-order popup)
	bool SortByStateEnabled() const;
	void SetSortByStateEnabled(bool value);
	std::vector<POEntryState> SortStateOrder() const;
	void SetSortStateOrder(const std::vector<POEntryState>& order);

	// [Translator]
	BString TranslatorName() const;
	void SetTranslatorName(const BString& value);
	BString TranslatorMail() const;
	void SetTranslatorMail(const BString& value);
	BString TranslatorTeam() const;
	void SetTranslatorTeam(const BString& value);
	BString TranslatorTeamMail() const;
	void SetTranslatorTeamMail(const BString& value);
	BString AcceptedLanguages() const;		// comma-separated ISO codes
	void SetAcceptedLanguages(const BString& value);

	bool HasTranslatorProfile() const;

	// [MachineTranslation] - the sliding translation panel (Ctrl+Shift+T).
	// Per-engine settings are stored as "<engineId>_<key>" so the settings
	// window can stay modular (each engine only reads/writes its own keys)
	// without the schema needing to know about every engine in advance.
	BString TranslationEngineId() const;		// e.g. "libretranslate"
	void SetTranslationEngineId(const BString& value);
	BString TranslationSourceLanguage() const;
	void SetTranslationSourceLanguage(const BString& value);
	BString TranslationTargetLanguage() const;
	void SetTranslationTargetLanguage(const BString& value);
	BString EngineSetting(const BString& engineId, const char* key,
		const char* defaultValue = "") const;
	void SetEngineSetting(const BString& engineId, const char* key, const BString& value);

	// [TranslationMemory] - local SQLite TM is always available when
	// TranslationMemoryEnabled() (see [General] above); a remote provider
	// is optional and supplements it the same way an MT engine does.
	BString TMSourceLanguage() const;			// e.g. "en"
	void SetTMSourceLanguage(const BString& value);
	int32 TMMatchThreshold() const;			// fuzzy-match cutoff, 0..100
	void SetTMMatchThreshold(int32 value);
	BString TMProviderId() const;				// "none"/"weblate"/"crowdin"
	void SetTMProviderId(const BString& value);
	BString TMProviderSetting(const BString& providerId, const char* key,
		const char* defaultValue = "") const;
	void SetTMProviderSetting(const BString& providerId, const char* key, const BString& value);

private:
	BString _Get(const char* section, const char* key, const char* def) const;
	void _Set(const char* section, const char* key, const char* value);
	bool _GetBool(const char* section, const char* key, bool def) const;
	void _SetBool(const char* section, const char* key, bool value);
	int32 _GetInt(const char* section, const char* key, int32 def) const;
	void _SetInt(const char* section, const char* key, int32 value);

	struct Section {
		BString name;
		std::vector<std::pair<BString, BString> > entries;
	};

	std::vector<Section>::iterator _FindOrCreateSection(const char* name);

	std::vector<Section> fSections;
};

#endif // POCOMPANION_CONFIG_H
