// ProjectUnchanged - sound and screen reactions to game moments

#include "UnchangedReactions.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedInteractables.h"
#include "UnchangedVilla.h"
#include "ProjectUnchanged.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

bool UUnchangedHitModifier::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	Time += DeltaTime;
	Amount = FMath::Max(0.0f, Amount - DeltaTime * 0.9f);

	if (Amount > 0.0f)
	{
		InOutPOV.Rotation.Pitch += FMath::Sin(Time * 47.0f) * 1.6f * Amount;
		InOutPOV.Rotation.Yaw += FMath::Sin(Time * 61.0f) * 1.6f * Amount;
		InOutPOV.Rotation.Roll += FMath::Sin(Time * 29.0f) * 1.2f * Amount;
		InOutPOV.FOV += 5.0f * Amount;
	}

	return Super::ModifyCamera(DeltaTime, InOutPOV);
}

void UUnchangedHitModifier::ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
	PostProcessBlendWeight = FMath::Clamp(FMath::Max(Amount, Dread), 0.0f, 1.0f);
	PostProcessSettings.bOverride_SceneColorTint = true;
	PostProcessSettings.SceneColorTint = FLinearColor(1.0f, 0.12f, 0.1f);
	PostProcessSettings.bOverride_VignetteIntensity = true;
	PostProcessSettings.VignetteIntensity = 1.0f;
}

UUnchangedReactions::UUnchangedReactions()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUnchangedReactions::BeginPlay()
{
	Super::BeginPlay();

	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalPlayerController())
	{
		return;
	}

	for (const TCHAR* Name : { TEXT("SW_Knock"), TEXT("SW_Reply"), TEXT("SW_Delivered"), TEXT("SW_Pickup"), TEXT("SW_Shutter"), TEXT("SW_Harm"),
		TEXT("SW_Failed"), TEXT("SW_Elevator"), TEXT("SW_DayEnd"), TEXT("SW_BookAppear"), TEXT("SW_BookPick"), TEXT("SW_Ambience"), TEXT("SW_PageTurn"), TEXT("SW_LightsOut"), TEXT("SW_Follow"), TEXT("SW_Shoes"), TEXT("SW_ElevatorOut"), TEXT("SW_LampOut"), TEXT("SW_DoorCreak"), TEXT("SW_Dread"), TEXT("SW_Lap"), TEXT("SW_Wade"), TEXT("SW_WaterShift"), TEXT("SW_Drip"), TEXT("SW_SurgeGather"), TEXT("SW_Surge"), TEXT("SW_Step"), TEXT("SW_StepGrass"), TEXT("SW_Knock_2"), TEXT("SW_Knock_3"), TEXT("SW_Doorbell"), TEXT("SW_LampHumTube") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Unchanged/Audio/%s.%s"), Name, Name);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path))
		{
			Sounds.Add(Name, Sound);
		}
		else
		{
			UE_LOG(LogProjectUnchanged, Warning, TEXT("Sound %s is missing"), *Path);
		}
	}
	// four strides for each floor surface (GetStepSurface)
	for (const TCHAR* Surface : { TEXT("Terrazzo"), TEXT("Stair"), TEXT("Concrete"), TEXT("Grass"), TEXT("Sheet") })
	{
		for (int32 i = 1; i <= 4; ++i)
		{
			const FString Name = FString::Printf(TEXT("SW_Step_%s_%d"), Surface, i);
			if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Unchanged/Audio/%s.%s"), *Name, *Name)))
			{
				Sounds.Add(FName(*Name), Sound);
			}
		}
	}

	DoorAttenuation = NewObject<USoundAttenuation>(this);
	DoorAttenuation->Attenuation.bAttenuate = true;
	DoorAttenuation->Attenuation.bSpatialize = true;
	// loud at the door, gone a few doors away: a sound must point at one door, not at the whole floor
	DoorAttenuation->Attenuation.AttenuationShapeExtents = FVector(250.0f, 0.0f, 0.0f);
	DoorAttenuation->Attenuation.FalloffDistance = 800.0f;

	CloseAttenuation = NewObject<USoundAttenuation>(this);
	CloseAttenuation->Attenuation = DoorAttenuation->Attenuation;
	CloseAttenuation->Attenuation.AttenuationShapeExtents = FVector(150.0f, 0.0f, 0.0f);
	CloseAttenuation->Attenuation.FalloffDistance = 450.0f;

	CorridorAttenuation = NewObject<USoundAttenuation>(this);
	CorridorAttenuation->Attenuation = DoorAttenuation->Attenuation;
	CorridorAttenuation->Attenuation.AttenuationShapeExtents = FVector(200.0f, 0.0f, 0.0f);
	CorridorAttenuation->Attenuation.FalloffDistance = 3200.0f;

	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		ReactionHandle = Delivery->OnReaction.AddUObject(this, &UUnchangedReactions::HandleReaction);
	}

	GetWorld()->GetTimerManager().SetTimer(WadeTimer, this, &UUnchangedReactions::TickWade, 0.05f, true);

	if (PC->PlayerCameraManager)
	{
		HitModifier = Cast<UUnchangedHitModifier>(PC->PlayerCameraManager->AddNewCameraModifier(UUnchangedHitModifier::StaticClass()));
	}

	if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_Ambience")))
	{
		Ambience = UGameplayStatics::SpawnSound2D(this, *Sound, 0.8f);
	}
}

void UUnchangedReactions::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UUnchangedDeliverySubsystem* Delivery = World->GetSubsystem<UUnchangedDeliverySubsystem>())
		{
			Delivery->OnReaction.Remove(ReactionHandle);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UUnchangedReactions::Play2D(FName SoundName, float Volume)
{
	if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(SoundName))
	{
		UGameplayStatics::PlaySound2D(this, *Sound, Volume);
	}
}

bool UUnchangedReactions::IsDoorOnMyFloor(FName DoorId) const
{
	// a sound behind a door belongs to its floor: through the slab it would read as a cue on the floor above
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	const FUnchangedDoorDefinition* Door = Delivery ? Delivery->FindDoor(DoorId) : nullptr;
	return Door && IsOnFloor(Door->FloorId);
}

void UUnchangedReactions::PlayAtDoor(FName SoundName, FName DoorId)
{
	const TObjectPtr<USoundBase>* Sound = Sounds.Find(SoundName);
	if (!Sound || !IsDoorOnMyFloor(DoorId))
	{
		return;
	}

	for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It; ++It)
	{
		if (It->DoorId == DoorId)
		{
			Reply = UGameplayStatics::SpawnSoundAtLocation(this, *Sound, It->GetPhotoPoint(), FRotator::ZeroRotator, 2.2f, 1.0f, 0.0f, DoorAttenuation);
			return;
		}
	}
}

void UUnchangedReactions::PlayOnceAtDoor(FName SoundName, FName DoorId)
{
	const TObjectPtr<USoundBase>* Sound = Sounds.Find(SoundName);
	if (!Sound || !IsDoorOnMyFloor(DoorId))
	{
		return;
	}
	for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It; ++It)
	{
		if (It->DoorId == DoorId)
		{
			UGameplayStatics::PlaySoundAtLocation(this, *Sound, It->GetPhotoPoint(), FRotator::ZeroRotator, 1.0f, 1.0f, 0.0f, CloseAttenuation);
			return;
		}
	}
}

bool UUnchangedReactions::IsOnFloor(FName FloorId) const
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Pawn || !Delivery)
	{
		return false;
	}
	// the subsystem knows where each player last stood
	return Delivery->GetPlayerFloor(UUnchangedDeliverySubsystem::GetPlayerId(PC)) == FloorId;
}

void UUnchangedReactions::StopReply(float FadeSeconds)
{
	if (Reply)
	{
		Reply->FadeOut(FadeSeconds, 0.0f);
		Reply = nullptr;
	}
}

void UUnchangedReactions::Flicker(float Seconds, float EndScale)
{
	for (TActorIterator<AUnchangedVilla> It(GetWorld()); It; ++It)
	{
		It->FlickerLights(Seconds, EndScale);
	}
}

void UUnchangedReactions::TickSteps(const APawn* Pawn, const UUnchangedDeliverySubsystem* Delivery, const FString& PlayerId, bool bWading)
{
	// A step is heard only while the walker's own legs carry them over a floor: not while they are let down a shaft,
	// slide to a stop after letting go, or are pushed along by something else
	const double Now = GetWorld()->GetTimeSeconds();
	const float Passed = FMath::Min(float(Now - LastStepTickSeconds), 0.2f);
	LastStepTickSeconds = Now;
	const ACharacter* Walker = Cast<ACharacter>(Pawn);
	const UCharacterMovementComponent* Legs = Walker ? Walker->GetCharacterMovement() : nullptr;
	const float Speed = Pawn ? Pawn->GetVelocity().Size2D() : 0.0f;
	if (!Delivery || bWading || Speed < 80.0f || !Legs || !Legs->IsMovingOnGround() || Legs->GetCurrentAcceleration().IsNearlyZero())
	{
		// the first step after standing still lands half a stride in, so that a nudge of the stick makes no sound
		StepWait = 0.25f;
		return;
	}
	StepWait -= Passed;
	if (StepWait > 0.0f)
	{
		return;
	}
	// a person's pace: about two steps a second at a walk (250 cm/s), three at a run (600 cm/s)
	StepWait += FMath::GetMappedRangeValueClamped(FVector2D(250.0f, 600.0f), FVector2D(0.52f, 0.33f), Speed);
	if (Delivery->AreStepsSilent(PlayerId))
	{
		return;
	}
	// one of four strides on what is underfoot, never the same one twice running
	const FName Surface = Delivery->GetStepSurface(PlayerId);
	const bool bGrass = Surface == TEXT("Grass");
	int32 Which = FMath::RandRange(1, 4);
	FName Pick(*FString::Printf(TEXT("SW_Step_%s_%d"), *Surface.ToString(), Which));
	if (Pick == LastStep)
	{
		Which = Which % 4 + 1;
		Pick = FName(*FString::Printf(TEXT("SW_Step_%s_%d"), *Surface.ToString(), Which));
	}
	LastStep = Pick;
	const TObjectPtr<USoundBase>* Sound = Sounds.Find(Pick);
	if (!Sound)
	{
		Sound = Sounds.Find(bGrass ? FName(TEXT("SW_StepGrass")) : FName(TEXT("SW_Step")));
	}
	if (Sound)
	{
		// under the building's hum, not over it
		UGameplayStatics::PlaySound2D(this, *Sound, bGrass ? 0.4f : 0.22f, FMath::FRandRange(0.96f, 1.04f));
	}
}

void UUnchangedReactions::TickWade()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();

	// floors 2 to 6: the fluorescent tubes hum while the corridor's lights are on. A blackout (3) and the last lamp
	// going (4) take it with them; the stairwell and the lobby have none
	{
		const FName Floor = (PC && Delivery) ? Delivery->GetPlayerFloor(UUnchangedDeliverySubsystem::GetPlayerId(PC)) : NAME_None;
		const FUnchangedFloorDefinition* Def = Floor.IsNone() ? nullptr : Delivery->FindFloor(Floor);
		const bool bTubes = Def && Def->FloorNumber >= 2 && Def->FloorNumber <= 6 && !bDark
			&& !Delivery->IsFloorDark(Floor) && !Delivery->IsFloorDarkening(Floor) && Delivery->GetLampsLit(Floor) != 0;
		if (bTubes && !TubeHum)
		{
			if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_LampHumTube")))
			{
				TubeHum = UGameplayStatics::SpawnSound2D(this, *Sound, 0.35f);
				if (TubeHum)
				{
					TubeHum->FadeIn(0.6f, 0.35f);
				}
			}
		}
		else if (!bTubes && TubeHum)
		{
			// the lights cut out at once; walking off the floor lets it go more slowly
			TubeHum->FadeOut(bDark || (Def && Delivery->IsFloorDark(Floor)) ? 0.05f : 0.6f, 0.0f);
			TubeHum = nullptr;
		}
	}
	const bool bWading = Pawn && Delivery && Pawn->GetVelocity().Size2D() > 40.0f
		&& Delivery->IsFloorFlooded(Delivery->GetPlayerFloor(UUnchangedDeliverySubsystem::GetPlayerId(PC)));

	if (bWading && !WadeLoop)
	{
		if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_Wade")))
		{
			WadeLoop = UGameplayStatics::SpawnSound2D(this, *Sound, 0.6f);
			if (WadeLoop)
			{
				WadeLoop->FadeIn(0.2f, 1.0f);
			}
		}
	}
	else if (!bWading && WadeLoop)
	{
		// the water takes a moment to settle after the last step
		WadeLoop->FadeOut(0.5f, 0.0f);
		WadeLoop = nullptr;
	}
	TickSteps(Pawn, Delivery, PC ? UUnchangedDeliverySubsystem::GetPlayerId(PC) : FString(), bWading);

	// a rippling door keeps lapping until its rings stop
	const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = RippleLaps.CreateIterator(); It; ++It)
	{
		TPair<FName, double>& Lap = *It;
		// a day that starts over stills every door without saying so
		if (!Delivery || !Delivery->IsDoorRippling(Lap.Key))
		{
			It.RemoveCurrent();
		}
		else if (Now >= Lap.Value)
		{
			Lap.Value = Now + 1.6;
			PlayOnceAtDoor(TEXT("SW_Lap"), Lap.Key);
		}
	}
}

void UUnchangedReactions::RestoreAmbience()
{
	if (Ambience && Ambience->IsPlaying())
	{
		return;
	}
	if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_Ambience")))
	{
		Ambience = UGameplayStatics::SpawnSound2D(this, *Sound, 0.8f);
	}
}

void UUnchangedReactions::StartDark(FName FloorId)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Pawn || !Delivery || bDark)
	{
		return;
	}
	bDark = true;

	Play2D(TEXT("SW_LightsOut"));
	if (Ambience)
	{
		Ambience->FadeOut(0.4f, 0.0f);
	}
	if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_Dread")))
	{
		DreadLoop = UGameplayStatics::SpawnSound2D(this, *Sound, 0.7f);
		if (DreadLoop)
		{
			DreadLoop->FadeIn(4.0f, 1.0f);
		}
	}
	if (HitModifier)
	{
		HitModifier->SetDread(0.3f);
	}

	// the doors open one after another, starting with the one farthest from where the player stands
	DarkDoors.Reset();
	const FVector Here = Pawn->GetActorLocation();
	for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It; ++It)
	{
		const FUnchangedDoorDefinition* Door = Delivery->FindDoor(It->DoorId);
		if (Door && Door->FloorId == FloorId)
		{
			DarkDoors.Add(It->GetPhotoPoint());
		}
	}
	DarkDoors.Sort([&Here](const FVector& A, const FVector& B) { return FVector::DistSquared(A, Here) > FVector::DistSquared(B, Here); });
	DarkDoorIndex = 0;
	GetWorld()->GetTimerManager().SetTimer(DarkDoorTimer, this, &UUnchangedReactions::PlayNextDoor, 1.5f, true, 2.0f);
}

void UUnchangedReactions::PlayNextDoor()
{
	const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_DoorCreak"));
	if (!Sound || DarkDoors.Num() == 0)
	{
		return;
	}
	// once it has come all the way it stays at the nearest doors
	const int32 Index = FMath::Min(DarkDoorIndex, DarkDoors.Num() - 1);
	UGameplayStatics::PlaySoundAtLocation(this, *Sound, DarkDoors[Index], FRotator::ZeroRotator, 1.6f, FMath::FRandRange(0.9f, 1.05f), 0.0f, CorridorAttenuation);
	++DarkDoorIndex;
}

void UUnchangedReactions::StopDark()
{
	if (!bDark)
	{
		return;
	}
	bDark = false;
	GetWorld()->GetTimerManager().ClearTimer(DarkDoorTimer);
	if (DreadLoop)
	{
		DreadLoop->FadeOut(0.3f, 0.0f);
		DreadLoop = nullptr;
	}
	if (HitModifier)
	{
		HitModifier->SetDread(0.0f);
	}
	RestoreAmbience();
}

void UUnchangedReactions::PlayShutter()
{
	Play2D(TEXT("SW_Shutter"));
}

void UUnchangedReactions::HandleReaction(const FString& PlayerId, EUnchangedReaction Reaction, FName DoorId)
{
	// no player id: the building did it, and it can be heard by anyone near
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || (!PlayerId.IsEmpty() && PlayerId != UUnchangedDeliverySubsystem::GetPlayerId(PC)))
	{
		return;
	}

	switch (Reaction)
	{
	case EUnchangedReaction::CargoPicked: Play2D(TEXT("SW_Pickup")); break;
	case EUnchangedReaction::Knock:
	{
		// one knock of three, so two in a row are not the same sound twice
		static const FName Knocks[] = { TEXT("SW_Knock"), TEXT("SW_Knock_2"), TEXT("SW_Knock_3") };
		int32 Which = FMath::RandRange(0, 2);
		if (Knocks[Which] == LastKnock)
		{
			Which = (Which + FMath::RandRange(1, 2)) % 3;
		}
		LastKnock = Sounds.Contains(Knocks[Which]) ? Knocks[Which] : FName(TEXT("SW_Knock"));
		Play2D(LastKnock);
		break;
	}
	case EUnchangedReaction::ReplyStarted:
		// there is one reply voice; a second door must not leave the first one sounding with nothing to stop it
		StopReply(0.05f);
		PlayAtDoor(TEXT("SW_Reply"), DoorId);
		break;
	case EUnchangedReaction::ReplyEnded: StopReply(0.1f); break;
	case EUnchangedReaction::Delivered: Play2D(TEXT("SW_Delivered")); break;
	case EUnchangedReaction::Elevator: Play2D(TEXT("SW_Elevator")); break;
	case EUnchangedReaction::BookCollected: Play2D(TEXT("SW_BookPick")); break;

	case EUnchangedReaction::ReadingStarted: PlayOnceAtDoor(TEXT("SW_PageTurn"), DoorId); break;
	case EUnchangedReaction::LightsOut:
		if (IsOnFloor(DoorId))
		{
			Play2D(TEXT("SW_LightsOut"));
		}
		break;
	case EUnchangedReaction::LightsBack: break;

	case EUnchangedReaction::ShoesTurned: PlayOnceAtDoor(TEXT("SW_Shoes"), DoorId); break;
	case EUnchangedReaction::SillBoxGone: PlayOnceAtDoor(TEXT("SW_WaterShift"), DoorId); break;
	case EUnchangedReaction::ElevatorOut: Play2D(TEXT("SW_ElevatorOut")); break;

	case EUnchangedReaction::LampOut:
		if (IsOnFloor(DoorId))
		{
			Play2D(TEXT("SW_LampOut"));
		}
		break;
	case EUnchangedReaction::LampsAllOut:
		if (IsOnFloor(DoorId))
		{
			StartDark(DoorId);
		}
		break;
	case EUnchangedReaction::LampsRelit: StopDark(); break;
	case EUnchangedReaction::RippleStarted: RippleLaps.Add(DoorId, 0.0); break;
	case EUnchangedReaction::RippleStopped:
		// one drop into still water: the door is quiet again
		if (RippleLaps.Remove(DoorId) > 0)
		{
			PlayOnceAtDoor(TEXT("SW_Drip"), DoorId);
		}
		break;
	case EUnchangedReaction::SurgeGathering:
		// the water running back down the corridor: heard before the swell is seen
		if (IsOnFloor(DoorId))
		{
			Play2D(TEXT("SW_SurgeGather"), 1.0f);
		}
		break;
	case EUnchangedReaction::SurgeStarted:
		if (IsOnFloor(DoorId))
		{
			Play2D(TEXT("SW_Surge"), 1.0f);
		}
		break;
	// its own sound now: the elevator chime it borrowed was the one that rings twice for a rule
	case EUnchangedReaction::BellRang: PlayOnceAtDoor(Sounds.Contains(TEXT("SW_Doorbell")) ? TEXT("SW_Doorbell") : TEXT("SW_Elevator"), DoorId); break;
	case EUnchangedReaction::ReflectionStepped:
		// one step in the water, under the player's feet: someone looking at a shelf on the wall does not see it go
		// SW_Wade is the wading loop: played fire-and-forget it never ends (heard as footsteps that never go).
		// One stride of it, through a component that is faded out again
		if (IsOnFloor(DoorId))
		{
			if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_Wade")))
			{
				if (UAudioComponent* Step = UGameplayStatics::SpawnSound2D(this, *Sound, 0.9f))
				{
					TWeakObjectPtr<UAudioComponent> Weak(Step);
					FTimerHandle Handle;
					GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [Weak]()
					{
						if (Weak.IsValid())
						{
							Weak->FadeOut(0.3f, 0.0f);
						}
					}), 0.45f, false);
				}
			}
		}
		break;
	case EUnchangedReaction::WaterTurned:
		if (IsOnFloor(DoorId))
		{
			Play2D(TEXT("SW_WaterShift"), 0.5f);
		}
		break;
	case EUnchangedReaction::FloorReentered:
		if (IsOnFloor(DoorId))
		{
			// a lamp that was out ticks once more, and every pair of shoes has just finished turning
			Play2D(TEXT("SW_LampOut"), 0.8f);
			const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
			const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_Shoes"));
			for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); Delivery && Sound && It; ++It)
			{
				const FUnchangedDoorDefinition* Door = Delivery->FindDoor(It->DoorId);
				if (Door && Door->FloorId == DoorId && Door->bHasShoes)
				{
					UGameplayStatics::PlaySoundAtLocation(this, *Sound, It->GetPhotoPoint(), FRotator::ZeroRotator, 1.8f, 1.0f, 0.0f, CorridorAttenuation);
				}
			}
		}
		break;
	case EUnchangedReaction::FollowerStarted:
		// a step behind and below, a beat after each of the player's own
		if (!Follower)
		{
			if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(TEXT("SW_Follow")))
			{
				Follower = UGameplayStatics::SpawnSound2D(this, *Sound, 0.55f);
			}
		}
		break;
	case EUnchangedReaction::FollowerStopped:
		if (Follower)
		{
			Follower->FadeOut(0.4f, 0.0f);
			Follower = nullptr;
		}
		break;

	case EUnchangedReaction::Harmed:
		Play2D(TEXT("SW_Harm"));
		Flicker(0.6f, 1.0f);
		if (HitModifier)
		{
			HitModifier->Kick(1.0f);
		}
		break;

	case EUnchangedReaction::Failed:
		Play2D(TEXT("SW_Failed"));
		Flicker(3.5f, 0.0f);
		if (HitModifier)
		{
			HitModifier->Kick(2.0f);
		}
		if (Ambience)
		{
			Ambience->FadeOut(1.0f, 0.0f);
		}
		break;

	case EUnchangedReaction::BookAppeared:
		// the building notices: from here on it stays dim
		Play2D(TEXT("SW_BookAppear"));
		Flicker(2.5f, 0.45f);
		break;

	case EUnchangedReaction::DayStarted:
		Play2D(TEXT("SW_DayEnd"));
		StopReply(0.1f);
		// a day begun again after the last flower: the lights and the building's hum went out with it
		StopDark();
		RestoreAmbience();
		Flicker(0.2f, 1.0f);
		break;

	case EUnchangedReaction::Exited:
		Play2D(TEXT("SW_DayEnd"));
		StopReply(0.1f);
		if (Ambience)
		{
			Ambience->FadeOut(2.0f, 0.0f);
		}
		break;
	}
}
