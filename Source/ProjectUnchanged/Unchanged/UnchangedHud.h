// ProjectUnchanged - Slate HUD: objective, flowers, target card, notification, the pad-shaped tablet, ending

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"
#include "UnchangedPlayerController.h"

class UUnchangedDeliverySubsystem;

class SUnchangedHud : public SCompoundWidget
{
public:

	SLATE_BEGIN_ARGS(SUnchangedHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AUnchangedPlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** The notebook's text box while it has keyboard focus and is on screen; null otherwise */
	TSharedPtr<SWidget> GetFocusedTextEntry() const;

	/** Autoplay: shows what is being typed, and Enter sends it the way the keyboard does */
	void SetNotebookDraft(const FString& Sentence, bool bEnter);

	/** The tablet was opened: the floor chips go back to the floor underfoot. A floor picked on an earlier visit that
	 *  stayed picked would have a sentence about this floor read and judged as one about that floor */
	void FollowCurrentFloor();
	void RequestWaybillFocus() { bFocusWaybill = true; }

	/** Autoplay: the floor chip the records, the notebook and the rulebook show */
	bool CloseEvidenceMap();
	/** Toggle the focused records page without changing its current selection. */
	void ToggleEvidenceFullscreen();
	void SetShownFloor(FName FloorId) { DraftFloor = FloorId; NotebookSignature = MAX_uint32; }

	/** Autoplay: the place in the list of the record with this id; INDEX_NONE when it is not listed on the shown floor */
	int32 FindListedRecord(const FString& EvidenceId) const;
	int32 GetListedRecordCount() const { return OrderKeys.Num(); }

	/** Autoplay: where on the desktop a listed record's row is (bButton: its "together" button), so a pointer can be sent there */
	bool GetListedRecordBox(int32 Row, bool bButton, FVector2D& OutCentre, FVector2D* OutSize = nullptr) const;
	/** The list turned until this row is in the middle of what shows, as the wheel would leave it (for the bot: the list
	 *  is longer than the tablet is tall, and a row half off the screen is not where its box says) */
	void ShowListedRecord(int32 Row);

	/** Autoplay: the buttons over records read together: 0 side by side, 1 one under the other */
	bool GetTogetherModeSpot(int32 Which, FVector2D& OutCentre) const;

	/** Autoplay: the newest Count entries show how the tablet read them, as a press on each sentence does */
	void ShowHowEntriesWereRead(int32 Count);

	/** Autoplay: a sentence is still with the LLM */
	bool IsNotebookReading() const { return DraftRead == EDraftRead::Reading; }

	/** Esc while the hint window is up: one step back, from the steps to the list and from the list to the menu. False when it is not up */
	bool StepBackFromHints();

	/** For the recording bot: what the hint window's buttons do, without a pointer. 0 open, 1 accept the warning, 2 choose, 3 one step more, 4 step back */
	void DriveHints(int32 Action, FName HintId = NAME_None);

	/** Enter on the hint warning presses its default button, which goes back */
	void ConfirmHintDefault();

	/** Esc while the settings screen is up: an unanswered "이대로 둘까요?" goes back to the window it was, otherwise back to the menu. False when it is not up */
	bool StepBackFromSettings();

	/** The settings screen is up, from the menu or the title */
	bool IsSettingsOpen() const { return SettingsView != ESettingsView::Closed; }

	/** Esc while a question is up ("지운다 · 그만둔다"): the question goes, nothing is done. False when none is up */
	bool StepBackFromAsk();

	/** For the bot that checks saving: what the title's and the menu's buttons do, without a pointer.
	 *  0 "이어 하기", 1 "새로 하기" and yes to its question, 2 the menu's "타이틀로" and yes to its question */
	void DriveTitle(int32 Action);

	/** For the recording bot: what the settings screen's controls do, without a pointer. 0 open, 1 volume, 2 brightness step,
	 *  3 mouse step, 4 pick a window mode (0 full screen, 1 borderless, 2 window), 5 apply, 6 step back, 7 everything to its default */
	void DriveSettings(int32 Action, int32 Value = 0);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	/** Draws the record row being dragged under the cursor, see-through, over everything else */
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	using ETabletPage = AUnchangedPlayerController::ETabletPage;

	const UUnchangedDeliverySubsystem* GetDelivery() const;
	const FSlateBrush* GetFlowerPreviewBrush();
	FSlateBrush FlowerPreviewBrush;

	// notebook page
	TSharedRef<SWidget> MakeNotebook();

	/** One chip per floor; the rulebook and the case book share the choice */
	TSharedRef<SWidget> MakeFloorChips();
	TSharedRef<SWidget> MakeSlotChip(const FText& Name, TFunction<FText()> Value, TFunction<void()> OnCycle);
	TArray<FName> GetNotebookFloors() const;
	FName GetDraftFloor() const;
	void WriteDraft();
	void WriteEntry(const FString& Sentence, FName FloorId, const FUnchangedHypothesis& Slots);
	void OnHypothesisCommitted(const FText& InText, ETextCommit::Type CommitType);
	void RequestSlotsFromLlm(const FString& Sentence);

	/** Blank page for the next sentence; the floor stays */
	void ResetDraft();

	/** Puts the caret back for the next sentence; leaves focus alone if the tablet was closed meanwhile */
	void FocusHypothesisBox();

	/** Slot chips and the write button show only when the player has to pick slots: LLM off or it just failed */
	EVisibility GetManualSlotsVisibility() const;
	/** Rebuilds the written entries when one is added or crossed out */
	void RebuildNotebookList();
	TSharedRef<SWidget> MakeNotebookEntry(const FUnchangedNotebookEntry& Entry);
	TSharedRef<SWidget> MakeTextAction(const FText& Label, TFunction<void()> OnClick);
	TSharedRef<SWidget> MakeTasksPage();
	TSharedRef<SWidget> MakeMessagesPage();
	TSharedRef<SWidget> MakeEvidencePage();
	bool IsEvidenceFullscreen() const;
	bool bEvidenceFullscreen = false;
	TSharedRef<SWidget> MakeEvidenceMapViewer();
	void OpenEvidenceMap(int32 Floor);
	int32 MapViewerFloor = 0;
	TSharedPtr<class SUnchangedFloorMap> MapViewer;
	TSharedRef<SWidget> MakeRulebookPage();
	TSharedRef<SWidget> MakeControlsPage();
	void RebuildTasksList();
	void RebuildMessagesList();
	void RebuildEvidenceList();
	void RebuildRulebookList();

	/** A line with a button that puts Rule in the rulebook or takes it out. bOnPaper: drawn on a sheet rather than on a dark card */
	TSharedRef<SWidget> MakeKeepRow(FName FloorId, const FString& Shown, const FString& Rule, const FString& Source, const FText& ButtonLabel, int32 FontSize, bool bOnPaper, bool bShowSource = true);
	EVisibility GetNotebookVisibility() const;

	// the pad's frame: the line along the top, and the menu down the left with the flowers under it
	TSharedRef<SWidget> MakeStatusBar();
	TSharedRef<SWidget> MakeSidebar();
	FText GetStatusClockText() const;
	FText GetStatusPlaceText() const;
	float GetBatteryFraction() const;

	// pieces the pages are built from: a title, a rounded card of cells, a cell with a tick and a tag
	enum class EPillTone : uint8 { Neutral, Ok, Hold, Tint, Paper };
	TSharedRef<SWidget> MakePageHeader(const FText& Title, TAttribute<FText> Subtitle = TAttribute<FText>());
	TSharedRef<SWidget> MakeGroupLabel(const FText& Label);
	TSharedRef<SWidget> MakeGroup(const TSharedRef<SWidget>& Content);
	TSharedRef<SWidget> MakeCell(bool bSeparator, bool bDone, const FString& Title, const FString& Small, const FString& Badge, EPillTone Tone);
	TSharedRef<SWidget> MakeCheck(bool bDone);
	TSharedRef<SWidget> MakePill(const FString& Label, EPillTone Tone);
	TSharedRef<SWidget> MakeKeyCap(const FText& Key);

	TSharedRef<SWidget> MakeFlowers(float Size);
	TSharedRef<SWidget> MakeTabletTab(ETabletPage Page, const FText& Name, const FText& Key, const FText& Glyph, const FLinearColor& IconColor, const FLinearColor& GlyphColor);
	TSharedRef<SWidget> MakeClickable(const FText& Label, TFunction<void()> OnClick, EPillTone Tone = EPillTone::Neutral);
	TSharedRef<SWidget> MakeMenuButton(const FText& Label, TFunction<void()> OnClick);

	/** The record open in the reader hangs by a pin: a note, a notice */
	bool IsDocumentPinned() const;

	/** It was written by hand, on the ruled paper of a memo pad */
	bool IsDocumentRuled() const;

	/** The title: a notice pinned up, with the choices as its numbered lines */
	TSharedRef<SWidget> MakeTitleSheet();

	/** One of those lines. Order 0 is "이어 하기"; Under is the smaller line beneath it, if any */
	TSharedRef<SWidget> MakeTitleLine(int32 Order, const FText& Label, TFunction<void()> OnClick, TAttribute<FText> Under);
	TSharedRef<SWidget> MakeCornerButton(const FText& Label, const FText& Key, bool bShowUnread, TFunction<void()> OnClick);

	FText GetTrainingStep() const;
	/** the tutorial step, second line: how it is done (the keys) */
	FText GetTrainingHow() const;
	FText GetLocationText() const;
	FText GetCarryingText() const;
	FText GetTargetNameText() const;
	FText GetTargetActionText() const;
	FText GetSpeakerText() const;
	FText GetSubtitleText() const;

	/** Everything the tasks page says, as one text; the page's cells are rebuilt when it changes */
	FText GetTabletPageText() const;
	FText GetCameraInfoText() const;
	FText GetFocusText() const;
	float GetFlashAlpha() const;
	/** Floor of the evacuation plan being read; 0 when the open document is text */
	int32 GetOpenMapFloor() const;
	FText GetDocumentTitleText() const;
	FText GetDocumentBodyText() const;

	/** Brush for a record that is a picture, made the first time it is asked for; null for ordinary records */
	const FSlateBrush* GetEvidenceBrush(FName EvidenceId) const;
	mutable TMap<FName, TSharedPtr<FSlateBrush>> EvidenceBrushes;
	FText GetDocumentFooterText() const;

	EVisibility GetTargetVisibility() const;
	EVisibility GetSubtitleVisibility() const;

	/** A message of a line or two comes down from the top; a longer one keeps the wide box at the bottom */
	EVisibility GetBannerVisibility() const;

	/** The latest message is something the player did, felt, heard or saw, not something sent to the tablet */
	FText GetFeltText() const;
	EVisibility GetFeltVisibility() const;
	EVisibility GetTabletVisibility() const;
	EVisibility GetMenuVisibility() const;

	// The title screen (Docs/기획/확정_정리.md): a layer over the building, which stands still behind it.
	// The settings screen can stand in its place as it does in the menu's
	EVisibility GetTitleVisibility() const;

	/** Asked once before something is lost: a save about to be deleted, a day about to go back to its morning */
	enum class EAsk : uint8 { None, NewRun, ToTitle, Quit };
	EAsk Ask = EAsk::None;
	EVisibility GetAskVisibility() const;
	FText GetAskText() const;
	void AnswerAsk(bool bYes);

	/** The menu's "타이틀로" and "게임 종료": asked first while a day is under way, done at once when there is nothing to lose */
	void LeaveRun(EAsk How);
	EVisibility GetCornerVisibility() const;
	EVisibility GetCameraVisibility() const;
	EVisibility GetDocumentVisibility() const;
	EVisibility GetEndingVisibility() const;
	EVisibility GetPlayVisibility() const;

	TWeakObjectPtr<AUnchangedPlayerController> Controller;

	/** Hypothesis being written: slots picked by the player (filled from the sentence once the LLM is connected) */
	FUnchangedHypothesis Draft;
	FName DraftFloor;
	TSharedPtr<class SEditableTextBox> HypothesisBox;
	TSharedPtr<class SScrollBox> NotebookScroll;

	/** Entries showing how the tablet read them */
	TSet<int32> OpenEntries;

	/** Entries on the page at the last rebuild; more than that means a new one to scroll to */
	int32 ShownEntries = 0;
	bool bScrollNotebookToNew = false;

	/** Line under the slots: reading, filled, or failed */
	FText LlmStatus;

	/** Bumped per request so a late answer for an older sentence is ignored */
	int32 LlmRequestId = 0;

	/** Failed: no usable answer, so the slots stay on screen until the entry is written by hand */
	enum class EDraftRead : uint8 { None, Reading, Failed };
	EDraftRead DraftRead = EDraftRead::None;

	/** The sentence being read, so a second Enter on it doesn't start over */
	FString ReadSentence;

	/** When the read began. A read that drags on offers the slots by hand as well: the request itself only gives up after a minute */
	double ReadStartSeconds = 0.0;
	bool IsReadSlow() const;

	// brushes must outlive the widgets that reference them
	FSlateBrush FrameBrush;
	FSlateBrush FocusBrush;
	FSlateBrush StrikeLineBrush;

	/**
	 *  Rounded boxes of one colour, made the first time each is asked for and kept for the HUD's life: the lists are
	 *  rebuilt often and every rebuild asks for the same few. Radii are top left, top right, bottom right, bottom left.
	 */
	const FSlateBrush* Box(const FLinearColor& Fill, const FVector4& Radii, const FLinearColor& Outline, float OutlineWidth) const;
	const FSlateBrush* Box(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.0f) const
	{
		return Box(Fill, FVector4(Radius, Radius, Radius, Radius), Outline, OutlineWidth);
	}

	/** A box whose ends are rounded to half its height: a tag, a key, a dot */
	const FSlateBrush* Pill(const FLinearColor& Fill) const;
	mutable TMap<FString, TSharedPtr<FSlateBrush>> BoxBrushes;

	/** The notebook's text box: no box of its own, light text */
	FEditableTextBoxStyle ComposeStyle;

	/** Red underline on a line the records contradict */
	FTextBlockStyle WrongLineStyle;

	/** Written entries, newest on top */
	TSharedPtr<class SVerticalBox> NotebookList;

	/** The tasks page's cells */
	TSharedPtr<class SVerticalBox> TasksList;
	/** G scrolls to the issued waybills as a group. */
	TSharedPtr<class SScrollBox> TasksScroll;
	TSharedPtr<class SVerticalBox> MessagesList;
	TSharedPtr<class SVerticalBox> ReplyOptions;
	bool bFollowMessages = true;
	TSharedPtr<class SScrollBox> MessagesScroll;
	uint32 MessagesSignature = MAX_uint32;
	bool bFocusWaybill = false;
	uint32 TasksSignature = MAX_uint32;

	/** Evidence: the records of the chosen floor on the left; on the right the chosen record on its sheet, or the ones set to be read together */
	TSharedPtr<class SVerticalBox> EvidenceIndex;
	TSharedPtr<class SScrollBox> EvidenceIndexScroll;
	TSharedPtr<class SVerticalBox> EvidenceList;
	/** Filter the captured records without changing their saved order or comparison selection. */
	FString EvidenceSearch;
	TSharedPtr<class SEditableTextBox> EvidenceSearchBox;
	TArray<FString> EvidenceSearchItems;
	/** Read captured floor records in one scrollable view without selecting them one by one. */
	bool bEvidenceOverview = true;

	/** "id:<evidence>", "place:<board>" for photos of one board, or "cases" */
	FString SelectedEvidence;

	/**
	 *  Dragging a record to another place in the floor's list. A press that does not move far is a click and chooses the row.
	 *  DragFrom and DropIndex count the floor's own records only: DropIndex is the gap the row would land in, 0 above the first.
	 */
	FString DragKey;
	/** What the dragged row says, for the copy of it that follows the cursor */
	FString DragTitle;
	bool bDragging = false;
	FVector2D DragStart = FVector2D::ZeroVector;
	int32 DragFrom = INDEX_NONE;
	int32 DropIndex = INDEX_NONE;

	/** The floor's records as listed: the key each one's place is kept under, and the box it takes up in the list */
	TArray<FString> OrderKeys;
	TArray<TWeakPtr<SWidget>> OrderBoxes;

	/** Each listed record's row and its "together" button, in the order of OrderKeys */
	TArray<TWeakPtr<SWidget>> OrderRows;
	TArray<TWeakPtr<SWidget>> OrderTogether;
	TWeakPtr<SWidget> TogetherModeButtons[2];

	/** Gap in the saved order under the cursor, ignoring rows hidden by search. */
	int32 FindDropIndex(double ScreenY) const;
	void DropDraggedRow();
	void LetGoOfRow();

	/** Records set to be read together, per floor, as the keys of their rows */
	TMap<FName, TArray<FString>> TogetherKeys;
	void ToggleTogether(const FString& Key);

	/** Together side by side, to compare two; otherwise one under the other, to read torn pieces as one sheet */
	bool bTogetherSideBySide = true;

	/** How many records are on the sheet together now; 0 when it shows the chosen one alone */
	int32 TogetherShown = 0;

	/** Two or more side by side need the room: the menu on the left keeps its icons only */
	bool IsMenuFolded() const;

	TSharedPtr<class SVerticalBox> RulebookList;

	// The hint window (Docs/기획/확정_정리.md). It is part of the menu, so the building stands still while it is read:
	// a warning, the stuck places of the floor underfoot, then one place a step at a time
	enum class EHintView : uint8 { Closed, Warning, List, Steps };
	EHintView HintView = EHintView::Closed;

	/** The stuck place being read; on the warning, the one waiting behind it (None: the warning at the door of the list) */
	FName HintChosen;

	/** The warning at the door was answered and nothing new has been opened since: the next first opening goes straight in */
	bool bHintWarned = false;

	/** The window is rebuilt on the next tick, not under the button that asked for it */
	bool bHintsDirty = false;
	TSharedPtr<class SVerticalBox> HintBody;

	void OpenHints();
	void ShowHintView(EHintView View, FName HintId = NAME_None);
	void ChooseHint(FName HintId);
	void AcceptHintWarning();
	void RebuildHints();
	EVisibility GetHintVisibility() const;

	// The settings screen (Docs/기획/확정_정리.md). Like the hint window it stands in the menu's place, so the building
	// stands still while it is used. Everything takes effect as it is moved, except the window mode and the resolution:
	// those wait for "적용", and then ask whether to stay
	enum class ESettingsView : uint8 { Closed, Main, Confirm };
	ESettingsView SettingsView = ESettingsView::Closed;
	bool bSettingsDirty = false;
	TSharedPtr<class SVerticalBox> SettingsBody;

	/** The window mode (EWindowMode as a number) and resolution picked but not applied yet, and what the window was before the last "적용" */
	int32 PendingWindowMode = 1;
	FIntPoint PendingResolution = FIntPoint::ZeroValue;
	int32 PreviousWindowMode = 1;
	FIntPoint PreviousResolution = FIntPoint::ZeroValue;

	/** Real seconds (the menu stops the game's clock) at which an unanswered "이대로 둘까요?" goes back */
	double ConfirmDeadline = 0.0;

	/** One line under "적용": the window went back by itself */
	FText SettingsNote;

	/** What this monitor can show, smallest first */
	TArray<FIntPoint> Resolutions;

	/** The notebook's models this PC has, as the local server last said */
	enum class EModelList : uint8 { Asking, Unreachable, Listed };
	EModelList ModelList = EModelList::Asking;
	TArray<FString> InstalledModels;

	void OpenSettings();
	void ShowSettingsView(ESettingsView View);
	void RebuildSettings();
	void ApplyWindow();
	void KeepWindow();
	void RevertWindow();
	EVisibility GetSettingsVisibility() const;
	TSharedRef<SWidget> MakeSettingChoice(const FText& Label, bool bChosen, bool bEnabled, TFunction<void()> OnClick);
	TSharedRef<SWidget> MakeSettingSteps(int32 Count, int32 Current, TFunction<void(int32)> OnPick);
	TSharedRef<SWidget> MakeVolumeBar();

	/** The ending's one line about hints: how many places, how many steps. No score */
	FText GetEndingHintText() const;

	/** What the list was last built from; rebuilt when it changes */
	uint32 NotebookSignature = MAX_uint32;
};
