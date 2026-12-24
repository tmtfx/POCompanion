#include "MainWindow.h"
#include "Constants.h"
#include "DataFile.h"

#include "AboutWindow.h"
#include "POMetadataWindow.h"
#include "HeaderWindow.h"
#include "TranslatorCommentWindow.h"
#include "POTChooserWindow.h"
#include "UserProfileWindow.h"
#include "SettingsWindow.h"
#include "FindReplaceWindow.h"
#include "SortOrderWindow.h"
#include "SpellChecker.h"
#include "SpellcheckSettingsWindow.h"
#include "TranslationEngine.h"
#include "LibreTranslateEngine.h"
#include "TranslationSettingsWindow.h"
#include "SqliteTranslationMemory.h"
#include "WeblateTranslationMemory.h"
#include "CrowdinTranslationMemory.h"
#include "TranslationMemorySettingsWindow.h"

#include <Alert.h>
#include <Application.h>
#include <Catalog.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <MenuItem.h>
#include <Node.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <ScrollView.h>
#include <Size.h>
#include <View.h>

#include <kernel/OS.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>


// Keeps the source and translation BTabViews on the same tab index, since
// a plural entry's msgid/msgid_plural pairs conceptually line up with its
// msgstr[0]/msgstr[1..] slots.
class SyncTabView : public BTabView {
public:
	SyncTabView(const char* name) : BTabView(name), fPartner(NULL), fSyncing(false) {}

	void SetPartner(BTabView* partner) { fPartner = partner; }

	virtual void Select(int32 tab)
	{
		BTabView::Select(tab);

		if (fPartner == NULL || fSyncing)
			return;

		// Rebuilding tabs (RemoveTab() during _LoadEntryIntoEditors()) can
		// drive BTabView::Select() with -1 ("nothing selected") while tabs
		// are torn down; BTabView silently ignores that instead of actually
		// storing it, so a Selection()-based equality guard alone never
		// converges and the two partnered views ping-pong forever. Only
		// propagate real, in-range tab indices, and guard re-entrancy
		// explicitly rather than relying on that equality check.
		if (tab < 0 || tab >= fPartner->CountTabs() || fPartner->Selection() == tab)
			return;

		fSyncing = true;
		fPartner->Select(tab);
		fSyncing = false;
	}

private:
	BTabView* fPartner;
	bool fSyncing;
};


// Notifies the window on every keystroke so unsaved changes can be tracked
// and periodically flushed to the .temp backup file. Also drives live
// spellcheck highlighting and a right-click suggestion menu, when a
// SpellChecker is supplied (NULL disables both, cheaply).
class EditableTextView : public BTextView {
public:
	EditableTextView(const char* name, BMessenger target, SpellChecker* spellChecker)
		: BTextView(name), fTarget(target), fSuppressNotify(false), fSpellChecker(spellChecker)
	{
		// BTextView defaults to non-stylable (single uniform run for the
		// whole text); without this, per-range SetFontAndColor() calls
		// collapse onto the entire text instead of just the given range -
		// that's what made every misspelled-word highlight color/bold the
		// whole field instead of just the word.
		SetStylable(true);
	}

	// BTextView::SetText() is itself implemented in terms of InsertText(),
	// so loading an entry's existing translation must not be mistaken for a
	// user edit - otherwise every open would immediately mark the file dirty.
	void SetTextSilently(const char* text)
	{
		fSuppressNotify = true;
		SetText(text);
		fSuppressNotify = false;
		UpdateSpellingHighlights();
	}

	virtual void InsertText(const char* text, int32 length, int32 offset,
		const text_run_array* runs)
	{
		BTextView::InsertText(text, length, offset, runs);
		if (!fSuppressNotify)
			fTarget.SendMessage(kMsgTranslationChanged);
	}

	virtual void DeleteText(int32 start, int32 finish)
	{
		BTextView::DeleteText(start, finish);
		if (!fSuppressNotify)
			fTarget.SendMessage(kMsgTranslationChanged);
	}

	void UpdateSpellingHighlights()
	{
		BFont plainFont;
		GetFontAndColor(0, &plainFont);
		rgb_color black = { 0, 0, 0, 255 };

		int32 length = TextLength();
		if (length == 0)
			return;
		SetFontAndColor(0, length, &plainFont, B_FONT_ALL, &black);

		if (fSpellChecker == NULL || !fSpellChecker->IsLoaded())
			return;

		BFont boldFont(plainFont);
		boldFont.SetFace(B_BOLD_FACE);
		BFont italicFont(plainFont);
		italicFont.SetFace(B_ITALIC_FACE);
		rgb_color red = { 200, 0, 0, 255 };

		BString text(Text());
		std::vector<MisspelledRange> ranges = fSpellChecker->FindMisspelledWords(text);
		for (size_t i = 0; i < ranges.size(); i++) {
			BString word(text.String() + ranges[i].start, ranges[i].length);
			// Bold when a fix is one click away via the right-click menu,
			// italic when the dictionary has nothing to suggest - distinct
			// enough to tell apart at a glance, without a third color.
			bool hasSuggestions = !fSpellChecker->Suggestions(word).empty();
			const BFont* font = hasSuggestions ? &boldFont : &italicFont;
			SetFontAndColor(ranges[i].start, ranges[i].start + ranges[i].length, font,
				B_FONT_ALL, &red);
		}
	}

	virtual void MouseDown(BPoint where)
	{
		BMessage* currentMessage = Window() != NULL ? Window()->CurrentMessage() : NULL;
		int32 buttons = 0;
		if (currentMessage != NULL)
			currentMessage->FindInt32("buttons", &buttons);

		if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0 && fSpellChecker != NULL
				&& fSpellChecker->IsLoaded() && _ShowSuggestionMenu(where)) {
			return;
		}

		BTextView::MouseDown(where);
	}

private:
	bool _ShowSuggestionMenu(BPoint where)
	{
		int32 offset = OffsetAt(where);
		BString text(Text());
		int32 start, length;
		if (!fSpellChecker->WordAt(text, offset, start, length))
			return false;

		BString word(text.String() + start, length);
		if (fSpellChecker->Check(word))
			return false;

		std::vector<BString> suggestions = fSpellChecker->Suggestions(word);
		BPopUpMenu* menu = new BPopUpMenu("suggestions", false, false);
		if (suggestions.empty()) {
			BMenuItem* none = new BMenuItem("No suggestions", NULL);
			none->SetEnabled(false);
			menu->AddItem(none);
		} else {
			for (size_t i = 0; i < suggestions.size() && i < 8; i++)
				menu->AddItem(new BMenuItem(suggestions[i].String(), NULL));
		}
		menu->AddSeparatorItem();
		menu->AddItem(new BMenuItem("Add to dictionary", NULL));

		BPoint screenPoint(where);
		ConvertToScreen(&screenPoint);
		BMenuItem* chosen = menu->Go(screenPoint, false, false, false);

		if (chosen != NULL) {
			BString label(chosen->Label());
			if (label == "Add to dictionary") {
				fSpellChecker->AddToPersonalDictionary(word);
			} else {
				Select(start, start + length);
				Delete();
				Insert(start, label.String(), label.Length());
				Select(start + label.Length(), start + label.Length());
			}
			UpdateSpellingHighlights();
		}

		delete menu;
		return true;
	}

	BMessenger fTarget;
	bool fSuppressNotify;
	SpellChecker* fSpellChecker;
};


// Pressing Del/Canc while the suggestions list has focus removes the
// selected suggestion from the translation memory (see
// MainWindow::_HandleTMDeleteSuggestion()).
class TMSuggestionsListView : public BListView {
public:
	TMSuggestionsListView(const char* name, BMessenger target)
		:
		BListView(name, B_SINGLE_SELECTION_LIST),
		fTarget(target)
	{
	}

	virtual void KeyDown(const char* bytes, int32 numBytes)
	{
		if (numBytes == 1 && bytes[0] == B_DELETE) {
			fTarget.SendMessage(kMsgTMDeleteSuggestion);
			return;
		}
		BListView::KeyDown(bytes, numBytes);
	}

private:
	BMessenger fTarget;
};


// A translation memory suggestion row: percent match drawn in green+bold
// at 100%, lilac otherwise, followed directly by the suggestion text (no
// separator) - matches HaiPO's own SugjItem coloring.
class TMSuggestionItem : public BListItem {
public:
	TMSuggestionItem(float percent, const BString& text)
		:
		BListItem(),
		fPercent(percent),
		fText(text)
	{
	}

	virtual void DrawItem(BView* owner, BRect frame, bool complete)
	{
		if (IsSelected() || complete) {
			owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR)
				: ui_color(B_LIST_BACKGROUND_COLOR));
			owner->FillRect(frame);
		}

		font_height fh;
		be_plain_font->GetHeight(&fh);
		float baseline = frame.bottom - fh.descent;

		BFont percentFont(be_plain_font);
		rgb_color percentColor;
		if (fPercent >= 100.0f) {
			percentFont.SetFace(B_BOLD_FACE);
			percentColor = (rgb_color){ 0, 150, 0, 255 };
		} else {
			percentColor = (rgb_color){ 170, 20, 170, 255 };
		}

		BString percentText;
		percentText << (int32)fPercent << "%";

		owner->SetFont(&percentFont);
		owner->SetHighColor(percentColor);
		owner->MovePenTo(frame.left + 4, baseline);
		owner->DrawString(percentText.String());

		float percentWidth = percentFont.StringWidth(percentText.String());

		rgb_color black = { 0, 0, 0, 255 };
		owner->SetFont(be_plain_font);
		owner->SetHighColor(black);
		owner->MovePenTo(frame.left + 4 + percentWidth + 6, baseline);
		owner->DrawString(fText.String());
	}

private:
	float fPercent;
	BString fText;
};


static BString
ComputeBackupPath(const BString& path)
{
	int32 slash = path.FindLast('/');
	int32 dot = path.FindLast('.');
	BString result;
	if (dot > slash) {
		result.SetTo(path.String(), dot);
		result << ".temp" << (path.String() + dot);
	} else {
		result = path;
		result << ".temp";
	}
	return result;
}


struct ValidateTask {
	BMessenger target;
	BString path;
	bool compileMo;
	BString moPath;
};


struct TranslateTask {
	BMessenger target;
	BString text;
	BString sourceLanguage;
	BString targetLanguage;
	BString engineId;
	BString server;
	BString apiKey;
};


// Only the remote-provider half of a TM lookup needs a background thread
// (network I/O) - the local SQLite half is fast enough to run inline on
// the main thread when an entry is loaded. generation lets stale results
// from a slow remote provider be discarded if the user has since
// navigated to a different entry.
struct TMSearchTask {
	BMessenger target;
	BString sourceText;
	BString sourceLanguage;
	BString targetLanguage;
	BString providerId;
	BString providerServer;
	BString providerToken;
	BString providerTmIds;
	int32 generation;
};


// Fire-and-forget: saving a translation to a remote TM is best-effort
// network I/O and must never block saving the PO file itself, and isn't
// reported back to the window at all (Weblate doesn't even support it).
struct TMStoreTask {
	BString providerId;
	BString providerServer, providerToken, providerTmIds, providerWriteTmId;
	BString sourceText, targetText, sourceLang, targetLang;
};


static int32
TMStoreThreadEntry(void* data)
{
	TMStoreTask* task = (TMStoreTask*)data;

	TranslationMemory* provider = NULL;
	if (task->providerId == "weblate")
		provider = new WeblateTranslationMemory(task->providerServer, task->providerToken);
	else if (task->providerId == "crowdin") {
		provider = new CrowdinTranslationMemory(task->providerToken, task->providerTmIds,
			task->providerWriteTmId);
	}

	if (provider != NULL) {
		BString error;
		provider->Store(task->sourceText, task->targetText, task->sourceLang, task->targetLang,
			error);
		delete provider;
	}

	delete task;
	return 0;
}


// Same fire-and-forget reasoning as TMStoreTask - today both providers'
// Delete() just return false immediately (no segment id tracked for
// Crowdin, no endpoint at all for Weblate), so this thread is cheap, but
// wiring it keeps MainWindow unchanged once that gets filled in later.
struct TMDeleteTask {
	BString providerId;
	BString providerServer, providerToken, providerTmIds, providerWriteTmId;
	BString sourceText, sourceLang, targetLang;
};


static int32
TMDeleteThreadEntry(void* data)
{
	TMDeleteTask* task = (TMDeleteTask*)data;

	TranslationMemory* provider = NULL;
	if (task->providerId == "weblate")
		provider = new WeblateTranslationMemory(task->providerServer, task->providerToken);
	else if (task->providerId == "crowdin") {
		provider = new CrowdinTranslationMemory(task->providerToken, task->providerTmIds,
			task->providerWriteTmId);
	}

	if (provider != NULL) {
		BString error;
		provider->Delete(task->sourceText, task->sourceLang, task->targetLang, error);
		delete provider;
	}

	delete task;
	return 0;
}


static const float kTranslatePanelHeight = 130.0f;
static const int32 kTranslateAnimSteps = 10;


MainWindow::MainWindow()
	:
	BWindow(BRect(80, 60, 1100, 760), kAppName, B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_QUIT_ON_WINDOW_CLOSE),
	fSpellChecker(NULL),
	fLocalTM(NULL),
	fRemoteTM(NULL),
	fTMSearchGeneration(0),
	fHasFile(false),
	fDirty(false),
	fCurrentEntryIndex(-1),
	fOpenPanel(NULL),
	fSavePanel(NULL),
	fPulseRunner(NULL),
	fFindMatchEntry(-1),
	fFindMatchTab(-1),
	fFindMatchStart(-1),
	fFindMatchLength(0),
	fFindInSource(false),
	fTranslatePanel(NULL),
	fTranslateSrcLangField(NULL),
	fTranslateDstLangField(NULL),
	fTranslateSourceView(NULL),
	fTranslateTargetView(NULL),
	fTranslateButton(NULL),
	fTranslatePanelOpen(false),
	fTranslatePanelOpening(false),
	fTranslateAnimStep(0),
	fTranslateAnimRunner(NULL)
{
	fConfig.Load();

	BString pluralPath = FindAppDataFile("plural_forms.txt");
	if (!pluralPath.IsEmpty())
		fPluralForms.LoadFromFile(pluralPath.String());

	fSpellChecker = new SpellChecker();
	if (fConfig.SpellCheckingEnabled() && !fConfig.SpellDictionary().IsEmpty())
		fSpellChecker->LoadDictionary(fConfig.SpellDictionary());

	fLocalTM = new SqliteTranslationMemory(fConfig.TMMatchThreshold());
	_RebuildRemoteTM();

	SetSizeLimits(640, 100000, 420, 100000);

	_BuildMenuBar();
	_BuildLayout();
	_UpdateWindowEnabled(false);
	_UpdateMenuChecks();
	_RebuildSortMenu();

	// Alt+Shift+1/2/3 apply translation memory suggestion #1/#2/#3 no
	// matter which view currently has focus (Ctrl+Shift+digit was tried
	// first, but logging showed this keyboard never reports B_CONTROL_KEY
	// set together with the digit key - Alt/B_COMMAND_KEY is what every
	// other shortcut in this app already uses reliably). This can't be
	// done with AddShortcut(): it matches on the already-keymap-translated
	// character ("bytes"), and Shift+1 produces '!' (not '1') on pretty
	// much every keyboard layout - so a filter checking the physical key
	// code ("key", layout-independent) plus the raw modifier bits is the
	// only way to get a Shift+digit combo that survives contact with a
	// real keyboard.
	AddCommonFilter(new BMessageFilter(B_KEY_DOWN, _TMSuggestionShortcutFilter));

	fPulseRunner = new BMessageRunner(BMessenger(this), new BMessage('ptck'), 1000000);
}


// Physical key codes for the '1'/'2'/'3' row (see e.g.
// src/data/keymaps/US.keymap in Haiku's source: "Key 0x12 = '1' '!' ...",
// 0x13 = '2', 0x14 = '3') - the same physical position across virtually
// every layout, unlike the character those keys actually produce once
// Shift is factored in.
static const int32 kTMSuggestionKeyCodes[3] = { 0x12, 0x13, 0x14 };


filter_result
MainWindow::_TMSuggestionShortcutFilter(BMessage* message, BHandler** target,
	BMessageFilter* filter)
{
	(void)target;

	if (message->what != B_KEY_DOWN)
		return B_DISPATCH_MESSAGE;

	int32 mods = 0;
	message->FindInt32("modifiers", &mods);
	int32 rawKey = 0;
	message->FindInt32("key", &rawKey);

	// Alt+Shift (B_COMMAND_KEY is Haiku's "Alt", the modifier every other
	// shortcut in this app already relies on and that's confirmed reliable
	// on this hardware) - plain Ctrl+Shift+digit turned out to not even
	// reach the app with Control set, on this keyboard.
	if ((mods & (B_COMMAND_KEY | B_SHIFT_KEY)) != (B_COMMAND_KEY | B_SHIFT_KEY))
		return B_DISPATCH_MESSAGE;

	for (int32 i = 0; i < 3; i++) {
		if (rawKey == kTMSuggestionKeyCodes[i]) {
			BMessage apply(kMsgTMSuggestionChosen);
			apply.AddInt32("index", i);
			filter->Looper()->PostMessage(&apply);
			return B_SKIP_MESSAGE;
		}
	}

	return B_DISPATCH_MESSAGE;
}


MainWindow::~MainWindow()
{
	delete fOpenPanel;
	delete fSavePanel;
	delete fPulseRunner;
	delete fSpellChecker;
	delete fTranslateAnimRunner;
	delete fLocalTM;
	delete fRemoteTM;
}


void
MainWindow::_BuildMenuBar()
{
	fMenuBar = new BMenuBar("menu");

	BMenu* fileMenu = new BMenu("File");
	fileMenu->AddItem(new BMenuItem("Open" B_UTF8_ELLIPSIS, new BMessage(kMsgOpen), 'O',
		B_COMMAND_KEY));
	fRecentMenu = new BMenu("Open Recent");
	fileMenu->AddItem(fRecentMenu);
	fileMenu->AddSeparatorItem();
	BMenuItem* saveItem = new BMenuItem("Save", new BMessage(kMsgSave), 'S', B_COMMAND_KEY);
	fileMenu->AddItem(saveItem);
	fFileDependentItems.push_back(saveItem);
	BMenuItem* saveAsItem = new BMenuItem("Save As" B_UTF8_ELLIPSIS, new BMessage(kMsgSaveAs), 'S',
		B_COMMAND_KEY | B_SHIFT_KEY);
	fileMenu->AddItem(saveAsItem);
	fFileDependentItems.push_back(saveAsItem);
	BMenuItem* closeItem = new BMenuItem("Close", new BMessage(kMsgClose), 'W', B_COMMAND_KEY);
	fileMenu->AddItem(closeItem);
	fFileDependentItems.push_back(closeItem);
	fileMenu->AddSeparatorItem();
	fileMenu->AddItem(new BMenuItem("Quit", new BMessage(B_QUIT_REQUESTED), 'Q', B_COMMAND_KEY));
	fMenuBar->AddItem(fileMenu);

	// Every shortcut below explicitly carries B_COMMAND_KEY. BMenuItem's
	// default modifier is 0 (no modifier at all), which would register the
	// bare key - that steals ordinary typing (e.g. the letter "b", Enter,
	// or the arrow keys) away from whatever BTextView currently has focus,
	// anywhere in the window. This bit the translation workflow badly, since
	// typing a translation routinely includes exactly those keys.
	BMenu* translationMenu = new BMenu("Translation");
	BMenuItem* copyItem = new BMenuItem("Copy from source", new BMessage(kMsgCopyFromSource), 'C',
		B_COMMAND_KEY | B_SHIFT_KEY);
	translationMenu->AddItem(copyItem);
	fFileDependentItems.push_back(copyItem);
	BMenuItem* commentItem = new BMenuItem("Edit translator comment" B_UTF8_ELLIPSIS,
		new BMessage(kMsgEditTranslatorComment));
	translationMenu->AddItem(commentItem);
	fFileDependentItems.push_back(commentItem);
	BMenuItem* doneItem = new BMenuItem("Done, go to next needing work", new BMessage(kMsgDoneAndNext),
		B_ENTER, B_COMMAND_KEY);
	translationMenu->AddItem(doneItem);
	fFileDependentItems.push_back(doneItem);
	BMenuItem* fuzzyItem = new BMenuItem("Mark/unmark fuzzy", new BMessage(kMsgToggleFuzzy), 'B',
		B_COMMAND_KEY);
	translationMenu->AddItem(fuzzyItem);
	fFileDependentItems.push_back(fuzzyItem);
	BMenuItem* prevItem = new BMenuItem("Previous entry", new BMessage(kMsgPreviousEntry),
		B_UP_ARROW, B_COMMAND_KEY);
	translationMenu->AddItem(prevItem);
	fFileDependentItems.push_back(prevItem);
	BMenuItem* nextItem = new BMenuItem("Next entry", new BMessage(kMsgNextEntry), B_DOWN_ARROW,
		B_COMMAND_KEY);
	translationMenu->AddItem(nextItem);
	fFileDependentItems.push_back(nextItem);
	BMenuItem* pageUpItem = new BMenuItem("Page up", new BMessage(kMsgPageUpEntry), B_PAGE_UP,
		B_COMMAND_KEY);
	translationMenu->AddItem(pageUpItem);
	fFileDependentItems.push_back(pageUpItem);
	BMenuItem* pageDownItem = new BMenuItem("Page down", new BMessage(kMsgPageDownEntry),
		B_PAGE_DOWN, B_COMMAND_KEY);
	translationMenu->AddItem(pageDownItem);
	fFileDependentItems.push_back(pageDownItem);
	translationMenu->AddSeparatorItem();
	BMenuItem* propsItem = new BMenuItem("PO properties" B_UTF8_ELLIPSIS,
		new BMessage(kMsgPoProperties));
	translationMenu->AddItem(propsItem);
	fFileDependentItems.push_back(propsItem);
	BMenuItem* headerItem = new BMenuItem("PO header" B_UTF8_ELLIPSIS, new BMessage(kMsgPoHeader));
	translationMenu->AddItem(headerItem);
	fFileDependentItems.push_back(headerItem);
	translationMenu->AddSeparatorItem();
	BMenuItem* compileItem = new BMenuItem("Compile .mo file", new BMessage(kMsgCompileMo));
	translationMenu->AddItem(compileItem);
	fFileDependentItems.push_back(compileItem);
	translationMenu->AddSeparatorItem();
	BMenuItem* findSrcItem = new BMenuItem("Find in source" B_UTF8_ELLIPSIS,
		new BMessage(kMsgFindSource), 'F', B_COMMAND_KEY);
	translationMenu->AddItem(findSrcItem);
	fFileDependentItems.push_back(findSrcItem);
	BMenuItem* findRepItem = new BMenuItem("Find/Replace in translation" B_UTF8_ELLIPSIS,
		new BMessage(kMsgFindReplaceTranslation), 'F', B_COMMAND_KEY | B_SHIFT_KEY);
	translationMenu->AddItem(findRepItem);
	fFileDependentItems.push_back(findRepItem);
	translationMenu->AddSeparatorItem();
	fTranslatePanelItem = new BMenuItem("Translation assistant", new BMessage(kMsgToggleTranslatePanel),
		'T', B_COMMAND_KEY | B_SHIFT_KEY);
	translationMenu->AddItem(fTranslatePanelItem);
	fMenuBar->AddItem(translationMenu);

	BMenu* viewMenu = new BMenu("View");
	fFuzzyFilterItem = new BMenuItem("Fuzzy", new BMessage(kMsgToggleFuzzyFilter));
	viewMenu->AddItem(fFuzzyFilterItem);
	fUntranslatedFilterItem = new BMenuItem("Untranslated", new BMessage(kMsgToggleUntranslatedFilter));
	viewMenu->AddItem(fUntranslatedFilterItem);
	fTranslatedFilterItem = new BMenuItem("Translated", new BMessage(kMsgToggleTranslatedFilter));
	viewMenu->AddItem(fTranslatedFilterItem);
	fObsoleteFilterItem = new BMenuItem("Obsolete", new BMessage(kMsgToggleObsoleteFilter));
	viewMenu->AddItem(fObsoleteFilterItem);
	viewMenu->AddSeparatorItem();
	fSortItem = new BMenuItem(BuildDisabledSortMenu(), new BMessage(kMsgSortToggle));
	viewMenu->AddItem(fSortItem);
	fMenuBar->AddItem(viewMenu);

	BMenu* settingsMenu = new BMenu("Settings");
	settingsMenu->AddItem(new BMenuItem("General" B_UTF8_ELLIPSIS, new BMessage(kMsgGeneralSettings)));
	settingsMenu->AddItem(new BMenuItem("Translator profile" B_UTF8_ELLIPSIS,
		new BMessage(kMsgUserSettings)));
	settingsMenu->AddItem(new BMenuItem("Spellcheck" B_UTF8_ELLIPSIS,
		new BMessage(kMsgSpellcheckSettings)));
	settingsMenu->AddItem(new BMenuItem("Translation" B_UTF8_ELLIPSIS,
		new BMessage(kMsgTranslationSettings)));
	settingsMenu->AddItem(new BMenuItem("Translation memory" B_UTF8_ELLIPSIS,
		new BMessage(kMsgTranslationMemorySettings)));
	fMenuBar->AddItem(settingsMenu);

	BMenu* aboutMenu = new BMenu("About");
	aboutMenu->AddItem(new BMenuItem("Help", new BMessage(kMsgHelp)));
	aboutMenu->AddSeparatorItem();
	aboutMenu->AddItem(new BMenuItem("About POCompanion" B_UTF8_ELLIPSIS, new BMessage(kMsgAbout)));
	fMenuBar->AddItem(aboutMenu);

	_PopulateRecentMenu();
}


void
MainWindow::_BuildLayout()
{
	fEntryList = new EntryListView("entrylist");
	fEntryList->SetSelectionMessage(new BMessage(kMsgEntrySelected));
	BScrollView* entryScroll = new BScrollView("entryscroll", fEntryList, 0, false, true);

	SyncTabView* sourceTabs = new SyncTabView("sourcetabs");
	SyncTabView* translationTabs = new SyncTabView("translationtabs");
	sourceTabs->SetPartner(translationTabs);
	translationTabs->SetPartner(sourceTabs);
	fSourceTabView = sourceTabs;
	fTranslationTabView = translationTabs;

	fInfoTabView = new BTabView("infotabs");
	fPreviousView = new BTextView("previous");
	fPreviousView->MakeEditable(false);
	fPreviousView->SetWordWrap(true);
	fContextView = new BTextView("context");
	fContextView->MakeEditable(false);
	fContextView->SetWordWrap(true);
	fCommentView = new BTextView("comment");
	fCommentView->MakeEditable(false);
	fCommentView->SetWordWrap(true);
	fTranslatorCommentView = new BTextView("tcomment");
	fTranslatorCommentView->MakeEditable(false);
	fTranslatorCommentView->SetWordWrap(true);

	// Smaller font on the tab view itself (not just in a custom DrawLabel)
	// so BTabView's own tab-width layout measures against it too - the
	// four labels need to actually fit the available width, not just be
	// drawn smaller inside tabs that are still sized for the default font.
	// Matches HaiPO's own fix for the same tabs (its infoTab class).
	BFont smallFont(be_plain_font);
	smallFont.SetSize(10.0f);
	fInfoTabView->SetFont(&smallFont);

	fInfoTabView->AddTab(new BScrollView("previousscroll", fPreviousView, 0, false, true));
	fInfoTabView->TabAt(0)->SetLabel("Previous source");
	fInfoTabView->AddTab(new BScrollView("contextscroll", fContextView, 0, false, true));
	fInfoTabView->TabAt(1)->SetLabel("Context");
	fInfoTabView->AddTab(new BScrollView("commentscroll", fCommentView, 0, false, true));
	fInfoTabView->TabAt(2)->SetLabel("Comment");
	fInfoTabView->AddTab(new BScrollView("tcommentscroll", fTranslatorCommentView, 0, false, true));
	fInfoTabView->TabAt(3)->SetLabel("Translator comment");

	fLineNumberView = new BStringView("lineno", "");
	fProgressBar = new BStatusBar("progress", "Translated: ");
	fStatusView = new BStringView("status", "");

	BView* translatePanel = _BuildTranslatePanel();
	BView* tmPanel = _BuildTMPanel();

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(fMenuBar)
		.Add(translatePanel)
		.AddSplit(B_HORIZONTAL, 0.0f)
			.Add(entryScroll, 1)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 2)
				.Add(tmPanel, 0)
				.AddSplit(B_HORIZONTAL, 0.0f)
					.Add(sourceTabs, 1)
					.Add(translationTabs, 1)
				.End()
				.AddGroup(B_HORIZONTAL)
					.Add(fInfoTabView, 1)
					.Add(fLineNumberView)
				.End()
			.End()
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fProgressBar, 1)
			.Add(fStatusView)
			.SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_SPACING, B_USE_WINDOW_SPACING,
				B_USE_SMALL_SPACING)
		.End();
}


BView*
MainWindow::_BuildTranslatePanel()
{
	fTranslateSrcLangField = new BTextControl("fromlang", "From:",
		fConfig.TranslationSourceLanguage().String(), NULL);
	BString defaultTarget = fConfig.TranslationTargetLanguage();
	if (defaultTarget.IsEmpty())
		defaultTarget = "it";
	fTranslateDstLangField = new BTextControl("tolang", "To:", defaultTarget.String(), NULL);
	fTranslateSrcLangField->SetDivider(35);
	fTranslateDstLangField->SetDivider(20);
	fTranslateSrcLangField->SetExplicitMaxSize(BSize(90, B_SIZE_UNSET));
	fTranslateDstLangField->SetExplicitMaxSize(BSize(90, B_SIZE_UNSET));

	fTranslateSourceView = new BTextView("translatesource");
	fTranslateSourceView->SetWordWrap(true);
	fTranslateTargetView = new BTextView("translatetarget");
	fTranslateTargetView->SetWordWrap(true);
	fTranslateTargetView->MakeEditable(false);

	fTranslateButton = new BButton("translatebtn", "Translate" B_UTF8_ELLIPSIS,
		new BMessage(kMsgRunTranslation));

	fTranslatePanel = new BView("translatepanel", B_WILL_DRAW);
	fTranslatePanel->SetExplicitMinSize(BSize(B_SIZE_UNSET, 0));
	fTranslatePanel->SetExplicitMaxSize(BSize(B_SIZE_UNSET, 0));
	fTranslatePanel->SetExplicitPreferredSize(BSize(B_SIZE_UNSET, 0));

	BLayoutBuilder::Group<>(fTranslatePanel, B_HORIZONTAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_SPACING, B_USE_WINDOW_SPACING,
			B_USE_SMALL_SPACING)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 1)
			.Add(fTranslateSrcLangField)
			.Add(new BScrollView("srcscroll", fTranslateSourceView, 0, false, true))
		.End()
		.Add(fTranslateButton)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 1)
			.Add(fTranslateDstLangField)
			.Add(new BScrollView("dstscroll", fTranslateTargetView, 0, false, true))
		.End();

	return fTranslatePanel;
}


BView*
MainWindow::_BuildTMPanel()
{
	fTMListView = new TMSuggestionsListView("tmlist", BMessenger(this));
	fTMListView->SetSelectionMessage(new BMessage(kMsgTMSuggestionPreview));
	fTMListView->SetInvocationMessage(new BMessage(kMsgTMSuggestionChosen));

	fTMPreviewView = new BTextView("tmpreview");
	fTMPreviewView->SetWordWrap(true);
	fTMPreviewView->MakeEditable(false);

	BView* panel = new BView("tmpanel", 0);
	panel->SetExplicitPreferredSize(BSize(B_SIZE_UNSET, 120));

	BLayoutBuilder::Group<>(panel, B_HORIZONTAL, B_USE_SMALL_SPACING)
		.Add(new BScrollView("tmlistscroll", fTMListView, 0, false, true), 1)
		.Add(new BScrollView("tmpreviewscroll", fTMPreviewView, 0, false, true), 1);

	return panel;
}


void
MainWindow::_PopulateRecentMenu()
{
	fRecentMenu->RemoveItems(0, fRecentMenu->CountItems(), true);

	BMessage recent;
	be_roster->GetRecentDocuments(&recent, 20, NULL, kAppSignature);

	entry_ref ref;
	int32 i = 0;
	bool any = false;
	while (recent.FindRef("refs", i, &ref) == B_OK) {
		BPath path(&ref);
		BMessage* msg = new BMessage(kMsgOpenRecent);
		msg->AddRef("refs", &ref);
		fRecentMenu->AddItem(new BMenuItem(path.Path(), msg));
		any = true;
		i++;
	}
	fRecentMenu->SetEnabled(any);
}


void
MainWindow::_UpdateWindowEnabled(bool hasFile)
{
	for (size_t i = 0; i < fFileDependentItems.size(); i++)
		fFileDependentItems[i]->SetEnabled(hasFile);
}


void
MainWindow::_UpdateMenuChecks()
{
	fFuzzyFilterItem->SetMarked(fConfig.ShowFuzzy());
	fUntranslatedFilterItem->SetMarked(fConfig.ShowUntranslated());
	fTranslatedFilterItem->SetMarked(fConfig.ShowTranslated());
	fObsoleteFilterItem->SetMarked(fConfig.ShowObsolete());
	fSortItem->SetMarked(fConfig.SortByStateEnabled());
}


void
MainWindow::_UpdateTitle()
{
	if (!fHasFile) {
		SetTitle(kAppName);
		return;
	}
	BString title(fCurrentPath);
	int32 slash = title.FindLast('/');
	if (slash >= 0)
		title.Remove(0, slash + 1);
	if (fDirty)
		title << " *";
	title << " - " << kAppName;
	SetTitle(title.String());
}


void
MainWindow::_UpdateStatusBar()
{
	if (!fHasFile) {
		fProgressBar->Reset("Translated: ");
		fStatusView->SetText("");
		return;
	}
	float percent = fPoFile.PercentTranslated();
	fProgressBar->Reset("Translated: ");
	fProgressBar->Update(percent);

	BString status;
	status << fPoFile.CountByState(kStateTranslated) << " translated, "
		<< fPoFile.CountByState(kStateFuzzy) << " fuzzy, "
		<< fPoFile.CountByState(kStateUntranslated) << " untranslated, "
		<< fPoFile.CountByState(kStateObsolete) << " obsolete";
	fStatusView->SetText(status.String());
}


void
MainWindow::MessageReceived(BMessage* message)
{
	if (message->WasDropped() && message->HasRef("refs")) {
		entry_ref ref;
		if (message->FindRef("refs", &ref) == B_OK) {
			BPath path(&ref);
			_DoOpen(path.Path());
		}
		return;
	}

	switch (message->what) {
		case kMsgOpen:
			_OpenPanel();
			break;

		case kMsgOpenRecent:
		case B_REFS_RECEIVED:
		{
			// BWindow (unlike BApplication) has no virtual RefsReceived()
			// hook, so the BFilePanel's B_REFS_RECEIVED reply lands here
			// like any other message.
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK) {
				BPath path(&ref);
				_DoOpen(path.Path());
			}
			break;
		}

		case kMsgSave:
			_Save(false);
			break;

		case kMsgSaveAs:
			_SavePanel();
			break;

		case kMsgSaveAsResult:
		{
			entry_ref dirRef;
			BString name;
			if (message->FindRef("directory", &dirRef) == B_OK
					&& message->FindString("name", &name) == B_OK) {
				BPath dirPath(&dirRef);
				BString fullPath(dirPath.Path());
				fullPath << "/" << name;
				_Save(true, fullPath.String());
			}
			break;
		}

		case kMsgClose:
			_Close();
			break;

		case kMsgCopyFromSource:
			_CopyFromSource();
			break;

		case kMsgEditTranslatorComment:
			_ShowTranslatorComment();
			break;

		case kMsgDoneAndNext:
			_GoToNextNeedingWork();
			break;

		case kMsgToggleFuzzy:
			_ToggleFuzzy();
			break;

		case kMsgPreviousEntry:
			_GoToEntry(-1);
			break;

		case kMsgNextEntry:
			_GoToEntry(1);
			break;

		case kMsgPageUpEntry:
		{
			int32 visible = _VisibleEntryCount();
			_GoToEntry(-(visible > 0 ? visible - 1 : visible));
			break;
		}

		case kMsgPageDownEntry:
		{
			int32 visible = _VisibleEntryCount();
			_GoToEntry(visible > 0 ? visible - 1 : visible);
			break;
		}

		case kMsgPoProperties:
			_ShowPoProperties();
			break;

		case kMsgPoHeader:
			_ShowPoHeader();
			break;

		case kMsgCompileMo:
			_CompileMo();
			break;

		case kMsgFindSource:
			_ShowFindSource();
			break;

		case kMsgFindReplaceTranslation:
			_ShowFindReplaceTranslation();
			break;

		case kMsgToggleFuzzyFilter:
			fConfig.SetShowFuzzy(!fConfig.ShowFuzzy());
			fConfig.Save();
			_UpdateMenuChecks();
			_ReloadEntryList();
			break;

		case kMsgToggleUntranslatedFilter:
			fConfig.SetShowUntranslated(!fConfig.ShowUntranslated());
			fConfig.Save();
			_UpdateMenuChecks();
			_ReloadEntryList();
			break;

		case kMsgToggleTranslatedFilter:
			fConfig.SetShowTranslated(!fConfig.ShowTranslated());
			fConfig.Save();
			_UpdateMenuChecks();
			_ReloadEntryList();
			break;

		case kMsgToggleObsoleteFilter:
			fConfig.SetShowObsolete(!fConfig.ShowObsolete());
			fConfig.Save();
			_UpdateMenuChecks();
			_ReloadEntryList();
			break;

		case kMsgSortToggle:
			_HandleSortToggle(message);
			break;

		case kMsgSortMove:
			_HandleSortMove(message);
			break;

		case kMsgGeneralSettings:
			(new SettingsWindow(fConfig, BMessenger(this)))->Show();
			break;

		case kMsgSaveGeneralSettings:
		{
			bool value;
			if (message->FindBool("mimecheck", &value) == B_OK)
				fConfig.SetMimeCheckEnabled(value);
			if (message->FindBool("checklang", &value) == B_OK)
				fConfig.SetCheckLangEnabled(value);
			if (message->FindBool("compilemo", &value) == B_OK)
				fConfig.SetCompileMoOnSave(value);
			fConfig.Save();
			break;
		}

		case kMsgUserSettings:
			(new UserProfileWindow(fConfig, BMessenger(this)))->Show();
			break;

		case kMsgSpellcheckSettings:
			(new SpellcheckSettingsWindow(fConfig, BMessenger(this)))->Show();
			break;

		case kMsgSaveSpellcheckSettings:
		{
			bool enabled = false;
			BString dictionary;
			message->FindBool("enabled", &enabled);
			message->FindString("dictionary", &dictionary);

			fConfig.SetSpellCheckingEnabled(enabled);
			fConfig.SetSpellDictionary(dictionary);
			fConfig.Save();

			if (enabled && !dictionary.IsEmpty()) {
				BString error = fSpellChecker->LoadDictionary(dictionary);
				if (!error.IsEmpty())
					(new BAlert("Spellcheck", error.String(), "OK"))->Go();
			} else {
				fSpellChecker->UnloadDictionary();
			}

			for (size_t i = 0; i < fTranslationTextViews.size(); i++)
				static_cast<EditableTextView*>(fTranslationTextViews[i])->UpdateSpellingHighlights();
			break;
		}

		case kMsgTranslationSettings:
			(new TranslationSettingsWindow(fConfig, BMessenger(this)))->Show();
			break;

		case kMsgSaveTranslationSettings:
			_HandleSaveTranslationSettings(message);
			break;

		case kMsgToggleTranslatePanel:
			_ToggleTranslatePanel();
			break;

		case 'tAnm':
			_AdvanceTranslatePanelAnimation();
			break;

		case kMsgRunTranslation:
			_RunTranslation();
			break;

		case kMsgTranslationDone:
			_HandleTranslationDone(message);
			break;

		case kMsgTranslationMemorySettings:
		{
			BString targetLang = fHasFile ? fPoFile.MetadataValue("Language", "") : BString();
			(new TranslationMemorySettingsWindow(fConfig, fConfig.TMSourceLanguage(), targetLang,
				BMessenger(this)))->Show();
			break;
		}

		case kMsgSaveTranslationMemorySettings:
			_HandleSaveTranslationMemorySettings(message);
			break;

		case kMsgTMSearchDone:
			_HandleTMSearchDone(message);
			break;

		case kMsgTMSuggestionPreview:
			_HandleTMSuggestionPreview();
			break;

		case kMsgTMSuggestionChosen:
			_HandleTMSuggestionChosen(message);
			break;

		case kMsgTMDeleteSuggestion:
			_HandleTMDeleteSuggestion(message);
			break;

		case kMsgSaveProfile:
		{
			BString value;
			if (message->FindString("name", &value) == B_OK)
				fConfig.SetTranslatorName(value);
			if (message->FindString("mail", &value) == B_OK)
				fConfig.SetTranslatorMail(value);
			if (message->FindString("team", &value) == B_OK)
				fConfig.SetTranslatorTeam(value);
			if (message->FindString("ltmail", &value) == B_OK)
				fConfig.SetTranslatorTeamMail(value);
			if (message->FindString("langs", &value) == B_OK)
				fConfig.SetAcceptedLanguages(value);
			fConfig.Save();
			break;
		}

		case kMsgHelp:
		{
			BString helpPath = FindAppDataFile("help/index.html");
			if (!helpPath.IsEmpty()) {
				BEntry entry(helpPath.String());
				entry_ref ref;
				if (entry.GetRef(&ref) == B_OK)
					be_roster->Launch(&ref);
			}
			break;
		}

		case kMsgAbout:
			(new AboutWindow())->Show();
			break;

		case kMsgSaveMetadata:
		{
			type_code type;
			int32 count = 0;
			message->GetInfo("key", &type, &count);
			for (int32 i = 0; i < count; i++) {
				BString key, value;
				if (message->FindString("key", i, &key) == B_OK
						&& message->FindString("value", i, &value) == B_OK) {
					fPoFile.SetMetadataValue(key.String(), value.String());
				}
			}
			fDirty = true;
			_UpdateTitle();
			break;
		}

		case kMsgSaveHeader:
		{
			BString text;
			if (message->FindString("text", &text) == B_OK) {
				fPoFile.SetHeaderComment(text);
				fDirty = true;
				_UpdateTitle();
			}
			break;
		}

		case kMsgSaveTranslatorComment:
		{
			BString text;
			int32 entryIndex;
			if (message->FindString("text", &text) == B_OK
					&& message->FindInt32("entryIndex", &entryIndex) == B_OK
					&& entryIndex >= 0 && (size_t)entryIndex < fPoFile.Entries().size()) {
				fPoFile.Entries()[entryIndex].tcomment = text;
				fDirty = true;
				if (entryIndex == fCurrentEntryIndex)
					fTranslatorCommentView->SetText(text.String());
				_UpdateTitle();
			}
			break;
		}

		case kMsgPotBuild:
		{
			BString potPath, language, pluralHeader, charset;
			int32 nplurals = 2;
			message->FindString("potPath", &potPath);
			message->FindString("language", &language);
			message->FindString("pluralHeader", &pluralHeader);
			message->FindInt32("nplurals", &nplurals);
			message->FindString("charset", &charset);

			POFile newFile;
			BString err;
			if (newFile.Load(potPath.String(), err) != B_OK) {
				(new BAlert("Error", err.String(), "OK"))->Go();
				break;
			}
			newFile.ResetTranslationsForLanguage(language, nplurals, pluralHeader, charset);

			BString suggestedName(potPath);
			int32 dot = suggestedName.FindLast('.');
			if (dot >= 0)
				suggestedName.Truncate(dot);
			suggestedName << "." << language << ".po";

			BString saveErr;
			if (newFile.Save(suggestedName.String(), saveErr) == B_OK) {
				fPoFile = newFile;
				fCurrentPath = suggestedName;
				fHasFile = true;
				fCurrentEntryIndex = -1;
				fDirty = false;
				_EnsureTranslatorProfile();
				_ReloadEntryList();
				_UpdateTitle();
				_UpdateWindowEnabled(true);
				_UpdateStatusBar();
			} else {
				(new BAlert("Error", saveErr.String(), "OK"))->Go();
			}
			break;
		}

		case kMsgEntrySelected:
		{
			int32 row = fEntryList->CurrentSelection();
			if (row >= 0) {
				EntryItem* item = static_cast<EntryItem*>(fEntryList->ItemAt(row));
				if (item != NULL)
					_SelectEntryByIndex(item->EntryIndex());
			}
			break;
		}

		case kMsgTranslationChanged:
			fDirty = true;
			break;

		case 'ptck':
			if (fHasFile) {
				_PullCurrentEditorTextIntoModel();
				if (fDirty) {
					_WriteBackup();
					_UpdateTitle();
					_UpdateStatusBar();
				}
				if (fConfig.SpellCheckingEnabled()) {
					for (size_t i = 0; i < fTranslationTextViews.size(); i++) {
						static_cast<EditableTextView*>(fTranslationTextViews[i])
							->UpdateSpellingHighlights();
					}
				}
			}
			break;

		case kMsgValidationResult:
		{
			bool ok = false;
			BString report;
			message->FindBool("ok", &ok);
			message->FindString("report", &report);
			if (!ok && !report.IsEmpty())
				(new BAlert("msgfmt", report.String(), "OK"))->Go();
			break;
		}

		case kMsgMoCompiled:
		{
			bool ok = false;
			BString report;
			message->FindBool("ok", &ok);
			message->FindString("report", &report);
			BString text = ok ? "Compiled .mo successfully." : report;
			(new BAlert(".mo", text.String(), "OK"))->Go();
			break;
		}

		case kMsgFindNext:
			_HandleFindNext(message);
			break;

		case kMsgReplace:
			_HandleReplace(message);
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


bool
MainWindow::QuitRequested()
{
	if (fHasFile && fDirty) {
		_PullCurrentEditorTextIntoModel();
		BAlert* alert = new BAlert("Unsaved changes",
			"There are unsaved changes. Save them before quitting?",
			"Cancel", "Quit without saving", "Save and quit");
		alert->SetShortcut(0, B_ESCAPE);
		int32 choice = alert->Go();
		if (choice == 0)
			return false;
		if (choice == 2) {
			if (!_Save(false))
				return false;
		} else {
			_RemoveBackup(_BackupPath());
		}
	}
	be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}


void
MainWindow::MenusBeginning()
{
	BWindow::MenusBeginning();
	fprintf(stderr, "[MainWindow] MenusBeginning\n");
	_RebuildSortMenu();
}


void
MainWindow::_OpenPanel()
{
	if (fOpenPanel == NULL) {
		BMessenger target(this);
		fOpenPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL, B_FILE_NODE, false);
	}
	fOpenPanel->Show();
}


void
MainWindow::_SavePanel()
{
	if (fSavePanel == NULL) {
		BMessenger target(this);
		fSavePanel = new BFilePanel(B_SAVE_PANEL, &target, NULL, B_FILE_NODE, false);
		fSavePanel->SetMessage(new BMessage(kMsgSaveAsResult));
	}
	if (!fCurrentPath.IsEmpty()) {
		int32 slash = fCurrentPath.FindLast('/');
		BString name = slash >= 0 ? BString(fCurrentPath.String() + slash + 1) : fCurrentPath;
		fSavePanel->SetSaveText(name.String());
	}
	fSavePanel->Show();
}


void
MainWindow::OpenFile(const char* path)
{
	_DoOpen(path);
}


void
MainWindow::_DoOpen(const char* path)
{
	BString backupPath = ComputeBackupPath(BString(path));
	BEntry backupEntry(backupPath.String());
	BString loadPath = path;

	if (backupEntry.Exists()) {
		time_t origTime = 0, backupTime = 0;
		BNode origNode(path);
		origNode.GetModificationTime(&origTime);
		BNode backupNode(backupPath.String());
		backupNode.GetModificationTime(&backupTime);

		if (backupTime > origTime) {
			BAlert* alert = new BAlert("Backup found",
				"A newer unsaved backup of this file exists (likely from a crash or an "
				"unclean exit). Do you want to resume from it?",
				"Open original", "Resume backup");
			int32 choice = alert->Go();
			if (choice == 1)
				loadPath = backupPath;
			else
				backupEntry.Remove();
		}
	}

	POFile newFile;
	BString err;
	if (newFile.Load(loadPath.String(), err) != B_OK) {
		BString msg("Could not open file:\n");
		msg << err;
		(new BAlert("Error", msg.String(), "OK"))->Go();
		return;
	}

	if (newFile.IsPot()) {
		(new POTChooserWindow(path, fPluralForms, BMessenger(this)))->Show();
		return;
	}

	fPoFile = newFile;
	fCurrentPath = path;
	fHasFile = true;
	fCurrentEntryIndex = -1;
	fDirty = (loadPath != BString(path));

	_SeedTMFromFile();

	entry_ref ref;
	if (get_ref_for_path(path, &ref) == B_OK)
		be_roster->AddToRecentDocuments(&ref, kAppSignature);
	_PopulateRecentMenu();

	_EnsureTranslatorProfile();
	_ReloadEntryList();
	_UpdateTitle();
	_UpdateWindowEnabled(true);
	_UpdateStatusBar();

	ValidateTask* task = new ValidateTask();
	task->target = BMessenger(this);
	task->path = loadPath;
	task->compileMo = false;
	thread_id t = spawn_thread(_ValidateThreadEntry, "pocompanion-validate", B_LOW_PRIORITY, task);
	if (t >= 0)
		resume_thread(t);
	else
		delete task;
}


int32
MainWindow::_ValidateThreadEntry(void* data)
{
	ValidateTask* task = (ValidateTask*)data;

	BString report;
	bool ok = POFile::ValidateFile(task->path.String(), report);

	BMessage msg(kMsgValidationResult);
	msg.AddBool("ok", ok);
	msg.AddString("report", report);
	task->target.SendMessage(&msg);

	if (task->compileMo) {
		BString moReport;
		bool moOk = POFile::CompileMo(task->path.String(), task->moPath.String(), moReport);
		BMessage moMsg(kMsgMoCompiled);
		moMsg.AddBool("ok", moOk);
		moMsg.AddString("report", moReport);
		task->target.SendMessage(&moMsg);
	}

	delete task;
	return 0;
}


bool
MainWindow::_Save(bool saveAs, const char* newPath)
{
	_PullCurrentEditorTextIntoModel();

	BString targetPath = (saveAs && newPath != NULL) ? BString(newPath) : fCurrentPath;
	if (targetPath.IsEmpty())
		return false;

	BString lastTranslator(fConfig.TranslatorName());
	if (!fConfig.TranslatorMail().IsEmpty())
		lastTranslator << " <" << fConfig.TranslatorMail() << ">";
	if (!lastTranslator.IsEmpty())
		fPoFile.SetMetadataValue("Last-Translator", lastTranslator.String());

	if (!fConfig.TranslatorTeam().IsEmpty()) {
		BString team(fConfig.TranslatorTeam());
		if (!fConfig.TranslatorTeamMail().IsEmpty())
			team << " <" << fConfig.TranslatorTeamMail() << ">";
		fPoFile.SetMetadataValue("Language-Team", team.String());
	}
	fPoFile.SetMetadataValue("PO-Revision-Date", POFile::CurrentPoTimestamp().String());

	BString editorVersion(kAppName);
	editorVersion << " " << kAppVersion;
	fPoFile.SetMetadataValue("X-Editor", editorVersion.String());

	BString err;
	status_t result = fPoFile.Save(targetPath.String(), err);
	if (result != B_OK) {
		BString msg("Save failed:\n");
		msg << err;
		(new BAlert("Error", msg.String(), "OK"))->Go();
		return false;
	}

	BString oldBackup = _BackupPath();
	fCurrentPath = targetPath;
	fDirty = false;
	_RemoveBackup(oldBackup);
	_RemoveBackup(_BackupPath());

	_UpdateTitle();

	entry_ref ref;
	if (get_ref_for_path(targetPath.String(), &ref) == B_OK)
		be_roster->AddToRecentDocuments(&ref, kAppSignature);
	_PopulateRecentMenu();

	ValidateTask* task = new ValidateTask();
	task->target = BMessenger(this);
	task->path = targetPath;
	task->compileMo = fConfig.CompileMoOnSave();
	if (task->compileMo) {
		BString moPath(targetPath);
		int32 dot = moPath.FindLast('.');
		if (dot >= 0)
			moPath.Truncate(dot);
		moPath << ".mo";
		task->moPath = moPath;
	}
	thread_id t = spawn_thread(_ValidateThreadEntry, "pocompanion-validate", B_LOW_PRIORITY, task);
	if (t >= 0)
		resume_thread(t);
	else
		delete task;

	return true;
}


void
MainWindow::_Close()
{
	if (!fHasFile)
		return;

	if (fDirty) {
		_PullCurrentEditorTextIntoModel();
		BAlert* alert = new BAlert("Unsaved changes",
			"Save changes before closing this file?",
			"Cancel", "Discard", "Save");
		alert->SetShortcut(0, B_ESCAPE);
		int32 choice = alert->Go();
		if (choice == 0)
			return;
		if (choice == 2)
			_Save(false);
		else
			_RemoveBackup(_BackupPath());
	}

	fHasFile = false;
	fCurrentPath = "";
	fCurrentEntryIndex = -1;
	fDirty = false;
	fPoFile = POFile();
	fEntryList->MakeEmpty();
	fVisibleEntries.clear();
	_ClearEditors();
	_UpdateTitle();
	_UpdateWindowEnabled(false);
	_UpdateStatusBar();
}


BString
MainWindow::_BackupPath() const
{
	return ComputeBackupPath(fCurrentPath);
}


void
MainWindow::_WriteBackup()
{
	BFile file(_BackupPath().String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK) {
		BString data = fPoFile.Serialize();
		file.Write(data.String(), data.Length());
	}
}


void
MainWindow::_RemoveBackup(const BString& path)
{
	BEntry entry(path.String());
	if (entry.Exists())
		entry.Remove();
}


void
MainWindow::_EnsureTranslatorProfile()
{
	if (!fConfig.HasTranslatorProfile())
		(new UserProfileWindow(fConfig, BMessenger(this)))->Show();
}


bool
MainWindow::_PassesFilter(const POEntry& entry) const
{
	switch (entry.State()) {
		case kStateFuzzy:
			return fConfig.ShowFuzzy();
		case kStateUntranslated:
			return fConfig.ShowUntranslated();
		case kStateTranslated:
			return fConfig.ShowTranslated();
		case kStateObsolete:
			return fConfig.ShowObsolete();
	}
	return true;
}


void
MainWindow::_ReloadEntryList()
{
	int32 previousEntryIndex = fCurrentEntryIndex;

	fEntryList->MakeEmpty();
	fVisibleEntries.clear();

	std::vector<POEntry>& entries = fPoFile.Entries();
	for (size_t i = 0; i < entries.size(); i++) {
		if (_PassesFilter(entries[i]))
			fVisibleEntries.push_back((int32)i);
	}

	if (fConfig.SortByStateEnabled()) {
		std::vector<POEntryState> order = fConfig.SortStateOrder();
		std::stable_sort(fVisibleEntries.begin(), fVisibleEntries.end(),
			[&order, &entries](int32 a, int32 b) {
				POEntryState stateA = entries[a].State();
				POEntryState stateB = entries[b].State();
				size_t rankA = std::find(order.begin(), order.end(), stateA) - order.begin();
				size_t rankB = std::find(order.begin(), order.end(), stateB) - order.begin();
				return rankA < rankB;
			});
	}

	for (size_t i = 0; i < fVisibleEntries.size(); i++) {
		int32 entryIndex = fVisibleEntries[i];
		BString label = entries[entryIndex].msgid;
		if (label.IsEmpty())
			label = "(empty)";
		fEntryList->AddItem(new EntryItem(label.String(), entryIndex, entries[entryIndex].State(),
			entries[entryIndex].HasPlural()));
	}

	_UpdateStatusBar();

	if (fEntryList->CountItems() == 0) {
		fCurrentEntryIndex = -1;
		_ClearEditors();
		return;
	}

	int32 row = _RowForEntryIndex(previousEntryIndex);
	if (row < 0)
		row = 0;
	fCurrentEntryIndex = -1;
	fEntryList->Select(row);
	fEntryList->ScrollToSelection();
}


int32
MainWindow::_RowForEntryIndex(int32 entryIndex) const
{
	for (size_t i = 0; i < fVisibleEntries.size(); i++) {
		if (fVisibleEntries[i] == entryIndex)
			return (int32)i;
	}
	return -1;
}


void
MainWindow::_SelectEntryByIndex(int32 entryIndex)
{
	if (fCurrentEntryIndex == entryIndex)
		return;

	_PullCurrentEditorTextIntoModel();
	fCurrentEntryIndex = entryIndex;
	_LoadEntryIntoEditors(entryIndex);

	// Every way the entry selection can change - mouse click, the
	// previous/next/page shortcuts, anything else - routes through here
	// via fEntryList's SelectionMessage, so focusing the translation
	// editor here covers all of them at once: ready to type immediately
	// after picking the next string to translate.
	if (!fTranslationTextViews.empty()) {
		int32 activeTab = fTranslationTabView->Selection();
		if (activeTab < 0 || (size_t)activeTab >= fTranslationTextViews.size())
			activeTab = 0;
		BTextView* view = fTranslationTextViews[activeTab];
		view->MakeFocus(true);
		int32 length = view->TextLength();
		view->Select(length, length);
		view->ScrollToSelection();
	}
}


void
MainWindow::_AddReadOnlyTab(BTabView* tabView, std::vector<BTextView*>& list, const char* label,
	const BString& text)
{
	BTextView* textView = new BTextView(label);
	textView->SetText(text.String());
	textView->MakeEditable(false);
	textView->SetWordWrap(true);
	BScrollView* scroll = new BScrollView(label, textView, 0, false, true);
	BTab* tab = new BTab();
	tabView->AddTab(scroll, tab);
	tab->SetLabel(label);
	list.push_back(textView);
}


void
MainWindow::_AddEditableTab(BTabView* tabView, std::vector<BTextView*>& list, const char* label,
	const BString& text)
{
	EditableTextView* textView = new EditableTextView(label, BMessenger(this), fSpellChecker);
	textView->SetTextSilently(text.String());
	textView->SetWordWrap(true);
	BScrollView* scroll = new BScrollView(label, textView, 0, false, true);
	BTab* tab = new BTab();
	tabView->AddTab(scroll, tab);
	tab->SetLabel(label);
	list.push_back(textView);
}


void
MainWindow::_ClearEditors()
{
	while (fSourceTabView->CountTabs() > 0)
		delete fSourceTabView->RemoveTab(0);
	fSourceTextViews.clear();
	while (fTranslationTabView->CountTabs() > 0)
		delete fTranslationTabView->RemoveTab(0);
	fTranslationTextViews.clear();

	fPreviousView->SetText("");
	fContextView->SetText("");
	fCommentView->SetText("");
	fTranslatorCommentView->SetText("");
	fLineNumberView->SetText("");
}


void
MainWindow::_LoadEntryIntoEditors(int32 entryIndex)
{
	if (entryIndex < 0 || (size_t)entryIndex >= fPoFile.Entries().size()) {
		_ClearEditors();
		return;
	}

	POEntry& entry = fPoFile.Entries()[entryIndex];

	while (fSourceTabView->CountTabs() > 0)
		delete fSourceTabView->RemoveTab(0);
	fSourceTextViews.clear();
	_AddReadOnlyTab(fSourceTabView, fSourceTextViews, "msgid", entry.msgid);
	if (entry.HasPlural())
		_AddReadOnlyTab(fSourceTabView, fSourceTextViews, "msgid_plural", entry.msgidPlural);

	while (fTranslationTabView->CountTabs() > 0)
		delete fTranslationTabView->RemoveTab(0);
	fTranslationTextViews.clear();
	if (entry.HasPlural()) {
		for (size_t i = 0; i < entry.msgstr.size(); i++) {
			BString label("msgstr[");
			label << (int32)i << "]";
			_AddEditableTab(fTranslationTabView, fTranslationTextViews, label.String(),
				entry.msgstr[i]);
		}
	} else {
		_AddEditableTab(fTranslationTabView, fTranslationTextViews, "msgstr",
			entry.msgstr.empty() ? BString() : entry.msgstr[0]);
	}

	fSourceTabView->Select(0);

	fPreviousView->SetText(entry.previousMsgid.String());

	BString ctx;
	if (!entry.msgctxt.IsEmpty())
		ctx << "msgctxt: " << entry.msgctxt << "\n\n";
	for (size_t i = 0; i < entry.references.size(); i++)
		ctx << entry.references[i] << "\n";
	fContextView->SetText(ctx.String());

	fCommentView->SetText(entry.comment.String());
	fTranslatorCommentView->SetText(entry.tcomment.String());

	BString lineLabel("Line ");
	lineLabel << entry.lineNumber;
	fLineNumberView->SetText(lineLabel.String());

	_RunTMSearch(entry.msgid);
}


void
MainWindow::_PullCurrentEditorTextIntoModel()
{
	if (fCurrentEntryIndex < 0 || (size_t)fCurrentEntryIndex >= fPoFile.Entries().size())
		return;

	POEntry& entry = fPoFile.Entries()[fCurrentEntryIndex];
	bool changed = false;

	if (entry.HasPlural()) {
		for (size_t i = 0; i < fTranslationTextViews.size() && i < entry.msgstr.size(); i++) {
			BString text(fTranslationTextViews[i]->Text());
			if (text != entry.msgstr[i]) {
				entry.msgstr[i] = text;
				changed = true;
			}
		}
	} else if (!fTranslationTextViews.empty()) {
		BString text(fTranslationTextViews[0]->Text());
		if (entry.msgstr.empty())
			entry.msgstr.resize(1);
		if (text != entry.msgstr[0]) {
			entry.msgstr[0] = text;
			changed = true;
		}
	}

	if (changed) {
		if (entry.IsFuzzy()) {
			entry.SetFuzzy(false);
			entry.previousMsgctxt = "";
			entry.previousMsgid = "";
			entry.previousMsgidPlural = "";
		}
		_RefreshEntryItemState(fCurrentEntryIndex);

		if (!entry.HasPlural() && entry.IsTranslated())
			_StoreCurrentTranslationInTM(entry.msgid, entry.msgstr[0]);
	}
}


void
MainWindow::_RefreshEntryItemState(int32 entryIndex)
{
	int32 row = _RowForEntryIndex(entryIndex);
	if (row < 0)
		return;
	EntryItem* item = static_cast<EntryItem*>(fEntryList->ItemAt(row));
	if (item == NULL)
		return;
	item->SetState(fPoFile.Entries()[entryIndex].State());
	fEntryList->InvalidateItem(row);
	_UpdateStatusBar();
}


void
MainWindow::_GoToEntry(int32 delta)
{
	int32 row = fEntryList->CurrentSelection();
	if (row < 0)
		return;
	int32 newRow = row + delta;
	if (newRow < 0)
		newRow = 0;
	if (newRow >= fEntryList->CountItems())
		newRow = fEntryList->CountItems() - 1;
	if (newRow != row) {
		fEntryList->Select(newRow);
		fEntryList->ScrollToSelection();
	}
}


int32
MainWindow::_VisibleEntryCount() const
{
	int32 count = fEntryList->CountItems();
	if (count == 0)
		return 1;

	// Page size tracks however many rows actually fit in the list right
	// now (so it scales with window size / font size), rather than a
	// constant - found via the items under the view's top and bottom
	// edges, not by assuming a fixed row height.
	int32 topIndex = fEntryList->IndexOf(BPoint(2, 2));
	if (topIndex < 0)
		topIndex = 0;

	float bottom = fEntryList->Bounds().Height() - 2;
	int32 bottomIndex = fEntryList->IndexOf(BPoint(2, bottom));
	if (bottomIndex < 0)
		bottomIndex = count - 1;

	int32 visible = bottomIndex - topIndex + 1;
	return visible > 0 ? visible : 1;
}


void
MainWindow::_GoToNextNeedingWork()
{
	int32 row = fEntryList->CurrentSelection();
	int32 count = fEntryList->CountItems();
	if (count == 0)
		return;
	if (row < 0)
		row = -1;
	for (int32 i = 1; i <= count; i++) {
		int32 candidate = (row + i) % count;
		EntryItem* item = static_cast<EntryItem*>(fEntryList->ItemAt(candidate));
		if (item != NULL
				&& (item->State() == kStateUntranslated || item->State() == kStateFuzzy)) {
			fEntryList->Select(candidate);
			fEntryList->ScrollToSelection();
			return;
		}
	}
}


void
MainWindow::_ToggleFuzzy()
{
	if (fCurrentEntryIndex < 0)
		return;
	_PullCurrentEditorTextIntoModel();
	POEntry& entry = fPoFile.Entries()[fCurrentEntryIndex];
	entry.SetFuzzy(!entry.IsFuzzy());
	fDirty = true;
	_RefreshEntryItemState(fCurrentEntryIndex);
	_UpdateTitle();
}


void
MainWindow::_CopyFromSource()
{
	if (fCurrentEntryIndex < 0 || fTranslationTextViews.empty())
		return;
	int32 transIdx = fTranslationTabView->Selection();
	if (transIdx < 0 || (size_t)transIdx >= fTranslationTextViews.size())
		transIdx = 0;
	int32 srcIdx = (fSourceTextViews.size() > 1 && transIdx > 0) ? 1 : 0;
	if ((size_t)srcIdx >= fSourceTextViews.size())
		srcIdx = 0;
	fTranslationTextViews[transIdx]->SetText(fSourceTextViews[srcIdx]->Text());
	fDirty = true;
	_UpdateTitle();
}


void
MainWindow::_CompileMo()
{
	if (!fHasFile || fCurrentPath.IsEmpty())
		return;
	_Save(false);

	BString moPath(fCurrentPath);
	int32 dot = moPath.FindLast('.');
	if (dot >= 0)
		moPath.Truncate(dot);
	moPath << ".mo";

	BString report;
	bool ok = POFile::CompileMo(fCurrentPath.String(), moPath.String(), report);
	BString text = ok ? "Compiled .mo successfully." : report;
	(new BAlert(".mo", text.String(), "OK"))->Go();
}


void
MainWindow::_ShowPoProperties()
{
	if (!fHasFile)
		return;
	(new POMetadataWindow(fPoFile.Metadata(), BMessenger(this)))->Show();
}


void
MainWindow::_ShowPoHeader()
{
	if (!fHasFile)
		return;
	(new HeaderWindow(fPoFile.HeaderComment(), BMessenger(this)))->Show();
}


void
MainWindow::_ShowTranslatorComment()
{
	if (!fHasFile || fCurrentEntryIndex < 0)
		return;
	POEntry& entry = fPoFile.Entries()[fCurrentEntryIndex];
	(new TranslatorCommentWindow(entry.tcomment, fCurrentEntryIndex, BMessenger(this)))->Show();
}


void
MainWindow::_ShowFindSource()
{
	if (!fHasFile)
		return;
	fFindMatchEntry = -1;
	(new FindReplaceWindow(false, BMessenger(this)))->Show();
}


void
MainWindow::_ShowFindReplaceTranslation()
{
	if (!fHasFile)
		return;
	fFindMatchEntry = -1;
	(new FindReplaceWindow(true, BMessenger(this)))->Show();
}


void
MainWindow::_HandleFindNext(BMessage* message)
{
	BString query;
	bool caseSensitive = false;
	bool searchSource = false;
	message->FindString("query", &query);
	message->FindBool("caseSensitive", &caseSensitive);
	message->FindBool("searchSource", &searchSource);

	BMessenger replyTo;
	message->FindMessenger("replyTo", &replyTo);

	if (query.IsEmpty() || !fHasFile) {
		BMessage reply('fnrs');
		reply.AddBool("found", false);
		replyTo.SendMessage(&reply);
		return;
	}

	_PullCurrentEditorTextIntoModel();

	BString needle = query;
	if (!caseSensitive)
		needle.ToLower();

	int32 count = (int32)fPoFile.Entries().size();
	int32 startRow = fEntryList->CurrentSelection();
	int32 startEntry = (startRow >= 0) ? fVisibleEntries[startRow] : -1;

	for (int32 step = 1; step <= count; step++) {
		int32 candidate = (startEntry + step) % count;
		if (candidate < 0)
			candidate += count;
		POEntry& entry = fPoFile.Entries()[candidate];

		BString haystack = searchSource ? entry.msgid
			: (entry.msgstr.empty() ? BString() : entry.msgstr[0]);
		BString compareHaystack = haystack;
		if (!caseSensitive)
			compareHaystack.ToLower();

		int32 matchPos = compareHaystack.FindFirst(needle);
		if (matchPos >= 0) {
			int32 row = _RowForEntryIndex(candidate);
			if (row < 0) {
				// entry filtered out of current view; skip it
				continue;
			}
			fEntryList->Select(row);
			fEntryList->ScrollToSelection();

			fFindMatchEntry = candidate;
			fFindMatchTab = 0;
			fFindMatchStart = matchPos;
			fFindMatchLength = query.Length();
			fFindInSource = searchSource;

			BTextView* view = searchSource
				? (fSourceTextViews.empty() ? NULL : fSourceTextViews[0])
				: (fTranslationTextViews.empty() ? NULL : fTranslationTextViews[0]);
			if (view != NULL) {
				view->Select(matchPos, matchPos + fFindMatchLength);
				view->ScrollToOffset(matchPos);
				view->MakeFocus(true);
			}

			BMessage reply('fnrs');
			reply.AddBool("found", true);
			replyTo.SendMessage(&reply);
			return;
		}
	}

	BMessage reply('fnrs');
	reply.AddBool("found", false);
	replyTo.SendMessage(&reply);
}


void
MainWindow::_HandleReplace(BMessage* message)
{
	BString replacement;
	message->FindString("replacement", &replacement);

	if (fFindMatchEntry >= 0 && !fFindInSource
			&& (size_t)fFindMatchEntry < fPoFile.Entries().size()) {
		POEntry& entry = fPoFile.Entries()[fFindMatchEntry];
		if (!entry.msgstr.empty()) {
			BString text = entry.msgstr[0];
			if (fFindMatchStart >= 0 && fFindMatchStart + fFindMatchLength <= text.Length()) {
				BString updated(text.String(), fFindMatchStart);
				updated << replacement;
				updated << (text.String() + fFindMatchStart + fFindMatchLength);
				entry.msgstr[0] = updated;
				fDirty = true;
				if (fFindMatchEntry == fCurrentEntryIndex && !fTranslationTextViews.empty())
					fTranslationTextViews[0]->SetText(updated.String());
				_RefreshEntryItemState(fFindMatchEntry);
				_UpdateTitle();
			}
		}
		fFindMatchEntry = -1;
	}

	_HandleFindNext(message);
}


std::vector<POEntryState>
MainWindow::_VisibleSortStates() const
{
	// Only the states currently visible in the View menu's own filters make
	// sense to offer for reordering - a hidden state's position wouldn't be
	// observable anyway.
	std::vector<POEntryState> fullOrder = fConfig.SortStateOrder();
	std::vector<POEntryState> visibleOrder;
	for (size_t i = 0; i < fullOrder.size(); i++) {
		POEntryState state = fullOrder[i];
		bool visible = false;
		switch (state) {
			case kStateUntranslated: visible = fConfig.ShowUntranslated(); break;
			case kStateFuzzy: visible = fConfig.ShowFuzzy(); break;
			case kStateTranslated: visible = fConfig.ShowTranslated(); break;
			case kStateObsolete: visible = fConfig.ShowObsolete(); break;
		}
		if (visible)
			visibleOrder.push_back(state);
	}
	return visibleOrder;
}


void
MainWindow::_RebuildSortMenu()
{
	// BMenuItem has no SetSubmenu() - the only way to swap which menu is
	// attached to "Sort" is to remove/delete the old item (which also
	// deletes the BMenu it owned) and build a fresh one.
	BMenu* parent = fSortItem->Menu();
	int32 index = parent != NULL ? parent->IndexOf(fSortItem) : -1;
	if (parent != NULL)
		parent->RemoveItem(fSortItem);
	delete fSortItem;

	bool enabled = fConfig.SortByStateEnabled();
	BMenu* submenu = enabled
		? BuildEnabledSortMenu(_VisibleSortStates(), BMessenger(this))
		: BuildDisabledSortMenu();

	fSortItem = new BMenuItem(submenu, new BMessage(kMsgSortToggle));
	fSortItem->SetMarked(enabled);
	if (parent != NULL)
		parent->AddItem(fSortItem, index);
}


void
MainWindow::_HandleSortToggle(BMessage* message)
{
	fConfig.SetSortByStateEnabled(!fConfig.SortByStateEnabled());
	fConfig.Save();
	_RebuildSortMenu();
	_ReloadEntryList();
}


void
MainWindow::_HandleSortMove(BMessage* message)
{
	int32 stateInt, direction;
	if (message->FindInt32("state", &stateInt) != B_OK
			|| message->FindInt32("direction", &direction) != B_OK) {
		return;
	}
	POEntryState state = (POEntryState)stateInt;

	// Swap within the currently-visible subsequence (what the user actually
	// sees ranked in the menu), then merge back into the full 4-state
	// preference, keeping any hidden states' relative order and appending
	// them after - so they slot back in predictably if that filter is
	// re-enabled later.
	std::vector<POEntryState> visible = _VisibleSortStates();
	std::vector<POEntryState>::iterator it = std::find(visible.begin(), visible.end(), state);
	if (it == visible.end())
		return;
	size_t index = it - visible.begin();

	if (direction < 0) {
		if (index == 0)
			return;
		std::swap(visible[index], visible[index - 1]);
	} else {
		if (index + 1 >= visible.size())
			return;
		std::swap(visible[index], visible[index + 1]);
	}

	std::vector<POEntryState> fullOrder = fConfig.SortStateOrder();
	std::vector<POEntryState> merged = visible;
	for (size_t i = 0; i < fullOrder.size(); i++) {
		POEntryState s = fullOrder[i];
		if (std::find(visible.begin(), visible.end(), s) == visible.end())
			merged.push_back(s);
	}

	fConfig.SetSortStateOrder(merged);
	fConfig.Save();

	_RebuildSortMenu();
	if (fConfig.SortByStateEnabled())
		_ReloadEntryList();
}


void
MainWindow::_ToggleTranslatePanel()
{
	if (fTranslateAnimRunner != NULL) {
		delete fTranslateAnimRunner;
		fTranslateAnimRunner = NULL;
	}

	fTranslatePanelOpening = !fTranslatePanelOpen;
	fTranslateAnimStep = 0;
	fTranslatePanelItem->SetMarked(fTranslatePanelOpening);

	if (fTranslatePanelOpening) {
		// Pre-fill the field to translate with the current selection in
		// the active *source* tab (msgid/msgid_plural), matching HaiPO:
		// you're translating from the original text, not from whatever
		// partial draft you already have in the translation field.
		int32 activeSrcTab = fSourceTabView->Selection();
		if (activeSrcTab >= 0 && (size_t)activeSrcTab < fSourceTextViews.size()) {
			BTextView* view = fSourceTextViews[activeSrcTab];
			int32 selStart, selEnd;
			view->GetSelection(&selStart, &selEnd);
			if (selEnd > selStart) {
				BString selected(view->Text() + selStart, selEnd - selStart);
				fTranslateSourceView->SetText(selected.String());
			}
		}
	}

	fTranslateAnimRunner = new BMessageRunner(BMessenger(this), new BMessage('tAnm'), 15000,
		kTranslateAnimSteps);
}


void
MainWindow::_AdvanceTranslatePanelAnimation()
{
	fTranslateAnimStep++;
	float progress = (float)fTranslateAnimStep / kTranslateAnimSteps;
	if (progress > 1.0f)
		progress = 1.0f;

	float height = fTranslatePanelOpening ? kTranslatePanelHeight * progress
		: kTranslatePanelHeight * (1.0f - progress);

	fTranslatePanel->SetExplicitMinSize(BSize(B_SIZE_UNSET, height));
	fTranslatePanel->SetExplicitMaxSize(BSize(B_SIZE_UNSET, height));
	fTranslatePanel->SetExplicitPreferredSize(BSize(B_SIZE_UNSET, height));
	fTranslatePanel->InvalidateLayout();

	if (fTranslateAnimStep >= kTranslateAnimSteps) {
		fTranslatePanelOpen = fTranslatePanelOpening;
		delete fTranslateAnimRunner;
		fTranslateAnimRunner = NULL;
	}
}


void
MainWindow::_RunTranslation()
{
	TranslateTask* task = new TranslateTask();
	task->target = BMessenger(this);
	task->text = fTranslateSourceView->Text();
	task->sourceLanguage = fTranslateSrcLangField->Text();
	task->targetLanguage = fTranslateDstLangField->Text();
	task->engineId = fConfig.TranslationEngineId();
	task->server = fConfig.EngineSetting(task->engineId, "server", "http://127.0.0.1:5000");
	task->apiKey = fConfig.EngineSetting(task->engineId, "apikey", "");

	fConfig.SetTranslationSourceLanguage(task->sourceLanguage);
	fConfig.SetTranslationTargetLanguage(task->targetLanguage);
	fConfig.Save();

	fTranslateTargetView->SetText("Translating" B_UTF8_ELLIPSIS);

	thread_id thread = spawn_thread(_TranslateThreadEntry, "pocompanion-translate",
		B_LOW_PRIORITY, task);
	if (thread >= 0)
		resume_thread(thread);
	else
		delete task;
}


int32
MainWindow::_TranslateThreadEntry(void* data)
{
	TranslateTask* task = (TranslateTask*)data;

	// Only one engine exists today; a real registry would switch on
	// task->engineId here once a second engine is added.
	LibreTranslateEngine engine(task->server, task->apiKey);

	BString result, error;
	status_t status = engine.Translate(task->text, task->sourceLanguage, task->targetLanguage,
		result, error);

	BMessage done(kMsgTranslationDone);
	done.AddBool("ok", status == B_OK);
	done.AddString("result", result);
	done.AddString("error", error);
	task->target.SendMessage(&done);

	delete task;
	return 0;
}


void
MainWindow::_HandleTranslationDone(BMessage* message)
{
	bool ok = false;
	BString result, error;
	message->FindBool("ok", &ok);
	message->FindString("result", &result);
	message->FindString("error", &error);
	fTranslateTargetView->SetText(ok ? result.String() : error.String());
}


void
MainWindow::_HandleSaveTranslationSettings(BMessage* message)
{
	BString engineId;
	if (message->FindString("engineId", &engineId) == B_OK)
		fConfig.SetTranslationEngineId(engineId);

	BString id, value;
	for (int32 i = 0; message->FindString("engineId_for_server", i, &id) == B_OK; i++) {
		if (message->FindString("server", i, &value) == B_OK)
			fConfig.SetEngineSetting(id, "server", value);
	}
	for (int32 i = 0; message->FindString("engineId_for_apikey", i, &id) == B_OK; i++) {
		if (message->FindString("apikey", i, &value) == B_OK)
			fConfig.SetEngineSetting(id, "apikey", value);
	}

	fConfig.Save();
}


void
MainWindow::_RebuildRemoteTM()
{
	delete fRemoteTM;
	fRemoteTM = NULL;

	BString providerId = fConfig.TMProviderId();
	if (providerId == "weblate") {
		fRemoteTM = new WeblateTranslationMemory(
			fConfig.TMProviderSetting("weblate", "server", ""),
			fConfig.TMProviderSetting("weblate", "token", ""));
	} else if (providerId == "crowdin") {
		fRemoteTM = new CrowdinTranslationMemory(
			fConfig.TMProviderSetting("crowdin", "token", ""),
			fConfig.TMProviderSetting("crowdin", "tmids", ""),
			fConfig.TMProviderSetting("crowdin", "writetmid", ""));
	}
}


void
MainWindow::_RunTMSearch(const BString& sourceText)
{
	fTMListView->MakeEmpty();
	fTMPreviewView->SetText("");
	fTMCurrentMatches.clear();
	fTMSearchGeneration++;

	if (!fConfig.TranslationMemoryEnabled() || sourceText.IsEmpty() || fLocalTM == NULL)
		return;

	BString sourceLang = fConfig.TMSourceLanguage();
	BString targetLang = fPoFile.MetadataValue("Language", "");
	if (targetLang.IsEmpty())
		return;

	std::vector<TMMatch> matches;
	BString error;
	fLocalTM->Search(sourceText, sourceLang, targetLang, 20, matches, error);
	for (size_t i = 0; i < matches.size(); i++) {
		fTMCurrentMatches.push_back(matches[i]);
		fTMListView->AddItem(new TMSuggestionItem(matches[i].score, matches[i].target));
	}

	if (fRemoteTM != NULL) {
		BString providerId = fConfig.TMProviderId();

		TMSearchTask* task = new TMSearchTask();
		task->target = BMessenger(this);
		task->sourceText = sourceText;
		task->sourceLanguage = sourceLang;
		task->targetLanguage = targetLang;
		task->providerId = providerId;
		task->generation = fTMSearchGeneration;
		if (providerId == "weblate") {
			task->providerServer = fConfig.TMProviderSetting("weblate", "server", "");
			task->providerToken = fConfig.TMProviderSetting("weblate", "token", "");
		} else if (providerId == "crowdin") {
			task->providerToken = fConfig.TMProviderSetting("crowdin", "token", "");
			task->providerTmIds = fConfig.TMProviderSetting("crowdin", "tmids", "");
		}

		thread_id thread = spawn_thread(_TMSearchThreadEntry, "pocompanion-tmsearch",
			B_LOW_PRIORITY, task);
		if (thread >= 0)
			resume_thread(thread);
		else
			delete task;
	}
}


int32
MainWindow::_TMSearchThreadEntry(void* data)
{
	TMSearchTask* task = (TMSearchTask*)data;

	TranslationMemory* provider = NULL;
	if (task->providerId == "weblate")
		provider = new WeblateTranslationMemory(task->providerServer, task->providerToken);
	else if (task->providerId == "crowdin")
		provider = new CrowdinTranslationMemory(task->providerToken, task->providerTmIds, "");

	BMessage done(kMsgTMSearchDone);
	done.AddInt32("generation", task->generation);

	if (provider != NULL) {
		std::vector<TMMatch> matches;
		BString error;
		if (provider->Search(task->sourceText, task->sourceLanguage, task->targetLanguage, 20,
				matches, error)) {
			for (size_t i = 0; i < matches.size(); i++) {
				done.AddString("source", matches[i].source);
				done.AddString("target", matches[i].target);
				done.AddFloat("score", matches[i].score);
			}
		}
		delete provider;
	}

	task->target.SendMessage(&done);
	delete task;
	return 0;
}


void
MainWindow::_HandleTMSearchDone(BMessage* message)
{
	int32 generation = -1;
	message->FindInt32("generation", &generation);
	if (generation != fTMSearchGeneration)
		return;

	BString source, target;
	for (int32 i = 0; message->FindString("target", i, &target) == B_OK; i++) {
		message->FindString("source", i, &source);
		float score = 0;
		message->FindFloat("score", i, &score);

		TMMatch match;
		match.source = source;
		match.target = target;
		match.score = score;
		fTMCurrentMatches.push_back(match);
		fTMListView->AddItem(new TMSuggestionItem(score, target));
	}
}


void
MainWindow::_HandleTMSuggestionPreview()
{
	int32 index = fTMListView->CurrentSelection();
	if (index < 0 || (size_t)index >= fTMCurrentMatches.size()) {
		fTMPreviewView->SetText("");
		return;
	}
	fTMPreviewView->SetText(fTMCurrentMatches[index].target.String());
}


void
MainWindow::_HandleTMSuggestionChosen(BMessage* message)
{
	// Either a BListView double-click invocation (which carries the
	// invoked row's "index") or a Ctrl+Shift+digit shortcut from the
	// translation editor (which sets "index" explicitly) - fall back to
	// the list's own current selection if neither is present.
	int32 index = -1;
	if (message == NULL || message->FindInt32("index", &index) != B_OK)
		index = fTMListView->CurrentSelection();

	if (index < 0 || (size_t)index >= fTMCurrentMatches.size())
		return;
	if (fTranslationTextViews.empty())
		return;

	int32 activeTab = fTranslationTabView->Selection();
	if (activeTab < 0 || (size_t)activeTab >= fTranslationTextViews.size())
		activeTab = 0;

	fTranslationTextViews[activeTab]->SetText(fTMCurrentMatches[index].target.String());
	_PullCurrentEditorTextIntoModel();

	fTMListView->Select(index);
	fTMPreviewView->SetText(fTMCurrentMatches[index].target.String());
}


void
MainWindow::_StoreCurrentTranslationInTM(const BString& sourceText, const BString& targetText)
{
	if (!fConfig.TranslationMemoryEnabled() || fLocalTM == NULL)
		return;
	if (sourceText.IsEmpty() || targetText.IsEmpty())
		return;

	BString sourceLang = fConfig.TMSourceLanguage();
	BString targetLang = fPoFile.MetadataValue("Language", "");
	if (targetLang.IsEmpty())
		return;

	BString error;
	fLocalTM->Store(sourceText, targetText, sourceLang, targetLang, error);

	if (fRemoteTM != NULL) {
		BString providerId = fConfig.TMProviderId();

		TMStoreTask* task = new TMStoreTask();
		task->providerId = providerId;
		task->sourceText = sourceText;
		task->targetText = targetText;
		task->sourceLang = sourceLang;
		task->targetLang = targetLang;
		if (providerId == "weblate") {
			task->providerServer = fConfig.TMProviderSetting("weblate", "server", "");
			task->providerToken = fConfig.TMProviderSetting("weblate", "token", "");
		} else if (providerId == "crowdin") {
			task->providerToken = fConfig.TMProviderSetting("crowdin", "token", "");
			task->providerWriteTmId = fConfig.TMProviderSetting("crowdin", "writetmid", "");
		}

		thread_id thread = spawn_thread(TMStoreThreadEntry, "pocompanion-tmstore",
			B_LOW_PRIORITY, task);
		if (thread >= 0)
			resume_thread(thread);
		else
			delete task;
	}
}


void
MainWindow::_HandleTMDeleteSuggestion(BMessage* message)
{
	int32 index = -1;
	if (message == NULL || message->FindInt32("index", &index) != B_OK)
		index = fTMListView->CurrentSelection();
	if (index < 0 || (size_t)index >= fTMCurrentMatches.size())
		return;

	TMMatch match = fTMCurrentMatches[index];
	BString sourceLang = fConfig.TMSourceLanguage();
	BString targetLang = fPoFile.MetadataValue("Language", "");

	if (fLocalTM != NULL && !targetLang.IsEmpty()) {
		BString error;
		fLocalTM->Delete(match.source, sourceLang, targetLang, error);
	}

	if (fRemoteTM != NULL && !targetLang.IsEmpty()) {
		BString providerId = fConfig.TMProviderId();

		TMDeleteTask* task = new TMDeleteTask();
		task->providerId = providerId;
		task->sourceText = match.source;
		task->sourceLang = sourceLang;
		task->targetLang = targetLang;
		if (providerId == "weblate") {
			task->providerServer = fConfig.TMProviderSetting("weblate", "server", "");
			task->providerToken = fConfig.TMProviderSetting("weblate", "token", "");
		} else if (providerId == "crowdin") {
			task->providerToken = fConfig.TMProviderSetting("crowdin", "token", "");
			task->providerWriteTmId = fConfig.TMProviderSetting("crowdin", "writetmid", "");
		}

		thread_id thread = spawn_thread(TMDeleteThreadEntry, "pocompanion-tmdelete",
			B_LOW_PRIORITY, task);
		if (thread >= 0)
			resume_thread(thread);
		else
			delete task;
	}

	delete fTMListView->RemoveItem(index);
	fTMCurrentMatches.erase(fTMCurrentMatches.begin() + index);
	fTMPreviewView->SetText("");
}


void
MainWindow::_SeedTMFromFile()
{
	// A freshly opened file's own already-translated entries are often
	// the single most useful source of matches for the entries still
	// left to do (repeated UI strings, boilerplate, etc.) - without this,
	// the local TM would stay empty until the user re-types something
	// that was already translated before, which defeats the point for
	// anyone opening a mostly-done file. This only touches the always-on
	// local store (never the remote provider - bulk-firing a network
	// write per entry on every file open would be both slow and rude to
	// whatever server is on the other end).
	if (!fConfig.TranslationMemoryEnabled() || fLocalTM == NULL)
		return;

	BString sourceLang = fConfig.TMSourceLanguage();
	BString targetLang = fPoFile.MetadataValue("Language", "");
	if (targetLang.IsEmpty())
		return;

	const std::vector<POEntry>& entries = fPoFile.Entries();
	for (size_t i = 0; i < entries.size(); i++) {
		const POEntry& entry = entries[i];
		if (entry.obsolete || entry.HasPlural() || entry.IsFuzzy() || !entry.IsTranslated())
			continue;

		BString error;
		fLocalTM->Store(entry.msgid, entry.msgstr[0], sourceLang, targetLang, error);
	}
}


void
MainWindow::_HandleSaveTranslationMemorySettings(BMessage* message)
{
	bool enabled = false;
	if (message->FindBool("enabled", &enabled) == B_OK)
		fConfig.SetTranslationMemoryEnabled(enabled);

	BString srcLang;
	if (message->FindString("srclang", &srcLang) == B_OK)
		fConfig.SetTMSourceLanguage(srcLang);

	int32 threshold;
	if (message->FindInt32("threshold", &threshold) == B_OK)
		fConfig.SetTMMatchThreshold(threshold);

	BString provider;
	if (message->FindString("provider", &provider) == B_OK)
		fConfig.SetTMProviderId(provider);

	BString providerId, key, value;
	for (int32 i = 0; message->FindString("tm_provider", i, &providerId) == B_OK; i++) {
		message->FindString("tm_key", i, &key);
		message->FindString("tm_value", i, &value);
		fConfig.SetTMProviderSetting(providerId, key.String(), value);
	}

	fConfig.Save();

	delete fLocalTM;
	fLocalTM = new SqliteTranslationMemory(fConfig.TMMatchThreshold());
	_RebuildRemoteTM();
}
