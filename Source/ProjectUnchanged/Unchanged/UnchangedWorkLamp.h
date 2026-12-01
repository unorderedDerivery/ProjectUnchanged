// ProjectUnchanged - floor 10's work lamp: a halogen head on three legs, plugged into a cable reel on the floor. It
// stands across the corridor from its door, so it lights the door from behind whoever stands there. E turns its head to
// the next way it can face (the floor by its foot, its door, and for one of them the tenth door). What a lamp is each
// day (UnchangedFloor10.h) and what turning it costs (UnchangedDeliveryFloor10.cpp) are kept elsewhere
#pragma once

#include "CoreMinimal.h"
#include "UnchangedInteractables.h"
#include "UnchangedFloor10.h"
#include "UnchangedWorkLamp.generated.h"

class USpotLightComponent;
class UPointLightComponent;
class UAudioComponent;

UCLASS()
class PROJECTUNCHANGED_API AUnchangedWorkLamp : public AUnchangedInteractable
{
	GENERATED_BODY()

public:

	AUnchangedWorkLamp();

	/** Slot is its place in the day's list (UnchangedFloor10::Lamps); DeckZ is floor 10's floor in the villa's space */
	void Init(int32 InSlot, float InDeckZ);

	virtual FText GetPrompt(const APlayerController* PC) const override;
	virtual void Interact(EUnchangedInput Input, APlayerController* PC) override;
	virtual bool IsInteractable() const override { return bActive; }
	virtual void Tick(float DeltaSeconds) override;

	/** The door it stands across from today, and which side of it (-1 toward the elevator) */
	int32 GetDoor() const { return Spec.Door; }
	int32 GetSide() const { return Spec.Side; }
	bool IsActiveLamp() const { return bActive; }
	bool IsFake() const { return Spec.bFake; }
	/** The door it lights now, or 0 while it faces the floor (the fake one never lights a door) */
	int32 GetAimDoor() const { return bActive && !Spec.bFake ? AimDoor : 0; }
	/** Whether the worker turned it to where it is; the morning's aim, and the tenth door on the last day, are not theirs */
	bool IsAimedByWorker() const { return bAimedByWorker; }
	int32 GetNoShadowDoor() const { return Spec.bNoShadow ? Spec.Door : 0; }
	int32 GetTwoShadowDoor() const { return Spec.bTwoShadows ? Spec.Door : 0; }

	/** For the bot: how many presses of E bring it round to Door from where it faces now (-1 if it cannot face it) */
	int32 PressesTo(int32 Door) const;

	/** Where the lamp's head is, in the world */
	FVector GetHeadLocation() const;

protected:

	virtual void BeginPlay() override;

private:

	/** Takes up the day's role: shown or not, what it is, and its morning aim */
	void ResetForDay(int32 Day);
	void SetAim(int32 Door, bool bByWorker);
	FVector AimPoint(int32 Door) const;
	FVector VillaPoint(const FVector& Local) const;
	void ShowParts(bool bShown);

	int32 Slot = 0;
	float DeckZ = 0.0f;
	bool bActive = false;
	bool bDetailedArt = false;
	UnchangedFloor10::FLampSpec Spec;
	/** 0 = the floor by its foot, 1..10 a door; -1 = turned onto the tenth door by nobody, the morning of the last day */
	int32 AimDoor = 0;
	bool bAimedByWorker = false;
	/** Turning it onto the tenth door is judged once the worker walks off and leaves it there */
	bool bTenthJudged = false;
	/** The fake one, touched: its head is turned on the worker for a moment */
	double GlareUntil = 0.0;
	int32 SeenSerial = -1;
	bool bOnFloor = false;
	bool bShadowHidden = false;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Head;
	UPROPERTY(Transient) TObjectPtr<USpotLightComponent> Beam;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> ReelFill;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Hum;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	/** The plugged cable (shown on real lamps) and the loose end (on the fake one) */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Cable;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LooseCable;
	/** Casts the second shadow: never seen, only its shadow in this lamp's light */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Ghost;
};
