#ifndef POCOMPANION_TRANSLATIONMEMORYSETTINGSWINDOW_H
#define POCOMPANION_TRANSLATIONMEMORYSETTINGSWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <CardLayout.h>
#include <CheckBox.h>
#include <TextControl.h>
#include <MenuField.h>
#include <StringView.h>

#include <vector>
#include <utility>

#include "Config.h"

// Settings for Translation Memory: the local SQLite store is always on
// when the feature is enabled; a remote provider is optional and only
// supplements it. Mirrors TranslationSettingsWindow's modular
// BCardLayout pattern - each provider is a card of (key, BTextControl*)
// pairs, so Save() can serialize any provider's fields generically
// without this window (or MainWindow) needing per-provider message
// fields. Also offers direct actions that don't need "Save" first: TMX
// import/export against the local store, and a one-shot bulk import
// from Pontoon's public per-locale TMX dump.
class TranslationMemorySettingsWindow : public BWindow {
public:
	TranslationMemorySettingsWindow(const Config& config, const BString& currentSourceLang,
		const BString& currentTargetLang, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	struct ProviderCard {
		BString providerId;
		BView* view;
		std::vector<std::pair<BString, BTextControl*> > fields;	// key -> control
	};

	void _BuildNoneCard(ProviderCard& card);
	void _BuildWeblateCard(const Config& config, ProviderCard& card);
	void _BuildCrowdinCard(const Config& config, ProviderCard& card);

	void _DoTmxExport();
	void _DoTmxImport();
	void _DoPontoonImport();
	static int32 _PontoonImportThreadEntry(void* data);
	void _HandlePontoonImportDone(BMessage* message);

	BMessenger fTarget;
	BString fCurrentSourceLang;
	BString fCurrentTargetLang;

	BCheckBox* fEnabledBox;
	BTextControl* fSourceLangField;
	BTextControl* fThresholdField;
	BMenuField* fProviderField;
	BCardLayout* fCardLayout;
	std::vector<ProviderCard> fCards;

	BTextControl* fPontoonLocaleField;
	BStringView* fPontoonStatus;
};

#endif // POCOMPANION_TRANSLATIONMEMORYSETTINGSWINDOW_H
