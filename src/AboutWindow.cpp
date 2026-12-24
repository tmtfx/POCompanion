#include "AboutWindow.h"
#include "Constants.h"

#include <Button.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>

static const uint32 kMsgCloseAboutWindow = 'abCl';


AboutWindow::AboutWindow()
	:
	BWindow(BRect(0, 0, 460, 400), "About POCompanion", B_MODAL_WINDOW,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_ASYNCHRONOUS_CONTROLS | B_CLOSE_ON_ESCAPE
			| B_AUTO_UPDATE_SIZE_LIMITS)
{
	BStringView* title = new BStringView("title", kAppName);
	BFont titleFont(be_bold_font);
	titleFont.SetSize(titleFont.Size() * 1.6f);
	title->SetFont(&titleFont);

	BString versionText("Version ");
	versionText << kAppVersion;
	BStringView* version = new BStringView("version", versionText.String());
	BFont versionFont(be_plain_font);
	versionFont.SetSize(versionFont.Size() * 0.85f);
	version->SetFont(&versionFont);

	BStringView* subtitle = new BStringView("subtitle",
		"A native C++ PO/POT editor for Haiku");

	BTextView* body = new BTextView("body");
	body->MakeEditable(false);
	body->SetWordWrap(true);
	body->SetText(
		"A native Haiku PO/POT editor inspired by HaiPO, rewritten from "
		"scratch in C++.\n\n"
		"Core editor: open/edit/save .po and .pot files, fuzzy and plural "
		"handling, state filters, find/replace, PO metadata and header "
		"editing, automatic backup and recovery, .mo compilation via "
		"msgfmt.\n\n"
		"Also includes live spellchecking, a translation memory with fuzzy "
		"matching and optional Weblate/Crowdin sync, and a machine-"
		"translation assistant panel.\n\n"
		"Released under the MIT license.");

	BButton* closeButton = new BButton("close", "Close", new BMessage(kMsgCloseAboutWindow));
	closeButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(title)
		.Add(version)
		.Add(subtitle)
		.Add(new BScrollView("bodyscroll", body, 0, false, true), 1)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(closeButton)
		.End();

	CenterOnScreen();
}


void
AboutWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgCloseAboutWindow) {
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	BWindow::MessageReceived(message);
}
