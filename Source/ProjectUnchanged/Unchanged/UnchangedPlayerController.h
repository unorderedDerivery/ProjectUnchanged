// ProjectUnchanged - player controller: input, interaction focus, HUD messages

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UnchangedInteractables.h"
#include "UnchangedTypes.h"
#include "UnchangedHypothesisReview.h"
#include "UnchangedSave.h"
#include "UnchangedPlayerController.generated.h"

class UInputMappingContext;
class UAudioComponent;
class SUnchangedHud;
class SWidget;
class UUnchangedReactions;

UCLASS()
class PROJECTUNCHANGED_API AUnchangedPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	AUnchangedPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	// looking around, at the speed the settings screen's mouse sensitivity gives
	virtual void AddYawInput(float Val) override;
	virtual void AddPitchInput(float Val) override;
	/** Autoplay: the mouse does not turn the head while a run plays (the run sets the view itself) */
	void SetLookFromBotOnly(bool bOnly) { bLookFromBotOnly = bOnly; }

	// read by the HUD

	/** Pages of the full tablet, switched with 1-6 while it is open. The observation log stays internal; the player keeps a notebook instead. */
	enum class ETabletPage : uint8 { Tasks, Records, Notebook, Rulebook, Controls, Messages };

	AUnchangedInteractable* GetFocused() const { return Focused.Get(); }
	UFUNCTION(BlueprintPure, Category="Tablet") bool IsTabletOpen() const { return bTabletOpen; }
	UFUNCTION(BlueprintPure, Category="Tablet") bool IsTabletScreenReady() const;
	bool IsMenuOpen() const { return bMenuOpen; }

	/** The title screen is up: the building stands still behind it and nothing of the game is on screen */
	bool IsTitleOpen() const { return bTitleOpen; }

	/** The menu or the title: what the settings screen can stand in the place of */
	bool IsMenuOrTitleOpen() const { return bMenuOpen || bTitleOpen; }

	/** What the title screen found of the save file when it came up */
	const UnchangedSave::FPeek& GetTitleSave() const { return TitleSave; }
	bool IsDocumentOpen() const { return !OpenDocumentId.IsNone() || !OpenWaybillId.IsNone(); }
	bool IsWaybillOpen() const { return !OpenWaybillId.IsNone(); }
	FName GetOpenWaybillId() const { return OpenWaybillId; }
	void OnWaybill();
	FName GetOpenDocumentId() const { return OpenDocumentId; }
	ETabletPage GetTabletPage() const { return TabletPage; }

	/** Messages that arrived while the tablet was closed */
	int32 GetUnreadCount() const { return UnreadCount; }

	// called by HUD clicks as well as keys

	UFUNCTION(BlueprintCallable, Category="Tablet") void SetTabletOpen(bool bOpen);
	void SetMenuOpen(bool bOpen);
	void ShowPage(ETabletPage Page);
	void OpenControlsFromMenu();

	/** The tablet and the rest of the screen; null on a machine with no viewport */
	SUnchangedHud* GetHud() const { return Hud.Get(); }

	/** Title: "이어 하기". Reads the file and begins its day at the lobby; the title stays if the file will not go on */
	void ContinueFromTitle();

	/** Title: "새로 하기". The file there was is gone, and the first day begins */
	void NewRunFromTitle();

	/** Menu: "타이틀로". What was learned is written down first; today's cargo is back at the counter when the run is picked up */
	void ReturnToTitle();

	/** Writes the file now, if this run keeps one and has begun */
	void SaveNow();

	/** Unchanged.Load: reads the file and puts it on, whatever is on screen */
	void LoadNow();

	/** After the last flower: back to the start of the same day */
	void RetryDayAfterFailure();
	void QuitFromMenu();

	/** Opens the next step of a hint from the menu's hint window; what was opened stays opened */
	void RevealHint(FName HintId);

	/** Reviews a hypothesis from the notebook page and keeps it there */
	void WriteHypothesis(const FUnchangedHypothesis& Hypothesis);

	/** Draws or takes back a line through a notebook entry */
	void SetNotebookStruck(int32 Number, bool bStruck);

	/** Removes a line the player wrote */
	void DeleteNotebookEntry(int32 Number);

	/** Puts a line in the rulebook or takes it out */
	void SetRuleKept(FName FloorId, const FString& Text, const FString& Source, bool bKeep);

	/** Keeps the order a floor's records were dragged into on the tablet */
	void SetEvidenceOrder(FName FloorId, const TArray<FString>& Keys);

	/** Shows a record in the reader. Reading never saves it. */
	void OpenDocument(FName EvidenceId);
	void CloseDocument();

	/** Explorer camera: C raises it, left click takes a photo of what is in the frame */
	void SetCameraRaised(bool bRaised);
	bool IsCameraRaised() const { return bCameraRaised; }
	double GetLastShutterTime() const { return LastShutterTime; }
	double GetCameraRaisedTime() const { return CameraRaisedTime; }
	AUnchangedInteractable* GetPhotoSubject() const { return PhotoSubject.Get(); }

	/** Latest message while it is still fresh; false when nothing should be shown */
	/** The newest line still on screen of one kind: sent (the company, the tablet, a record) or felt (what the player
	 *  did and heard). The two are shown apart, so a line felt does not push a message off the screen */
	bool GetLatestMessage(bool bFelt, EUnchangedSpeaker& OutSpeaker, FText& OutText) const;

	/** Kept messages, newest first, with timestamps */
	FText GetMessageLog(int32 MaxCount) const;

	/** Company messages and player replies, oldest first, for the tablet's thread */
	int32 GetConversationCount() const { return Conversation.Num(); }
	uint32 GetConversationRevision() const { return ConversationRevision; }
	void GetConversationAt(int32 Index, EUnchangedSpeaker& OutSpeaker, FText& OutText, double& OutTime) const
	{
		OutSpeaker = Conversation[Index].Speaker;
		OutText = Conversation[Index].Text;
		OutTime = Conversation[Index].Time;
	}

	/** Floor number the pawn is on, from its height */
	int32 GetCurrentFloorNumber() const;

	/** Black-out between days: 0 = none, 1 = fully black */
	float GetDayFadeAlpha() const;
	bool IsDayFading() const { return GetDayFadeAlpha() > 0.0f; }

	/** Text shown on the black-out, e.g. "1일차 업무 종료" / "2일차" */
	FText GetDayFadeText() const;

	// what the keys do; the run that plays the game by itself presses them through here, the same way a hand does

	/** E, R or F on whatever is aimed at */
	void Interact(EUnchangedInput Input);

	/** E: puts away the record being read, otherwise uses what is aimed at */
	void OnPrimary();

	/** Left click, C and V */
	void OnShutter();
	void OnToggleCamera() { SetCameraRaised(!bCameraRaised); }
	void OnCycleCharacterView();

protected:

	UPROPERTY(VisibleAnywhere, Category="Presentation")
	TObjectPtr<UUnchangedReactions> Reactions;

	UPROPERTY(EditAnywhere, Category="Input")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	/** The game's own keys (use, knock, place, camera, tablet, menu), built in SetupInputComponent; it holds their Input Actions */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> InteractionContext;

	/** How far the player can reach to interact */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(Units="cm"))
	float InteractDistance = 250.0f;

	/** How long a message stays on screen */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(Units="s"))
	float MessageLifetime = 9.0f;

	UPROPERTY(EditAnywhere, Category="Camera")
	float CameraFOV = 60.0f;
	/** The viewfinder must be wide enough for the 9th-floor delivery photo. */
	float GetRaisedCameraFOV() const;
	float AppliedCameraFOV = 0.0f;
	bool bDeliveryCameraWide = false;

	/** How far from the frame centre a subject may be and still count */
	UPROPERTY(EditAnywhere, Category="Camera", meta=(Units="deg"))
	float PhotoMaxAngle = 12.0f;

	UPROPERTY(EditAnywhere, Category="Camera", meta=(Units="cm"))
	float PhotoMaxDistance = 700.0f;

	UPROPERTY(EditAnywhere, Category="Camera", meta=(Units="s"))
	float ShutterCooldown = 0.6f;

	/** Day change: fade to black, hold on the day title, fade back in at the lobby */
	UPROPERTY(EditAnywhere, Category="Day", meta=(Units="s"))
	float DayFadeOutSeconds = 0.8f;

	UPROPERTY(EditAnywhere, Category="Day", meta=(Units="s"))
	float DayTitleSeconds = 2.6f;

	UPROPERTY(EditAnywhere, Category="Day", meta=(Units="s"))
	float DayFadeInSeconds = 1.0f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

	void UpdateFocus();
	void UpdatePhotoSubject();
	void OnKnock() { Interact(EUnchangedInput::Knock); }
	void OnPlace() { Interact(EUnchangedInput::Place); }
	void OnToggleTablet() { SetTabletOpen(!bTabletOpen); }
	void OnToggleEvidenceFullscreen();
	/** Esc or M: steps back out of the hint window or the settings screen first, then opens or shuts the menu */
	void OnToggleMenu();

	/** Enter: the default button of whatever in the menu is asking */
	void OnConfirm();
	// the keys follow the tabs top to bottom: tasks, messages, records, notebook, rulebook, controls
	void OnPage1() { ShowPage(ETabletPage::Tasks); }
	void OnPage2() { ShowPage(ETabletPage::Messages); }
	void OnPage3() { ShowPage(ETabletPage::Records); }
	void OnPage4() { ShowPage(ETabletPage::Notebook); }
	void OnPage5() { ShowPage(ETabletPage::Rulebook); }
	void OnPage6() { ShowPage(ETabletPage::Controls); }

	void HandleMessage(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message);
	void HandleStateChanged();
	void HandleDayStarted(const FString& PlayerId, int32 NewDay);

	/** Title screen up or down: the sound that goes with it, the pause, the cursor */
	void SetTitleOpen(bool bOpen);

	/** The first day as it has always begun: the tablet opens by itself once, and the company's first message follows it */
	void BeginFirstDay();

	/** Every few seconds: writes the file when something it keeps has changed since the last time */
	void TickAutosave();

	/** Under cover of the black-out: back to the lobby start */
	void MoveToDayStart();
	void FinishDayFade();

	/** Shows the cursor and stops looking around while any window is open */
	void RefreshInputMode();

	TWeakObjectPtr<AUnchangedInteractable> Focused;
	bool bTabletOpen = false;
	/** the tasks page was showing last tick: coming onto it with a box in hand goes to today's waybills once */
	bool bWasOnTasks = false;
	bool bLookFromBotOnly = false;
	bool bMenuOpen = false;
	bool bTitleOpen = false;

	/** The title has been up for a moment and the building behind it stands still. Not from the very first frame:
	 *  a world that is stopped before it has drawn once has no view to show behind the title */
	bool bTitleSettled = false;
	UnchangedSave::FPeek TitleSave;

	/** A run is under way, begun anew or picked up: only then is there anything of the player's to write */
	bool bRunBegun = false;
	uint32 SavedStamp = 0;
	FTimerHandle AutosaveTimer;

	/** Plays while the title is up; it is not the building's sound and stops when the building's begins */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TitleSound;
	FName OpenWaybillId = NAME_None;
	bool bWaybillFromTablet = false;
	FName OpenDocumentId;
	bool bCameraRaised = false;
	double LastShutterTime = -100.0;
	double CameraRaisedTime = -100.0;

	/** Grain and colour fringing on the view while the camera is up, stronger for a moment after the shutter */
	void UpdateCameraLook();
	TWeakObjectPtr<AUnchangedInteractable> PhotoSubject;
	bool bLookBlockedByWindow = false;

	/** A text box has keyboard focus: every key goes to it, none to the game (Korean jamo share keys with WASD/E/R/F) */
	bool bTyping = false;
	int32 UnreadCount = 0;
	uint32 ConversationRevision = 0;

	/** The company's first message: read the ledger, then look up the rules and the day's work on the tablet */
	void ShowIntro();
	ETabletPage TabletPage = ETabletPage::Tasks;

	struct FTimedMessage
	{
		EUnchangedSpeaker Speaker;
		FText Text;
		double Time;
		/** When it came in on the clock that runs on through a pause: what is on screen goes when it has been there long
		 *  enough, the tablet or the settings open or not */
		double ShownAt = 0.0;
	};
	TArray<FTimedMessage> Messages;
	TArray<FTimedMessage> Conversation;

	TSharedPtr<SUnchangedHud> Hud;
	TSharedPtr<SWidget> HudContainer;
	FDelegateHandle MessageHandle;
	FDelegateHandle StateHandle;
	FDelegateHandle DayHandle;
	FTimerHandle RestartTimer;
	FTimerHandle EndingTimer;
	float EndingSeconds = 10.0f;
	FTimerHandle DayMoveTimer;
	FTimerHandle DayEndTimer;

	/** World time the current black-out started; negative when none */
	double DayFadeStart = -1.0;
	int32 FadeNewDay = 0;
};
