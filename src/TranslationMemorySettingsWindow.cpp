#include "TranslationMemorySettingsWindow.h"
#include "Constants.h"
#include "SqliteTranslationMemory.h"
#include "PontoonTmxFetch.h"
#include "HttpJson.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <FilePanel.h>
#include <Entry.h>
#include <Path.h>
#include <OS.h>

#include <cstdio>
#include <cstdlib>

static const uint32 kMsgDoSaveTM = 'tmS2';
static const uint32 kMsgProviderChosen = 'tmPc';
static const uint32 kMsgDoTmxExport = 'tmXe';
static const uint32 kMsgDoTmxImport = 'tmXi';
static const uint32 kMsgTmxSaveRequested = 'tmXs';
static const uint32 kMsgDoPontoonImport = 'tmPi';
static const uint32 kMsgPontoonImportDone = 'tmPd';


TranslationMemorySettingsWindow::TranslationMemorySettingsWindow(const Config& config,
	const BString& currentSourceLang, const BString& currentTargetLang, BMessenger target)
	:
	BWindow(BRect(0, 0, 460, 360), "Translation memory settings", B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target),
	fCurrentSourceLang(currentSourceLang),
	fCurrentTargetLang(currentTargetLang)
{
	fEnabledBox = new BCheckBox("enabled", "Use translation memory", NULL);
	fEnabledBox->SetValue(config.TranslationMemoryEnabled() ? B_CONTROL_ON : B_CONTROL_OFF);

	fSourceLangField = new BTextControl("srclang", "Source language:",
		config.TMSourceLanguage().String(), NULL);
	fSourceLangField->SetDivider(130);

	BString thresholdText;
	thresholdText << config.TMMatchThreshold();
	fThresholdField = new BTextControl("threshold", "Fuzzy match threshold (%):",
		thresholdText.String(), NULL);
	fThresholdField->SetDivider(130);

	BPopUpMenu* providerPopup = new BPopUpMenu("provider");

	// Registering a new remote provider means: add a BuildXxxCard() method,
	// push a ProviderCard for it here, and implement its TranslationMemory
	// subclass. The local SQLite store is always on and isn't a card here -
	// it has no settings of its own beyond the fields above.
	ProviderCard noneCard;
	noneCard.providerId = "none";
	_BuildNoneCard(noneCard);
	fCards.push_back(noneCard);

	ProviderCard weblateCard;
	weblateCard.providerId = "weblate";
	_BuildWeblateCard(config, weblateCard);
	fCards.push_back(weblateCard);

	ProviderCard crowdinCard;
	crowdinCard.providerId = "crowdin";
	_BuildCrowdinCard(config, crowdinCard);
	fCards.push_back(crowdinCard);

	fCardLayout = new BCardLayout();
	BView* cardView = new BView("cards", 0, fCardLayout);

	BString currentProvider = config.TMProviderId();
	int32 selectedIndex = 0;
	for (size_t i = 0; i < fCards.size(); i++) {
		fCardLayout->AddView(fCards[i].view);

		BMessage* chooseMessage = new BMessage(kMsgProviderChosen);
		chooseMessage->AddInt32("cardIndex", (int32)i);
		const char* label = fCards[i].providerId == "none" ? "None (local only)"
			: fCards[i].providerId == "weblate" ? "Weblate"
			: fCards[i].providerId == "crowdin" ? "Crowdin" : fCards[i].providerId.String();
		BMenuItem* item = new BMenuItem(label, chooseMessage);
		providerPopup->AddItem(item);
		if (fCards[i].providerId == currentProvider) {
			item->SetMarked(true);
			selectedIndex = (int32)i;
		}
	}
	fCardLayout->SetVisibleItem(selectedIndex);

	fProviderField = new BMenuField("providerfield", "Remote provider:", providerPopup);

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveTM));
	saveButton->MakeDefault(true);

	BButton* exportButton = new BButton("export", "Export TMX" B_UTF8_ELLIPSIS,
		new BMessage(kMsgDoTmxExport));
	BButton* importButton = new BButton("import", "Import TMX" B_UTF8_ELLIPSIS,
		new BMessage(kMsgDoTmxImport));

	fPontoonLocaleField = new BTextControl("pontoonlocale", "Pontoon locale:",
		currentTargetLang.String(), NULL);
	fPontoonLocaleField->SetDivider(130);
	BButton* pontoonButton = new BButton("pontoon", "Download && import",
		new BMessage(kMsgDoPontoonImport));
	fPontoonStatus = new BStringView("pontoonstatus", "");

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fEnabledBox)
		.Add(fSourceLangField)
		.Add(fThresholdField)
		.Add(fProviderField)
		.Add(cardView)
		.AddGroup(B_HORIZONTAL)
			.Add(exportButton)
			.Add(importButton)
			.AddGlue()
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fPontoonLocaleField)
			.Add(pontoonButton)
		.End()
		.Add(fPontoonStatus)
		.AddGlue()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(saveButton)
		.End();

	CenterOnScreen();
}


void
TranslationMemorySettingsWindow::_BuildNoneCard(ProviderCard& card)
{
	BView* view = new BView("none", 0);
	BStringView* hint = new BStringView("hint",
		"Only the local translation memory is used - nothing leaves this machine.");
	BLayoutBuilder::Group<>(view, B_VERTICAL).Add(hint).AddGlue();
	card.view = view;
}


void
TranslationMemorySettingsWindow::_BuildWeblateCard(const Config& config, ProviderCard& card)
{
	BView* view = new BView("weblate", 0);

	BTextControl* server = new BTextControl("server", "Server URL:",
		config.TMProviderSetting("weblate", "server", "https://hosted.weblate.org").String(),
		NULL);
	BTextControl* token = new BTextControl("token", "API token:",
		config.TMProviderSetting("weblate", "token", "").String(), NULL);
	server->SetDivider(100);
	token->SetDivider(100);

	BStringView* hint = new BStringView("hint",
		"Read-only: looks up matches in Weblate's memory. Weblate has no documented "
		"endpoint for POCompanion to add entries to it directly.");

	BLayoutBuilder::Group<>(view, B_VERTICAL, B_USE_SMALL_SPACING)
		.Add(server)
		.Add(token)
		.Add(hint)
		.AddGlue();

	card.view = view;
	card.fields.push_back(std::make_pair(BString("server"), server));
	card.fields.push_back(std::make_pair(BString("token"), token));
}


void
TranslationMemorySettingsWindow::_BuildCrowdinCard(const Config& config, ProviderCard& card)
{
	BView* view = new BView("crowdin", 0);

	BTextControl* token = new BTextControl("token", "API token:",
		config.TMProviderSetting("crowdin", "token", "").String(), NULL);
	BTextControl* tmIds = new BTextControl("tmids", "TM ids to search (comma-separated):",
		config.TMProviderSetting("crowdin", "tmids", "").String(), NULL);
	BTextControl* writeTmId = new BTextControl("writetmid", "TM id to save new entries to:",
		config.TMProviderSetting("crowdin", "writetmid", "").String(), NULL);
	token->SetDivider(140);
	tmIds->SetDivider(140);
	writeTmId->SetDivider(140);

	BStringView* hint = new BStringView("hint",
		"TM ids are visible in Crowdin's translation memory settings for your account.");

	BLayoutBuilder::Group<>(view, B_VERTICAL, B_USE_SMALL_SPACING)
		.Add(token)
		.Add(tmIds)
		.Add(writeTmId)
		.Add(hint)
		.AddGlue();

	card.view = view;
	card.fields.push_back(std::make_pair(BString("token"), token));
	card.fields.push_back(std::make_pair(BString("tmids"), tmIds));
	card.fields.push_back(std::make_pair(BString("writetmid"), writeTmId));
}


void
TranslationMemorySettingsWindow::_DoTmxExport()
{
	BFilePanel* panel = new BFilePanel(B_SAVE_PANEL, new BMessenger(this), NULL, 0, false);
	panel->SetSaveText("translation_memory.tmx");
	panel->Window()->SetTitle("Export TMX");
	panel->Show();
}


void
TranslationMemorySettingsWindow::_DoTmxImport()
{
	BFilePanel* panel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this), NULL, 0, false);
	panel->Window()->SetTitle("Import TMX");
	panel->Show();
}


struct PontoonImportTask {
	BMessenger target;
	BString locale;
	BString sourceLang;
	BString targetLang;
};


void
TranslationMemorySettingsWindow::_DoPontoonImport()
{
	PontoonImportTask* task = new PontoonImportTask();
	task->target = BMessenger(this);
	task->locale = fPontoonLocaleField->Text();
	task->sourceLang = fSourceLangField->Text();
	task->targetLang = fCurrentTargetLang;

	fPontoonStatus->SetText("Downloading" B_UTF8_ELLIPSIS);

	thread_id thread = spawn_thread(_PontoonImportThreadEntry, "pocompanion-pontoon-import",
		B_LOW_PRIORITY, task);
	if (thread >= 0)
		resume_thread(thread);
	else
		delete task;
}


int32
TranslationMemorySettingsWindow::_PontoonImportThreadEntry(void* data)
{
	PontoonImportTask* task = (PontoonImportTask*)data;

	BString tmpPath = UniqueTempFilePath("pontoon");
	tmpPath << "_" << task->locale << ".tmx";

	BMessage done(kMsgPontoonImportDone);
	BString error;
	if (FetchPontoonTmx(task->locale, tmpPath, error) == B_OK) {
		SqliteTranslationMemory tm;
		int32 imported = 0;
		if (tm.ImportTmx(tmpPath.String(), task->sourceLang, task->targetLang, imported, error)) {
			done.AddBool("ok", true);
			done.AddInt32("imported", imported);
		} else {
			done.AddBool("ok", false);
			done.AddString("error", error);
		}
		BEntry(tmpPath.String()).Remove();
	} else {
		done.AddBool("ok", false);
		done.AddString("error", error);
	}

	task->target.SendMessage(&done);
	delete task;
	return 0;
}


void
TranslationMemorySettingsWindow::_HandlePontoonImportDone(BMessage* message)
{
	bool ok = false;
	message->FindBool("ok", &ok);
	if (ok) {
		int32 imported = 0;
		message->FindInt32("imported", &imported);
		BString text;
		text << "Imported " << imported << " entries.";
		fPontoonStatus->SetText(text.String());
	} else {
		BString error;
		message->FindString("error", &error);
		fPontoonStatus->SetText(error.String());
	}
}


void
TranslationMemorySettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgProviderChosen:
		{
			int32 index;
			if (message->FindInt32("cardIndex", &index) == B_OK)
				fCardLayout->SetVisibleItem(index);
			break;
		}

		case kMsgDoTmxExport:
			_DoTmxExport();
			break;

		case kMsgDoTmxImport:
			_DoTmxImport();
			break;

		case kMsgDoPontoonImport:
			_DoPontoonImport();
			break;

		case kMsgPontoonImportDone:
			_HandlePontoonImportDone(message);
			break;

		case B_SAVE_REQUESTED:
		{
			entry_ref dirRef;
			BString name;
			if (message->FindRef("directory", &dirRef) == B_OK
					&& message->FindString("name", &name) == B_OK) {
				BPath dirPath(&dirRef);
				BString fullPath(dirPath.Path());
				fullPath << "/" << name;

				SqliteTranslationMemory tm;
				BString error;
				if (tm.ExportTmx(fullPath.String(), fSourceLangField->Text(), fCurrentTargetLang,
						error)) {
					fPontoonStatus->SetText("TMX exported.");
				} else {
					fPontoonStatus->SetText(error.String());
				}
			}
			break;
		}

		case B_REFS_RECEIVED:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK) {
				BPath path(&ref);
				SqliteTranslationMemory tm;
				int32 imported = 0;
				BString error;
				if (tm.ImportTmx(path.Path(), fSourceLangField->Text(), fCurrentTargetLang,
						imported, error)) {
					BString text;
					text << "Imported " << imported << " entries.";
					fPontoonStatus->SetText(text.String());
				} else {
					fPontoonStatus->SetText(error.String());
				}
			}
			break;
		}

		case kMsgDoSaveTM:
		{
			BMessage save(kMsgSaveTranslationMemorySettings);
			save.AddBool("enabled", fEnabledBox->Value() == B_CONTROL_ON);
			save.AddString("srclang", fSourceLangField->Text());
			save.AddInt32("threshold", atoi(fThresholdField->Text()));

			BMenuItem* marked = fProviderField->Menu()->FindMarked();
			int32 selected = marked != NULL ? fProviderField->Menu()->IndexOf(marked) : 0;
			if (selected >= 0 && selected < (int32)fCards.size())
				save.AddString("provider", fCards[selected].providerId);

			for (size_t i = 0; i < fCards.size(); i++) {
				for (size_t f = 0; f < fCards[i].fields.size(); f++) {
					save.AddString("tm_provider", fCards[i].providerId);
					save.AddString("tm_key", fCards[i].fields[f].first);
					save.AddString("tm_value", fCards[i].fields[f].second->Text());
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
