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

	/** A red wash that stays without the shake, for as long as something is closing in; 0 turns it off */
	void SetDread(float Strength) { Dread = Strength; }

	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;

protected:

	float Amount = 0.0f;
	float Dread = 0.0f;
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

	/** A one-off sound at a door that nothing needs to stop */
	void PlayOnceAtDoor(FName SoundName, FName DoorId);

	bool IsOnFloor(FName FloorId) const;

	/** The floor's last lamp went out: the building's hum stops and doors start opening down the corridor, the far ones first */
	void StartDark(FName FloorId);
	void StopDark();
	void PlayNextDoor();
	void RestoreAmbience();

	/** Wading: the slosh of the player's own steps, for as long as they walk through a flooded floor */
	void TickWade();
	/** The worker's own steps on a dry floor: one every stride, of grass on floor 3 when it has come to that, and none on floor 4 while they are taken */
	void TickSteps(const class APawn* Pawn, const class UUnchangedDeliverySubsystem* Delivery, const FString& PlayerId, bool bWading);
	float StepWait = 0.25f;
	double LastStepTickSeconds = 0.0;

	/** Doors whose ripples are running, and when each laps next: the sound lasts exactly as long as the rings do */
	TMap<FName, double> RippleLaps;
	FTimerHandle WadeTimer;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WadeLoop;

	/** Door positions on the dark floor, farthest from the player first */
	TArray<FVector> DarkDoors;
	int32 DarkDoorIndex = 0;
	bool bDark = false;
	FTimerHandle DarkDoorTimer;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> DreadLoop;

	/** Carries the length of a corridor, so a door opening at the far end is still heard */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> CorridorAttenuation;
	bool IsDoorOnMyFloor(FName DoorId) const;

	/** The footsteps that follow on the stairs; one loop at a time */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Follower;
	void Flicker(float Seconds, float EndScale);

	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> DoorAttenuation;

	/** Quieter sounds you have to stand at the door to hear: pages turning, shoes */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> CloseAttenuation;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Ambience;

	/** the knock variant played last, so the next is another */
	FName LastKnock;
	/** the footstep variant played last, so the next is another */
	FName LastStep;
	/** floors 2 to 6: the corridor's fluorescent hum, while its lights are on */
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> TubeHum;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Reply;

	UPROPERTY()
	TObjectPtr<UUnchangedHitModifier> HitModifier;

	FDelegateHandle ReactionHandle;
};
