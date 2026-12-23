#ifndef POCOMPANION_POTCHOOSERWINDOW_H
#define POCOMPANION_POTCHOOSERWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <Button.h>
#include <TextControl.h>
#include <StringView.h>
#include <String.h>

#include "PluralForms.h"

class POTChooserWindow : public BWindow {
public:
	POTChooserWindow(const BString& potPath, const PluralForms& pluralForms, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	BMessenger fTarget;
	BString fPotPath;
	PluralForms fPluralForms;
	BTextControl* fLanguageControl;
	BTextControl* fCharsetControl;
	BStringView* fPluralPreview;
	BButton* fBuildButton;

	void _UpdatePreview();
};

#endif // POCOMPANION_POTCHOOSERWINDOW_H
