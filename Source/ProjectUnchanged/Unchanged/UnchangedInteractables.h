// ProjectUnchanged - interactable greybox actors. They only forward requests to UUnchangedDeliverySubsystem.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "UnchangedInteractables.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;
class URectLightComponent;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class APlayerController;
class APawn;
class UUnchangedDeliverySubsystem;

UENUM()
enum class EUnchangedInput : uint8
{
	/** E: use / investigate */
	Primary,
	/** R: knock */
	Knock,
	/** F: place cargo */
	Place
};

UCLASS(abstract)
class PROJECTUNCHANGED_API AUnchangedInteractable : public AActor
{
	GENERATED_BODY()

protected:

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FLinearColor Tint = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FText DisplayName;

	/** Modelled mesh shown instead of the box; the box stays for collision and aiming. Empty keeps the greybox. */
	FString ArtPath;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Art;

public:

	AUnchangedInteractable();

	/** The visible art piece, if the part has one (for checks such as Unchanged.CheckNotes) */
	UStaticMeshComponent* GetArtComponent() const { return Art; }

	/** Name shown on the target card */
	virtual FText GetDisplayName() const { return DisplayName; }

	/** The villa copies this shape to show the part in the editor */
	const UStaticMeshComponent* GetPreviewMesh() const { return Mesh; }

	/** Prompt shown while the player looks at this actor */
	virtual FText GetPrompt(const APlayerController* PC) const { return FText::GetEmpty(); }

	virtual void Interact(EUnchangedInput Input, APlayerController* PC) {}

	/** False while the actor should not be traced or interacted with */
	virtual bool IsInteractable() const { return true; }

	/** Whether the explorer camera can take a meaningful photo of this */
	virtual bool CanBePhotographed() const { return false; }

	/** Point the camera has to frame */
	virtual FVector GetPhotoPoint() const;

	virtual void OnPhotographed(APlayerController* PC) {}

	void SetLabel(const FString& Text);

	/** Replace only visual art; collision, aiming and document identity stay on the existing actor. */
	void SetVisualArt(const TCHAR* MeshPath, const FVector& Offset, bool bHideDebugLabel = true);

protected:

	/** Box shaped mesh standing on the actor origin, front facing +X */
	void SetBox(const FVector& SizeCm, const FLinearColor& Color);

	/** Constructor only: the box wears painted, rusting metal tinted by its colour, like a flat's steel door */
	void UsePaintedMetal();

	/** Places the label just in front of the box at the given height */
	void PlaceLabel(float Height, float FrontOffset, float WorldSize);

	virtual void BeginPlay() override;

	UUnchangedDeliverySubsystem* GetDelivery() const;
};

/** Lobby counter. Hands out every pending cargo. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedCargoCounter : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedCargoCounter();
	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/**
	 *  Today's cargo as it waits to be collected: one box each, its label on top with the room number.
	 *  The box that goes to no door is told apart here, by eye: its label has no number, or sits on the box's side.
	 */
	static constexpr int32 MaxBoxes = 6;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Boxes;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> BoxLabels;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UTextRenderComponent>> BoxNumbers;

	UPROPERTY(Transient) TArray<TObjectPtr<class UWidgetComponent>> WaybillLabels;

	/** What is on the counter now, so it is only laid out again when that changes */
	FString ShownBoxes = TEXT("?");
};

/** A posted notice that can be read and captured into the tablet */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedNoticeBoard : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedNoticeBoard();
	void ConfigureFloorThreeBoard();
	void ConfigureFloorFiveBoard();
	void ConfigureFloorSixBoard();
	void RefreshFloorThreePosting();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	FDelegateHandle NoticeStateHandle;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FloorTenPaper;

	UPROPERTY(EditAnywhere, Category="Unchanged")
	/** Board whose current posting is shown; postings change per round */
	FName BoardId;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool CanBePhotographed() const override { return true; }
	virtual void OnPhotographed(APlayerController* PC) override;
};

/** The floor's evacuation plan. Reads and photographs like a notice, but shows a map instead of text. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedFloorMapBoard : public AUnchangedNoticeBoard
{
	GENERATED_BODY()

public:
	AUnchangedFloorMapBoard();
};

/** Apartment door. Investigate, knock, place cargo. Never opens. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedDeliveryDoor : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedDeliveryDoor();
	void ConfigureFloorTwoDoor(bool bDigital, bool bUseFloorTwoGapLight = true);
	void ConfigureFloorTenFilm(bool bFinished);
	void ConfigureFloorThreeFinish();
	void ConfigureFloor78Finish();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool CanBePhotographed() const override { return true; }
	virtual void OnPhotographed(APlayerController* PC) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Whether the actual room number and the delivered parcel are visible inside the camera frame. */
	bool IsDeliveryPhotoFramed(const APlayerController* PC) const;

protected:

	/** Light leaking under the door, mirrors the door state in the subsystem */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> GapLight;

	/** Floor 2's finished threshold aperture, driven by the same rule state. */
	UPROPERTY(Transient)
	TObjectPtr<URectLightComponent> FloorTwoGapLight;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FloorTwoGapSlit;


	/** Closer than this to a door the plan doesn't have is within its reach */
	static constexpr float OffPlanReach = 100.0f;

	/** The cargo left at this door today: it stands where it was put down until the day is over */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Parcel;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ParcelMaterial;

	FString ShownLabel;
	bool bOffPlanLook = false;
	bool bParcelShown = false;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> DoorLamp;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> DoorLampBulb;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DoorLampMaterial;

	bool bDoorLampShownOn = true;

	/** A box found on the sill before anyone delivered, on flooded floors */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> SillBox;

	/** On floors where cargo goes on a shelf: the shelf beside the door is part of the door to aim at. The shelf hangs
	 *  past the door's edge, so with only the leaf to aim at, looking at the shelf itself offered nothing */
	UPROPERTY()
	TObjectPtr<class UBoxComponent> ShelfAim;

	bool bShelfAimSet = false;

public:
	/** Whether a trace that hit this door hit the shelf beside it rather than the door */
	bool IsShelfAim(const UPrimitiveComponent* Component) const;

protected:

	/** The door's number as the water in front of it shows it */
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> MirrorLabel;

	FString MirrorShown;
};

/** Door to a stairwell. Locked until the building lets it open, then the player opens it by hand. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedStairDoor : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedStairDoor();

	/** Turn in degrees when it swings open, from the hinge at the actor origin */
	float SwingYaw = -90.0f;

	/** Apply the repaired lobby door art without changing its collision or unlock rules. */
	void SetRepairedArt(class UStaticMesh* Leaf, class UStaticMesh* Arm);
	void UpdateCloser();

	void SetUnlocked(bool bInUnlocked) { bUnlocked = bInUnlocked; }
	bool IsUnlocked() const { return bUnlocked; }

	/** Swings away from From, the way a pushed door does; with nobody pushing it swings the way it was hung */
	void Open(const FVector* From = nullptr);

	/** Shut again at once, as it is found the next morning */
	void Close();
	bool IsOpen() const { return bOpen; }

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override { return true; }
	virtual void Tick(float DeltaSeconds) override;

protected:

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Handle;

	bool bUnlocked = false;
	bool bOpen = false;
	float ClosedYaw = 0.0f;
	float Swung = 0.0f;

	/** Opened with nobody pushing: left open and not in the way. A door pushed by hand shuts itself behind whoever went through */
	bool bPropped = false;
	bool bClosing = false;
	float AwayTime = 0.0f;

	/** The player stands where the leaf would swing through on its way shut */
	bool IsPlayerInSwing() const;
	void SetBlocksWalker(bool bBlocks);
};

/** A record left by a previous explorer. Not part of any rulebook. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedExplorerNote : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedExplorerNote();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName EvidenceId;

	/** Use this over setting the id directly: a note spawned mid-play has already run BeginPlay without one */
	void SetEvidenceId(FName Id);

	/** A sheet that goes up where another was: it is not there until that one has been taken off the wall */
	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName AfterTaken;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override;
	virtual bool CanBePhotographed() const override { return IsInteractable(); }
	virtual void OnPhotographed(APlayerController* PC) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RefreshVisibility();

	FDelegateHandle StateHandle;
};

/** A piece of a record lying on the floor. Nothing on it says which record it came from. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedTornPage : public AUnchangedExplorerNote
{
	GENERATED_BODY()

public:
	AUnchangedTornPage();
};

/** The management office's household ledger, lying open on the office desk. It stays there; the photo is what the company wants. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedLedger : public AUnchangedExplorerNote
{
	GENERATED_BODY()

public:
	AUnchangedLedger();
	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void OnPhotographed(APlayerController* PC) override;
};

/**
 * One of the two "탐사 14조" lines on the office ledger's open page, from day 15. Aimed at, E held for two seconds strikes
 * it (on the last day only); a short press reads the ledger as the book itself does. Line 0 is the player's, 1 is its
 */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedLedgerLine : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedLedgerLine();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	int32 Line = 0;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Lays the ink flat on the page, its top away from whoever reads it, running to their right */
	void LayOnPage(const FVector& TowardReader);

	/** What the line reads now, for its ink */
	FText GetInkText() const { return InkText; }

	static constexpr float StrikeSeconds = 1.0f;

protected:
	virtual void BeginPlay() override;

	/** The handwriting: a small world widget in the game's own typeface (the text renders' font has no Hangul) */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UWidgetComponent> Ink;
	FText InkText;

	/** Who is holding E on this line, and since when */
	TWeakObjectPtr<APlayerController> Holder;
	double HoldStartedAt = 0.0;

	void Refresh();
};

/** The ink of one ledger line: its text in the game's typeface, read off the line every frame */
UCLASS()
class PROJECTUNCHANGED_API UUnchangedLedgerInk : public UUserWidget
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<AUnchangedLedgerLine> Line;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};

/** A doormat in front of a door. Not interactable: walking onto it is the only thing it reacts to. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedDoorMat : public AActor
{
	GENERATED_BODY()

public:
	AUnchangedDoorMat();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	void SetDoorId(FName Id);

protected:
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Trigger;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void Refresh();

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	FDelegateHandle StateHandle;
};

/** One shoe lying in a corridor: the other half of a pair that stands, one short, in front of DoorId. Picked up and carried back. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedStrayShoe : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedStrayShoe();
	void SetSplitShoeArt();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Heel;
};

/** A pair of shoes beside a door. Toes low, heels high, so which way they point can be seen. Never interactable. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedDoorShoes : public AActor
{
	GENERATED_BODY()

public:
	AUnchangedDoorShoes();
	void SetSplitShoeArt();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	virtual void Tick(float DeltaSeconds) override;

	/** The building stops the shoes of floors the player is nowhere near from looking; shoes that are not looking are not watched */
	virtual void SetActorTickEnabled(bool bEnabled) override;

protected:
	/** Turns with the shoes; pointing at the door (-X) when in */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	bool bShownOut = false;
	bool bShownOne = false;
	bool bWasWatched = false;
};

class AUnchangedElevatorCabin;

/** One floor button on the panel inside an elevator car */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedElevatorButton : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedElevatorButton();

	int32 FloorNumber = 1;

	TWeakObjectPtr<AUnchangedElevatorCabin> Cabin;

	void SetFloor(int32 InFloor);
	void SetLit(bool bLit);

	/** The whole panel as one target: it sends the car where the day's work is. The floor buttons only show where it goes. */
	void MakePanel();

	/** The shut doors seen from the hall, as one unseen target: only while the car is sealed, and it only says so */
	void MakeHallDoor(float Width, float Height);

	/** The door-open or the door-close button under the floor buttons: a target of its own */
	void MakeDoorButton(bool bOpen);
	void MakeHallCall(bool bUp);
	void RefreshLobbyCallArea();
	bool IsLobbyCall() const;

	virtual bool IsInteractable() const override;

	/** Middle of the button face, for anything that has to aim at it */
	FVector GetFaceLocation() const;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;

private:
	bool bPanel = false;
	bool bHallDoor = false;
	UPROPERTY(Transient) TObjectPtr<class UBoxComponent> LobbyCallArea;
	bool bHallCall = false;
	bool bDoorOpen = false;
	bool bDoorClose = false;
};

/**
 *  An elevator car the player walks into. Its doors close, it "travels" and the pawns inside are moved into
 *  the matching car on the target floor, which then chimes and opens. Nothing moves between floors.
 *  The origin is the middle of the car floor and +X points out through the doors.
 */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedElevatorCabin : public AActor
{
	GENERATED_BODY()

public:

	/** Buttons on the panel. The building has ten floors even where only a few are built. */
	static constexpr int32 ButtonCount = 10;

	/** From this floor up the cars are shut and taped over: nobody rides to the floors the stairs lead to */
	static constexpr int32 SealedFromFloor = 4;
	/** From this floor up the cars come back when the elevator runs again (day 11), and floor 7's with them: the alleys'
	 *  yard. Floors 4 to 6 and 8 never get theirs back */
	static constexpr int32 ReopensFromFloor = 9;
	static constexpr int32 AlleysCarFloor = 7;
	static bool ComesBack(int32 Floor) { return Floor >= ReopensFromFloor || Floor == AlleysCarFloor; }
	bool IsSealed() const { return bSealed; }

	AUnchangedElevatorCabin();

	/** Floor this car stands at and which car of the floor it is; the lobby's only car is 0 */
	void Setup(int32 InFloor, int32 InCarIndex);

	int32 GetFloorNumber() const { return FloorNumber; }

	/** No travel or door movement is in progress; an empty car may be closed. */
	bool IsIdle() const { return State == EState::Idle; }

	/** The doors last opened to more than one chime and someone is still inside */
	bool IsWarningPending() const { return State == EState::Idle && ArrivalChimes >= 2 && !Riders.IsEmpty(); }

	bool IsInside(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category="Elevator")
	bool AreDoorsOpen() const { return DoorOpen >= 0.99f; }

	/** Hall calls open only this empty car and never count as a rule-bearing arrival. */
	UFUNCTION(BlueprintCallable, Category="Elevator")
	bool CallFromHall(APlayerController* PC);

	AUnchangedElevatorButton* GetHallCallButton(bool bUp) const { return bUp ? HallUpButton : HallDownButton; }
	void SetFloorActive(bool bActive);

	AUnchangedElevatorButton* GetButton(int32 Floor) const;

	/** Where the panel sends the car: the same floor again after a double chime, otherwise today's floor from the lobby and the lobby from anywhere else */
	int32 GetPanelDestination() const;
	/** The floor button the player's view points at on the panel (within a few centimetres), or INDEX_NONE */
	int32 GetAimedPanelFloor(const APlayerController* PC) const;
	/** A button that does not send the car: it lights, goes out again, and the car stays */
	void PressDeadButton(int32 Floor, APlayerController* PC);

	/** Called by a button on this car's panel */
	UFUNCTION(BlueprintCallable, Category="Elevator")
	void PressButton(int32 Floor, APlayerController* PC);

	/** Open cancels closing; close shuts an idle car without selecting a destination. */
	UFUNCTION(BlueprintCallable, Category="Elevator")
	void PressDoorButton(bool bOpen, APlayerController* PC);

	/** The door-open button (true) or the door-close one, for anything that has to aim at it */
	AUnchangedElevatorButton* GetDoorButton(bool bOpen) const { return bOpen ? OpenButton : CloseButton; }

	virtual void Tick(float DeltaSeconds) override;

protected:

	enum class EState : uint8 { Idle, ClosingIdle, Closing, Travelling, Arriving, Opening };

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> LeftDoor;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> RightDoor;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Panel;

	/** Floor number above the doors, read from inside */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UTextRenderComponent> Indicator;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UTextRenderComponent> HallSign;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UTextRenderComponent> HallIndicator;
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<URectLightComponent> CabinLight;
	UPROPERTY(Transient)
	TObjectPtr<AUnchangedElevatorButton> HallUpButton;
	UPROPERTY(Transient)
	TObjectPtr<AUnchangedElevatorButton> HallDownButton;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AUnchangedElevatorButton>> Buttons;

	UPROPERTY(Transient)
	TObjectPtr<AUnchangedElevatorButton> PanelTarget;

	UPROPERTY(Transient)
	TObjectPtr<AUnchangedElevatorButton> HallDoorTarget;

	UPROPERTY(Transient)
	TObjectPtr<AUnchangedElevatorButton> OpenButton;

	UPROPERTY(Transient)
	TObjectPtr<AUnchangedElevatorButton> CloseButton;

	UPROPERTY(Transient)
	TObjectPtr<AUnchangedNoticeBoard> Notice;

	int32 FloorNumber = 1;
	int32 CarIndex = 0;
	FName FloorId = TEXT("F1");

	EState State = EState::Idle;

	/** 0 closed, 1 open */
	float DoorOpen = 0.0f;
	float EmptyOpenSeconds = 0.0f;
	bool bFloorActive = true;

	/** Where the car goes once the doors are shut, and which button to put out on the way */
	TWeakObjectPtr<AUnchangedElevatorCabin> Destination;
	int32 DestinationFloor = 0;

	/** Pawns that rode in; after the doors open, each is reported once when it walks out */
	TArray<TWeakObjectPtr<APawn>> Riders;

	/** Rings of the chime when the doors last opened */
	int32 ArrivalChimes = 1;

	/** How long someone has stood in the open car */
	float InsideSeconds = 0.0f;
	/** A new boarding starts one automatic trip; arrivals must first leave and board again. */
	bool bAutoDepartureArmed = true;
	bool bAutoNoticeShown = false;
	float AutoBoardingSeconds = 0.0f;
	/** Day 14, floor 9: the door-open button was pressed when asked. The doors stand open a moment on an empty corridor,
	 *  shut by themselves, and the car goes down; no button is heard until then */
	bool bEscort = false;
	bool bEscortNoted = false;
	float EscortSeconds = 0.0f;
	int32 ChimesLeft = 0;

	FTimerHandle StepTimer;
	FTimerHandle ChimeTimer;
	FTimerHandle HoldTimer;
	FTimerHandle ButtonTimer;

	/** Someone stands where the doors would shut on them */
	bool IsDoorwayBlocked() const;

	AUnchangedElevatorCabin* FindCar(int32 Floor) const;
	TArray<APawn*> GatherPawnsInside() const;

	void BeginClosing();
	void Depart();
	void FinishTravel();
	void Arrive(const TArray<TWeakObjectPtr<APawn>>& InRiders);
	void Chime();
	void BeginOpening();
	void HoldExpired();
	void UnlightButtons();
	void WatchRiders();
	void ApplyDoors();
	void ApplyLobbyFinish();
	bool bLobbyFinishRequested = false;

	/** Shuts the doors for good and crosses them with tape on the hall side */
	void Seal();

	/** Takes the tape off again: only when the day is moved back to one on which the elevator still ran */
	void Unseal();

	/** Sealed on its floor for good, or everywhere from the day the elevator is out of service */
	bool ShouldBeSealed() const;
	bool bSealed = false;
	float DoorOpenBeforeSeal = 0.0f;
	TArray<TObjectPtr<UStaticMeshComponent>> Tapes;
	void RefreshIndicator(bool bMoving);

	UUnchangedDeliverySubsystem* GetDelivery() const;
};

/** The recovered item. Hidden until the last delivery is complete. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedRecoveredBook : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedRecoveredBook();
	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RefreshVisibility();

	FDelegateHandle StateHandle;
};

UCLASS()
class PROJECTUNCHANGED_API AUnchangedExitDoor : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedExitDoor();
	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
};
