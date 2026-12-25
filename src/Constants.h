#ifndef POCOMPANION_CONSTANTS_H
#define POCOMPANION_CONSTANTS_H

#include <SupportDefs.h>

inline constexpr const char* kAppSignature = "application/x-vnd.POCompanion-POCompanion";
inline constexpr const char* kAppName = "POCompanion";
inline constexpr const char* kAppVersion = "1.1";
inline constexpr const char* kPoMimeType = "text/x-gettext-translation";
inline constexpr const char* kPotMimeType = "text/x-gettext-translation-template";
inline constexpr const char* kSettingsDirName = "POCompanion";
inline constexpr const char* kSettingsFileName = "config.ini";

enum {
	// File menu
	kMsgOpen = 'fOpn',
	kMsgOpenRecent = 'fOrc',
	kMsgSave = 'fSav',
	kMsgSaveAs = 'fSvA',
	kMsgSaveAsResult = 'fSvR',
	kMsgClose = 'fCls',

	// Translation menu
	kMsgCopyFromSource = 'tCfs',
	kMsgEditTranslatorComment = 'tEtc',
	kMsgDoneAndNext = 'tDan',
	kMsgToggleFuzzy = 'tTfz',
	kMsgPreviousEntry = 'tPrv',
	kMsgNextEntry = 'tNxt',
	kMsgPageUpEntry = 'tPgU',
	kMsgPageDownEntry = 'tPgD',
	kMsgPoProperties = 'tPrp',
	kMsgPoHeader = 'tHdr',
	kMsgCompileMo = 'tCmo',
	kMsgFindSource = 'tFSr',
	kMsgFindReplaceTranslation = 'tFRt',

	// View menu (state filters)
	kMsgToggleFuzzyFilter = 'vFuz',
	kMsgToggleUntranslatedFilter = 'vUnt',
	kMsgToggleTranslatedFilter = 'vTra',
	kMsgToggleObsoleteFilter = 'vObs',

	// "Sort" submenu (two static BMenus of plain BMenuItems, swapped onto
	// the "Sort" item depending on its flag - see SortOrderWindow.h)
	kMsgSortToggle = 'srTg',
	kMsgSortMove = 'srMv',

	// Settings menu
	kMsgGeneralSettings = 'sGen',
	kMsgUserSettings = 'sUsr',
	kMsgSpellcheckSettings = 'sSpl',
	kMsgTranslationSettings = 'sTrn',
	kMsgTranslationMemorySettings = 'sTme',

	// About menu
	kMsgHelp = 'aHlp',
	kMsgAbout = 'aAbt',

	// Entry list / tabs
	kMsgEntrySelected = 'eSel',
	kMsgEntryInvoked = 'eInv',
	kMsgSourceTabSelected = 'eSts',
	kMsgTranslationTabSelected = 'eTts',
	kMsgInfoTabSelected = 'eIts',
	kMsgTranslationChanged = 'eTch',

	// Background work results, posted back to MainWindow
	kMsgBackupSaved = 'bkSv',
	kMsgValidationResult = 'vlRs',
	kMsgMoCompiled = 'moCp',

	// Find/Replace window
	kMsgFindNext = 'frFn',
	kMsgReplace = 'frRp',
	kMsgFindRepClosed = 'frCl',

	// PO metadata window
	kMsgSaveMetadata = 'pmSv',

	// PO header window
	kMsgSaveHeader = 'phSv',

	// Translator comment window
	kMsgSaveTranslatorComment = 'tcSv',

	// POT chooser
	kMsgPotLanguageChosen = 'ptLc',
	kMsgPotCharsetChosen = 'ptCc',
	kMsgPotBuild = 'ptBl',

	// User profile window
	kMsgAddLanguage = 'upAl',
	kMsgRemoveLanguage = 'upRl',
	kMsgSaveProfile = 'upSv',

	// Settings window
	kMsgSaveGeneralSettings = 'sgSv',
	kMsgSaveSpellcheckSettings = 'ssSv',
	kMsgSaveTranslationSettings = 'stSv',
	kMsgSaveTranslationMemorySettings = 'tmSv',

	// Translation memory suggestions panel
	kMsgTMSearchDone = 'tmSd',
	kMsgTMSuggestionChosen = 'tmSc',
	kMsgTMSuggestionPreview = 'tmSp',
	kMsgTMDeleteSuggestion = 'tmDl',

	// Translation panel (View menu's hidden "Translate" strip, Ctrl+Shift+T)
	kMsgToggleTranslatePanel = 'tTgl',
	kMsgRunTranslation = 'tRun',
	kMsgTranslationDone = 'tDne',

	// About window
	kMsgCloseAbout = 'abCl',
};

#endif // POCOMPANION_CONSTANTS_H
