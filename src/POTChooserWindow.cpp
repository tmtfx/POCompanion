#include "POTChooserWindow.h"
#include "Constants.h"

#include <LayoutBuilder.h>

static const uint32 kMsgDoBuild = 'ptB2';
static const uint32 kMsgLanguageEdited = 'ptLe';


POTChooserWindow::POTChooserWindow(const BString& potPath, const PluralForms& pluralForms,
	BMessenger target)
	:
	BWindow(BRect(0, 0, 420, 220), "Choose your destiny" B_UTF8_ELLIPSIS, B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target),
	fPotPath(potPath),
	fPluralForms(pluralForms)
{
	fLanguageControl = new BTextControl("language", "Target language (ISO code):", "",
		new BMessage(kMsgLanguageEdited));
	fLanguageControl->SetModificationMessage(new BMessage(kMsgLanguageEdited));
	fLanguageControl->SetDivider(190);

	fCharsetControl = new BTextControl("charset", "Charset:", "UTF-8", NULL);
	fCharsetControl->SetDivider(190);

	fPluralPreview = new BStringView("preview", "");

	fBuildButton = new BButton("build", "Build and open", new BMessage(kMsgDoBuild));
	fBuildButton->SetEnabled(false);
	fBuildButton->MakeDefault(true);

	BStringView* hint = new BStringView("hint",
		"ISO code for the language to start translating (e.g. \"it\", \"fur\", \"de\")");

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(hint)
		.Add(fLanguageControl)
		.Add(fCharsetControl)
		.Add(fPluralPreview)
		.AddGlue()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(fBuildButton)
		.End();

	CenterOnScreen();
}


void
POTChooserWindow::_UpdatePreview()
{
	BString lang(fLanguageControl->Text());
	bool hasLang = !lang.IsEmpty();
	fBuildButton->SetEnabled(hasLang);

	if (!hasLang) {
		fPluralPreview->SetText("");
		return;
	}

	const PluralRule* rule = fPluralForms.FindForLanguage(lang);
	PluralRule fallback;
	if (rule == NULL) {
		fallback = PluralForms::DefaultRule();
		rule = &fallback;
	}
	BString preview("Plural-Forms: ");
	preview << rule->Header();
	fPluralPreview->SetText(preview.String());
}


void
POTChooserWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgLanguageEdited:
			_UpdatePreview();
			break;

		case kMsgDoBuild:
		{
			BString lang(fLanguageControl->Text());
			if (lang.IsEmpty())
				break;

			const PluralRule* rule = fPluralForms.FindForLanguage(lang);
			PluralRule fallback;
			if (rule == NULL) {
				fallback = PluralForms::DefaultRule();
				rule = &fallback;
			}

			BMessage build(kMsgPotBuild);
			build.AddString("potPath", fPotPath);
			build.AddString("language", lang);
			build.AddString("pluralHeader", rule->Header());
			build.AddInt32("nplurals", rule->nplurals);
			build.AddString("charset", fCharsetControl->Text());
			fTarget.SendMessage(&build);
			PostMessage(B_QUIT_REQUESTED);
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}
