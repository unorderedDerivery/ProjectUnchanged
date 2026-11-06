// ProjectUnchanged - procedural greybox of the villa

#include "UnchangedVilla.h"
#include "UnchangedInteractables.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	// lobby room bounds, relative to the villa origin
	const FVector LobbyMin(0.0f, -500.0f, 0.0f);
	const FVector LobbyMax(1400.0f, 500.0f, 350.0f);

	// floor 2 corridor bounds, Z is added at build time
	const FVector CorridorMin(0.0f, -200.0f, 0.0f);
	const FVector CorridorMax(2000.0f, 200.0f, 300.0f);
}

AUnchangedVilla::AUnchangedVilla()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wall(TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray.MI_PrototypeGrid_Gray"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Floor(TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark.MI_PrototypeGrid_TopDark"));
	WallMaterial = Wall.Object;
	FloorMaterial = Floor.Object;
}

void AUnchangedVilla::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

void AUnchangedVilla::AddBox(const FVector& Center, const FVector& Size, UMaterialInterface* Material)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));

	UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
	Box->SetStaticMesh(Cube);
	Box->SetupAttachment(RootComponent);
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / 100.0f);
	Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	if (Material)
	{
		Box->SetMaterial(0, Material);
	}
	Box->RegisterComponent();
}

void AUnchangedVilla::AddRoom(const FVector& Min, const FVector& Max, float Thickness)
{
	const FVector Center = (Min + Max) * 0.5f;
	const FVector Size = Max - Min;
	const float T = Thickness;

	AddBox(FVector(Center.X, Center.Y, Min.Z - T * 0.5f), FVector(Size.X + 2 * T, Size.Y + 2 * T, T), FloorMaterial);
	AddBox(FVector(Center.X, Center.Y, Max.Z + T * 0.5f), FVector(Size.X + 2 * T, Size.Y + 2 * T, T), WallMaterial);
	AddBox(FVector(Center.X, Max.Y + T * 0.5f, Center.Z), FVector(Size.X, T, Size.Z), WallMaterial);
	AddBox(FVector(Center.X, Min.Y - T * 0.5f, Center.Z), FVector(Size.X, T, Size.Z), WallMaterial);
	AddBox(FVector(Min.X - T * 0.5f, Center.Y, Center.Z), FVector(T, Size.Y + 2 * T, Size.Z), WallMaterial);
	AddBox(FVector(Max.X + T * 0.5f, Center.Y, Center.Z), FVector(T, Size.Y + 2 * T, Size.Z), WallMaterial);
}

void AUnchangedVilla::AddLight(const FVector& Location, float Intensity, const FLinearColor& Color)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(Location);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Intensity);
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(900.0f);
	Light->SetMobility(EComponentMobility::Movable);
	Light->RegisterComponent();

	Lights.Add(Light);
	LightIntensities.Add(Intensity);
}

void AUnchangedVilla::AddPostProcess()
{
	UPostProcessComponent* Post = NewObject<UPostProcessComponent>(this);
	Post->bUnbound = true;
	Post->Settings.bOverride_AutoExposureMethod = true;
	Post->Settings.AutoExposureMethod = AEM_Manual;
	Post->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post->Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Post->Settings.bOverride_AutoExposureBias = true;
	Post->Settings.AutoExposureBias = ExposureBias;
	Post->Settings.bOverride_VignetteIntensity = true;
	Post->Settings.VignetteIntensity = 0.6f;
	Post->RegisterComponent();
}

void AUnchangedVilla::ApplyLightScale(float Scale)
{
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		Lights[i]->SetIntensity(LightIntensities[i] * Scale);
	}
}

void AUnchangedVilla::FlickerLights(float Seconds, float EndScale)
{
	FlickerEndScale = EndScale;
	FlickerEndTime = GetWorld()->GetTimeSeconds() + Seconds;
	GetWorldTimerManager().SetTimer(FlickerTimer, this, &AUnchangedVilla::TickFlicker, 0.06f, true);
}

void AUnchangedVilla::TickFlicker()
{
	if (GetWorld()->GetTimeSeconds() >= FlickerEndTime)
	{
		GetWorldTimerManager().ClearTimer(FlickerTimer);
		LightScale = FlickerEndScale;
		ApplyLightScale(LightScale);
		return;
	}
	ApplyLightScale(FMath::RandBool() ? 0.08f : FMath::FRandRange(0.5f, 1.0f));
}

void AUnchangedVilla::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;

	const FLinearColor Warm(1.0f, 0.82f, 0.6f);
	const FLinearColor Sick(0.85f, 0.95f, 0.8f);

	AddPostProcess();

	// --- 1F lobby ---------------------------------------------------------

	AddRoom(LobbyMin, LobbyMax, 20.0f);
	AddLight(FVector(400.0f, 0.0f, 320.0f), 25.0f, Warm);
	AddLight(FVector(1050.0f, 0.0f, 320.0f), 12.0f, Warm);

	// table for the book
	AddBox(FVector(1100.0f, -380.0f, 37.5f), FVector(90.0f, 90.0f, 75.0f), WallMaterial);

	LobbyStart = SpawnPart<APlayerStart>(FVector(400.0f, -150.0f, 100.0f), 90.0f);

	SpawnPart<AUnchangedCargoCounter>(FVector(700.0f, 420.0f, 0.0f), -90.0f);

	if (AUnchangedNoticeBoard* Board = SpawnPart<AUnchangedNoticeBoard>(FVector(300.0f, 498.0f, 0.0f), -90.0f))
	{
		Board->BoardId = TEXT("F1_BOARD");
	}

	SpawnPart<AUnchangedRecoveredBook>(FVector(1100.0f, -380.0f, 75.0f), 20.0f);
	SpawnPart<AUnchangedExitDoor>(FVector(1398.0f, 0.0f, 0.0f), 180.0f);

	// --- 2F corridor --------------------------------------------------------

	const FVector Up(0.0f, 0.0f, Floor2Z);
	AddRoom(CorridorMin + Up, CorridorMax + Up, 20.0f);
	AddLight(FVector(250.0f, 0.0f, 280.0f) + Up, 10.0f, Sick);
	AddLight(FVector(1000.0f, 0.0f, 280.0f) + Up, 6.0f, Sick);
	AddLight(FVector(1750.0f, 0.0f, 280.0f) + Up, 2.0f, Sick);

	if (AUnchangedNoticeBoard* Board = SpawnPart<AUnchangedNoticeBoard>(FVector(350.0f, 198.0f, 0.0f) + Up, -90.0f))
	{
		Board->BoardId = TEXT("F2_BOARD");
	}

	// explorer notes: one at the corridor end past 204, one wedged next to 202
	if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(FVector(1998.0f, 60.0f, 0.0f) + Up, 180.0f))
	{
		Note->EvidenceId = TEXT("EV-2-N1");
	}
	if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(FVector(860.0f, -198.0f, 0.0f) + Up, 90.0f))
	{
		Note->EvidenceId = TEXT("EV-2-N2");
	}

	struct FDoorSpot { const TCHAR* DoorId; const TCHAR* Label; float X; bool bNorth; };
	const FDoorSpot Doors[] = {
		{ TEXT("F2_201"), TEXT("201"), 700.0f, true },
		{ TEXT("F2_202"), TEXT("202"), 700.0f, false },
		{ TEXT("F2_203"), TEXT("203"), 1300.0f, true },
		{ TEXT("F2_204"), TEXT("204"), 1300.0f, false },
	};

	for (const FDoorSpot& Spot : Doors)
	{
		const FVector Location(Spot.X, Spot.bNorth ? 198.0f : -198.0f, 0.0f);
		if (AUnchangedDeliveryDoor* Door = SpawnPart<AUnchangedDeliveryDoor>(Location + Up, Spot.bNorth ? -90.0f : 90.0f))
		{
			Door->DoorId = Spot.DoorId;
			Door->SetLabel(Spot.Label);
		}
	}

	// --- elevators ----------------------------------------------------------

	if (AUnchangedElevator* Down = SpawnPart<AUnchangedElevator>(FVector(2.0f, 0.0f, 0.0f) + Up, 0.0f))
	{
		Down->TargetLocation = GetActorTransform().TransformPosition(FVector(180.0f, 0.0f, 100.0f));
		Down->TargetYaw = GetActorRotation().Yaw;
		Down->TargetName = LOCTEXT("ToLobby", "1층");
		Down->FloorId = TEXT("F2");
	}

	if (AUnchangedElevator* UpElevator = SpawnPart<AUnchangedElevator>(FVector(2.0f, 0.0f, 0.0f), 0.0f))
	{
		UpElevator->TargetLocation = GetActorTransform().TransformPosition(FVector(180.0f, 0.0f, 100.0f) + Up);
		UpElevator->TargetYaw = GetActorRotation().Yaw;
		UpElevator->TargetName = LOCTEXT("ToFloor2", "2층");
		UpElevator->FloorId = TEXT("F1");
	}
}

#undef LOCTEXT_NAMESPACE
