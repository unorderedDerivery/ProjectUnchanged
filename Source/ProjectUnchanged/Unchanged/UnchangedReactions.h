// ProjectUnchanged - sound and screen reactions to game moments

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "Components/ActorComponent.h"
#include "UnchangedTypes.h"
#include "UnchangedReactions.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** Shakes the view and washes it red after a hit; both fade out on their own */
UCLASS()
class PROJECTUNCHANGED_API UUnchangedHitModifier : public UCameraModifier
{
	GENERATED_BODY()

public:

	/** Strength 1 = a normal hit */
	void Kick(float Strength) { Amount = FMath::Max(Amount, Strength); }

	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;

protected:

	float Amount = 0.0f;
	float Time = 0.0f;
};

/** Presentation only: listens to the subsystem's reactions and never touches game state */
UCLASS()
class PROJECTUNCHANGED_API UUnchangedReactions : public UActorComponent
{
	GENERATED_BODY()

public:

	UUnchangedReactions();

	void PlayShutter();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void HandleReaction(const FString& PlayerId, EUnchangedReaction Reaction, FName DoorId);
	void Play2D(FName SoundName, float Volume = 1.0f);
	void PlayAtDoor(FName SoundName, FName DoorId);
	void StopReply(float FadeSeconds);
	void Flicker(float Seconds, float EndScale);

	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> DoorAttenuation;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Ambience;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Reply;

	UPROPERTY()
	TObjectPtr<UUnchangedHitModifier> HitModifier;

	FDelegateHandle ReactionHandle;
};
