#ifndef POCOMPANION_MAINWINDOW_H
#define POCOMPANION_MAINWINDOW_H

#include <Window.h>
#include <FilePanel.h>
#include <Messenger.h>
#include <MenuBar.h>
#include <Menu.h>
#include <MenuItem.h>
#include <TabView.h>
#include <TextView.h>
#include <StatusBar.h>
#include <StringView.h>
#include <MessageRunner.h>
#include <MessageFilter.h>
#include <TextControl.h>
#include <Button.h>
#include <ListView.h>

#include <vector>

#include "POFile.h"
#include "Config.h"
#include "PluralForms.h"
#include "EntryListView.h"
#include "TranslationMemory.h"

class SpellChecker;
class SqliteTranslationMemory;

class MainWindow : public BWindow {
public:
	MainWindow();
	virtual ~MainWindow();

	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
	virtual void MenusBeginning();

	void OpenFile(const char* path);

private:
	void _BuildMenuBar();
	void _BuildLayout();
	BView* _BuildTranslatePanel();
	void _PopulateRecentMenu();

	void _OpenPanel();
	void _SavePanel();
	void _DoOpen(const char* path);
	bool _Save(bool saveAs, const char* newPath = NULL);
	void _Close();
	void _UpdateTitle();
	void _UpdateWindowEnabled(bool hasFile);
	void _UpdateMenuChecks();

	void _ReloadEntryList();
	bool _PassesFilter(const POEntry& entry) const;
	void _SelectEntryByIndex(int32 entryIndex);
	void _PullCurrentEditorTextIntoModel();
	void _LoadEntryIntoEditors(int32 entryIndex);
	void _ClearEditors();
	void _RefreshEntryItemState(int32 entryIndex);
	int32 _RowForEntryIndex(int32 entryIndex) const;
	void _AddReadOnlyTab(BTabView* tabView, std::vector<BTextView*>& list, const char* label,
		const BString& text);
	void _AddEditableTab(BTabView* tabView, std::vector<BTextView*>& list, const char* label,
		const BString& text);

	void _GoToEntry(int32 delta);
	int32 _VisibleEntryCount() const;
	void _GoToNextNeedingWork();
	void _ToggleFuzzy();
	void _CopyFromSource();
	void _CompileMo();
	void _EnsureTranslatorProfile();
	void _UpdateStatusBar();

	void _ShowPoProperties();
	void _ShowPoHeader();
	void _ShowTranslatorComment();
	void _ShowFindSource();
	void _ShowFindReplaceTranslation();

	void _HandleFindNext(BMessage* message);
	void _HandleReplace(BMessage* message);

	void _RebuildSortMenu();
	std::vector<POEntryState> _VisibleSortStates() const;
	void _HandleSortToggle(BMessage* message);
	void _HandleSortMove(BMessage* message);

	void _ToggleTranslatePanel();
	void _AdvanceTranslatePanelAnimation();
	void _RunTranslation();
	void _HandleTranslationDone(BMessage* message);
	void _HandleSaveTranslationSettings(BMessage* message);
	static int32 _TranslateThreadEntry(void* data);

	BView* _BuildTMPanel();
	void _RebuildRemoteTM();
	void _RunTMSearch(const BString& sourceText);
	static int32 _TMSearchThreadEntry(void* data);
	void _HandleTMSearchDone(BMessage* message);
	void _HandleTMSuggestionPreview();
	void _HandleTMSuggestionChosen(BMessage* message);
	void _HandleTMDeleteSuggestion(BMessage* message);
	static filter_result _TMSuggestionShortcutFilter(BMessage* message, BHandler** target,
		BMessageFilter* filter);
	void _StoreCurrentTranslationInTM(const BString& sourceText, const BString& targetText);
	void _SeedTMFromFile();
	void _HandleSaveTranslationMemorySettings(BMessage* message);

	BString _BackupPath() const;
	void _WriteBackup();
	void _RemoveBackup(const BString& path);

	static int32 _ValidateThreadEntry(void* data);

	POFile fPoFile;
	Config fConfig;
	PluralForms fPluralForms;
	SpellChecker* fSpellChecker;
	SqliteTranslationMemory* fLocalTM;
	TranslationMemory* fRemoteTM;		// NULL when no remote provider is configured
	int32 fTMSearchGeneration;
	std::vector<TMMatch> fTMCurrentMatches;

	BString fCurrentPath;
	bool fHasFile;
	bool fDirty;
	int32 fCurrentEntryIndex;
	std::vector<int32> fVisibleEntries;

	BFilePanel* fOpenPanel;
	BFilePanel* fSavePanel;
	BMessageRunner* fPulseRunner;

	BMenuBar* fMenuBar;
	BMenu* fRecentMenu;
	BMenuItem* fFuzzyFilterItem;
	BMenuItem* fUntranslatedFilterItem;
	BMenuItem* fTranslatedFilterItem;
	BMenuItem* fObsoleteFilterItem;
	BMenuItem* fSortItem;
	BMenuItem* fTranslatePanelItem;
	std::vector<BMenuItem*> fFileDependentItems;

	EntryListView* fEntryList;

	BTabView* fSourceTabView;
	BTabView* fTranslationTabView;
	std::vector<BTextView*> fSourceTextViews;
	std::vector<BTextView*> fTranslationTextViews;

	BTabView* fInfoTabView;
	BTextView* fPreviousView;
	BTextView* fContextView;
	BTextView* fCommentView;
	BTextView* fTranslatorCommentView;
	BListView* fTMListView;
	BTextView* fTMPreviewView;

	BStringView* fLineNumberView;
	BStatusBar* fProgressBar;
	BStringView* fStatusView;

	// current find/replace match, so "Replace" knows what to substitute
	int32 fFindMatchEntry;
	int32 fFindMatchTab;
	int32 fFindMatchStart;
	int32 fFindMatchLength;
	bool fFindInSource;

	// Sliding translation assistant panel (Ctrl+Shift+T)
	BView* fTranslatePanel;
	BTextControl* fTranslateSrcLangField;
	BTextControl* fTranslateDstLangField;
	BTextView* fTranslateSourceView;
	BTextView* fTranslateTargetView;
	BButton* fTranslateButton;
	bool fTranslatePanelOpen;
	bool fTranslatePanelOpening;
	int32 fTranslateAnimStep;
	BMessageRunner* fTranslateAnimRunner;
};

#endif // POCOMPANION_MAINWINDOW_H
