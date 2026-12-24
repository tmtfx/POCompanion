#include "TranslationSettingsWindow.h"
#include "Constants.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>

static const uint32 kMsgDoSaveTranslationSettings = 'stS2';
static const uint32 kMsgEngineChosen = 'stEc';


TranslationSettingsWindow::TranslationSettingsWindow(const Config& config, BMessenger target)
	:
	BWindow(BRect(0, 0, 420, 220), "Translation settings", B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target)
{
	BPopUpMenu* enginePopup = new BPopUpMenu("engine");

	// Registering a new TranslationEngine means: add a BuildXxxCard() method
	// building its settings view, push an EngineCard for it here, and add
	// its implementation + DisplayName to the engine list MainWindow builds
	// when actually running a translation. Nothing else in this window
	// needs to change.
	EngineCard libreTranslateCard;
	libreTranslateCard.engineId = "libretranslate";
	libreTranslateCard.serverField = NULL;
	libreTranslateCard.apiKeyField = NULL;
	_BuildLibreTranslateCard(config, libreTranslateCard);
	fCards.push_back(libreTranslateCard);

	fCardLayout = new BCardLayout();
	BView* cardView = new BView("cards", 0, fCardLayout);
	for (size_t i = 0; i < fCards.size(); i++) {
		fCardLayout->AddView(fCards[i].view);

		BMessage* chooseMessage = new BMessage(kMsgEngineChosen);
		chooseMessage->AddInt32("cardIndex", (int32)i);
		BMenuItem* item = new BMenuItem(
			fCards[i].engineId == "libretranslate" ? "LibreTranslate" : fCards[i].engineId.String(),
			chooseMessage);
		enginePopup->AddItem(item);
		if (fCards[i].engineId == config.TranslationEngineId())
			item->SetMarked(true);
	}

	int32 selectedIndex = 0;
	for (size_t i = 0; i < fCards.size(); i++) {
		if (fCards[i].engineId == config.TranslationEngineId()) {
			selectedIndex = (int32)i;
			break;
		}
	}
	fCardLayout->SetVisibleItem(selectedIndex);

	fEngineField = new BMenuField("enginefield", "Engine:", enginePopup);

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveTranslationSettings));
	saveButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fEngineField)
		.Add(cardView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(saveButton)
		.End();

	CenterOnScreen();
}


void
TranslationSettingsWindow::_BuildLibreTranslateCard(const Config& config, EngineCard& card)
{
	BView* view = new BView("libretranslate", 0);

	BTextControl* server = new BTextControl("server", "Server URL:",
		config.EngineSetting("libretranslate", "server", "http://127.0.0.1:5000").String(), NULL);
	BTextControl* apiKey = new BTextControl("apikey", "API key (optional):",
		config.EngineSetting("libretranslate", "apikey", "").String(), NULL);
	server->SetDivider(100);
	apiKey->SetDivider(100);

	BStringView* hint = new BStringView("hint",
		"LibreTranslate is meant to be self-hosted (free, no limits) - "
		"leave the default to use a local instance.");

	BLayoutBuilder::Group<>(view, B_VERTICAL, B_USE_SMALL_SPACING)
		.Add(server)
		.Add(apiKey)
		.Add(hint)
		.AddGlue();

	card.view = view;
	card.serverField = server;
	card.apiKeyField = apiKey;
}


void
TranslationSettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgEngineChosen:
		{
			int32 index;
			if (message->FindInt32("cardIndex", &index) == B_OK)
				fCardLayout->SetVisibleItem(index);
			break;
		}

		case kMsgDoSaveTranslationSettings:
		{
			BMessage save(kMsgSaveTranslationSettings);

			BMenuItem* marked = fEngineField->Menu()->FindMarked();
			int32 selected = marked != NULL ? fEngineField->Menu()->IndexOf(marked) : 0;
			if (selected >= 0 && selected < (int32)fCards.size())
				save.AddString("engineId", fCards[selected].engineId);

			for (size_t i = 0; i < fCards.size(); i++) {
				if (fCards[i].serverField != NULL) {
					save.AddString("engineId_for_server", fCards[i].engineId);
					save.AddString("server", fCards[i].serverField->Text());
				}
				if (fCards[i].apiKeyField != NULL) {
					save.AddString("engineId_for_apikey", fCards[i].engineId);
					save.AddString("apikey", fCards[i].apiKeyField->Text());
				}
			}

			fTarget.SendMessage(&save);
			PostMessage(B_QUIT_REQUESTED);
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}
