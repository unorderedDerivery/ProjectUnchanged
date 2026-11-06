// ProjectUnchanged - player controller: input, interaction focus, HUD messages

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UnchangedInteractables.h"
#include "UnchangedTypes.h"
#include "UnchangedHypothesisReview.h"
#include "UnchangedPlayerController.generated.h"

class UInputMappingContext;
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

	// read by the HUD

	/** Pages of the full tablet, switched with 1-4 while it is open. The observation log stays internal; the player keeps a notebook instead. */
	enum class ETabletPage : uint8 { Tasks, Records, Notebook, Controls };

	AUnchangedInteractable* GetFocused() const { return Focused.Get(); }
	bool IsTabletOpen() const { return bTabletOpen; }
	bool IsMenuOpen() const { return bMenuOpen; }
	bool IsDocumentOpen() const { return !OpenDocumentId.IsNone(); }
	FName GetOpenDocumentId() const { return OpenDocumentId; }
	ETabletPage GetTabletPage() const { return TabletPage; }

	/** Messages that arrived while the tablet was closed */
	int32 GetUnreadCount() const { return UnreadCount; }

	// called by HUD clicks as well as keys

	void SetTabletOpen(bool bOpen);
	void SetMenuOpen(bool bOpen);
	void ShowPage(ETabletPage Page);
	void OpenControlsFromMenu();
	void RestartFromMenu();
	void QuitFromMenu();

	/** Reviews a hypothesis from the notebook page and keeps it there */
	void WriteHypothesis(const FUnchangedHypothesis& Hypothesis);

	/** Draws or takes back a line through a notebook entry */
	void SetNotebookStruck(int32 Number, bool bStruck);

	/** Shows a record in the reader. Reading never saves it. */
	void OpenDocument(FName EvidenceId);
	void CloseDocument();

	/** Explorer camera: C raises it, left click takes a photo of what is in the frame */
	void SetCameraRaised(bool bRaised);
	bool IsCameraRaised() const { return bCameraRaised; }
	double GetLastShutterTime() const { return LastShutterTime; }
	AUnchangedInteractable* GetPhotoSubject() const { return PhotoSubject.Get(); }

	/** Latest message while it is still fresh; false when nothing should be shown */
	bool GetLatestMessage(EUnchangedSpeaker& OutSpeaker, FText& OutText) const;

	/** Kept messages, newest first, with timestamps */
	FText GetMessageLog(int32 MaxCount) const;

	/** Floor number the pawn is on, from its height */
	int32 GetCurrentFloorNumber() const;

	/** Black-out between days: 0 = none, 1 = fully black */
	float GetDayFadeAlpha() const;
	bool IsDayFading() const { return GetDayFadeAlpha() > 0.0f; }

	/** Text shown on the black-out, e.g. "1일차 업무 종료" / "2일차" */
	FText GetDayFadeText() const;

protected:

	friend class UUnchangedAutoPlay;

	UPROPERTY(VisibleAnywhere, Category="Presentation")
	TObjectPtr<UUnchangedReactions> Reactions;

	UPROPERTY(EditAnywhere, Category="Input")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	/** How far the player can reach to interact */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(Units="cm"))
	float InteractDistance = 250.0f;

	/** How long a message stays on screen */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(Units="s"))
	float MessageLifetime = 9.0f;

	UPROPERTY(EditAnywhere, Category="Camera")
	float CameraFOV = 60.0f;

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
	void Interact(EUnchangedInput Input);
	void OnPrimary();
	void OnCycleCharacterView();
	void OnToggleCamera() { SetCameraRaised(!bCameraRaised); }
	void OnShutter();
	void UpdatePhotoSubject();
	void OnKnock() { Interact(EUnchangedInput::Knock); }
	void OnPlace() { Interact(EUnchangedInput::Place); }
	void OnToggleTablet() { SetTabletOpen(!bTabletOpen); }
	void OnToggleMenu() { SetMenuOpen(!bMenuOpen); }
	void OnPage1() { ShowPage(ETabletPage::Tasks); }
	void OnPage2() { ShowPage(ETabletPage::Records); }
	void OnPage3() { ShowPage(ETabletPage::Notebook); }
	void OnPage4() { ShowPage(ETabletPage::Controls); }

	void HandleMessage(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message);
	void HandleStateChanged();
	void HandleDayStarted(const FString& PlayerId, int32 NewDay);

	/** Under cover of the black-out: back to the lobby start */
	void MoveToDayStart();
	void FinishDayFade();

	/** Shows the cursor and stops looking around while any window is open */
	void RefreshInputMode();

	TWeakObjectPtr<AUnchangedInteractable> Focused;
	bool bTabletOpen = false;
	bool bMenuOpen = false;
	FName OpenDocumentId;
	bool bCameraRaised = false;
	double LastShutterTime = -100.0;
	TWeakObjectPtr<AUnchangedInteractable> PhotoSubject;
	bool bLookBlockedByWindow = false;

	/** A text box has keyboard focus: every key goes to it, none to the game (Korean jamo share keys with WASD/E/R/F) */
	bool bTyping = false;
	int32 UnreadCount = 0;
	ETabletPage TabletPage = ETabletPage::Tasks;

	struct FTimedMessage
	{
		EUnchangedSpeaker Speaker;
		FText Text;
		double Time;
	};
	TArray<FTimedMessage> Messages;

	TSharedPtr<SUnchangedHud> Hud;
	TSharedPtr<SWidget> HudContainer;
	FDelegateHandle MessageHandle;
	FDelegateHandle StateHandle;
	FDelegateHandle DayHandle;
	FTimerHandle RestartTimer;
	FTimerHandle DayMoveTimer;
	FTimerHandle DayEndTimer;

	/** World time the current black-out started; negative when none */
	double DayFadeStart = -1.0;
	int32 FadeNewDay = 0;
};
