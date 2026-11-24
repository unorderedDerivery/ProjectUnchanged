// ProjectUnchanged - a box adrift on a flooded floor

#pragma once

#include "CoreMinimal.h"
#include "UnchangedInteractables.h"
#include "UnchangedFloatingBox.generated.h"

/** Looks like cargo somebody dropped. It rides the water, turning slowly, until somebody pulls it out. */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedFloatingBox : public AUnchangedInteractable
{
	GENERATED_BODY()

public:
	AUnchangedFloatingBox();

	UPROPERTY(EditAnywhere, Category="Unchanged")
	FName BoxId;

	/** World height of the floor it floats over; set by the villa when it places the box */
	float FloorZ = 0.0f;

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RefreshVisibility();

	FDelegateHandle StateHandle;

	/** Water height the box currently rides at; follows the floor's water a little late */
	float RideCm = 0.0f;
	float Age = 0.0f;

	/** How much of it sits under the surface */
	float DraughtCm = 9.0f;
};

/** A sheet of paper lying on the water */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedFloatingPaper : public AUnchangedFloatingBox
{
	GENERATED_BODY()

public:
	AUnchangedFloatingPaper();

	virtual FText GetPrompt(const APlayerController* PC) const override;
};
