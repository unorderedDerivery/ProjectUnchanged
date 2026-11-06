// ProjectUnchanged - interactable greybox actors. They only forward requests to UUnchangedDeliverySubsystem.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UnchangedInteractables.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;
class APlayerController;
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

public:

	AUnchangedInteractable();

	/** Name shown on the target card */
	virtual FText GetDisplayName() const { return DisplayName; }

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

protected:

	/** Box shaped mesh standing on the actor origin, front facing +X */
	void SetBox(const FVector& SizeCm, const FLinearColor& Color);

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
};

/** A posted notice that can be read and captured into the tablet */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedNoticeBoard : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedNoticeBoard();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	/** Board whose current posting is shown; postings change per round */
	FName BoardId;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool CanBePhotographed() const override { return true; }
	virtual void OnPhotographed(APlayerController* PC) override;
};

/** Apartment door. Investigate, knock, place cargo. Never opens. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedDeliveryDoor : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedDeliveryDoor();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool CanBePhotographed() const override { return true; }
	virtual void OnPhotographed(APlayerController* PC) override;
	virtual void Tick(float DeltaSeconds) override;

protected:

	/** Light leaking under the door, mirrors the door state in the subsystem */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> GapLight;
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

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool CanBePhotographed() const override { return true; }
	virtual void OnPhotographed(APlayerController* PC) override;
};

/** Teleports the pawn to another floor */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedElevator : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedElevator();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FVector TargetLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category="Unchanged")
	float TargetYaw = 0.0f;

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FText TargetName;

	/** Floor this elevator stands on; leaving it resets knocks there */
	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName FloorId;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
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
