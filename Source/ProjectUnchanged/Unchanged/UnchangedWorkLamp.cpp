// ProjectUnchanged - floor 10's work lamp (UnchangedWorkLamp.h)

#include "UnchangedWorkLamp.h"
#include "UnchangedDeliverySubsystem.h"
#include "FieldAgentAppearanceComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	constexpr float HeadZ = 118.0f;
	// how far the worker walks off before a lamp left on the tenth door is theirs to answer for
	constexpr float LeftLampCm = 250.0f;
	// the worker stands within this of a door to be in its light
	constexpr float InLightCm = 230.0f;
	// a site lamp turned on one door, not a floodlight: enough to see the door and a shadow on it
	constexpr float Candelas = 9.0f;

	enum EPart : int32 { LegA, LegB, LegC, Pole, Housing, LensPart, Reel, PartCount };
}

AUnchangedWorkLamp::AUnchangedWorkLamp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	// the box is only what the eye and E find: a column the size of the lamp
	SetBox(FVector(50.0f, 50.0f, 150.0f), FLinearColor::Black);
	Mesh->SetHiddenInGame(true);
	Mesh->SetCastShadow(false);
	DisplayName = LOCTEXT("WorkLampName", "작업등");

	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(Root);
	Head->SetRelativeLocation(FVector(0.0f, 0.0f, HeadZ));

	Beam = CreateDefaultSubobject<USpotLightComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Head);
	Beam->SetRelativeLocation(FVector(12.0f, 0.0f, 0.0f));
	Beam->SetIntensityUnits(ELightUnits::Candelas);
	Beam->SetIntensity(Candelas);
	Beam->SetLightColor(FLinearColor(1.0f, 0.8f, 0.55f));
	Beam->SetAttenuationRadius(800.0f);
	Beam->SetInnerConeAngle(16.0f);
	Beam->SetOuterConeAngle(26.0f);
	// A smaller emitter keeps the door-shadow edge readable without raising shadow quality for every light.
	Beam->SetSourceRadius(0.0f);
	Beam->SetCastShadows(true);
	// a faint beam in the dust, not a wall of light
	Beam->SetVolumetricScatteringIntensity(0.35f);
	// channel 0 is everything; channel 2 is only the second shadow (Ghost)
	Beam->SetLightingChannels(true, false, true);
	Beam->SetMobility(EComponentMobility::Movable);

	// A small, non-shadowing bounce near the reel keeps the plug readable
	// without illuminating the opposite door or altering its shadow mechanic.
	ReelFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("ReelFill"));
	ReelFill->SetupAttachment(Root);
	ReelFill->SetRelativeLocation(FVector(0.0f, -45.0f, 40.0f));
	ReelFill->SetIntensityUnits(ELightUnits::Candelas);
	ReelFill->SetIntensity(0.4f);
	ReelFill->SetLightColor(FLinearColor(1.0f, 0.88f, 0.72f));
	ReelFill->SetAttenuationRadius(90.0f);
	ReelFill->SetCastShadows(false);
	ReelFill->SetMobility(EComponentMobility::Movable);

	Hum = CreateDefaultSubobject<UAudioComponent>(TEXT("Hum"));
	Hum->SetupAttachment(Head);
	Hum->bAutoActivate = false;
	Hum->bOverrideAttenuation = true;
	Hum->AttenuationOverrides.bAttenuate = true;
	Hum->AttenuationOverrides.FalloffDistance = 650.0f;
	Hum->AttenuationOverrides.AttenuationShapeExtents = FVector(60.0f);
	Hum->SetVolumeMultiplier(0.45f);
	static ConstructorHelpers::FObjectFinder<USoundBase> HumSound(TEXT("/Game/Unchanged/Audio/SW_LampHum.SW_LampHum"));
	if (HumSound.Succeeded())
	{
		Hum->SetSound(HumSound.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	const auto MakePart = [&](const TCHAR* Name, UStaticMesh* Shape, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Shape);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		return Part;
	};
	// three splayed legs and a pole; the head is a yellow housing with its glass to the front (+X)
	Parts.SetNum(PartCount);
	Parts[LegA] = MakePart(TEXT("LegA"), Cube.Object, Root);
	Parts[LegB] = MakePart(TEXT("LegB"), Cube.Object, Root);
	Parts[LegC] = MakePart(TEXT("LegC"), Cube.Object, Root);
	Parts[Pole] = MakePart(TEXT("Pole"), Cube.Object, Root);
	Parts[Housing] = MakePart(TEXT("Housing"), Cube.Object, Head);
	Parts[LensPart] = MakePart(TEXT("Lens"), Cube.Object, Head);
	Parts[Reel] = MakePart(TEXT("Reel"), Cylinder.Object, Root);
	const struct { EPart Part; FVector At; FVector Size; FRotator Turn; } Layout[] =
	{
		{ LegA, FVector(14.0f, 0.0f, 22.0f), FVector(2.5f, 2.5f, 50.0f), FRotator(28.0f, 0.0f, 0.0f) },
		{ LegB, FVector(-7.0f, 12.0f, 22.0f), FVector(2.5f, 2.5f, 50.0f), FRotator(-14.0f, 0.0f, -28.0f) },
		{ LegC, FVector(-7.0f, -12.0f, 22.0f), FVector(2.5f, 2.5f, 50.0f), FRotator(-14.0f, 0.0f, 28.0f) },
		{ Pole, FVector(0.0f, 0.0f, HeadZ * 0.5f), FVector(3.0f, 3.0f, HeadZ), FRotator::ZeroRotator },
		{ Housing, FVector(-2.0f, 0.0f, 0.0f), FVector(14.0f, 24.0f, 18.0f), FRotator::ZeroRotator },
		{ LensPart, FVector(5.5f, 0.0f, 0.0f), FVector(1.0f, 20.0f, 14.0f), FRotator::ZeroRotator },
		{ Reel, FVector(0.0f, -45.0f, 14.0f), FVector(26.0f, 26.0f, 28.0f), FRotator(0.0f, 0.0f, 90.0f) },
	};
	for (const auto& L : Layout)
	{
		Parts[L.Part]->SetRelativeLocationAndRotation(L.At, L.Turn);
		Parts[L.Part]->SetRelativeScale3D(L.Size / 100.0f);
	}
	Parts[LensPart]->SetCastShadow(false);

	// the cable from the reel to the foot of the pole; the fake one's lies on the floor and stops short of it
	Cable = MakePart(TEXT("Cable"), Cube.Object, Root);
	Cable->SetRelativeLocation(FVector(0.0f, -22.0f, 1.0f));
	Cable->SetRelativeScale3D(FVector(1.2f, 46.0f, 1.2f) / 100.0f);
	LooseCable = MakePart(TEXT("LooseCable"), Cube.Object, Root);
	LooseCable->SetRelativeLocationAndRotation(FVector(18.0f, -48.0f, 0.8f), FRotator(0.0f, 35.0f, 0.0f));
	LooseCable->SetRelativeScale3D(FVector(1.2f, 30.0f, 1.2f) / 100.0f);

	// Use the authored floor-10 meshes as a complete set. If any is unavailable, retain the working blockout.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LampStand(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_WorkLampStand.SM_WorkLampStand"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LampHead(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_WorkLampHead.SM_WorkLampHead"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CableReel(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_CableReel.SM_CableReel"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CablePlugged(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_LampCable.SM_LampCable"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CableUnplugged(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_LampCableLoose.SM_LampCableLoose"));
	bDetailedArt = LampStand.Succeeded() && LampHead.Succeeded() && CableReel.Succeeded() && CablePlugged.Succeeded() && CableUnplugged.Succeeded();
	if (bDetailedArt)
	{
		Parts[LegA]->SetStaticMesh(nullptr);
		Parts[LegB]->SetStaticMesh(nullptr);
		Parts[LegC]->SetStaticMesh(nullptr);
		Parts[LensPart]->SetStaticMesh(nullptr);
		Parts[Pole]->SetStaticMesh(LampStand.Object);
		Parts[Pole]->SetRelativeTransform(FTransform::Identity);
		Parts[Housing]->SetStaticMesh(LampHead.Object);
		Parts[Housing]->SetRelativeTransform(FTransform::Identity);
		Parts[Reel]->SetStaticMesh(CableReel.Object);
		Parts[Reel]->SetRelativeTransform(FTransform(FVector(0.0f, -45.0f, 0.0f)));
		Cable->SetStaticMesh(CablePlugged.Object);
		Cable->SetRelativeTransform(FTransform::Identity);
		LooseCable->SetStaticMesh(CableUnplugged.Object);
		LooseCable->SetRelativeTransform(FTransform::Identity);
	}

	// a body's worth of shape standing nowhere anyone can see: only this lamp's light, on channel 2, finds it
	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(i == 0 ? TEXT("GhostBody") : TEXT("GhostHead"));
		Piece->SetStaticMesh(i == 0 ? Cylinder.Object : Sphere.Object);
		Piece->SetupAttachment(Root);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetHiddenInGame(true);
		Piece->SetCastHiddenShadow(true);
		Piece->SetCastShadow(false);
		Piece->bCastDynamicShadow = true;
		Piece->SetLightingChannels(false, false, true);
		Piece->SetRelativeScale3D(i == 0 ? FVector(0.36f, 0.30f, 1.45f) : FVector(0.24f));
		Ghost.Add(Piece);
	}
}

void AUnchangedWorkLamp::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const auto Paint = [this, Plain](const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* M = Plain ? UMaterialInstanceDynamic::Create(Plain, this) : nullptr;
		if (M)
		{
			M->SetVectorParameterValue(TEXT("Color"), Color);
		}
		return M;
	};
	UMaterialInstanceDynamic* Steel = Paint(FLinearColor(0.03f, 0.03f, 0.028f));
	UMaterialInstanceDynamic* Yellow = Paint(FLinearColor(0.35f, 0.25f, 0.02f));
	UMaterialInstanceDynamic* Glass = Paint(FLinearColor(1.0f, 0.9f, 0.7f));
	UMaterialInstanceDynamic* Orange = Paint(FLinearColor(0.45f, 0.12f, 0.02f));
	UMaterialInstanceDynamic* Rubber = Paint(FLinearColor(0.01f, 0.01f, 0.01f));
	if (!bDetailedArt)
	{
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			Parts[i]->SetMaterial(0, i == Housing ? Yellow : i == LensPart ? Glass : i == Reel ? Orange : Steel);
		}
		Cable->SetMaterial(0, Rubber);
		LooseCable->SetMaterial(0, Rubber);
	}
	ShowParts(false);
}

void AUnchangedWorkLamp::Init(int32 InSlot, float InDeckZ)
{
	Slot = InSlot;
	DeckZ = InDeckZ;
	SetLabel(FString());
}

FVector AUnchangedWorkLamp::VillaPoint(const FVector& Local) const
{
	const AActor* Villa = GetOwner();
	return Villa ? Villa->GetActorTransform().TransformPosition(Local) : Local;
}

FVector AUnchangedWorkLamp::AimPoint(int32 Door) const
{
	if (Door == 0)
	{
		// as it was left: tipped down at the floor a step toward the elevator, out of anyone's eyes
		const FVector2D Foot = UnchangedFloor10::LampFoot(Spec);
		return VillaPoint(FVector(Foot.X, Foot.Y - 140.0f, DeckZ));
	}
	// -1 is the tenth door as the last morning finds it
	const FVector2D Spot = UnchangedFloor10::DoorSpot(Door < 0 ? 10 : Door);
	return VillaPoint(FVector(Spot.X, Spot.Y, DeckZ + 95.0f));
}

FVector AUnchangedWorkLamp::GetHeadLocation() const
{
	return Head ? Head->GetComponentLocation() : GetActorLocation();
}

void AUnchangedWorkLamp::ShowParts(bool bShown)
{
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->SetVisibility(bShown);
	}
	Cable->SetVisibility(bShown && !Spec.bFake);
	LooseCable->SetVisibility(bShown && Spec.bFake);
	Beam->SetVisibility(bShown);
	ReelFill->SetVisibility(bShown && bDetailedArt);
	SetActorEnableCollision(bShown);
	if (bShown && !Spec.bFake)
	{
		if (!Hum->IsPlaying())
		{
			Hum->Play(FMath::FRand() * 1.5f);
		}
	}
	else
	{
		Hum->Stop();
	}
}

void AUnchangedWorkLamp::ResetForDay(int32 Day)
{
	const TArray<UnchangedFloor10::FLampSpec> Today = UnchangedFloor10::Lamps(Day);
	bActive = Today.IsValidIndex(Slot);
	Spec = bActive ? Today[Slot] : UnchangedFloor10::FLampSpec();
	if (bDetailedArt && bActive)
	{
		// The authored socket faces +X. Lamps stand on opposite walls, so mirror
		// the reel and its continuous cables to keep the socket facing the aisle.
		const float SocketSide = UnchangedFloor10::IsWestDoor(Spec.Door) ? -1.0f : 1.0f;
		// Adjacent stands are only 50 cm apart: their reels belong on their
		// outside edges. Mirror the whole cable with the reel, not just the plug.
		const float CableSide = Spec.Side < 0 ? 1.0f : -1.0f;
		const FVector ReelScale(SocketSide, CableSide, 1.0f);
		// turned round the foot as the day's spec says (the first pair's far reel), the cable with it
		const FRotator Turn(0.0f, Spec.ReelTurn, 0.0f);
		Parts[Reel]->SetRelativeLocationAndRotation(Turn.RotateVector(FVector(0.0f, Spec.Side * 45.0f, 0.0f)), Turn);
		ReelFill->SetRelativeLocation(Turn.RotateVector(FVector(0.0f, Spec.Side * 45.0f, 40.0f)));
		Parts[Reel]->SetRelativeScale3D(ReelScale);
		Cable->SetRelativeRotation(Turn);
		LooseCable->SetRelativeRotation(Turn);
		Cable->SetRelativeScale3D(ReelScale);
		LooseCable->SetRelativeScale3D(ReelScale);
	}
	bTenthJudged = false;
	GlareUntil = 0.0;
	// the foot by the wall across from its door, a little to one side of it
	const FVector2D Foot = UnchangedFloor10::LampFoot(Spec);
	SetActorLocation(VillaPoint(FVector(Foot.X, Foot.Y, DeckZ)));
	SetAim(UnchangedFloor10::MorningOnTenth(Day) && !Spec.bFake ? -1 : 0, false);
	if (Head)
	{
		Head->SetWorldRotation((AimPoint(AimDoor) - GetHeadLocation()).Rotation());
	}
	ShowParts(bActive && bOnFloor);
	// where the second shadow stands: beside the worker at the door, a step out from the wall
	if (Spec.bTwoShadows)
	{
		const FVector2D Spot = UnchangedFloor10::DoorSpot(Spec.Door);
		const FVector2D On = FMath::Lerp(Foot, Spot, 0.55f) + FVector2D(0.0f, -Spec.Side * 55.0f);
		const FVector Body = VillaPoint(FVector(On.X, On.Y, DeckZ + 72.0f));
		Ghost[0]->SetWorldLocation(Body);
		Ghost[1]->SetWorldLocation(Body + FVector(0.0f, 0.0f, 86.0f));
	}
}

void AUnchangedWorkLamp::SetAim(int32 Door, bool bByWorker)
{
	AimDoor = Door;
	bAimedByWorker = bByWorker;
	if (Door != 10)
	{
		bTenthJudged = false;
	}
}

int32 AUnchangedWorkLamp::PressesTo(int32 Door) const
{
	const TArray<int32> Aims = UnchangedFloor10::Aims(Spec);
	const int32 Want = Aims.IndexOfByKey(Door);
	if (Want == INDEX_NONE || Spec.bFake)
	{
		return -1;
	}
	// from the tenth door (the last morning) the first press brings it back to the elevator
	const int32 From = AimDoor < 0 ? INDEX_NONE : Aims.IndexOfByKey(AimDoor);
	if (From == INDEX_NONE)
	{
		return Want + 1;
	}
	return (Want - From + Aims.Num()) % Aims.Num();
}

FText AUnchangedWorkLamp::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("WorkLampPrompt", "E 작업등 돌리기");
}

void AUnchangedWorkLamp::Interact(EUnchangedInput Input, APlayerController* PC)
{
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (Input != EUnchangedInput::Primary || !Delivery || !bActive)
	{
		return;
	}
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	if (!Delivery->F10TurnLamp(PlayerId, this))
	{
		// the one with no cable does not turn: its head comes round on whoever took hold of it
		GlareUntil = GetWorld()->GetTimeSeconds() + 3.0;
		return;
	}
	const TArray<int32> Aims = UnchangedFloor10::Aims(Spec);
	const int32 From = AimDoor < 0 ? INDEX_NONE : Aims.IndexOfByKey(AimDoor);
	SetAim(Aims[(From + 1) % Aims.Num()], true);
	// the head turned by hand: a scrape and a click from its joint, one of two
	const TCHAR* Turn = FMath::RandBool() ? TEXT("/Game/Unchanged/Audio/SW_LampTurn.SW_LampTurn") : TEXT("/Game/Unchanged/Audio/SW_LampTurn_2.SW_LampTurn_2");
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, Turn))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetHeadLocation(), FRotator::ZeroRotator, 0.8f);
	}
}

void AUnchangedWorkLamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	UWorld* World = GetWorld();
	if (!Delivery || !World)
	{
		return;
	}
	APlayerController* PC = World->GetFirstPlayerController();
	ACharacter* Worker = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;

	// only lit, heard and found while the worker is on floor 10
	const bool bNowOnFloor = Worker && FMath::Abs(Worker->GetActorLocation().Z - VillaPoint(FVector(0.0f, 0.0f, DeckZ)).Z) < 250.0f;
	const int32 Serial = Delivery->GetF10Serial();
	if (Serial != SeenSerial)
	{
		SeenSerial = Serial;
		bOnFloor = bNowOnFloor;
		ResetForDay(Delivery->GetCurrentDay());
	}
	else if (bNowOnFloor != bOnFloor)
	{
		bOnFloor = bNowOnFloor;
		ShowParts(bActive && bOnFloor);
		if (UFieldAgentAppearanceComponent* Look = Worker ? Worker->FindComponentByClass<UFieldAgentAppearanceComponent>() : nullptr)
		{
			Look->SetFirstPersonShadow(bOnFloor);
		}
	}
	if (!bActive || !bOnFloor || !Worker)
	{
		if (bShadowHidden)
		{
			bShadowHidden = false;
			if (UFieldAgentAppearanceComponent* Look = Worker ? Worker->FindComponentByClass<UFieldAgentAppearanceComponent>() : nullptr)
			{
				Look->SetWorldShadowHidden(false);
			}
		}
		return;
	}

	// the head goes round to where it is turned; the fake one faces the floor, or the worker who touched it
	const double Now = World->GetTimeSeconds();
	const FVector Target = Spec.bFake && Now < GlareUntil ? Worker->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f) : AimPoint(Spec.bFake ? 0 : AimDoor);
	const FRotator Want = (Target - GetHeadLocation()).Rotation();
	Head->SetWorldRotation(FMath::RInterpTo(Head->GetComponentRotation(), Want, DeltaSeconds, 6.0f));

	const FVector2D WorkerAt(GetOwner() ? GetOwner()->GetActorTransform().InverseTransformPosition(Worker->GetActorLocation()) : Worker->GetActorLocation());

	// turned onto the tenth door and walked away from: the worker left it so
	if (AimDoor == 10 && bAimedByWorker && !bTenthJudged
		&& FVector2D::Distance(WorkerAt, FVector2D(GetOwner() ? GetOwner()->GetActorTransform().InverseTransformPosition(GetActorLocation()) : GetActorLocation())) > LeftLampCm)
	{
		bTenthJudged = true;
		Delivery->F10LeftOnTenth(UUnchangedDeliverySubsystem::GetPlayerId(PC), this);
	}

	// this lamp on its door does not light the worker: nothing of theirs throws a shadow while they stand in it
	if (Spec.bNoShadow)
	{
		const bool bHide = AimDoor == Spec.Door && FVector2D::Distance(WorkerAt, UnchangedFloor10::DoorSpot(Spec.Door)) < InLightCm;
		if (bHide != bShadowHidden)
		{
			bShadowHidden = bHide;
			if (UFieldAgentAppearanceComponent* Look = Worker->FindComponentByClass<UFieldAgentAppearanceComponent>())
			{
				Look->SetWorldShadowHidden(bHide);
			}
		}
	}
	// and this one, on its door, has someone standing in its light
	if (Spec.bTwoShadows)
	{
		const bool bThere = AimDoor == Spec.Door;
		for (UStaticMeshComponent* Piece : Ghost)
		{
			if (Piece->CastShadow != bThere)
			{
				Piece->SetCastShadow(bThere);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
