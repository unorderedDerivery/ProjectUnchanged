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
	PostProcessBlendWeight = FMath::Clamp(Amount, 0.0f, 1.0f);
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
		TEXT("SW_Failed"), TEXT("SW_Elevator"), TEXT("SW_DayEnd"), TEXT("SW_BookAppear"), TEXT("SW_BookPick"), TEXT("SW_Ambience") })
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

	DoorAttenuation = NewObject<USoundAttenuation>(this);
	DoorAttenuation->Attenuation.bAttenuate = true;
	DoorAttenuation->Attenuation.bSpatialize = true;
	DoorAttenuation->Attenuation.AttenuationShapeExtents = FVector(200.0f, 0.0f, 0.0f);
	DoorAttenuation->Attenuation.FalloffDistance = 1000.0f;

	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		ReactionHandle = Delivery->OnReaction.AddUObject(this, &UUnchangedReactions::HandleReaction);
	}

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

void UUnchangedReactions::PlayAtDoor(FName SoundName, FName DoorId)
{
	const TObjectPtr<USoundBase>* Sound = Sounds.Find(SoundName);
	if (!Sound)
	{
		return;
	}

	for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It; ++It)
	{
		if (It->DoorId == DoorId)
		{
			Reply = UGameplayStatics::SpawnSoundAtLocation(this, *Sound, It->GetPhotoPoint(), FRotator::ZeroRotator, 1.0f, 1.0f, 0.0f, DoorAttenuation);
			return;
		}
	}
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

void UUnchangedReactions::PlayShutter()
{
	Play2D(TEXT("SW_Shutter"));
}

void UUnchangedReactions::HandleReaction(const FString& PlayerId, EUnchangedReaction Reaction, FName DoorId)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || PlayerId != UUnchangedDeliverySubsystem::GetPlayerId(PC))
	{
		return;
	}

	switch (Reaction)
	{
	case EUnchangedReaction::CargoPicked: Play2D(TEXT("SW_Pickup")); break;
	case EUnchangedReaction::Knock: Play2D(TEXT("SW_Knock")); break;
	case EUnchangedReaction::ReplyStarted: PlayAtDoor(TEXT("SW_Reply"), DoorId); break;
	case EUnchangedReaction::ReplyEnded: StopReply(0.1f); break;
	case EUnchangedReaction::Delivered: Play2D(TEXT("SW_Delivered")); break;
	case EUnchangedReaction::Elevator: Play2D(TEXT("SW_Elevator")); break;
	case EUnchangedReaction::BookCollected: Play2D(TEXT("SW_BookPick")); break;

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
