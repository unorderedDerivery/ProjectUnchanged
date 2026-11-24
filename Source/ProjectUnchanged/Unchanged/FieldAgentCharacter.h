// ProjectUnchanged - the field agent the player walks as

#pragma once

#include "CoreMinimal.h"
#include "ProjectUnchangedCharacter.h"
#include "FieldAgentCharacter.generated.h"

class USpotLightComponent;
class UInputAction;

/**
 *  The field agent the player walks as: walking, running with Shift (it never runs out), slowed in standing water.
 *  Its body, tablet and lantern are put on by FieldAgentAppearanceComponent and FieldAgentTabletComponent
 */
UCLASS()
class PROJECTUNCHANGED_API AFieldAgentCharacter : public AProjectUnchangedCharacter
{
	GENERATED_BODY()

	/** A light at the camera, kept for when the lantern's mesh cannot be loaded (the appearance hides it otherwise) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpotLightComponent* SpotLight;

protected:

	/** Sprint input action (Shift) */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* SprintAction;

	/** Walking speed */
	UPROPERTY(EditAnywhere, Category="Walk", meta = (ClampMin = 0, Units = "cm/s"))
	float WalkSpeed = 250.0f;

	/** Speed while Shift is held */
	UPROPERTY(EditAnywhere, Category="Walk", meta = (ClampMin = 0, Units = "cm/s"))
	float SprintSpeed = 600.0f;

	bool bSprinting = false;
	bool bWading = false;

	/** Sets the movement speed from the sprint key and the water */
	void ApplySpeed();

public:

	AFieldAgentCharacter();

	/** Walking through standing water: every speed is cut while it lasts */
	void SetWading(bool bInWater);

protected:

	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	void DoStartSprint();
	void DoEndSprint();
};
