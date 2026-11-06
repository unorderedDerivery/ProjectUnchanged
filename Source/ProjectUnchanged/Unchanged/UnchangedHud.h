// ProjectUnchanged - Slate HUD: objective, flowers, docked tablet, target card, subtitle, full tablet, ending

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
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

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:

	using ETabletPage = AUnchangedPlayerController::ETabletPage;

	const UUnchangedDeliverySubsystem* GetDelivery() const;

	// notebook page
	TSharedRef<SWidget> MakeNotebook();
	TSharedRef<SWidget> MakeSlotChip(const FText& Name, TFunction<FText()> Value, TFunction<void()> OnCycle);
	TArray<FName> GetNotebookFloors() const;
	FName GetDraftFloor() const;
	void WriteDraft();
	void WriteEntry(const FString& Sentence, FName FloorId, const FUnchangedHypothesis& Slots);
	void OnHypothesisCommitted(const FText& InText, ETextCommit::Type CommitType);
	void RequestSlotsFromLlm(const FString& Sentence);

	/** Slot chips and the write button show only when the player has to pick slots: LLM off or it just failed */
	EVisibility GetManualSlotsVisibility() const;
	/** Rebuilds the written entries when one is added or crossed out */
	void RebuildNotebookList();
	TSharedRef<SWidget> MakeNotebookEntry(const FUnchangedNotebookEntry& Entry);
	EVisibility GetNotebookVisibility() const;
	EVisibility GetPageTextVisibility() const;

	TSharedRef<SWidget> MakeFlowers();
	TSharedRef<SWidget> MakeTabletTab(ETabletPage Page, const FText& Label);
	TSharedRef<SWidget> MakeClickable(const FText& Label, TFunction<void()> OnClick);
	TSharedRef<SWidget> MakeMenuButton(const FText& Label, TFunction<void()> OnClick);
	TSharedRef<SWidget> MakeCornerButton(const FText& Label, const FText& Key, bool bShowUnread, TFunction<void()> OnClick);

	FText GetLocationText() const;
	FText GetObjectiveText() const;
	FText GetNextStepText() const;
	FText GetFlowerCountText() const;
	FText GetTargetNameText() const;
	FText GetTargetActionText() const;
	FText GetSpeakerText() const;
	FText GetSubtitleText() const;
	FText GetTabletTitleText() const;
	FText GetTabletPageText() const;
	FText GetCameraInfoText() const;
	FText GetFocusText() const;
	float GetFlashAlpha() const;
	FText GetDocumentTitleText() const;
	FText GetDocumentBodyText() const;
	FText GetDocumentFooterText() const;

	EVisibility GetTargetVisibility() const;
	EVisibility GetSubtitleVisibility() const;
	EVisibility GetTabletVisibility() const;
	EVisibility GetMenuVisibility() const;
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

	/** Line under the slots: reading, filled, or failed */
	FText LlmStatus;

	/** Bumped per request so a late answer for an older sentence is ignored */
	int32 LlmRequestId = 0;

	/** The last request got no usable answer; manual slots stay up until that entry is written */
	bool bLlmFailed = false;

	// brushes must outlive the widgets that reference them
	FSlateBrush PanelBrush;
	FSlateBrush ChipBrush;
	FSlateBrush ActiveChipBrush;
	FSlateBrush HoverChipBrush;
	FSlateBrush BadgeBrush;
	FSlateBrush FrameBrush;
	FSlateBrush FocusBrush;
	FSlateBrush PaperBrush;
	FSlateBrush SolidBrush;
	FSlateBrush StrikeLineBrush;

	/** Written entries, newest on top */
	TSharedPtr<class SVerticalBox> NotebookList;

	/** What the list was last built from; rebuilt when it changes */
	uint32 NotebookSignature = MAX_uint32;
};
