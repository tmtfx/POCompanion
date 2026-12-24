#ifndef POCOMPANION_TRANSLATIONSETTINGSWINDOW_H
#define POCOMPANION_TRANSLATIONSETTINGSWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <CardLayout.h>
#include <TextControl.h>
#include <MenuField.h>

#include <vector>

#include "Config.h"

// Settings for the sliding translation panel's engine. The engine picker
// swaps a BCardLayout to show only the settings relevant to the selected
// engine - adding a new TranslationEngine later just means adding another
// card here, nothing else in this window changes.
class TranslationSettingsWindow : public BWindow {
public:
	TranslationSettingsWindow(const Config& config, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	struct EngineCard {
		BString engineId;
		BView* view;
		BTextControl* serverField;	// NULL if this engine doesn't need one
		BTextControl* apiKeyField;	// NULL if this engine doesn't need one
	};

	void _BuildLibreTranslateCard(const Config& config, EngineCard& card);

	BMessenger fTarget;
	BMenuField* fEngineField;
	BCardLayout* fCardLayout;
	std::vector<EngineCard> fCards;
};

#endif // POCOMPANION_TRANSLATIONSETTINGSWINDOW_H
