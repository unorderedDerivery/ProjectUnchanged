// ProjectUnchanged - things only a flooded floor has: the board as the water shows it, and a sill that is one too many

#pragma once

#include "CoreMinimal.h"
#include "UnchangedInteractables.h"
#include "UnchangedWaterProps.generated.h"

/** The notice board as the water under it shows it. Only readable while the water is still, which means while the player is. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedReflectedBoard : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedReflectedBoard();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName BoardId;

	/** Floor whose water it lies in */
	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName FloorId;

	/** World height of the floor under it; set by the villa */
	float FloorZ = 0.0f;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool CanBePhotographed() const override { return IsCalm(); }
	virtual void OnPhotographed(APlayerController* PC) override;
	virtual FVector GetPhotoPoint() const override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Seconds the player must stand still before the letters hold */
	static constexpr float CalmSeconds = 2.0f;

	/** The wall board's aim box (AUnchangedNoticeBoard): 120 wide, 80 tall */
	static constexpr float BoardHalfWidth = 60.0f;
	static constexpr float BoardHalfHeight = 40.0f;

	/** How far past the reflection's edge an aim still counts */
	static constexpr float AimMargin = 20.0f;

	bool IsCalm() const { return StillFor >= CalmSeconds; }

	/** The board on the wall that the water reflects: the one whose id is this one's without MIRROR (MIRROR5_BOARD, F5_BOARD) */
	const AUnchangedInteractable* FindRealBoard() const;

	/** Where on the water a point of the wall is seen from the player's eye: the line from the eye to the point mirrored
	 *  under the surface, where it crosses the surface. False when there is no eye or it is not over the water */
	bool SeenOnWater(const FVector& WallPoint, FVector& OutOnWater) const;

	float StillFor = 0.0f;

	mutable TWeakObjectPtr<const AUnchangedInteractable> RealBoard;
};

/** The stand beside a door on a flooded floor: blocks against the wall, with the office's yellow line on top.
 *  Cargo for the door goes on it, so it is what the player aims at; the door itself takes none on such a floor */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedCargoStand : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedCargoStand();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	/** Depth from the wall and width along it, cm; the copied stand is the same size and only taller */
	static constexpr float DepthCm = 40.0f;
	static constexpr float WidthCm = 44.0f;

	/** Top of the stand over the floor, cm; set by the villa from the door's content */
	void SetHeight(float HeightCm);
	/** Optional floor-5 art; the existing collision box and placement height remain authoritative. */
	void ConfigureFloorFiveVisual();

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RefreshMirroredBox();

	/** A box on top that only the water's mirror draws: on the day the content says, the stand is taken in there */
	UPROPERTY(VisibleAnywhere, Category="Unchanged")
	TObjectPtr<UStaticMeshComponent> MirroredBox;

	FDelegateHandle MirroredStateHandle;
	float TopCm = 28.0f;
};

/** A second stand on the other side of a door: higher than the real one, never under water, and with no line painted on it */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedFakeSill : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedFakeSill();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override;

	/** A second shelf beside the door, hung too low, rather than a second stand beside it */
	void MakeShelf();
	/** Match the floor-5 real stand without adding its yellow line. */
	void ConfigureFloorFiveVisual();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RefreshVisibility();

	FDelegateHandle StateHandle;

	bool bShelf = false;
};

/**
 *  A flower lying at one end of a door's shelf: the worker's own, copied and put where no flower goes. Like everything
 *  this floor copied, the water does not show it. It is its own thing to aim at, a hand's width from where the box goes:
 *  the door takes the cargo, and only E on the flower itself picks it up
 */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedShelfFlower : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedShelfFlower();

	/** The door whose shelf it lies on */
	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName DoorId;

	/** Where it lies, from the door's own spot and in the door's frame: the far end of the shelf, on its top */
	static FVector ShelfOffset() { return FVector(16.0f, 96.5f, 107.0f); }

	/** Stem to head, as it lies on the shelf */
	static constexpr float FlowerLengthCm = 20.0f;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RefreshVisibility();

	/** The first of the flowers the worker carries (SM_LifeFlower01_Tripo), lying on the shelf */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Flower;

	FDelegateHandle StateHandle;
};
