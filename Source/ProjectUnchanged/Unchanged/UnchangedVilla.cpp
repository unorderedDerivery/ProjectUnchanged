// ProjectUnchanged - procedural greybox of the villa

#include "UnchangedVilla.h"
#include "UnchangedFont.h"
#include "Components/WidgetComponent.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/Text/STextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "NiagaraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedDemoContent.h"
#include "UnchangedFloatingBox.h"
#include "UnchangedWorkLamp.h"
#include "UnchangedInteractables.h"
#include "UnchangedMaze.h"
#include "UnchangedPlayerController.h"
#include "UnchangedWaterMirror.h"
#include "FieldAgentAppearanceComponent.h"
#include "UnchangedWaterProps.h"
#include "EngineUtils.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "KismetProceduralMeshLibrary.h"
#include "ProceduralMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "FieldAgentCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProjectUnchanged.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	// the printed running-person exit sign every stair door has (the old SM_ExitSign was a plain green box)
	const TCHAR* const ExitPictogram = TEXT("LobbyTripoReview/Meshes/SM_LobbyExitPictogram");

	// lobby room bounds, relative to the villa origin
	const FVector LobbyMin(0.0f, -500.0f, 0.0f);
	const FVector LobbyMax(1400.0f, 500.0f, 235.0f);

	// the office takes the lobby's south-east corner, from here to the walls
	const FVector OfficeMin(950.0f, -180.0f, 0.0f);

	// mats lie this far out from the door, toward the corridor
	const float MatOffset = 45.0f;

	// delivery floors are rectangles on a grid and share one plan; walls come from the outline
	const float Cell = 100.0f;
	const float WallThickness = 20.0f;
	const float CorridorCeiling = 235.0f;
	// Floor to floor. 260 left 243cm over the stairs, which read as about to hit the head in first person; 300 still felt
	// low from inside the well
	const float Storey = AUnchangedVilla::StoreyHeight;

	// How much the gathered swell lets go of each time the water is refreshed (ten times a second). Not one frame's
	// time, which would make the fade as fast as the frame rate; this is what that comes to at 60 frames a second
	const float SurgeFadeStep = 1.0f / 60.0f;

	// a floor that counts its lamps blinks the count: this long after the change, one blink this often, dark for this much of it
	const float LampBlinkDelay = 0.8f;
	const float LampBlinkPeriod = 0.6f;
	const float LampBlinkOff = 0.25f;

	// A storey is climbed in steps a built stair would have: 17 high, 28 deep. In the two stairwells that is two half
	// flights of ten with a landing between them, the stair turning back on itself; the four stairs between floors 7
	// and 8 are single flights of twenty
	const int32 StairSteps = 20;
	const float StairTread = 28.0f;
	// The landing at a stair door, from the door's wall to the first step. The half flights take 2.8 m of a well 9 m
	// long, and what is left beyond them is the landing the stair turns round on (2.8 m)
	const float StairLanding = 340.0f;
	// the wall the stair turns round, between the flight going up and the flight coming down
	const float StairSpine = 20.0f;

	// floors 7 and 8: lower overhead than the corridors below
	const float MazeCeiling = 220.0f;
	// floor 7's elevator car stands in a shaft cell under a ceiling of its own, over the car's light
	const float MazeCarCeiling = 250.0f;
	// an exit sign beside a stair door on floors 7 and 8, from the door's middle: half the door, its frame, half the sign
	const float ExitBesideDoor = 88.0f;
	// What follows there starts this far back along the way the player came and takes this long to arrive; standing and
	// looking back for LookSeconds stops it. Then it keeps away for QuietSeconds and until WalkMin to WalkMax more has
	// been walked.
	// Standing, and a whole second: the board says "멈춰서 돌아보십시오", and a glance of 0.2 s on the move would be
	// enough. Most sets of steps that come to a walker heeding nothing would be stopped so, by turning a corner
	// or turning to leave a door, without the walker having done anything about them
	const float MazeFollowFrom = 1400.0f;
	const float MazeFollowSeconds = 15.0f;
	const float MazeLookSeconds = 1.0f;
	const float MazeLookStillSpeed = 40.0f;
	const float MazeQuietSeconds = 90.0f;
	const float MazeWalkMin = 3500.0f;
	const float MazeWalkMax = 6000.0f;
	// Floor 7's rules kept by walking: the newest prints are not walked back over for more than this; now and then they are
	// in two rows, and a second follows this long after; a dark cell is one whose nearest lamp is out
	const float MazeBackOverCm = 300.0f;
	const float MazeTwoRowsChance = 0.34f;
	const double MazeSecondAfterSeconds = 3.0;
	// floor 8: running this long without a break costs a flower

	// A green lamp comes on after WalkMin to WalkMax of walking, one at a time, a lamp FromMin to FromMax ahead and in view.
	// StareSeconds of looking at it puts it out. Walked under (within UnderCm) and then PastCm on with it still lit costs a
	// flower. Lamps a day: 4, 6, 8 on the three days (the numbers are to be tuned by walking them)
	const float MazeGreenWalkMin = 4000.0f;
	const float MazeGreenWalkMax = 8000.0f;
	const float MazeGreenFromMin = 800.0f;
	const float MazeGreenFromMax = 1400.0f;
	const float MazeGreenStareSeconds = 2.5f;
	const float MazeGreenUnderCm = 120.0f;
	const float MazeGreenPastCm = 300.0f;
	const int32 MazeGreenFirstDay = 11;
	const int32 MazeGreensFirstDay = 4;
	const int32 MazeGreensMore = 2;
	const FLinearColor MazeLampWhite(0.75f, 1.0f, 0.85f);
	const FLinearColor MazeLampGreen(0.15f, 1.0f, 0.3f);

	// the floor whose corridor stands in water. Its corridor lies this far below the stair landings: one step down from each
	// stair door, so the water has somewhere to stay and the building is plainly not built like the floors below
	const int32 FloodedFloor = 5;
	const float FloodedSink = AUnchangedVilla::SinkOfFloor(FloodedFloor);

	// floor 6 lies deeper still: four steps down from its stair doors. Its water starts at the shin and climbs to the thigh
	const int32 DeepFloor = 6;
	const float DeepSink = AUnchangedVilla::SinkOfFloor(DeepFloor);

	// The corridor ceiling of the floor being built. A sunk floor's ceiling does not sink with it: floor 6's stays where an
	// ordinary floor's would be, so the room over the water is as tall as the water is deep; floor 5's rises as far as
	// the slab of floor 6 above it allows
	float ShellCeiling = CorridorCeiling;
	float CeilingOf(int32 FloorNumber)
	{
		return FloorNumber == DeepFloor ? CorridorCeiling + DeepSink : FloorNumber == FloodedFloor ? CorridorCeiling + 25.0f : CorridorCeiling;
	}

	// the east stairs start here
	const int32 FirstEastFloor = 2;

	// floor 2 is the tutorial: the elevator is the only way until its last day's work is done
	const int32 LastFloor2Day = 2;

	struct FCellRect { int32 X0, Y0, X1, Y1; };

	// East of the lobby, whose corner reaches x 1400 on the ground floor: the well starts there and widens eastward
	const FCellRect Stairwell = { 14, 4, 20, 13 };

	// behind the east exit; it only joins the delivery floors, never the lobby
	const FCellRect EastStairwell = { 32, -3, 41, 3 };

	// A place told from a stair door: the middle of the door on its wall line, then this far along the wall, this far out
	// into the corridor, this high. The door, its sign, its lamp and whatever measures from it all ask here. (The exit
	// signs once kept numbers of their own, and stayed where they were when the wells were widened.)
	FVector StairDoorSpot(bool bEast, float Along = 0.0f, float Out = 0.0f, float Z = 0.0f)
	{
		return bEast
			? FVector(EastStairwell.X0 * Cell - Out, (EastStairwell.Y0 + EastStairwell.Y1) * Cell * 0.5f + Along, Z)
			: FVector((Stairwell.X0 + Stairwell.X1) * Cell * 0.5f + Along, Stairwell.Y0 * Cell - Out, Z);
	}

	const FCellRect FloorPlan[] =
	{
		{ 0, -16, 2, 16 },      // west wing
		{ 30, -16, 32, 16 },    // east wing
		{ 0, -1, 32, 1 },       // bar between the wings, no flats on it
		{ 12, -5, 20, -1 },     // elevator hall
		{ 14, 1, 18, 4 },       // stair lobby
		Stairwell,
		EastStairwell,
		{ 13, -7, 15, -5 },     // elevator cabins
		{ 17, -7, 19, -5 },
		{ 0, 14, 8, 16 },       // the four tips turn inward
		{ 24, 14, 32, 16 },
		{ 0, -16, 8, -14 },
		{ 24, -16, 32, -14 },
	};

	// each wing has a door at its four corners and its middle, numbered north to south, west wing first; the east middle is the exit
	struct FDoorSpot { int32 Room; FVector Location; float Yaw; };
	const FDoorSpot DoorSpots[] =
	{
		{ 1, FVector(100.0f, 1598.0f, 0.0f), -90.0f },
		{ 2, FVector(798.0f, 1500.0f, 0.0f), 180.0f },
		{ 3, FVector(2.0f, 0.0f, 0.0f), 0.0f },
		{ 4, FVector(798.0f, -1500.0f, 0.0f), 180.0f },
		{ 5, FVector(100.0f, -1598.0f, 0.0f), 90.0f },
		{ 6, FVector(3100.0f, 1598.0f, 0.0f), -90.0f },
		{ 7, FVector(2402.0f, 1500.0f, 0.0f), 0.0f },
		{ 8, FVector(2402.0f, -1500.0f, 0.0f), 0.0f },
		{ 9, FVector(3100.0f, -1598.0f, 0.0f), 90.0f },
	};

	// beside the notice board, on the way out of the elevators
	const FVector FloorMapPlate(1300.0f, 98.0f, 0.0f);

	// Floor 10 is one corridor and one elevator: the west car's doors open straight onto it, and it runs on for twenty
	// metres, as wide as the car, then two more past the last door the plan shows, to the end wall. No hall, no bar, no
	// wings, and the east car does not come this high
	const int32 LineFloor = 10;
	const FCellRect LinePlan[] =
	{
		{ 13, -5, 15, 17 },     // the corridor
		{ 13, -7, 15, -5 },     // the one elevator cabin
	};
	// Doors two metres apart along it, odd numbers on the west wall and even on the east, so that no two face each other.
	// The board counts nine (1001~1009); a tenth hangs in the last two metres, its plate blank until day 16
	const float LineStart = -500.0f;
	const float LineFirstDoor = -200.0f;
	const float LineDoorPitch = 200.0f;
	const int32 LineDoors = 10;
	const int32 LinePlannedDoors = 9;
	const float LineWestWall = 1300.0f;
	const float LineEastWall = 1500.0f;
	const float LineEnd = 1700.0f;

	// Floor 10's finish stops part of the way along: wallpaper, tile and ceiling as far as so many doors from the elevator,
	// bare concrete and work lamps beyond. Overnight the bare part grows toward the elevator ("마감없는 곳이
	// 늘어나는 방향으로"). The corridor is told apart in the two-metre stretch each door stands in
	const int32 LineFinishedFirstDay = 5;
	const int32 LineFinishedSecondDay = 3;
	const int32 LineSecondDay = 16;

	// The plan BuildFloorShell lays out, and whether it has the two stairwells in it
	TConstArrayView<FCellRect> ShellPlan = FloorPlan;
	bool bShellStairs = true;
	// Floor 10 keeps its walls in one-metre pieces, and every box of its shell is handed back, so that a stretch of the
	// corridor can change what it is made of
	bool bShellSplit = false;
	TArray<UStaticMeshComponent*>* ShellCapture = nullptr;

	bool IsStairCell(int32 X, int32 Y)
	{
		const auto Inside = [X, Y](const FCellRect& Rect)
		{
			return X >= Rect.X0 && X < Rect.X1 && Y >= Rect.Y0 && Y < Rect.Y1;
		};
		return bShellStairs && (Inside(Stairwell) || Inside(EastStairwell));
	}

	float CellCeiling(int32 X, int32 Y)
	{
		return IsStairCell(X, Y) ? Storey : ShellCeiling;
	}

	/** Splits integers into [start, end) ranges of consecutive values */
	TArray<FIntPoint> ConsecutiveRuns(TArray<int32> Values)
	{
		Values.Sort();
		TArray<FIntPoint> Runs;
		for (const int32 Value : Values)
		{
			if (!Runs.IsEmpty() && Runs.Last().Y == Value)
			{
				Runs.Last().Y = Value + 1;
			}
			else
			{
				Runs.Add(FIntPoint(Value, Value + 1));
			}
		}
		return Runs;
	}
}

AUnchangedVilla::AUnchangedVilla()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wall(TEXT("/Game/Unchanged/Art/Materials/M_RealWall.M_RealWall"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Floor(TEXT("/Game/Unchanged/Art/Materials/M_RealFloor.M_RealFloor"));
	WallMaterial = Wall.Object;
	FloorMaterial = Floor.Object;

	// found here rather than loaded by path when the floor is built, so the cooker follows them into the package
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Water(TEXT("/Game/Unchanged/Art/Materials/M_Water.M_Water"));
	WaterMaterial = Water.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mark(TEXT("/Game/Unchanged/Art/Materials/M_RealSurface.M_RealSurface"));
	MarkMaterial = Mark.Object;
}

void AUnchangedVilla::BeginPlay()
{
	Super::BeginPlay();
	Build();

	// the parts that keep looking their state up, filed by the floor they stand on (RefreshFloorParts)
	FloorParts.Reset();
	FloorPartFloors.Reset();
	FloorPartsLive = FIntPoint::ZeroValue;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() == this && (It->IsA<AUnchangedDeliveryDoor>() || It->IsA<AUnchangedDoorShoes>() || It->IsA<AUnchangedStrayShoe>()))
		{
			// the same margin RefreshFloorLights reads the player's floor with: a sunken corridor still counts as its floor
			const float Z = GetActorTransform().InverseTransformPosition(It->GetActorLocation()).Z;
			FloorParts.Add(*It);
			FloorPartFloors.Add(1 + FMath::FloorToInt32((Z + DeepSink + 12.0f) / StoreyHeight));
		}
	}

	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedVilla::RefreshStairDoors);
		DayHandle = Delivery->OnDayStarted.AddUObject(this, &AUnchangedVilla::ShutStairDoors);
	}
	RefreshStairDoors();

	GetWorldTimerManager().SetTimer(FloorLightTimer, this, &AUnchangedVilla::RefreshFloorLights, 0.1f, true);
	GetWorldTimerManager().SetTimer(NeonTimer, this, &AUnchangedVilla::TickNeon, 0.08f, true);
}

void AUnchangedVilla::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->OnStateChanged.Remove(StateHandle);
		Delivery->OnDayStarted.Remove(DayHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AUnchangedVilla::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (IsPreview())
	{
		bBuilt = false;
		Build();
	}
}

void AUnchangedVilla::AddMarker(UClass* Class, const FVector& Location, float Yaw, const FString& Label)
{
	const FTransform Frame(FRotator(0.0f, Yaw, 0.0f), Location);
	// The completed lift is visible in the editor on the same floors as in play.
	const int32 PreviewFloor = FMath::RoundToInt(Location.Z / StoreyHeight) + 1;
	if (Class == AUnchangedElevatorCabin::StaticClass() && (PreviewFloor == 1 || PreviewFloor == 2 || PreviewFloor == 9 || PreviewFloor == 10))
	{
		AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftHall_D"), Location, Yaw, false);
		AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCar_D"), Location, Yaw, false);
		AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftHallPanel_E"), Frame.TransformPosition(FVector(118.4f, 87.0f, 98.0f)), Yaw, false);
		if (PreviewFloor != 10) AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCallUp_E"), Frame.TransformPosition(FVector(121.0f, 87.0f, 123.0f)), Yaw, false);
		if (PreviewFloor != 1) AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCallDown_E"), Frame.TransformPosition(FVector(121.0f, 87.0f, 111.0f)), Yaw, false);
		AddLabel(FTransform(FRotator::ZeroRotator, FVector(121.6f, 87.0f, 146.0f)) * Frame, FString::FromInt(PreviewFloor), 5.8f);
		for (const float Side : { -1.0f, 1.0f })
			AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftLeaf_D"), Frame.TransformPosition(FVector(86.0f, Side * 28.0f, 106.0f)), Yaw, false);
		return;
	}

	if (const AUnchangedInteractable* Part = Cast<AUnchangedInteractable>(Class->GetDefaultObject()))
	{
		const UStaticMeshComponent* Source = Part->GetPreviewMesh();
		UStaticMeshComponent* Shape = MakeComponent<UStaticMeshComponent>();
		Shape->SetStaticMesh(Source->GetStaticMesh());
		Shape->SetMaterial(0, Source->GetMaterial(0));
		Shape->SetupAttachment(RootComponent);
		Shape->SetRelativeTransform(Source->GetRelativeTransform() * Frame);
		Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shape->RegisterComponent();
	}

	FString Name = Label;
	if (Name.IsEmpty())
	{
		Name = Class->GetName();
		Name.RemoveFromStart(TEXT("Unchanged"));
	}

	AddLabel(FTransform(FRotator::ZeroRotator, FVector(14.0f, 0.0f, 235.0f)) * Frame, Name, 26.0f);
}

void AUnchangedVilla::AddLabel(const FTransform& Frame, const FString& Text, float WorldSize)
{
	UTextRenderComponent* Tag = MakeComponent<UTextRenderComponent>();
	Tag->SetupAttachment(RootComponent);
	Tag->SetRelativeTransform(Frame);
	Tag->SetHorizontalAlignment(EHTA_Center);
	Tag->SetVerticalAlignment(EVRTA_TextCenter);
	Tag->SetWorldSize(WorldSize);
	Tag->SetTextRenderColor(FColor(255, 214, 90));
	Tag->SetText(FText::FromString(Text));
	Tag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tag->RegisterComponent();
}

void AUnchangedVilla::AddPreviewLighting()
{
	// the room lights stay inside the walls, so the outside would be black without these;
	// shadows are off so one floor does not darken the floor below it
	// the editor warns unless one of them is named the main light
	const struct { FRotator Rotation; float Intensity; int32 Priority; } Sides[] =
	{
		{ FRotator(-55.0f, 60.0f, 0.0f), 2.5f, 1 },
		{ FRotator(-35.0f, -120.0f, 0.0f), 1.0f, 0 },
	};

	for (const auto& Side : Sides)
	{
		UDirectionalLightComponent* Light = MakeComponent<UDirectionalLightComponent>();
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeRotation(Side.Rotation);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensity(Side.Intensity);
		Light->SetCastShadows(false);
		Light->ForwardShadingPriority = Side.Priority;
		Light->RegisterComponent();
	}
}

void AUnchangedVilla::AddBox(const FVector& Center, const FVector& Size, UMaterialInterface* Material, const FRotator& Rotation)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));

	UStaticMeshComponent* Box = MakeComponent<UStaticMeshComponent>();
	Box->SetStaticMesh(Cube);
	Box->SetupAttachment(RootComponent);
	Box->SetRelativeLocation(Center);
	Box->SetRelativeRotation(Rotation);
	Box->SetRelativeScale3D(Size / 100.0f);
	Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	if (Material)
	{
		Box->SetMaterial(0, Material);
	}
	Box->RegisterComponent();
	if (ShellCapture)
	{
		ShellCapture->Add(Box);
	}
}

UStaticMeshComponent* AUnchangedVilla::AddArt(const TCHAR* MeshPath, const FVector& Location, float Yaw, bool bCollide, float Roll)
{
	UStaticMesh* ArtMesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
	if (!ArtMesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = MakeComponent<UStaticMeshComponent>();
	Piece->SetStaticMesh(ArtMesh);
	Piece->SetupAttachment(RootComponent);
	Piece->SetRelativeLocation(Location);
	Piece->SetRelativeRotation(FRotator(0.0f, Yaw, Roll));
	if (bCollide)
	{
		Piece->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		// furniture stops bodies, not the eye: its box covers everything on top of it, like the ledger on the office desk
		Piece->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Piece->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	else
	{
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Piece->RegisterComponent();
	return Piece;
}

void AUnchangedVilla::AddExitSign(const FVector& DoorFoot, float Yaw, float Ceiling, float FlickerChance)
{
	// The sign is 16 cm tall. It goes in the middle of what wall there is over the door, and is made smaller where
	// that wall is lower than the sign: a sunken corridor's ceiling, an alley's
	const float DoorTop = 210.0f;
	const float Room = FMath::Max(Ceiling - DoorTop, 6.0f);
	const float Scale = FMath::Clamp((Room - 1.0f) / 16.0f, 0.5f, 1.0f);
	const float Height = FMath::Min(DoorTop + Room * 0.5f, 222.0f);
	ExitSignSpots.Add(FTransform(FRotator(0.0f, Yaw, 0.0f), DoorFoot));
	if (LightBuildFloor == 2 || LightBuildFloor == 9)
	{
		if (auto* Sign = AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_LobbyExitPictogram"), DoorFoot + FVector(0,0,Height), Yaw, false))
		{
			Sign->SetRelativeScale3D(FVector(Scale));
			return;
		}
	}
	// on floors 7 and 8 green is the colour of the door that waits, and the sign's spill tinted the alley by the stair
	// door: there it only lights itself and a hand round it
	const bool bMaze = UnchangedMaze::IsFloor(LightBuildFloor);
	AddNeon(ExitPictogram, DoorFoot + FVector(0.0f, 0.0f, Height), Yaw, FLinearColor(0.1f, 1.0f, 0.35f), bMaze ? 0.15f : 0.6f, FlickerChance, Scale);
}

void AUnchangedVilla::AddStairFloorSign(bool bEast, int32 FloorNumber, const FVector& Landing)
{
	// the plates were made for floors 2 to 10 (Tools/art/build_flyers_neon.py)
	if (FloorNumber < 2 || FloorNumber > 10)
	{
		return;
	}
	// The plate is 36 cm tall and the door 210: it hangs between the door's top and the landing of the floor above.
	// Steady, and dim: the well has its own bulbs, and this is only there to be read
	const FString Sign = FString::Printf(TEXT("SM_FloorSign%d"), FloorNumber);
	AddNeon(*Sign, StairDoorSpot(bEast, 0.0f, -(WallThickness * 0.5f + 0.5f), 252.0f) + Landing, bEast ? 0.0f : 90.0f, FLinearColor(0.2f, 0.85f, 1.0f), 0.5f, 0.0f);
}

void AUnchangedVilla::AddNeon(const TCHAR* Name, const FVector& Location, float Yaw, const FLinearColor& Glow, float Candelas, float FlickerChance, float Scale)
{
	// a bare name is a mesh in Art/, a path with folders (Floor/Meshes/SM_X) is under Art/ too
	const FString Leaf = FPaths::GetBaseFilename(Name);
	UStaticMeshComponent* Piece = AddArt(*FString::Printf(TEXT("/Game/Unchanged/Art/%s.%s"), Name, *Leaf), Location, Yaw, false);
	if (Piece && Scale != 1.0f)
	{
		Piece->SetRelativeScale3D(FVector(Scale));
	}
	if (!Piece || IsPreview())
	{
		return;
	}

	const int32 Sign = NeonFlicker.Num();
	NeonFlicker.Add(FlickerChance);
	NeonOutUntil.Add(0.0);
	for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
	{
		float Strength = 0.0f;
		UMaterialInstanceDynamic* MID = Piece->CreateDynamicMaterialInstance(Slot);
		if (MID && MID->GetScalarParameterValue(FName(TEXT("EmissiveStrength")), Strength) && Strength > 0.0f)
		{
			NeonMaterials.Add(MID);
			NeonMaterialSign.Add(Sign);
			NeonMaterialStrength.Add(Strength);
		}
	}

	// the sign's own colour spilling onto the wall and floor in front of it
	UPointLightComponent* Light = MakeComponent<UPointLightComponent>();
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(Location + FRotator(0.0f, Yaw, 0.0f).RotateVector(FVector(30.0f, 0.0f, 0.0f)));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Candelas);
	Light->SetLightColor(Glow);
	Light->SetAttenuationRadius(320.0f);
	Light->SetCastShadows(false);
	Light->SetMobility(EComponentMobility::Movable);
	Light->RegisterComponent();
	NeonLights.Add(Light);
	NeonLightStrength.Add(Candelas);
	NeonLightFloors.Add(LightBuildFloor);
}

void AUnchangedVilla::TickNeon()
{
	const double Now = GetWorld()->GetTimeSeconds();
	TArray<float> Factor;
	Factor.Init(1.0f, NeonFlicker.Num());
	for (int32 i = 0; i < NeonFlicker.Num(); ++i)
	{
		// a dead tube for a moment now and then, the way old neon goes
		if (NeonFlicker[i] > 0.0f && Now >= NeonOutUntil[i] && FMath::FRand() < NeonFlicker[i])
		{
			NeonOutUntil[i] = Now + FMath::FRandRange(0.06f, 0.3f);
		}
		if (Now < NeonOutUntil[i])
		{
			Factor[i] = 0.04f;
		}
	}
	for (int32 i = 0; i < NeonMaterials.Num(); ++i)
	{
		if (NeonMaterials[i] && Factor.IsValidIndex(NeonMaterialSign[i]))
		{
			NeonMaterials[i]->SetScalarParameterValue(TEXT("EmissiveStrength"), NeonMaterialStrength[i] * Factor[NeonMaterialSign[i]]);
		}
	}
	for (int32 i = 0; i < NeonLights.Num(); ++i)
	{
		if (NeonLights[i] && Factor.IsValidIndex(i))
		{
			NeonLights[i]->SetIntensity(NeonLightStrength[i] * Factor[i]);
		}
	}
}

void AUnchangedVilla::AddStairDoor(const FVector& Location, float Yaw, float Swing, bool bEast)
{
	// every stair door is the fire door modelled for the lobby: frame, leaf and closer arm
	UStaticMesh* Leaf = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_StairDoor_AlignedLeaf"));
	UStaticMesh* Arm = Leaf ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_06_CloserArm")) : nullptr;
	UStaticMesh* Frame = Arm ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_06_DoorFrame")) : nullptr;
	if (Frame)
	{
		AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_06_DoorFrame"), Location, Yaw, false);
		if (IsPreview())
		{
			AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_StairDoor_AlignedLeaf"), Location, Yaw, false);
			const FVector A(-9.0f, 30.0f, 207.5f), B(-15.0f, 5.5f, 207.5f);
			const FVector Delta = B - A;
			const float Distance = Delta.Size();
			const FVector Along = Delta / Distance;
			const float Reach = (28.0f * 28.0f - 30.0f * 30.0f + Distance * Distance) / (2.0f * Distance);
			const FVector Joint = A + Reach * Along - FMath::Sqrt(FMath::Max(0.0f, 28.0f * 28.0f - Reach * Reach)) * FVector(-Along.Y, Along.X, 0.0f);
			const FVector Points[3] = { A, Joint, B };
			for (int32 i = 0; i < 2; ++i)
			{
				const FVector Span = Points[i + 1] - Points[i];
				if (UStaticMeshComponent* Link = AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_06_CloserArm"), Location + FRotator(0.0f, Yaw, 0.0f).RotateVector(Points[i]), Yaw + Span.Rotation().Yaw, false))
					Link->SetRelativeScale3D(FVector(Span.Size() / 100.0f, 1.0f, 1.0f));
			}
			return;
		}
	}
	if (AUnchangedStairDoor* Door = SpawnPart<AUnchangedStairDoor>(Location, Yaw, TEXT("비상구")))
	{
		if (Frame) Door->SetRepairedArt(Leaf, Arm);
		Door->SwingYaw = Swing;
		StairDoors.Add(Door);
		StairDoorFloors.Add(LightBuildFloor);
		StairDoorEast.Add(bEast);
	}
}

float AUnchangedVilla::StairLane(bool bEast, bool bUp)
{
	const float Mid = (bEast ? EastStairwell.Y0 + EastStairwell.Y1 : Stairwell.X0 + Stairwell.X1) * Cell * 0.5f;
	return Mid + (bUp ? -0.5f : 0.5f) * (StairSpine + StairFlightWidth);
}

bool AUnchangedVilla::IsOutOfSurge(const FVector2D& Spot)
{
	// the corridors that run off the ends of the wings, where the doors at the tips are: the same test M_Water makes
	const bool bDeadEnd = FMath::Abs(Spot.Y) >= 1400.0f && FMath::Abs(Spot.X - 1600.0f) < 1330.0f;
	// behind a stair door: the wells are not part of the corridors the water runs down
	const bool bInWell = (Spot.Y > Stairwell.Y0 * Cell && Spot.X > Stairwell.X0 * Cell && Spot.X < Stairwell.X1 * Cell) || Spot.X > EastStairwell.X0 * Cell;
	return bDeadEnd || bInWell;
}

float AUnchangedVilla::SurgePathTo(const FVector2D& Spot)
{
	// from the middle of the bar. Every corridor runs along X or Y, so the way round is the two distances added
	const float AcrossX = FMath::Abs(Spot.X - 1600.0f);
	const float AlongY = FMath::Abs(Spot.Y);
	// except in the tips that turn inward: the way there is to the wing's end and back toward the middle. The same as M_Water
	if (AlongY > 1400.0f && AcrossX < 1500.0f)
	{
		return 3000.0f + AlongY - AcrossX;
	}
	return AcrossX + AlongY;
}

bool AUnchangedVilla::GetDoorSpot(int32 Room, FVector2D& OutSpot, float& OutYaw, int32 FloorNumber)
{
	// floor 10's doors stand along its one corridor, odd numbers on the west wall
	if (FloorNumber == LineFloor)
	{
		if (Room < 1 || Room > LineDoors)
		{
			return false;
		}
		const bool bWest = Room % 2 == 1;
		OutSpot = FVector2D(bWest ? LineWestWall + 2.0f : LineEastWall - 2.0f, LineFirstDoor + LineDoorPitch * (Room - 1));
		OutYaw = bWest ? 0.0f : 180.0f;
		return true;
	}
	for (const FDoorSpot& Spot : DoorSpots)
	{
		if (Spot.Room == Room)
		{
			OutSpot = FVector2D(Spot.Location);
			OutYaw = Spot.Yaw;
			return true;
		}
	}
	return false;
}

FUnchangedFloorMap AUnchangedVilla::GetFloorMap(int32 FloorNumber)
{
	const auto ToBox = [](const FCellRect& Rect)
	{
		return FBox2D(FVector2D(Rect.X0, Rect.Y0) * Cell, FVector2D(Rect.X1, Rect.Y1) * Cell);
	};

	FUnchangedFloorMap Map;
	if (FloorNumber == LineFloor)
	{
		// the one corridor and the one car. No stairs are drawn: there are none, whatever the sign over the end door says
		for (const FCellRect& Rect : LinePlan)
		{
			Map.Corridors.Add(ToBox(Rect));
		}
		// the plan shows the nine doors it was drawn with, not the tenth
		for (int32 Room = 1; Room <= LinePlannedDoors; ++Room)
		{
			FUnchangedFloorMapRoom Spot;
			Spot.Room = Room;
			GetDoorSpot(Room, Spot.Location, Spot.Yaw, FloorNumber);
			Map.Rooms.Add(Spot);
		}
		Map.Elevators = FVector2D(14.0f, -7.0f) * Cell;
		Map.Posted = FVector2D(LineEastWall - 2.0f, LineStart + 230.0f);
		return Map;
	}
	for (const FCellRect& Rect : FloorPlan)
	{
		Map.Corridors.Add(ToBox(Rect));
	}
	Map.Stairs = { ToBox(Stairwell), ToBox(EastStairwell) };
	for (const FDoorSpot& Spot : DoorSpots)
	{
		Map.Rooms.Add({ Spot.Room, FVector2D(Spot.Location), Spot.Yaw });
	}
	Map.Elevators = FVector2D(16.0f, -7.0f) * Cell;
	Map.Posted = FVector2D(FloorMapPlate);
	return Map;
}

void AUnchangedVilla::OpenStairDoors()
{
	for (AUnchangedStairDoor* Door : StairDoors)
	{
		Door->Open();
	}
}

void AUnchangedVilla::ShutStairDoors(const FString& PlayerId, int32 Day)
{
	// Every stair door opened before is shut when a day starts. A day started over after the last flower is a day started:
	// going by the day's number alone left the doors of a failed day standing open
	int32 Shut = 0;
	for (AUnchangedStairDoor* Door : StairDoors)
	{
		Shut += Door->IsOpen() ? 1 : 0;
		Door->Close();
	}
	StairDoorsDay = Day;
	UE_LOG(LogProjectUnchanged, Log, TEXT("Day %d starts: shut %d stair doors left open"), Day, Shut);

	// yesterday's footprints are gone with yesterday
	ClearMazePrintBatches();
	if (MazePrints)
	{
		MazePrints->ClearInstances();
	}
	if (MazePrintsRight)
	{
		MazePrintsRight->ClearInstances();
	}
	StopMazeFollower();
	MazeTrail.Reset();
	// and floors 7 and 8 begin their day again on their next tick: a day started over keeps its number, so going by the
	// number alone left a retried day without the stair's prints and with the green lamps already counted
	MazeDay = 0;
	MazeGreenDay = 0;
}

void AUnchangedVilla::RefreshStairDoors()
{
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery)
	{
		return;
	}
	const int32 Day = Delivery->GetCurrentDay();
	// every stair door opened yesterday is shut again in the morning
	if (Day != StairDoorsDay)
	{
		StairDoorsDay = Day;
		int32 Shut = 0;
		for (AUnchangedStairDoor* Door : StairDoors)
		{
			Shut += Door->IsOpen() ? 1 : 0;
			Door->Close();
		}
		UE_LOG(LogProjectUnchanged, Log, TEXT("Day %d: shut %d stair doors left open"), Day, Shut);
	}
	const bool bUnlocked = Day > LastFloor2Day || (Day == LastFloor2Day && Delivery->GetStage() != EUnchangedStage::Working);
	// The days floor 6 is worked, one way up is left: central to 3, east to 5, central to 6. Shut are the central door on 2
	// (central to 2, east to 4) and the east door on 4 (east from 3 to 4), so floor 5's corridor is crossed on the way
	const bool bOneWayUp = Delivery->AreStairsAwake() && Delivery->GetTodayFloorNumber() == DeepFloor;
	bool bNewlyUnlocked = false;
	for (int32 i = 0; i < StairDoors.Num(); ++i)
	{
		// floor 4 stays shut until the day the elevator stops and the stairs are the only way up
		const bool bFloor4 = StairDoorFloors.IsValidIndex(i) && StairDoorFloors[i] >= 4;
		const bool bEast = StairDoorEast.IsValidIndex(i) && StairDoorEast[i];
		const bool bShutForRoute = bOneWayUp && StairDoorFloors.IsValidIndex(i) && (StairDoorFloors[i] == 2 ? !bEast : StairDoorFloors[i] == 4 && bEast);
		// and the floors above today's stay shut: what waits on floor 5 is not to be walked into on the way to floor 4
		const bool bMazeDoor = StairDoorFloors.IsValidIndex(i) && UnchangedMaze::IsFloor(StairDoorFloors[i]);
		// from floor 9 up they never open: there are no stairs behind them. Nor does floor 8's on the east stairs: floor 8
		// is come up to by floor 7's inner stairs only (7·8층 공통 게시문 6번)
		if (StairDoorFloors.IsValidIndex(i) && (StairDoorFloors[i] >= 9 || (StairDoorFloors[i] == UnchangedMaze::LastFloor && bEast)))
		{
			StairDoors[i]->SetUnlocked(false);
			continue;
		}
		// from the day their cargo starts they open like the rest; before that only when Unchanged.Maze says so
		const bool bNow = bMazeDoor ? bMazeOpen || Delivery->GetTodayFloorNumber() >= UnchangedMaze::FirstFloor : bShutForRoute ? false : bFloor4 ? Delivery->AreStairsAwake() && StairDoorFloors[i] <= Delivery->GetTodayFloorNumber() : bUnlocked;
		bNewlyUnlocked |= bNow && !StairDoors[i]->IsUnlocked();
		StairDoors[i]->SetUnlocked(bNow);
	}

	// latches letting go all through the building: heard wherever the player stands, with nothing said about who did it.
	// Not the first time through, which only reads the state a game starts in
	if (bNewlyUnlocked && bStairDoorsRead && !IsPreview())
	{
		if (USoundBase* Latch = LoadObject<USoundBase>(nullptr, TEXT("/Game/Unchanged/Audio/SW_StairUnlock.SW_StairUnlock")))
		{
			UGameplayStatics::PlaySound2D(this, Latch);
		}
	}
	bStairDoorsRead = true;

	// a notice that goes up on a later day is not on its wall before then
	for (AUnchangedNoticeBoard* Board : LatePostedBoards)
	{
		const bool bPosted = Board && !Delivery->ResolveBoard(Board->BoardId).IsNone();
		if (Board)
		{
			Board->SetActorHiddenInGame(!bPosted);
			Board->SetActorEnableCollision(bPosted);
		}
	}
}

void AUnchangedVilla::AddLobbyRoom()
{
	// the lobby's floor, ceiling and walls; its east side is left open for the stair foyer (BuildStairFoyer)
	const FVector& Min = LobbyMin;
	const FVector& Max = LobbyMax;
	const FVector Center = (Min + Max) * 0.5f;
	const FVector Size = Max - Min;
	const float T = 20.0f;

	AddBox(FVector(Center.X, Center.Y, Min.Z - T * 0.5f), FVector(Size.X + 2 * T, Size.Y + 2 * T, T), FloorMaterial);
	// the finished lobby is reviewed from player height in the editor too, so it keeps its ceiling there
	UMaterialInterface* CeilingMaterial = WallMaterial;
	if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Materials/M_LobbyWorld_Ceiling"))) CeilingMaterial = Finish;
	AddBox(FVector(Center.X, Center.Y, Max.Z + T * 0.5f), FVector(Size.X + 2 * T, Size.Y + 2 * T, T), CeilingMaterial);
	AddBox(FVector(Center.X, Max.Y + T * 0.5f, Center.Z), FVector(Size.X, T, Size.Z), WallMaterial);
	// the 180 x 225 common entrance is a real opening behind its glazing
	const float DoorLeft = 210.0f, DoorRight = 390.0f, DoorTop = 225.0f;
	AddBox(FVector((Min.X + DoorLeft) * 0.5f, Min.Y - T * 0.5f, Center.Z), FVector(DoorLeft - Min.X, T, Size.Z), WallMaterial);
	AddBox(FVector((DoorRight + Max.X) * 0.5f, Min.Y - T * 0.5f, Center.Z), FVector(Max.X - DoorRight, T, Size.Z), WallMaterial);
	AddBox(FVector(300.0f, Min.Y - T * 0.5f, (DoorTop + Max.Z) * 0.5f), FVector(180.0f, T, Max.Z - DoorTop), WallMaterial);
	AddBox(FVector(Min.X - T * 0.5f, Center.Y, Center.Z), FVector(T, Size.Y + 2 * T, Size.Z), WallMaterial);
}

void AUnchangedVilla::AddLight(const FVector& Location, float Intensity, const FLinearColor& Color, float Radius, bool bShadows)
{
	UPointLightComponent* Light = MakeComponent<UPointLightComponent>();
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(Location);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Intensity);
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(Radius);
	Light->SetCastShadows(bShadows);
	Light->SetMobility(EComponentMobility::Movable);
	Light->RegisterComponent();

	Lights.Add(Light);
	LightIntensities.Add(Intensity);
	LightFloors.Add(LightBuildFloor);
	LightLampFactors.Add(1.0f);
}

void AUnchangedVilla::AddPostProcess()
{
	UPostProcessComponent* Post = MakeComponent<UPostProcessComponent>();
	Post->bUnbound = true;
	Post->Settings.bOverride_AutoExposureMethod = true;
	Post->Settings.AutoExposureMethod = AEM_Manual;
	Post->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post->Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Post->Settings.bOverride_AutoExposureBias = true;
	Post->Settings.AutoExposureBias = ExposureBias;
	Post->Settings.bOverride_VignetteIntensity = true;
	Post->Settings.VignetteIntensity = 0.6f;

	// the look: a real building graded like an anime night scene that went wrong. Teal in the shadows, warm highlights,
	// a little more colour and contrast than life, soft bloom on the lights and a fine grain over everything
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.12f, 1.12f, 1.12f, 1.0f);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.08f, 1.08f, 1.08f, 1.0f);
	S.bOverride_ColorGainShadows = true;
	S.ColorGainShadows = FVector4(0.86f, 1.0f, 1.08f, 1.0f);
	S.bOverride_ColorGainHighlights = true;
	S.ColorGainHighlights = FVector4(1.06f, 1.0f, 0.92f, 1.0f);
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 0.9f;
	S.bOverride_BloomThreshold = true;
	S.BloomThreshold = 0.8f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.22f;
	S.bOverride_SceneFringeIntensity = true;
	S.SceneFringeIntensity = 0.35f;
	Post->RegisterComponent();
}

void AUnchangedVilla::RefreshFloorParts(int32 Lowest, int32 Highest)
{
	if (FloorPartsLive == FIntPoint(Lowest, Highest))
	{
		return;
	}
	FloorPartsLive = FIntPoint(Lowest, Highest);
	for (int32 i = 0; i < FloorParts.Num(); ++i)
	{
		if (FloorParts[i])
		{
			const bool bActive = FloorPartFloors[i] >= Lowest && FloorPartFloors[i] <= Highest;
			FloorParts[i]->SetActorTickEnabled(bActive);
			if (auto* Cabin = Cast<AUnchangedElevatorCabin>(FloorParts[i])) Cabin->SetFloorActive(bActive);
		}
	}
}

void AUnchangedVilla::RefreshFloorLights()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	// standing on a floor is one floor; on the stairs it is the two the flight joins
	const float Feet = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation()).Z - 90.0f;
	// wide enough that the flooded floor's sunken corridor still counts as its floor
	const float Margin = DeepSink + 12.0f;
	const int32 Lowest = 1 + FMath::FloorToInt32((Feet + Margin) / StoreyHeight);
	const int32 Highest = 1 + FMath::FloorToInt32((Feet + StoreyHeight - Margin) / StoreyHeight);

	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		// a lobby fixture's tube light hangs under its lamp as a child, so it goes with it. The well's bulbs reach one floor
		// further each way: switched with their floor, the next one's came on all at once as the feet reached the flight
		const int32 Reach = StairLights.Contains(i) ? 1 : 0;
		Lights[i]->SetVisibility(LightFloors[i] >= Lowest - Reach && LightFloors[i] <= Highest + Reach, true);
	}

	// the air belongs to the floor the feet are nearest
	// ...but not inside a stairwell: the well has no floor's air, lens or dust of its own. Taken from the nearest floor,
	// the look changed halfway up a flight (floor 3's dust and lens all at once); now it changes at the stair door
	const FVector AirAt = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	const auto AirInWell = [&AirAt](const FCellRect& Rect)
	{
		return AirAt.X >= Rect.X0 * Cell && AirAt.X < Rect.X1 * Cell && AirAt.Y >= Rect.Y0 * Cell && AirAt.Y < Rect.Y1 * Cell;
	};
	// floor 10's corridor runs over the central well (the same test as the stairs' below)
	const bool bAirInWell = Lowest < LineFloor && (AirInWell(Stairwell) || AirInWell(EastStairwell));
	const int32 AirFloor = bAirInWell ? 0 : FMath::Clamp(1 + FMath::RoundToInt32(Feet / StoreyHeight), 1, 10);
	RefreshFloorAir(AirFloor);
	PlaceFloorMotes(Pawn, AirFloor);

	// Emergency signs stay lit on the occupied floor even after its corridor lamps fail.
	// Cull only distant light spill; retain the emissive signs as stairway landmarks.
	for (int32 i = 0; i < NeonLights.Num(); ++i)
	{
		NeonLights[i]->SetVisibility(NeonLightFloors[i] >= Lowest && NeonLightFloors[i] <= Highest);
	}

	// one floor further each way than the lights: what a stair door opens onto, or a gap in floor 8 looks down on, is already current
	RefreshFloorParts(Lowest - 1, Highest + 1);

	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery)
	{
		return;
	}

	// floor 10's bare concrete has come further toward the elevator overnight
	RefreshLineFinish(Delivery->GetCurrentDay());

	// on the stairs the player is on no floor; the judge only cares where someone stands
	const FVector Velocity = Pawn->GetVelocity();

	// stairs: which well, which level, on a flight or not, and whether the view points back down the way the player came
	{
		const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
		const auto InWell = [&Local](const FCellRect& Rect)
		{
			return Local.X >= Rect.X0 * Cell && Local.X < Rect.X1 * Cell && Local.Y >= Rect.Y0 * Cell && Local.Y < Rect.Y1 * Cell;
		};
		// floor 10's corridor runs over the central well: there is no stair under the feet there
		const int32 Well = Lowest >= LineFloor ? 0 : InWell(Stairwell) ? 1 : InWell(EastStairwell) ? 2 : 0;
		bool bOnFlight = false;
		bool bLookingBack = false;
		if (Well != 0)
		{
			// the same frame BuildStairLevel uses: V runs along the well from the door's wall
			const bool bEast = Well == 2;
			const FCellRect& Rect = bEast ? EastStairwell : Stairwell;
			const float V = bEast ? Local.X : Local.Y;
			const float FlightStart = (bEast ? Rect.X0 : Rect.Y0) * Cell + StairLanding;
			const float FlightEnd = FlightStart + StairTread * (StairSteps / 2);
			// either half flight: they lie side by side between the door's landing and the far one
			bOnFlight = V > FlightStart && V < FlightEnd;
			// On a landing nothing is "back": the stair turns round there. Which way the next flight is taken is told by
			// the first step on it; carried over from the last flight, the turn itself would count as looking back
			if (!bOnFlight)
			{
				StairTravelSign = 0.0f;
			}

			const FVector LocalVelocity = GetActorTransform().InverseTransformVector(Velocity);
			const float AlongV = bEast ? LocalVelocity.X : LocalVelocity.Y;
			const FVector View = GetActorTransform().InverseTransformVector(PC->GetControlRotation().Vector());
			const FVector2D ViewFlat = FVector2D(View.X, View.Y).GetSafeNormal();
			// Only the flight says which way is back; the walkway at the top runs the other way.
			// And only a step taken the way the player faces sets it: backing away without turning the head is not
			// looking back, and would flip "back" to wherever the player was already looking.
			// It is set once, by the first steps on the flight, and holds until the next landing. Set again at every
			// step, it would follow whoever turned round slowly while walking: by the time they faced the way they had
			// come that way would be "ahead", and only a turn too quick for the walk to follow would ever be caught
			const float ViewAlongV = bEast ? ViewFlat.X : ViewFlat.Y;
			if (bOnFlight && StairTravelSign == 0.0f && FMath::Abs(AlongV) > 40.0f && AlongV * ViewAlongV > 0.0f)
			{
				StairTravelSign = AlongV > 0.0f ? 1.0f : -1.0f;
			}
			const FVector2D Back = (bEast ? FVector2D(1.0f, 0.0f) : FVector2D(0.0f, 1.0f)) * -StairTravelSign;
			// The stair turns back on itself at every landing, so everyone turns right round there. The turn is only free
			// if it can start a step early and end a step late: the first and the last step of a flight count as landing
			const float TurnRoom = StairTread * 1.5f;
			const bool bMidFlight = V > FlightStart + TurnRoom && V < FlightEnd - TurnRoom;
			bLookingBack = bMidFlight && FVector2D::DotProduct(ViewFlat, Back) > 0.5f;
		}
		Delivery->NoteStairs(UUnchangedDeliverySubsystem::GetPlayerId(PC), Well, Lowest, bOnFlight, bLookingBack);

		// a stairwell belongs to no floor: the corridor rules start at its door
		Delivery->NoteMovement(UUnchangedDeliverySubsystem::GetPlayerId(PC), Well == 0 && Lowest == Highest ? Lowest : 0, FVector2D(Velocity.X, Velocity.Y).Size());
		// the worker's own steps: what they sound of on floor 3, and whether they sound at all on floor 4
		Delivery->NoteSteps(UUnchangedDeliverySubsystem::GetPlayerId(PC), Well == 0 && Lowest == Highest ? Lowest : 0, Local, GetActorTransform().InverseTransformVector(Velocity), Well != 0);
	}

	if (const AUnchangedPlayerController* Worker = Cast<AUnchangedPlayerController>(PC))
	{
		Delivery->NoteFloor9Camera(UUnchangedDeliverySubsystem::GetPlayerId(PC), Worker->IsCameraRaised(), Pawn->GetActorLocation());
	}

	RefreshWater(Delivery, PC->GetPawn(), UUnchangedDeliverySubsystem::GetPlayerId(PC));
	TickMaze(Delivery, PC, Pawn, Lowest, Highest);

	// a floor about to go dark stutters first, then goes out; the door gaps keep their own light
	bool bChanged = false;
	for (int32 Floor = Lowest; Floor <= Highest; ++Floor)
	{
		const FName FloorId = Delivery->GetFloorIdByNumber(Floor);
		float Factor = 1.0f;
		if (Delivery->IsFloorDark(FloorId))
		{
			Factor = 0.02f;
		}
		else if (Delivery->IsFloorDarkening(FloorId))
		{
			Factor = FMath::RandBool() ? 0.05f : FMath::FRandRange(0.4f, 1.0f);
		}

		const float* Old = FloorLightFactors.Find(Floor);
		if ((Old ? *Old : 1.0f) != Factor)
		{
			FloorLightFactors.Add(Floor, Factor);
			bChanged = true;
		}
	}
	// floors that count their lamps: the far ones are out, and once all are out only the stair doors' green is left
	for (const TPair<int32, TArray<int32>>& Pair : FloorLamps)
	{
		const int32 Lit = Delivery->GetLampsLit(Delivery->GetFloorIdByNumber(Pair.Key));
		const int32 Count = FMath::Max(1, Delivery->GetLampCount());
		const int32 Out = Lit < 0 ? 0 : FMath::Clamp(FMath::RoundToInt32((1.0f - (float)Lit / Count) * Pair.Value.Num()), 0, Pair.Value.Num());

		// the count is shown, not told: whenever it changes, every lamp still on blinks once for each lamp left.
		// stepping onto the floor counts too, so coming back to one lamp fewer is seen at the door
		FLampBlink& Blink = LampBlinks.FindOrAdd(Pair.Key);
		if (Blink.LastLit != Lit)
		{
			Blink.LastLit = Lit;
			Blink.Left = FMath::Max(0, Lit);
			Blink.Time = 0.0f;
		}
		bool bBlinkOff = false;
		if (Blink.Left > 0)
		{
			// the lamp that went out goes first; the count starts a moment after it
			const float Since = Blink.Time - LampBlinkDelay;
			Blink.Time += 0.1f;
			if (Since >= Blink.Left * LampBlinkPeriod)
			{
				Blink.Left = 0;
			}
			else
			{
				bBlinkOff = Since >= 0.0f && FMath::Fmod(Since, LampBlinkPeriod) < LampBlinkOff;
			}
		}

		const int32 State = (Lit == 0 ? -1 : Out) * 2 + (bBlinkOff ? 1 : 0);
		const int32* Old = FloorLampsOut.Find(Pair.Key);
		if ((Old ? *Old : 0) == State)
		{
			continue;
		}
		FloorLampsOut.Add(Pair.Key, State);
		bChanged = true;

		// the lamps that are still on sag a little with each one lost
		const float Remaining = Lit < 0 ? 1.0f : 0.4f + 0.6f * (float)(Pair.Value.Num() - Out) / FMath::Max(1, Pair.Value.Num());
		for (int32 i = 0; i < Lights.Num(); ++i)
		{
			if (LightFloors[i] == Pair.Key && !ExitLights.Contains(i) && !StairLights.Contains(i))
			{
				LightLampFactors[i] = Lit == 0 ? 0.02f : bBlinkOff ? 0.04f : Remaining;
			}
		}
		for (int32 k = 0; k < Out; ++k)
		{
			LightLampFactors[Pair.Value[k]] = 0.0f;
		}
	}
	if (bChanged && !GetWorldTimerManager().IsTimerActive(FlickerTimer))
	{
		ApplyLightScale(LightScale);
	}
}

// A lobby fluorescent is two lights: the tube itself, a strip the size of the fixture that shines down only, and a faint
// glow round the housing. The glow is the lamp in Lights; these are what each takes of the fixture's strength
static const float LobbyTubeShare = 1.7f;
static const float LobbyGlowShare = 0.07f;
// floor 4: the guide beside the board throws this share of its lamp along the wall
static const float Floor4WallWashShare = 5.0f;

void AUnchangedVilla::ApplyLightScale(float Scale)
{
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		const float* Factor = StairLights.Contains(i) ? nullptr : FloorLightFactors.Find(LightFloors[i]);
		const float Intensity = LightIntensities[i] * Scale * (Factor ? *Factor : 1.0f) * LightLampFactors[i];
		if (auto* TubeMaterial = FloorThreeTubeMaterials.Find(i))
		{
			(*TubeMaterial)->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.65f * FMath::Clamp(Intensity / FMath::Max(LightIntensities[i], 0.001f), 0.0f, 1.0f));
		}
		Lights[i]->SetIntensity(Intensity);
		for (USceneComponent* Child : Lights[i]->GetAttachChildren())
		{
			if (URectLightComponent* Tube = Cast<URectLightComponent>(Child))
			{
				// floor 3's tubes carry more of the fitting's light than the lobby's
				const bool bFloorThree = Tube->ComponentHasTag(TEXT("Floor3CeilingLight"));
				Tube->SetIntensity(Intensity * (Tube->ComponentHasTag(TEXT("Floor4WallWash")) ? Floor4WallWashShare : Tube->ComponentHasTag(TEXT("Floor4GuideLight")) ? 0.12f : bFloorThree ? FloorThreeTubeShare / FloorThreeGlowShare : LobbyTubeShare / LobbyGlowShare));
			}
		}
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

void AUnchangedVilla::AddDoorway(int32 Start, int32 End, int32 Line, float Height, const FVector& Up, bool bAlongX, float Sill, UMaterialInterface* Finish)
{
	const float Middle = (Start + End) * Cell * 0.5f;
	const float Left = Middle - 55.0f;
	const float Right = Middle + 55.0f;
	const float Wall = Line * Cell;
	const auto AddPiece = [&](float Along, float Length, float Z, float PieceHeight)
	{
		const FVector Center = bAlongX ? FVector(Along, Wall, Z) : FVector(Wall, Along, Z);
		const FVector Size = bAlongX ? FVector(Length, WallThickness, PieceHeight) : FVector(WallThickness, Length, PieceHeight);
		AddBox(Center + Up, Size, Finish ? Finish : WallMaterial.Get());
	};
	AddPiece((Start * Cell + Left) * 0.5f, Left - Start * Cell, Height * 0.5f, Height);
	AddPiece((End * Cell + Right) * 0.5f, End * Cell - Right, Height * 0.5f, Height);
	AddPiece(Middle, 110.0f, (Sill + 210.0f + Height) * 0.5f, Height - 210.0f - Sill);
	if (Sill > 0.0f)
	{
		// the opening starts above the floor on this side: closed below it
		AddPiece(Middle, 110.0f, Sill * 0.5f, Sill);
	}
}

void AUnchangedVilla::BuildStairLevel(bool bEast, const FVector& Up, bool bBottom, bool bTop, UMaterialInterface* LandingFinish)
{
	// U runs across the well, V along it from the door's wall. The stair turns back on itself, as a building's does:
	// from the landing at the door, half a storey up the low U side to a landing at the far end, then back up the high
	// U side to the next floor's door. So at every door the way up and the way down lie side by side: up on the low U
	// side, and on the high U side the flight the floor below built, coming up to this landing.
	const FCellRect& Well = bEast ? EastStairwell : Stairwell;
	UMaterialInterface* StairWall = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Stairs/Materials/M_Stair_Wall.M_Stair_Wall"));
	if (!StairWall) StairWall = WallMaterial.Get();
	UMaterialInterface* StairTreadMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Stairs/Materials/M_Stair_Tread.M_Stair_Tread"));
	if (!StairTreadMaterial) StairTreadMaterial = FloorMaterial.Get();
	const float U0 = (bEast ? Well.Y0 : Well.X0) * Cell;
	const float U1 = (bEast ? Well.Y1 : Well.X1) * Cell;
	const float V0 = (bEast ? Well.X0 : Well.Y0) * Cell;
	const float V1 = (bEast ? Well.X1 : Well.Y1) * Cell;
	const float Mid = (U0 + U1) * 0.5f;
	const int32 Half = StairSteps / 2;
	const float Rise = Storey / StairSteps;
	const float Tread = StairTread;
	const float HalfStorey = Storey * 0.5f;
	const float FlightStart = V0 + StairLanding;
	const float FlightEnd = FlightStart + Tread * Half;
	// the two flights, either side of the wall between them, each StairFlightWidth wide
	const float UpMax = Mid - StairSpine * 0.5f;
	const float UpMin = UpMax - StairFlightWidth;
	const float BackMin = Mid + StairSpine * 0.5f;
	const float BackMax = BackMin + StairFlightWidth;

	const auto AddWellBox = [this, &Up, bEast](float U, float V, float Z, float SizeU, float SizeV, float SizeZ, UMaterialInterface* Material)
	{
		const FVector Center = bEast ? FVector(V, U, Z) : FVector(U, V, Z);
		const FVector Size = bEast ? FVector(SizeV, SizeU, SizeZ) : FVector(SizeU, SizeV, SizeZ);
		AddBox(Center + Up, Size, Material);
	};
	const auto AddSlab = [&](float UMin, float UMax, float VMin, float VMax, float Z)
	{
		AddWellBox((UMin + UMax) * 0.5f, (VMin + VMax) * 0.5f, Z - WallThickness * 0.5f, UMax - UMin, VMax - VMin, WallThickness, LandingFinish && Z < Storey ? LandingFinish : FloorMaterial.Get());
		// A thin, non-colliding soffit hides the landing's floor texture from below.
		if (UMaterialInterface* Soffit = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Stairs/Materials/M_Stair_Underside.M_Stair_Underside")))
		{
			const float U = (UMin + UMax) * 0.5f;
			const float V = (VMin + VMax) * 0.5f;
			const FVector Center = (bEast ? FVector(V, U, Z - WallThickness - 0.12f) : FVector(U, V, Z - WallThickness - 0.12f)) + Up;
			const FVector Size = bEast ? FVector(VMax - VMin, UMax - UMin, 0.2f) : FVector(UMax - UMin, VMax - VMin, 0.2f);
			if (UStaticMeshComponent* Face = AddArt(TEXT("/Engine/BasicShapes/Cube.Cube"), Center, 0.0f, false))
			{
				Face->SetRelativeScale3D(Size / 100.0f);
				Face->SetMaterial(0, Soffit);
				Face->SetCastShadow(false);
			}
		}
	};

	// the landing at the door; where nothing lies below, the whole floor of the well
	AddSlab(U0, U1, V0, bBottom ? V1 : FlightStart, 0.0f);

	// The well is wider than two flights. What is left over on either side is wall from end to end, so the stair and its
	// landings are as wide as the flights and no wider
	if (UpMin > U0)
	{
		AddWellBox((U0 + UpMin) * 0.5f, (V0 + V1) * 0.5f, Storey * 0.5f, UpMin - U0, V1 - V0, Storey, StairWall);
		AddWellBox((BackMax + U1) * 0.5f, (V0 + V1) * 0.5f, Storey * 0.5f, U1 - BackMax, V1 - V0, Storey, StairWall);
	}

	if (bTop)
	{
		AddSlab(U0, U1, V0, V1, Storey + WallThickness);
		// The stairs go no higher. Where the next flight would start there is a wall, and the wall between the flights
		// stands on to the ceiling: beyond both is the drop to the flight below
		AddWellBox((UpMin + UpMax) * 0.5f, FlightStart + 4.0f, Storey * 0.5f, UpMax - UpMin, 8.0f, Storey, StairWall);
		AddWellBox(Mid, (FlightStart + FlightEnd) * 0.5f, Storey * 0.5f, StairSpine, FlightEnd - FlightStart, Storey, StairWall);
		return;
	}

	// the landing the stair turns round on, half a storey up at the far end
	AddSlab(U0, U1, FlightEnd, V1, HalfStorey);
	// the wall between the two flights, from this floor to the next
	AddWellBox(Mid, (FlightStart + FlightEnd) * 0.5f, Storey * 0.5f, StairSpine, FlightEnd - FlightStart, Storey, StairWall);

	for (int32 i = 0; i < Half; ++i)
	{
		// Up the low U side, away from the door. Each step is two risers thick, so it laps under the one above and no
		// light shows between them; at the bottom of the well the steps stand on the floor and nothing gets under them
		const float UpTop = Rise * (i + 1);
		const float UpThick = bBottom ? UpTop : Rise * 2.0f;
		AddWellBox((UpMin + UpMax) * 0.5f, FlightStart + Tread * (i + 0.5f), UpTop - UpThick * 0.5f, UpMax - UpMin, Tread, UpThick, StairTreadMaterial);
		// back up the high U side, toward the door of the floor above
		const float BackTop = HalfStorey + Rise * (i + 1);
		AddWellBox((BackMin + BackMax) * 0.5f, FlightEnd - Tread * (i + 0.5f), BackTop - Rise, BackMax - BackMin, Tread, Rise * 2.0f, StairTreadMaterial);
	}


	// Cosmetic pieces leave the original walkable stair collision untouched.
	// The FBX handrail is along local X; local -Y is the side facing the room.
	const auto NewStairInstances = [this](const TCHAR* Path) -> UInstancedStaticMeshComponent*
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
		if (!Mesh) return nullptr;
		UInstancedStaticMeshComponent* Pieces = MakeComponent<UInstancedStaticMeshComponent>();
		Pieces->SetStaticMesh(Mesh);
		Pieces->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pieces->SetupAttachment(RootComponent);
		Pieces->RegisterComponent();
		return Pieces;
	};
	UInstancedStaticMeshComponent* Handrails = NewStairInstances(TEXT("/Game/Unchanged/Art/Stairs/Meshes/SM_Stair_WallRailFlight.SM_Stair_WallRailFlight"));
	UInstancedStaticMeshComponent* LandingRails = NewStairInstances(TEXT("/Game/Unchanged/Art/Stairs/Meshes/SM_Stair_WallRailLanding.SM_Stair_WallRailLanding"));
	UInstancedStaticMeshComponent* Nosing = NewStairInstances(TEXT("/Game/Unchanged/Art/Stairs/Meshes/SM_Stair_Nosing135.SM_Stair_Nosing135"));
	UInstancedStaticMeshComponent* Underside = NewStairInstances(TEXT("/Game/Unchanged/Art/Stairs/Meshes/SM_Stair_Underside280.SM_Stair_Underside280"));
	const auto WellPoint = [bEast, &Up](float U, float V, float Z)
	{
		return (bEast ? FVector(V, U, Z) : FVector(U, V, Z)) + Up;
	};
	const auto Handrail = [&](float U, float V, float Z, float Yaw, bool bMirror)
	{
		if (Handrails) Handrails->AddInstance(FTransform(FRotator(0.0f, Yaw, 0.0f), WellPoint(U, V, Z), FVector(1.0f, bMirror ? -1.0f : 1.0f, 1.0f)));
	};
	// The partition is a full-height wall, so both runs are mounted to its
	// surfaces and the outside walls, not suspended where no support exists.
	Handrail(UpMin, FlightStart, 0.0f, bEast ? 0.0f : 90.0f, bEast);
	Handrail(UpMax, FlightStart, 0.0f, bEast ? 0.0f : 90.0f, !bEast);
	Handrail(BackMin, FlightEnd, HalfStorey, bEast ? 180.0f : -90.0f, !bEast);
	Handrail(BackMax, FlightEnd, HalfStorey, bEast ? 180.0f : -90.0f, bEast);
	if (LandingRails)
	{
		const FRotator Turn(0.0f, bEast ? 90.0f : 0.0f, 0.0f);
		const FVector Scale(1.0f, bEast ? -1.0f : 1.0f, 1.0f);
		LandingRails->AddInstance(FTransform(Turn, WellPoint(UpMin, V1 - 1.0f, HalfStorey), Scale));
	}
	if (Underside)
	{
		// The grounded first flight has no underside; preserve its closed base.
		if (!bBottom) Underside->AddInstance(FTransform(FRotator(0.0f, bEast ? 0.0f : 90.0f, 0.0f), WellPoint((UpMin + UpMax) * 0.5f, FlightStart, 0.0f)));
		Underside->AddInstance(FTransform(FRotator(0.0f, bEast ? 180.0f : -90.0f, 0.0f), WellPoint((BackMin + BackMax) * 0.5f, FlightEnd, HalfStorey)));
	}
	if (Nosing)
	{
		for (int32 i = 0; i < Half; ++i)
		{
			const FRotator Turn(0.0f, bEast ? 90.0f : 0.0f, 0.0f);
			Nosing->AddInstance(FTransform(Turn, WellPoint((UpMin + UpMax) * 0.5f, FlightStart + Tread * i + 3.0f, Rise * (i + 1) + 0.15f)));
			Nosing->AddInstance(FTransform(Turn, WellPoint((BackMin + BackMax) * 0.5f, FlightEnd - Tread * i - 3.0f, HalfStorey + Rise * (i + 1) + 0.15f)));
		}
	}

	if (bBottom)
	{
		// At the bottom the high U side has no flight coming up from below: under the one going up is a closed cupboard
		// space, as under a building's first flight
		AddWellBox((BackMin + BackMax) * 0.5f, FlightStart + 4.0f, (Storey - Rise * 2.0f) * 0.5f, BackMax - BackMin, 8.0f, Storey - Rise * 2.0f, StairWall);
	}
}

void AUnchangedVilla::AddStairBarricade(const FVector& Mouth, const FVector& Across, const FVector& Into, float Width)
{
	// Where a flight stops being used: boards nailed across its foot in a hurry, none of them level and not all the same
	// age, hazard tape wound over them in a cross with one end torn loose and hanging, and broken boards left on the
	// first steps beyond. The gaps show the stair going on up into the dark. Nothing to duck under or climb over.
	// Mouth is the foot of the flight on the landing's floor, Across runs from wall to wall and Into up the flight
	const float Yaw = Across.Rotation().Yaw;
	const float IntoYaw = Into.Rotation().Yaw;
	const float Rise = Storey / StairSteps;
	UMaterialInstanceDynamic* Wood = MakeTint(FLinearColor(0.13f, 0.08f, 0.045f));
	UMaterialInstanceDynamic* WoodPale = MakeTint(FLinearColor(0.24f, 0.17f, 0.10f));
	UMaterialInstanceDynamic* Yellow = MakeTint(FLinearColor(0.80f, 0.62f, 0.03f));
	UMaterialInstanceDynamic* Black = MakeTint(FLinearColor(0.015f, 0.015f, 0.015f));
	const auto At = [&](float A, float I, float Z) { return Mouth + Across * A + Into * I + FVector(0.0f, 0.0f, Z); };

	// the boards, nailed to the wall on one side and the wall between the flights on the other
	struct FBoard { float Z; float Tilt; float Shift; float Height; bool bPale; };
	const FBoard Boards[] =
	{
		{ 34.0f, 6.0f, 3.0f, 15.0f, false },
		{ 81.0f, -9.0f, -5.0f, 12.0f, true },
		{ 122.0f, 3.0f, 2.0f, 16.0f, false },
		{ 168.0f, -14.0f, 6.0f, 11.0f, false },
	};
	for (const FBoard& B : Boards)
	{
		AddBox(At(B.Shift, -3.0f, B.Z), FVector(Width + 16.0f, 2.5f, B.Height), B.bPale ? WoodPale : Wood, FRotator(B.Tilt, Yaw, 0.0f));
	}

	// a strip of tape in short yellow and black lengths, so it reads as hazard tape from across the landing
	const auto Tape = [&](float A, float I, float Z, float Tilt, float Length)
	{
		const int32 Pieces = FMath::Max(2, FMath::RoundToInt32(Length / 12.0f));
		const float Piece = Length / Pieces;
		const float C = FMath::Cos(FMath::DegreesToRadians(Tilt));
		const float S = FMath::Sin(FMath::DegreesToRadians(Tilt));
		for (int32 k = 0; k < Pieces; ++k)
		{
			const float Along = (k + 0.5f - Pieces * 0.5f) * Piece;
			AddBox(At(A + Along * C, I, Z + Along * S), FVector(Piece, 0.4f, 5.0f), k % 2 ? Black : Yellow, FRotator(Tilt, Yaw, 0.0f));
		}
	};
	Tape(0.0f, -5.5f, 100.0f, 34.0f, Width * 1.2f);
	Tape(4.0f, -6.0f, 96.0f, -29.0f, Width * 1.15f);
	// one end torn off the wall, hanging down by the boards
	Tape(-Width * 0.5f + 14.0f, -6.5f, 122.0f, -76.0f, 58.0f);

	// broken boards on the first steps, and one fallen against them
	AddBox(At(-22.0f, 16.0f, Rise + 1.3f), FVector(58.0f, 11.0f, 2.5f), Wood, FRotator(0.0f, Yaw + 23.0f, 0.0f));
	AddBox(At(26.0f, 44.0f, Rise * 2.0f + 1.3f), FVector(42.0f, 9.0f, 2.5f), WoodPale, FRotator(3.0f, Yaw - 31.0f, 0.0f));
	AddBox(At(34.0f, 46.0f, 27.0f), FVector(92.0f, 12.0f, 2.5f), Wood, FRotator(FMath::RadiansToDegrees(FMath::Atan2(Rise, StairTread)), IntoYaw, 0.0f));
}

void AUnchangedVilla::BuildStairFoyer()
{
	// the ground floor has no plan of its own: a small room off the lobby, then the same stairwell
	const FVector Up = FVector::ZeroVector;
	const float X0 = Stairwell.X0 * Cell;
	const float X1 = Stairwell.X1 * Cell;
	const float Y0 = Stairwell.Y0 * Cell;
	const float Y1 = Stairwell.Y1 * Cell;
	const float RoomY = 100.0f;

	AddBox(FVector((X0 + X1) * 0.5f, (RoomY + Y0) * 0.5f, -WallThickness * 0.5f), FVector(X1 - X0, Y0 - RoomY, WallThickness), FloorMaterial);
	AddBox(FVector((X0 + X1) * 0.5f, (RoomY + Y0) * 0.5f, CorridorCeiling + WallThickness * 0.5f), FVector(X1 - X0, Y0 - RoomY, WallThickness), WallMaterial);
	AddBox(FVector((X0 + X1) * 0.5f, RoomY - WallThickness * 0.5f, CorridorCeiling * 0.5f), FVector(X1 - X0, WallThickness, CorridorCeiling), WallMaterial);
	AddBox(FVector(X1 + WallThickness * 0.5f, (RoomY + Y0) * 0.5f, CorridorCeiling * 0.5f), FVector(WallThickness, Y0 - RoomY, CorridorCeiling), WallMaterial);

	// lobby east wall, with the way through
	const float WallX = LobbyMax.X + WallThickness * 0.5f;
	const float GapMin = 195.0f;
	const float GapMax = 305.0f;
	const float WallHeight = LobbyMax.Z;
	const float SouthLength = GapMin - LobbyMin.Y + WallThickness;
	const float NorthLength = LobbyMax.Y + WallThickness - GapMax;
	AddBox(FVector(WallX, LobbyMin.Y - WallThickness + SouthLength * 0.5f, WallHeight * 0.5f), FVector(WallThickness, SouthLength, WallHeight), WallMaterial);
	AddBox(FVector(WallX, GapMax + NorthLength * 0.5f, WallHeight * 0.5f), FVector(WallThickness, NorthLength, WallHeight), WallMaterial);
	AddBox(FVector(WallX, (GapMin + GapMax) * 0.5f, (210.0f + WallHeight) * 0.5f), FVector(WallThickness, GapMax - GapMin, WallHeight - 210.0f), WallMaterial);
	AddStairDoor(FVector(WallX, GapMin, 0.0f), 0.0f, -90.0f);

	// the stairwell walls the floors above get from their plan
	UMaterialInterface* StairWall = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Stairs/Materials/M_Stair_Wall.M_Stair_Wall"));
	if (!StairWall) StairWall = WallMaterial.Get();
	// The first metre of the stair enclosure projects into the painted lobby.
	const auto WestWall = [&](float FromY, float ToY, float Bottom, float Top, UMaterialInterface* Finish)
	{
		AddBox(FVector(X0 - WallThickness * 0.5f, (FromY + ToY) * 0.5f, (Bottom + Top) * 0.5f),
			FVector(WallThickness, ToY - FromY, Top - Bottom), Finish);
	};
	WestWall(Y0, LobbyMax.Y, 0.0f, WallHeight, WallMaterial.Get());
	WestWall(Y0, LobbyMax.Y, WallHeight, Storey, StairWall);
	WestWall(LobbyMax.Y, Y1, 0.0f, Storey, StairWall);
	AddBox(FVector(X1 + WallThickness * 0.5f, (Y0 + Y1) * 0.5f, Storey * 0.5f), FVector(WallThickness, Y1 - Y0, Storey), StairWall);
	AddBox(FVector((X0 + X1) * 0.5f, Y1 + WallThickness * 0.5f, Storey * 0.5f), FVector(X1 - X0, WallThickness, Storey), StairWall);
	AddDoorway(Stairwell.X0, Stairwell.X1, Stairwell.Y0, Storey, Up);

	BuildStairLevel(false, Up, true, false);
	AddLight(StairDoorSpot(false, 0.0f, 60.0f, 200.0f), 1.5f, FLinearColor(0.15f, 1.0f, 0.35f), 380.0f);
	AddStairLights(FVector::ZeroVector);
}

void AUnchangedVilla::BuildFloorShell(const FVector& Up, float StairSill)
{
	TSet<FIntPoint> Cells;
	for (const FCellRect& Rect : ShellPlan)
	{
		for (int32 X = Rect.X0; X < Rect.X1; ++X)
		{
			for (int32 Y = Rect.Y0; Y < Rect.Y1; ++Y)
			{
				Cells.Add(FIntPoint(X, Y));
			}
		}
	}

	// floor and ceiling, one box per row of cells at the same height
	TMap<FIntPoint, TArray<int32>> Rows;
	for (const FIntPoint& Point : Cells)
	{
		if (IsStairCell(Point.X, Point.Y))
		{
			continue;
		}
		Rows.FindOrAdd(FIntPoint(Point.Y, FMath::RoundToInt32(CellCeiling(Point.X, Point.Y)))).Add(Point.X);
	}
	for (const TPair<FIntPoint, TArray<int32>>& Row : Rows)
	{
		for (const FIntPoint& Run : ConsecutiveRuns(Row.Value))
		{
			const FVector Center((Run.X + Run.Y) * Cell * 0.5f, (Row.Key.X + 0.5f) * Cell, 0.0f);
			const FVector Size((Run.Y - Run.X) * Cell, Cell, WallThickness);
			AddBox(Center + FVector(0.0f, 0.0f, -WallThickness * 0.5f) + Up, Size, FloorMaterial);
			if (!IsPreview() || LightBuildFloor == 2 || LightBuildFloor == 3 || LightBuildFloor == 4 || LightBuildFloor == 9)
			{
				UMaterialInterface* Ceiling = LightBuildFloor == 4 ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_Ceiling")) : LightBuildFloor == 3 ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Ceiling")) : LightBuildFloor == 2 || LightBuildFloor == 9 || LightBuildFloor == 10 ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_Ceiling")) : nullptr;
				AddBox(Center + FVector(0.0f, 0.0f, Row.Key.Y + WallThickness * 0.5f) + Up, Size, Ceiling ? Ceiling : WallMaterial.Get());
			}
		}
	}

	// walls along every edge between a cell and nothing
	using FEdge = TTuple<bool, int32, int32, int32, bool>; // along X, line, inside, height, stairwell
	TMap<FEdge, TArray<int32>> Edges;
	// a stairwell's walls, like its doors' wall below, stop where a sunk floor above starts instead of standing on into
	// the bottom of that floor's own
	const float StairTopCut = SinkOfFloor(LightBuildFloor + 1);
	const auto AddEdge = [this, &Cells, &Edges, StairSill, StairTopCut](const FIntPoint& Point, const FIntPoint& Other, bool bAlongX, int32 Line, int32 Inside, int32 Along)
	{
		if (!Cells.Contains(Other))
		{
			// The central stair doorway already builds this end of the wall. On 6F the
			// exposed stairwell edge lies inside that same wall and gives the renderer
			// overlapping faces near the exit. Keep the doorway wall as the sole surface.
			if (LightBuildFloor == DeepFloor && bAlongX && Line == Stairwell.Y0 && Inside == 1
				&& Along >= 18 && Along < Stairwell.X1)
			{
				return;
			}
			// a stairwell's walls still reach its own ceiling when the corridor beside it lies lower
			const int32 Height = FMath::RoundToInt32(CellCeiling(Point.X, Point.Y) + (IsStairCell(Point.X, Point.Y) ? StairSill - StairTopCut : 0.0f));
			Edges.FindOrAdd(FEdge(bAlongX, Line, Inside, Height, IsStairCell(Point.X, Point.Y))).Add(Along);
		}
	};
	for (const FIntPoint& P : Cells)
	{
		AddEdge(P, FIntPoint(P.X, P.Y - 1), true, P.Y, 1, P.X);
		AddEdge(P, FIntPoint(P.X, P.Y + 1), true, P.Y + 1, -1, P.X);
		AddEdge(P, FIntPoint(P.X - 1, P.Y), false, P.X, 1, P.Y);
		AddEdge(P, FIntPoint(P.X + 1, P.Y), false, P.X + 1, -1, P.Y);
	}
	UMaterialInterface* StairShellWall = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Stairs/Materials/M_Stair_Wall.M_Stair_Wall"));
	if (!StairShellWall) StairShellWall = WallMaterial.Get();
	for (const TPair<FEdge, TArray<int32>>& Edge : Edges)
	{
		const bool bAlongX = Edge.Key.Get<0>();
		const float Offset = Edge.Key.Get<1>() * Cell - Edge.Key.Get<2>() * WallThickness * 0.5f;
		const float Height = Edge.Key.Get<3>();
		TArray<FIntPoint> Runs = ConsecutiveRuns(Edge.Value);
		if (bShellSplit)
		{
			TArray<FIntPoint> Units;
			for (const FIntPoint& Run : Runs)
			{
				for (int32 At = Run.X; At < Run.Y; ++At)
				{
					Units.Add(FIntPoint(At, At + 1));
				}
			}
			Runs = MoveTemp(Units);
		}
		for (const FIntPoint& Run : Runs)
		{
			const float Middle = (Run.X + Run.Y) * Cell * 0.5f;
			const float Length = (Run.Y - Run.X) * Cell;
			const FVector Center = bAlongX ? FVector(Middle, Offset, Height * 0.5f) : FVector(Offset, Middle, Height * 0.5f);
			const FVector Size = bAlongX ? FVector(Length, WallThickness, Height) : FVector(WallThickness, Length, Height);
			AddBox(Center + Up, Size, Edge.Key.Get<4>() ? StairShellWall : WallMaterial.Get());
		}
	}

	AddDoorway(13, 15, -5, ShellCeiling, Up);
	if (Cells.Contains(FIntPoint(17, -6)))
	{
		AddDoorway(17, 19, -5, ShellCeiling, Up);
	}
	if (!bShellStairs)
	{
		return;
	}
	// The stair doors' wall runs up to the next floor's landing. Where the floor above is sunk (5 and 6), its corridor and
	// its own doorway wall start lower than that landing, and this wall stood inside the bottom of that one, face on face
	// with another floor's finish: floor 5's streaked wall flickered through floor 6's below its stair doors. It stops
	// where the floor above starts instead
	const float DoorwayTop = Storey + StairSill - StairTopCut;
	AddDoorway(Stairwell.X0, Stairwell.X1, Stairwell.Y0, DoorwayTop, Up, true, StairSill);

	AddDoorway(EastStairwell.Y0, EastStairwell.Y1, EastStairwell.X0, DoorwayTop, Up, false, StairSill);

	if (StairSill > 0.0f)
	{
		// steps of a hand and a half between the corridor and each stair door: one for a shallow floor, two for a deep one
		const int32 Risers = FMath::Max(2, FMath::RoundToInt32(StairSill / 18.0f));
		for (int32 Step = 1; Step < Risers; ++Step)
		{
			const float Top = StairSill * (Risers - Step) / Risers;
			const float Out = 17.0f + 34.0f * (Step - 1);
			AddBox(StairDoorSpot(false, 0.0f, Out, Top * 0.5f) + Up, FVector(170.0f, 34.0f, Top), FloorMaterial);
			AddBox(StairDoorSpot(true, 0.0f, Out, Top * 0.5f) + Up, FVector(34.0f, 170.0f, Top), FloorMaterial);
		}
	}
}

FVector AUnchangedVilla::FloorDeck(int32 FloorNumber) const
{
	return FloorUp(FloorNumber) - FVector(0.0f, 0.0f, SinkOfFloor(FloorNumber));
}

void AUnchangedVilla::AddStairLights(const FVector& Landing)
{
	// two plain bulbs, one over the landing at the door and one over the landing the stair turns round on, bright
	// enough that the whole well reads at a glance
	const FLinearColor Bulb(1.0f, 0.94f, 0.82f);
	const float Across = (Stairwell.X0 + Stairwell.X1) * Cell * 0.5f;
	const float DoorWall = Stairwell.Y0 * Cell;
	const float FarLanding = DoorWall + StairLanding + StairTread * (StairSteps / 2);
	StairLights.Add(Lights.Num());
	AddLight(FVector(Across, DoorWall + StairLanding * 0.5f, 295.0f) + Landing, 9.0f, Bulb, 900.0f);
	StairLights.Add(Lights.Num());
	AddLight(FVector(Across, (FarLanding + Stairwell.Y1 * Cell) * 0.5f, Storey * 0.5f + 295.0f) + Landing, 9.0f, Bulb, 900.0f);
}

void AUnchangedVilla::BuildFloorLights(const FVector& Up, bool bBright, const FVector& Landing)
{
	if (LightBuildFloor == 3)
	{
		BuildFloorThreeLights(Up);
		AddStairLights(Landing);
		return;
	}
	// floor 9 is lit as floor 2 is: the same tubes in the same places, new and yellowed
	if (LightBuildFloor == 2 || LightBuildFloor == 9)
	{
		BuildFloorTwoLights(Up);
		AddStairLights(Landing);
		return;
	}

	const FLinearColor Sick(0.75f, 1.0f, 0.85f);
	const FLinearColor Green(0.15f, 1.0f, 0.35f);

	// weaker on floor 4 (the dark floor) and on the water floors, where the green spread through the haze and the water
	// and turned the whole stair lobby green
	const float ExitGlow = LightBuildFloor == 4 ? 0.4f : LightBuildFloor == 5 || LightBuildFloor == 6 ? 0.35f : 1.5f;
	ExitLights.Add(Lights.Num());
	AddLight(StairDoorSpot(false, 0.0f, 60.0f, 200.0f) + Up, ExitGlow, Green, 380.0f);
	ExitLights.Add(Lights.Num());
	AddLight(StairDoorSpot(true, 0.0f, 50.0f, 200.0f) + Up, ExitGlow, Green, 380.0f);

	// even light to learn the plan by, or a faint fill so shapes stay readable between the real lights
	const float Spacing = bBright ? 6.0f : 8.0f;
	const FLinearColor FloorFiveLight(0.84f, 0.92f, 0.94f);
	const FLinearColor Fill = bBright ? FLinearColor(1.0f, 0.96f, 0.88f) : (LightBuildFloor == FloodedFloor || LightBuildFloor == DeepFloor) ? FloorFiveLight : Sick;
	for (const FCellRect& Rect : FloorPlan)
	{
		// the stairwells are lit on their own terms: the one from the lobby brightly, the east one not at all
		if (IsStairCell(Rect.X0, Rect.Y0))
		{
			continue;
		}
		const int32 Steps = FMath::FloorToInt32(FMath::Max(Rect.X1 - Rect.X0, Rect.Y1 - Rect.Y0) / Spacing);
		for (int32 i = 0; i <= Steps; ++i)
		{
			const float T = (i + 0.5f) / (Steps + 1);
			const FVector Location(FMath::Lerp<float>(Rect.X0, Rect.X1, T) * Cell, FMath::Lerp<float>(Rect.Y0, Rect.Y1, T) * Cell, 210.0f);
			// floor 4 (the floor whose lamps go out) is darker than floor 3: its fill is a third
			AddLight(Location + Up, bBright ? 3.5f : LightBuildFloor == 4 ? 0.08f : LightBuildFloor == FloodedFloor ? 0.16f : 0.25f, Fill, bBright ? 650.0f : 500.0f, bBright);
		}
	}

	AddStairLights(Landing);

	if (bBright)
	{
		return;
	}

	struct FSpot { float X, Y, Candelas, Radius; };
	const FSpot Spots[] =
	{
		{ 1600.0f, -300.0f, 4.0f, 600.0f }, { 3500.0f, 0.0f, 2.0f, 500.0f }, { 800.0f, 0.0f, 2.0f, 500.0f }, { 2400.0f, 0.0f, 1.5f, 500.0f },
		{ 100.0f, 800.0f, 2.5f, 550.0f }, { 3100.0f, -800.0f, 2.5f, 550.0f }, { 600.0f, 1500.0f, 2.0f, 500.0f },
		{ 2600.0f, 1500.0f, 2.0f, 500.0f }, { 600.0f, -1500.0f, 2.0f, 500.0f }, { 2600.0f, -1500.0f, 2.0f, 500.0f },
	};
	// the lamps go out from the far ends inward, so the ones left point at the stair doors
	TArray<FSpot> Ordered(Spots, UE_ARRAY_COUNT(Spots));
	const auto ToStairDoor = [](const FSpot& Spot)
	{
		return FMath::Min(FVector2D::Distance(FVector2D(Spot.X, Spot.Y), FVector2D(1600.0f, 340.0f)), FVector2D::Distance(FVector2D(Spot.X, Spot.Y), FVector2D(3150.0f, 0.0f)));
	};
	Ordered.Sort([&ToStairDoor](const FSpot& A, const FSpot& B) { return ToStairDoor(A) > ToStairDoor(B); });
	TArray<int32>& Lamps = FloorLamps.FindOrAdd(LightBuildFloor);
	for (const FSpot& Spot : Ordered)
	{
		const int32 LampIndex = Lights.Num();
		Lamps.Add(LampIndex);
		// floor 4 is darker than floor 3: each lamp a pool around itself, the stretches between them dark
		const float LampStrength = LightBuildFloor == 4 ? Spot.Candelas * 0.4f : LightBuildFloor == FloodedFloor ? Spot.Candelas * 0.65f : Spot.Candelas;
		AddLight(FVector(Spot.X, Spot.Y, 215.0f) + Up, LampStrength, (LightBuildFloor == FloodedFloor || LightBuildFloor == DeepFloor) ? FloorFiveLight : Sick, LightBuildFloor == 4 ? Spot.Radius * 0.75f : Spot.Radius);
		if (LightBuildFloor == FloodedFloor || LightBuildFloor == DeepFloor)
		{
			// Reuse the existing fluorescent fitting; do not add another light to the water.
			const float Yaw = FMath::Abs(Spot.Y) < 1.0f || FMath::Abs(Spot.Y) > 1000.0f ? 90.0f : 0.0f;
			if (auto* Fixture = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyFluorescent_E"), FVector(Spot.X, Spot.Y, CeilingOf(LightBuildFloor) - 0.5f) + Up, Yaw, false))
			{
				Fixture->SetCastShadow(false);
				for (int32 Slot = 0; Slot < Fixture->GetNumMaterials(); ++Slot)
				{
					auto* Existing = Fixture->GetMaterial(Slot);
					if (Existing && Existing->GetName().Contains(TEXT("Tube")))
						if (auto* Tube = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Tube"))) Fixture->SetMaterial(Slot, Tube);
				}
			}
		}
		if (LightBuildFloor == 4)
		{
			// The fixture and small wall light share this lamp's state. When the rule switches the lamp off,
			// both their light and their visible diffuser go dark as well.
			UMaterialInstanceDynamic* Diffuser = nullptr;
			const float Yaw = FMath::Abs(Spot.Y) < 1.0f || FMath::Abs(Spot.Y) > 1000.0f ? 90.0f : 0.0f;
			if (auto* Fixture = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyFluorescent_E"), FVector(Spot.X, Spot.Y, 234.5f) + Up, Yaw, false))
			{
				Fixture->SetCastShadow(false);
				for (int32 Slot = 0; Slot < Fixture->GetNumMaterials(); ++Slot)
				{
					auto* Existing = Fixture->GetMaterial(Slot);
					if (Existing && Existing->GetName().Contains(TEXT("Tube")))
					{
						if (auto* TubeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Tube")))
						{
							Fixture->SetMaterial(Slot, TubeMaterial);
							Diffuser = Fixture->CreateDynamicMaterialInstance(Slot);
							if (Diffuser) FloorThreeTubeMaterials.Add(LampIndex, Diffuser);
						}
					}
				}
			}
			if (FMath::IsNearlyEqual(Spot.Y, 0.0f) && (FMath::IsNearlyEqual(Spot.X, 800.0f) || FMath::IsNearlyEqual(Spot.X, 2400.0f)))
			{
				// The low guide beside the board is on the circuit of the lamp that goes out first: whoever stands reading
				// the board sees the light on the wall beside the paper go, though that lamp is out of sight down the wing.
				// The other guide stays with the lamp above it
				const bool bBesideBoard = LightBuildFloor == 4 && FMath::IsNearlyEqual(Spot.X, 800.0f) && Lamps.Num() > 0;
				const int32 Circuit = bBesideBoard ? Lamps[0] : LampIndex;
				UMaterialInstanceDynamic* CircuitTube = bBesideBoard ? FloorThreeTubeMaterials.FindRef(Circuit).Get() : Diffuser;
				if (auto* Guide = AddArt(TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_LowGuide"), FVector(Spot.X, 98.0f, 35.0f) + Up, -90.0f, false))
				{
					for (int32 Slot = 0; Slot < Guide->GetNumMaterials(); ++Slot)
						if (CircuitTube && Guide->GetMaterial(Slot) && Guide->GetMaterial(Slot)->GetName().Contains(TEXT("Tube"))) Guide->SetMaterial(Slot, CircuitTube);
				}
				auto* Beam = MakeComponent<URectLightComponent>();
				Beam->SetupAttachment(Lights[Circuit]);
				Beam->ComponentTags.Add(TEXT("Floor4GuideLight"));
				Beam->SetRelativeTransform(FTransform(FRotator(-4.0f, -90.0f, 0.0f), FVector(Spot.X, 88.0f, 35.0f) + Up).GetRelativeTransform(Lights[Circuit]->GetRelativeTransform()));
				Beam->SetIntensityUnits(ELightUnits::Candelas); Beam->SetIntensity(Spot.Candelas * .4f * .12f);
				Beam->SetLightColor(FLinearColor(.88f, .91f, .83f)); Beam->SetAttenuationRadius(150.0f);
				Beam->SetSourceWidth(15.0f); Beam->SetSourceHeight(5.0f);
				Beam->SetCastShadows(false); Beam->SetMobility(EComponentMobility::Movable); Beam->RegisterComponent();
				if (bBesideBoard)
				{
					// what the board's reader sees go: the guide's light thrown along the wall toward the board, a band
					// beside the paper. On the first lamp's circuit with the rest of the guide
					auto* Wash = MakeComponent<URectLightComponent>();
					Wash->SetupAttachment(Lights[Circuit]);
					Wash->ComponentTags.Add(TEXT("Floor4WallWash"));
					Wash->SetRelativeTransform(FTransform(FRotator(35.0f, 18.0f, 0.0f), FVector(Spot.X + 6.0f, 90.0f, 42.0f) + Up).GetRelativeTransform(Lights[Circuit]->GetRelativeTransform()));
					Wash->SetIntensityUnits(ELightUnits::Candelas); Wash->SetIntensity(0.0f);
					Wash->SetLightColor(FLinearColor(.88f, .91f, .83f)); Wash->SetAttenuationRadius(360.0f);
					Wash->SetSourceWidth(4.0f); Wash->SetSourceHeight(4.0f);
					Wash->SetBarnDoorAngle(25.0f); Wash->SetBarnDoorLength(10.0f);
					Wash->SetCastShadows(false); Wash->SetMobility(EComponentMobility::Movable); Wash->RegisterComponent();
				}
			}
		}
	}
}

// Floor 2's board and plan carry floor 2's own print (its rules, "2F" and 201 to 209). On floor 9 that one sheet is
// floor 9's print, or blank paper until there is one: never floor 2's words on floor 9. The other sheets (management,
// inspection) belong to the building and stay
static void SwapFloorNinePrints(AUnchangedInteractable* Part, const TCHAR* Floor2Slot, const TCHAR* Floor9Print)
{
	UStaticMeshComponent* Art = Part ? Part->GetArtComponent() : nullptr;
	if (!Art)
	{
		return;
	}
	UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, Floor9Print);
	if (!Print)
	{
		Print = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/M_PaperWhite.M_PaperWhite"));
	}
	for (int32 Slot = 0; Print && Slot < Art->GetNumMaterials(); ++Slot)
	{
		if (const UMaterialInterface* Old = Art->GetMaterial(Slot); Old && Old->GetName() == Floor2Slot)
		{
			Art->SetMaterial(Slot, Print);
		}
	}
}

void AUnchangedVilla::BuildFloor(int32 FloorNumber, bool bBright)
{
	// everything in the corridor stands on the deck; the stairs and their doors stay at the storey's own height
	const FVector Landing = FloorUp(FloorNumber);
	const FVector Up = FloorDeck(FloorNumber);
	LightBuildFloor = FloorNumber;

	// The stairs end at floor 8: the central ones stop on floor 7 and the east ones on floor 8 (BuildMazeFloor). From floor
	// 9 up the building is reached by the elevator only. The corridors there look like any other, with a stair door and
	// its exit sign in the usual places: the doors are locked and stay locked (RefreshStairDoors), and behind them is a
	// wall, a wall's thickness back, so that no gap round the leaf shows the outside. Floor 8's east flight up is taped
	// off; past the tape it climbs to a landing behind floor 9's walled-up east door
	UMaterialInterface* PreviousFloorWall = WallMaterial;
	UMaterialInterface* PreviousFloorFinish = FloorMaterial;
	// floor 9 is floor 2's plan again and wears floor 2's finish: familiar, so that only the tablet is wrong there
	if (FloorNumber == 2 || FloorNumber == 9)
	{
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_Wall"))) WallMaterial = Finish;
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_Floor"))) FloorMaterial = Finish;
	}
	if (FloorNumber == 3)
	{
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Wall"))) WallMaterial = Finish;
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Floor"))) FloorMaterial = Finish;
	}
	if (FloorNumber == 4)
	{
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_WallV5"))) WallMaterial = Finish;
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_DryTile"))) FloorMaterial = Finish;
	}
	if (FloorNumber == 5)
	{
		// Only the corridor wall finish changes; the existing water surface and floor stay intact.
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor05/Materials/M_F5_DampWall"))) WallMaterial = Finish;
	}
	if (FloorNumber == 6)
	{
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor06/Materials/M_F6_DampWall"))) WallMaterial = Finish;
	}
	const bool bNoStairs = FloorNumber >= 9;
	ShellCeiling = CeilingOf(FloorNumber);
	BuildFloorShell(Up, Landing.Z - Up.Z);
	ShellCeiling = CorridorCeiling;
	if (bNoStairs)
	{
		AddBox(FVector((Stairwell.X0 + Stairwell.X1) * Cell * 0.5f, Stairwell.Y0 * Cell + WallThickness, 105.0f) + Landing, FVector(130.0f, WallThickness, 210.0f), WallMaterial);
		AddBox(FVector(EastStairwell.X0 * Cell + WallThickness, (EastStairwell.Y0 + EastStairwell.Y1) * Cell * 0.5f, 105.0f) + Landing, FVector(WallThickness, 130.0f, 210.0f), WallMaterial);
		if (FloorNumber == 9)
		{
			// where floor 8's east stairs come up: a landing behind the walled-up door, and no flight on from it
			BuildStairLevel(true, Landing, false, true);
		}
	}
	else
	{
		BuildStairLevel(false, Landing, false, false);
		BuildStairLevel(true, Landing, FloorNumber == FirstEastFloor, false);
		AddStairFloorSign(false, FloorNumber, Landing);
		AddStairFloorSign(true, FloorNumber, Landing);
	}
	// Hinged on the side away from the flight: pushed open from the corridor, the leaf comes to rest along the way back
	// and leaves the way to the first step clear
	AddStairDoor(StairDoorSpot(false, 55.0f) + Landing, 90.0f, 90.0f);
	AddStairDoor(StairDoorSpot(true, 55.0f) + Landing, 180.0f, -90.0f, true);
	BuildFloorLights(Up, bBright, Landing);
	if (FloorNumber == 2 || FloorNumber == 9) BuildFloorTwoFinish(Up, FloorNumber);
	if (FloorNumber == 5)
	{
		// Reuse the approved service box and conduit, off the walking route toward room 504.
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_UtilityCabinet"), FVector(550.0f, -1401.0f, 148.0f) + Up, -90.0f, false);
		// the floor number as on floors 2 to 4: a plate with the number, not the old glowing cyan sign that lit the
		// whole wall
		if (auto* Plate = AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"), FVector(1201,-300,160)+Up, 0, false)) Plate->SetRelativeScale3D(FVector(1.8f));
		AddLabel(FTransform(FRotator::ZeroRotator, FVector(1203,-300,160)+Up), TEXT("5F"), 10);
	}
	if (FloorNumber == 3)
	{
		BuildFloorThreeFinish(Up);
		// The floor's look was one box over the whole floor, and the stairwell inside it took the look alone of the
		// whole well the moment the stairs reached floor 3. Here it becomes a box to each piece of the plan but the
		// stairwells, with the same settings
		TInlineComponentArray<UPostProcessComponent*> Looks(this);
		for (UPostProcessComponent* Whole : Looks)
		{
			UBoxComponent* WholeBox = Whole ? Cast<UBoxComponent>(Whole->GetAttachParent()) : nullptr;
			if (!WholeBox || !Whole->ComponentTags.Contains(TEXT("Floor3Look")) || Whole->ComponentTags.Contains(TEXT("Floor3LookPiece")))
			{
				continue;
			}
			for (const FCellRect& Rect : FloorPlan)
			{
				if (IsStairCell(Rect.X0, Rect.Y0))
				{
					continue;
				}
				// a little over each piece's own size, so neighbouring boxes meet without a seam
				UBoxComponent* Piece = MakeComponent<UBoxComponent>();
				Piece->SetupAttachment(RootComponent);
				Piece->SetRelativeLocation(FVector((Rect.X0 + Rect.X1) * 0.5f * Cell, (Rect.Y0 + Rect.Y1) * 0.5f * Cell, 117.5f) + Up);
				Piece->SetBoxExtent(FVector((Rect.X1 - Rect.X0) * 0.5f * Cell + 5.0f, (Rect.Y1 - Rect.Y0) * 0.5f * Cell + 5.0f, 117.5f));
				Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Piece->RegisterComponent();
				UPostProcessComponent* Look = MakeComponent<UPostProcessComponent>();
				Look->SetupAttachment(Piece);
				Look->bUnbound = false;
				Look->Priority = Whole->Priority;
				// no blend radius: it would reach from a corridor into the well beside it
				Look->BlendRadius = 0.0f;
				Look->Settings = Whole->Settings;
				Look->ComponentTags = { TEXT("Floor3Look"), TEXT("Floor3LookPiece") };
				Look->RegisterComponent();
			}
			Whole->DestroyComponent();
			WholeBox->DestroyComponent();
		}
	}

	if (FloorNumber == 4)
	{
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Skirting"), Up, 0, false);
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_CeilingTrim"), Up, 0, false);
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_ServicePanel"), FVector(199,-450,50)+Up, 180, false);
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_ServicePanel"), FVector(3001,450,50)+Up, 0, false);
		// Thin three-dimensional dry flakes, with no collision; kept off the centre of the walking route.
		AddArt(TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_PaintDebris"), FVector(37,-60,0)+Up, 18, false);
		AddArt(TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_PaintDebris"), FVector(790,55,0)+Up, 172, false);
		// Localized marks imply deliberate force. They are placed clear of the real notes, plan and room numbers.
		// Two different patterns and sizes avoid repeating a single claw-shaped mark along the whole corridor.
		struct FDamageMark { const TCHAR* Material; FVector Location; FRotator Rotation; FVector Size; };
		const FDamageMark Marks[] = {
			{ TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_Gouges_01"), FVector(790,98,150), FRotator(0,90,0), FVector(8,110,55) },
			{ TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_Impact_02"), FVector(1850,98,75), FRotator(0,90,0), FVector(8,65,30) },
			{ TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_Gouges_01"), FVector(2900,-98,125), FRotator(0,-90,0), FVector(8,80,40) },
			{ TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_Impact_02"), FVector(2,-500,145), FRotator(0,0,0), FVector(8,85,40) }
		};
		for (const FDamageMark& Mark : Marks)
		{
			if (auto* Material = LoadObject<UMaterialInterface>(nullptr, Mark.Material))
			{
				auto* Decal = MakeComponent<UDecalComponent>(); Decal->SetupAttachment(RootComponent);
				Decal->SetDecalMaterial(Material); Decal->DecalSize = Mark.Size;
				Decal->SetRelativeLocation(Mark.Location + Up); Decal->SetRelativeRotation(Mark.Rotation);
				Decal->RegisterComponent();
			}
		}
		if (auto* Plate = AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"), FVector(1201,-300,160)+Up, 0, false)) Plate->SetRelativeScale3D(FVector(1.8f));
		AddLabel(FTransform(FRotator::ZeroRotator, FVector(1203,-300,160)+Up), TEXT("4F"), 10);
		// Wayfinding as on floor 3 (Tools/art/Floor03/Wayfinding): red-lit hydrant cabinets and glow arrows where the
		// corridors meet, two emergency-light housings. They stay lit when the floor's lamps go out one by one, so the
		// way to the stairs can still be found in the dark; they are not lamps and the rule does not count them
		{
			const FLinearColor Red(1.0f, 0.055f, 0.025f);
			const struct { const TCHAR* Arrow; FVector Wall; float Yaw; FVector2D Out; } Guides[] = {
				{ TEXT("SM_F3Guide_Arrow_R"), FVector(193, 650, 0), 180, FVector2D(-1, 0) },
				{ TEXT("SM_F3Guide_Arrow_L"), FVector(193, -650, 0), 180, FVector2D(-1, 0) },
				// floor 3 had one at x 550; on floor 4 that wall is the off-plan door 410, which must stay clear
				{ TEXT("SM_F3Guide_Arrow_L"), FVector(360, 93, 0), -90, FVector2D(0, -1) },
				{ TEXT("SM_F3Guide_Arrow_L"), FVector(2750, 93, 0), -90, FVector2D(0, -1) },
			};
			for (const auto& G : Guides)
			{
				AddArt(*FString::Printf(TEXT("/Game/Unchanged/Art/Floor03/Meshes/%s"), G.Arrow), G.Wall + FVector(0, 0, 14) + Up, G.Yaw, false);
				const FVector Cabinet = G.Wall + FVector(G.Out.X * 5.0f, G.Out.Y * 5.0f, 50.0f);
				AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_22_hydrant_box"), Cabinet + Up, G.Yaw, false);
				const FVector Lamp = Cabinet + FVector(G.Out.X * 11.0f, G.Out.Y * 11.0f, 64.0f);
				AddArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3Guide_RedLamp"), Lamp + Up, G.Yaw, false);
				AddLight(Lamp + FVector(G.Out.X * 4.0f, G.Out.Y * 4.0f, 0.0f) + Up, 0.025f, Red, 105.0f, false);
			}
			AddArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3Guide_EmergencyLight"), FVector(1050, 93, 220) + Up, -90, false);
			AddArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3Guide_EmergencyLight"), FVector(2250, 93, 220) + Up, -90, false);
		}
		// Keep the floor look out of the stairwell so walking upstairs does not change the whole stairwell's exposure.
		for (const FCellRect& Rect : FloorPlan)
		{
			if (IsStairCell(Rect.X0, Rect.Y0)) continue;
			auto* Bounds = MakeComponent<UBoxComponent>(); Bounds->SetupAttachment(RootComponent);
			Bounds->SetRelativeLocation(FVector((Rect.X0+Rect.X1)*.5f*Cell, (Rect.Y0+Rect.Y1)*.5f*Cell, 117.5f)+Up);
			Bounds->SetBoxExtent(FVector((Rect.X1-Rect.X0)*.5f*Cell+5, (Rect.Y1-Rect.Y0)*.5f*Cell+5, 117.5f));
			Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision); Bounds->RegisterComponent();
			auto* Look = MakeComponent<UPostProcessComponent>(); Look->SetupAttachment(Bounds);
			Look->bUnbound=false; Look->Priority=11; Look->BlendRadius=0; Look->ComponentTags.Add(TEXT("Floor4Look"));
			auto& S=Look->Settings;
			S.bOverride_AutoExposureMethod=true; S.AutoExposureMethod=AEM_Manual;
			S.bOverride_AutoExposureApplyPhysicalCameraExposure=true; S.AutoExposureApplyPhysicalCameraExposure=false;
			S.bOverride_AutoExposureBias=true; S.AutoExposureBias=-.1f;
			S.bOverride_FilmGrainIntensity=true; S.FilmGrainIntensity=.08f;
			S.bOverride_SceneFringeIntensity=true; S.SceneFringeIntensity=0;
			S.bOverride_BloomIntensity=true; S.BloomIntensity=.13f;
			S.bOverride_BloomThreshold=true; S.BloomThreshold=1.4f;
			S.bOverride_BloomSizeScale=true; S.BloomSizeScale=1.2f;
			S.bOverride_LensFlareIntensity=true; S.LensFlareIntensity=0;
			S.bOverride_VignetteIntensity=true; S.VignetteIntensity=.45f;
			S.bOverride_ColorSaturation=true; S.ColorSaturation=FVector4(.82f,.82f,.82f,1);
			S.bOverride_ColorContrast=true; S.ColorContrast=FVector4(1.08f,1.08f,1.08f,1);
			S.bOverride_IndirectLightingIntensity=true; S.IndirectLightingIntensity=.30f;
			Look->RegisterComponent();
		}
	}

	// exit signs over both stair doors and the floor number facing the elevators; floor 4's stutter
	{
		const FLinearColor Cyan(0.2f, 0.85f, 1.0f);
		const float ExitFlicker = FloorNumber >= 4 ? 0.03f : 0.0f;
		// The signs go with the doors, not with the corridor: the doors stand at the storey's height where the corridor
		// is sunk, and in the middle of their wells wherever those are
		const float OverDoor = CeilingOf(FloorNumber) - (Landing.Z - Up.Z);
		AddExitSign(StairDoorSpot(false, 0.0f, WallThickness * 0.5f + 0.5f) + Landing, -90.0f, OverDoor, ExitFlicker);
		AddExitSign(StairDoorSpot(true, 0.0f, WallThickness * 0.5f + 0.5f) + Landing, 180.0f, OverDoor, ExitFlicker);
		const FString Sign = FString::Printf(TEXT("SM_FloorSign%d"), FloorNumber);
		if (FloorNumber == 6)
		{
			// as on floors 2 to 5: a plate with the number, not the glowing cyan sign that lit the whole wall
			if (auto* Plate = AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"), FVector(1201,-300,160)+Up, 0, false)) Plate->SetRelativeScale3D(FVector(1.8f));
			AddLabel(FTransform(FRotator::ZeroRotator, FVector(1203,-300,160)+Up), TEXT("6F"), 10);
		}
		if ((FloorNumber < 2 || FloorNumber > 6) && FloorNumber != 9)
		AddNeon(*Sign, FVector(1201.0f, -300.0f, 160.0f) + Up, 0.0f, Cyan, 2.0f, FloorNumber >= 4 ? 0.07f : FloorNumber == 3 ? 0.01f : 0.0f);
	}

	// No flyers, posters or stickers on the walls: nobody lives here, and nobody comes to put them up
	LightBuildFloor = 1;

	if (IsPreview())
	{
		AddLabel(FTransform(FRotator(0.0f, -90.0f, 0.0f), FVector(1600.0f, -900.0f, 420.0f) + Up), FString::Printf(TEXT("%dF"), FloorNumber), 140.0f);
	}

	if (AUnchangedNoticeBoard* Board = (FloorNumber == 2 && IsPreview()) ? nullptr : SpawnPart<AUnchangedNoticeBoard>(FVector(1000.0f, 98.0f, 0.0f) + Up, -90.0f))
	{
		Board->BoardId = FName(*FString::Printf(TEXT("F%d_BOARD"), FloorNumber));
		if (FloorNumber == 3 || FloorNumber == 4) Board->ConfigureFloorThreeBoard();
		if (FloorNumber == 5) Board->ConfigureFloorFiveBoard();
		if (FloorNumber == 6) Board->ConfigureFloorSixBoard();
		if (FloorNumber == 2 || FloorNumber == 9) Board->SetVisualArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NoticeBoard"), FVector(0,0,160));
		if (FloorNumber == 9) SwapFloorNinePrints(Board, TEXT("M_F2_PostingRules"), TEXT("/Game/Unchanged/Art/Floor09/Materials/M_F9_PostingRules"));
	}

	if (AUnchangedFloorMapBoard* Map = (FloorNumber == 2 && IsPreview()) ? nullptr : SpawnPart<AUnchangedFloorMapBoard>(FloorMapPlate + Up, -90.0f))
	{
		Map->BoardId = FName(*FString::Printf(TEXT("F%d_MAP"), FloorNumber));
		if (FloorNumber == 3) Map->SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Map"), FVector(0,0,160));
		if (FloorNumber == 4) Map->SetVisualArt(TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_Map"), FVector(0,0,160));
		if (FloorNumber == 5) Map->SetVisualArt(TEXT("/Game/Unchanged/Art/Floor05/Meshes/SM_F5_Map"), FVector(0,0,160));
		if (FloorNumber == 6) Map->SetVisualArt(TEXT("/Game/Unchanged/Art/Floor06/Meshes/SM_F6_Map"), FVector(0,0,160));
		if (FloorNumber == 2 || FloorNumber == 9) Map->SetVisualArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_MapApproved"), FVector(0,0,160));
		if (FloorNumber == 9) SwapFloorNinePrints(Map, TEXT("M_F2_Directory"), TEXT("/Game/Unchanged/Art/Floor09/Materials/M_F9_Directory"));
	}

	for (const FDoorSpot& Spot : DoorSpots)
	{
		const FString RoomLabel = FString::Printf(TEXT("%d%02d"), FloorNumber, Spot.Room);
		// The editor viewport shows the reused door where gameplay spawns one (floor 9's doors are floor 2's too)
		if (((FloorNumber >= 2 && FloorNumber <= 6) || FloorNumber == 9) && IsPreview())
		{
			AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Door_Mechanical"), Spot.Location + Up, Spot.Yaw, false);
			AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_DoorFrame"), Spot.Location + Up, Spot.Yaw, false);
			AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"), Spot.Location + Up + FRotator(0,Spot.Yaw,0).RotateVector(FVector(5.1f,0,180)), Spot.Yaw, false);
			AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Doorbell"), Spot.Location + Up + FRotator(0,Spot.Yaw,0).RotateVector(FVector(-1,-65,135)), Spot.Yaw, false);
			AddLabel(FTransform(FRotator(0,Spot.Yaw,0), Spot.Location + Up + FRotator(0,Spot.Yaw,0).RotateVector(FVector(6.2f,0,180))), RoomLabel, 6.5f);
			continue;
		}
		if (AUnchangedDeliveryDoor* Door = SpawnPart<AUnchangedDeliveryDoor>(Spot.Location + Up, Spot.Yaw, RoomLabel))
		{
			Door->DoorId = FName(*FString::Printf(TEXT("F%d_%s"), FloorNumber, *RoomLabel));
			Door->SetLabel(RoomLabel);
			if (FloorNumber == 2 || FloorNumber == 3 || FloorNumber == 4) Door->ConfigureFloorTwoDoor(false);
			// Reuse the accepted apartment door while keeping the floor-5 gap light unchanged.
			// floor 9's doors are floor 2's, without the light under them that floor 2's rule reads
			if (FloorNumber == 5 || FloorNumber == 6 || FloorNumber == 9) Door->ConfigureFloorTwoDoor(false, false);
			if (FloorNumber == 3 || FloorNumber == 4) Door->ConfigureFloorThreeFinish();
		}

		// every door gets one; the content decides which are really there
		const FVector MatSpot = Spot.Location + FRotator(0.0f, Spot.Yaw, 0.0f).RotateVector(FVector(MatOffset, 0.0f, 0.0f));
		if (AUnchangedDoorMat* Mat = IsPreview() ? nullptr : SpawnPart<AUnchangedDoorMat>(MatSpot + Up, Spot.Yaw))
		{
			Mat->SetDoorId(FName(*FString::Printf(TEXT("F%d_%s"), FloorNumber, *RoomLabel)));
		}

		// every door gets a place for shoes too; the content decides which have them
		const FVector ShoeSpot = Spot.Location + FRotator(0.0f, Spot.Yaw, 0.0f).RotateVector(FVector(22.0f, -68.0f, 0.0f));
		if (AUnchangedDoorShoes* Shoes = IsPreview() ? nullptr : SpawnPart<AUnchangedDoorShoes>(ShoeSpot + Up, Spot.Yaw))
		{
			Shoes->DoorId = FName(*FString::Printf(TEXT("F%d_%s"), FloorNumber, *RoomLabel));
			Shoes->SetSplitShoeArt();
		}
	}

	// the two cars stand in the cabin cells and open onto the hall
	const float CarX[2] = { 1400.0f, 1800.0f };
	for (int32 Car = 0; Car < 2; ++Car)
	{
		if (AUnchangedElevatorCabin* Cabin = SpawnPart<AUnchangedElevatorCabin>(FVector(CarX[Car], -600.0f, 0.0f) + Up, 90.0f, TEXT("Elevator")))
		{
			Cabin->Setup(FloorNumber, Car);
		}
	}
	WallMaterial = PreviousFloorWall;
	FloorMaterial = PreviousFloorFinish;
}

void AUnchangedVilla::BuildLineFloor(int32 FloorNumber)
{
	const FVector Up = FloorUp(FloorNumber);
	LightBuildFloor = FloorNumber;

	// The finished end deliberately reuses floor 2's accepted wall; its clean
	// sheet floor has its own material. Keep the original globals for other floors.
	UMaterialInterface* PreviousFloorWall = WallMaterial;
	UMaterialInterface* PreviousFloorFinish = FloorMaterial;
	if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_Wall"))) WallMaterial = Finish;
	if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_FloorSheet"))) FloorMaterial = Finish;

	TArray<UStaticMeshComponent*> Shell;
	ShellPlan = LinePlan;
	bShellStairs = false;
	bShellSplit = true;
	ShellCapture = &Shell;
	BuildFloorShell(Up);
	ShellCapture = nullptr;
	bShellSplit = false;
	ShellPlan = FloorPlan;
	bShellStairs = true;

	// which stretch each piece of the shell belongs to: the two metres a door stands in the middle of. What lies before
	// the first door's stretch, at the elevator, is always finished and is not kept
	LineParts.Reset();
	LinePartStretch.Reset();
	LinePartIsFloor.Reset();
	LinePartIsCeiling.Reset();
	const float FirstStretch = LineFirstDoor - LineDoorPitch * 0.5f;
	for (UStaticMeshComponent* Part : Shell)
	{
		const float Along = Part->GetRelativeLocation().Y;
		if (Along < FirstStretch)
		{
			continue;
		}
		LineParts.Add(Part);
		LinePartStretch.Add(FMath::Clamp(FMath::FloorToInt32((Along - FirstStretch) / LineDoorPitch), 0, LineDoors - 1));
		LinePartIsFloor.Add(Part->GetMaterial(0) == FloorMaterial);
		LinePartIsCeiling.Add(Part->GetRelativeLocation().Z > Up.Z + 220.0f);
	}
	// bare concrete, dark and dull: it gives back almost nothing of the light that reaches it
	LineRaw = MakeTint(FLinearColor(0.085f, 0.083f, 0.08f));
	LineFinished = -1;

	const float Middle = (LineWestWall + LineEastWall) * 0.5f;
	const TCHAR* SkirtingPath = TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_F10_Baseboard200");
	// The entrance stretch remains finished; the later sections switch with the day.
	AddArt(SkirtingPath, FVector(LineWestWall + 0.2f, LineStart + 100.0f, 0.0f) + Up, 0.0f, false);
	AddArt(SkirtingPath, FVector(LineEastWall - 0.2f, LineStart + 100.0f, 0.0f) + Up, 180.0f, false);
	LineSkirting.Reset();
	for (int32 i=0; i<LineDoors; ++i)
	{
		const float Y = FirstStretch + 100.0f + LineDoorPitch * i;
		LineSkirting.Add(AddArt(SkirtingPath, FVector(LineWestWall + 0.2f,Y,0.0f) + Up,0.0f,false));
		LineSkirting.Add(AddArt(SkirtingPath, FVector(LineEastWall - 0.2f,Y,0.0f) + Up,180.0f,false));
	}

	// The one way out that the corridor shows from the elevator: a stair door on the end wall under its green sign.
	// There is nothing behind it but the wall, and it stays locked (RefreshStairDoors, floor 9 and up)
	AddStairDoor(FVector(Middle + 55.0f, LineEnd - 5.0f, 0.0f) + Up, 90.0f, 90.0f);
	AddExitSign(FVector(Middle, LineEnd - 0.5f, 0.0f) + Up, -90.0f, CorridorCeiling, 0.0f);
	ExitLights.Add(Lights.Num());
	AddLight(FVector(Middle, LineEnd - 60.0f, 200.0f) + Up, 1.5f, FLinearColor(0.15f, 1.0f, 0.35f), 380.0f);
	AddNeon(TEXT("SM_FloorSign10"), FVector(LineWestWall + 1.0f, LineStart + 35.0f, 160.0f) + Up, 0.0f, FLinearColor(0.2f, 0.85f, 1.0f), 2.0f, 0.0f);

	// The brightest floor in the building, and the evenest: one panel in front of the car and one over each of the nine
	// doors, all the same cold white. The tenth door has none; the green light on the end wall is all it gets. They are kept one by one (LineLamps, in door order) for whatever the floor's rules come to do with them
	const FLinearColor Cold(0.92f, 0.97f, 1.0f);
	AddLight(FVector(Middle, LineStart + 100.0f, 215.0f) + Up, 2.4f, Cold, 420.0f);
	AddArt(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_F10_CeilingPanel"), FVector(Middle, LineStart + 100.0f, CorridorCeiling) + Up, 0.0f, false);
	LineLamps.Reset();
	LinePanels.Reset();
	for (int32 i = 0; i < LinePlannedDoors; ++i)
	{
		LineLamps.Add(Lights.Num());
		AddLight(FVector(Middle, LineFirstDoor + LineDoorPitch * i, 215.0f) + Up, 2.4f, Cold, 420.0f);
		LinePanels.Add(AddArt(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_F10_CeilingPanel"), FVector(Middle, LineFirstDoor + LineDoorPitch * i, CorridorCeiling) + Up, 0.0f, false));
	}
	BuildFloorTenLook(Up);
	LineFinishEdge = AddArt(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_F10_FinishEdge"), FVector(Middle, FirstStretch + LineDoorPitch * LineFinishedFirstDay, 0.0f) + Up, 0.0f, false);
	LightBuildFloor = 1;
	RefreshLineFinish(0);

	if (IsPreview())
	{
		AddLabel(FTransform(FRotator(0.0f, -90.0f, 0.0f), FVector(1600.0f, -900.0f, 420.0f) + Up), FString::Printf(TEXT("%dF"), FloorNumber), 140.0f);
	}

	// the board on the right-hand wall, between the car and 1002: read on stepping out. Floor 10 has no plan; the board says how to count the doors
	if (AUnchangedNoticeBoard* Board = SpawnPart<AUnchangedNoticeBoard>(FVector(LineEastWall - 2.0f, LineStart + 100.0f, 0.0f) + Up, 180.0f))
	{
		Board->BoardId = FName(*FString::Printf(TEXT("F%d_BOARD"), FloorNumber));
		Board->ConfigureFloorThreeBoard();
	}
	// the company's sheet, a step on toward 1002
	if (AUnchangedNoticeBoard* Paper = SpawnPart<AUnchangedNoticeBoard>(FVector(LineEastWall - 2.0f, LineStart + 345.0f, 0.0f) + Up, 180.0f))
	{
		Paper->BoardId = FName(*FString::Printf(TEXT("F%d_PAPER"), FloorNumber));
		Paper->ConfigureFloorThreeBoard();
	}
	// 13조's sheets beside the doors they are about; the first, and day 16's letter, across from the board
	{
		const float WestNote = LineWestWall + 2.0f, EastNote = LineEastWall - 2.0f;
		const auto DoorY = [](int32 Door) { return LineFirstDoor + LineDoorPitch * (Door - 1); };
		// day 16 adds: the checklist by the elevator, 13조's word about the company's sheet across from it, a report
		// numbered after 13조's beside 1003, and at 1001 a line that is only there once 10-1 has been taken off the wall
		const struct { const TCHAR* Id; FVector Location; float Yaw; const TCHAR* AfterTaken; } LineNotes[] =
		{
			{ TEXT("EV-10-N0"), FVector(WestNote, LineStart + 100.0f, 0.0f), 0.0f, nullptr },
			{ TEXT("EV-10-L1"), FVector(WestNote, LineStart + 170.0f, 0.0f), 0.0f, nullptr },
			{ TEXT("EV-10-K1"), FVector(WestNote, LineStart + 222.0f, 0.0f), 0.0f, nullptr },
			{ TEXT("EV-10-L3"), FVector(EastNote, LineStart + 420.0f, 0.0f), 180.0f, nullptr },
			{ TEXT("EV-10-N1"), FVector(WestNote, DoorY(1) + 75.0f, 0.0f), 0.0f, nullptr },
			{ TEXT("EV-10-R1"), FVector(WestNote, DoorY(1) + 75.0f, 0.0f), 0.0f, TEXT("EV-10-N1") },
			{ TEXT("EV-10-M1"), FVector(WestNote, DoorY(3) - 75.0f, 0.0f), 0.0f, nullptr },
			{ TEXT("EV-10-N3"), FVector(WestNote, DoorY(5) + 75.0f, 0.0f), 0.0f, nullptr },
			{ TEXT("EV-10-N2"), FVector(WestNote, DoorY(7) + 75.0f, 0.0f), 0.0f, nullptr },
		};
		for (const auto& Spot : LineNotes)
		{
			if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(Spot.Location + Up, Spot.Yaw, Spot.Id))
			{
				Note->AfterTaken = Spot.AfterTaken ? FName(Spot.AfterTaken) : NAME_None;
				Note->SetEvidenceId(Spot.Id);
			}
		}
	}

	// the work lamps: each morning they take up the day's places and roles themselves (AUnchangedWorkLamp, UnchangedFloor10.h)
	for (int32 Slot = 0; Slot < UnchangedFloor10::MaxLamps; ++Slot)
	{
		if (AUnchangedWorkLamp* Lamp = SpawnPart<AUnchangedWorkLamp>(FVector(1400.0f, LineStart, 0.0f) + Up, 0.0f))
		{
			Lamp->Init(Slot, Up.Z);
		}
	}

	LineFloorDoors.SetNum(LineDoors);
	LineDoorGuards.Reset();
	for (int32 i = 0; i < LineDoors; ++i)
	{
		const bool bWest = i % 2 == 0;
		const FVector Spot(bWest ? LineWestWall + 2.0f : LineEastWall - 2.0f, LineFirstDoor + LineDoorPitch * i, 0.0f);
		const FString RoomLabel = FString::Printf(TEXT("%d%02d"), FloorNumber, i + 1);
		const FRotator DoorTurn(0.0f, bWest ? 0.0f : 180.0f, 0.0f);
		for (int32 Side : { -1, 1 })
		{
			// Keep the white corner guard clear of the door frame face to avoid z-fighting.
			const FVector Offset = DoorTurn.RotateVector(FVector(6.1f, Side * 53.0f, 0.0f));
			UStaticMeshComponent* Guard = AddArt(TEXT("/Game/Unchanged/Art/Floor10/Meshes/SM_F10_CornerGuard"), Spot + Up + Offset, DoorTurn.Yaw, false);
			if (Guard && Side > 0) Guard->SetRelativeScale3D(FVector(1.0f,-1.0f,1.0f));
			LineDoorGuards.Add(Guard);
		}
		// The editor viewport shows the door gameplay spawns: floor 2's, under the film where the finish has reached
		if (IsPreview())
		{
			const FString Plate = i < LinePlannedDoors ? RoomLabel : FString();
			if (UStaticMeshComponent* Leaf = AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Door_Mechanical"), Spot + Up, DoorTurn.Yaw, false); Leaf && i < LineFinishedFirstDay)
			{
				if (UMaterialInterface* Film = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_DoorFilm")))
				{
					for (int32 Slot = 0; Slot < Leaf->GetNumMaterials(); ++Slot)
						if (Leaf->GetMaterial(Slot) && Leaf->GetMaterial(Slot)->GetName() == TEXT("M_F2_DoorPaint")) Leaf->SetMaterial(Slot, Film);
				}
			}
			AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_DoorFrame"), Spot + Up, DoorTurn.Yaw, false);
			AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"), Spot + Up + DoorTurn.RotateVector(FVector(5.1f,0,180)), DoorTurn.Yaw, false);
			AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Doorbell"), Spot + Up + DoorTurn.RotateVector(FVector(-1,-65,135)), DoorTurn.Yaw, false);
			if (!Plate.IsEmpty()) AddLabel(FTransform(DoorTurn, Spot + Up + DoorTurn.RotateVector(FVector(6.2f,0,180))), Plate, 6.5f);
			continue;
		}
		if (AUnchangedDeliveryDoor* Door = SpawnPart<AUnchangedDeliveryDoor>(Spot + Up, bWest ? 0.0f : 180.0f, RoomLabel))
		{
			Door->DoorId = FName(*FString::Printf(TEXT("F%d_%s"), FloorNumber, *RoomLabel));
			// the tenth door is hung with a blank plate; its number goes up on the day the content says (PlateFromDay)
			Door->SetLabel(i < LinePlannedDoors ? RoomLabel : FString());
			Door->ConfigureFloorTwoDoor(false, false);
			Door->ConfigureFloorTenFilm(i < LineFinished);
			LineFloorDoors[i] = Door;
		}
	}

	// the editor viewport has no day: it shows the first one, as the finish edge does
	for (int32 i=0; i<LineDoorGuards.Num(); ++i)
		if (LineDoorGuards[i]) LineDoorGuards[i]->SetVisibility(i / 2 < (IsPreview() ? LineFinishedFirstDay : LineFinished));

	// the west car only: the one the lobby's car rides up to
	if (AUnchangedElevatorCabin* Cabin = SpawnPart<AUnchangedElevatorCabin>(FVector(Middle, -600.0f, 0.0f) + Up, 90.0f, TEXT("Elevator")))
	{
		Cabin->Setup(FloorNumber, 0);
	}
	WallMaterial = PreviousFloorWall;
	FloorMaterial = PreviousFloorFinish;
}

void AUnchangedVilla::RefreshLineFinish(int32 Day)
{
	const int32 Finished = Day >= LineSecondDay ? LineFinishedSecondDay : LineFinishedFirstDay;
	if (Finished == LineFinished)
	{
		return;
	}
	LineFinished = Finished;
	for (int32 i=0; i<LineSkirting.Num(); ++i)
		if (LineSkirting[i]) LineSkirting[i]->SetVisibility(i / 2 < Finished);
	for (int32 i=0; i<LineDoorGuards.Num(); ++i)
		if (LineDoorGuards[i]) LineDoorGuards[i]->SetVisibility(i / 2 < Finished);
	if (LineFinishEdge)
	{
		const float Middle = (LineWestWall + LineEastWall) * 0.5f;
		const float Boundary = LineFirstDoor - LineDoorPitch * 0.5f + LineDoorPitch * Finished;
		LineFinishEdge->SetRelativeLocation(FVector(Middle, Boundary, 0.0f) + FloorUp(LineFloor));
	}
	for (int32 i = 0; i < LineFloorDoors.Num(); ++i)
		if (LineFloorDoors[i]) LineFloorDoors[i]->ConfigureFloorTenFilm(i < Finished);

	for (int32 i = 0; i < LineParts.Num(); ++i)
	{
		if (LineParts[i])
		{
			const bool bDone = LinePartStretch[i] < Finished;
			const bool bFloor = LinePartIsFloor[i];
			const bool bCeiling = LinePartIsCeiling.IsValidIndex(i) && LinePartIsCeiling[i];
			const TCHAR* Path = bDone
				? (bFloor ? TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_FloorSheet") : bCeiling ? TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_Ceiling") : TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_Wall"))
				: (bFloor ? TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_ConcreteFloor") : bCeiling ? TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_ConcreteSlab") : TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_ConcreteWall"));
			UMaterialInterface* Finish = LoadObject<UMaterialInterface>(nullptr, Path);
			LineParts[i]->SetMaterial(0, Finish ? Finish : bDone ? (bFloor ? FloorMaterial.Get() : WallMaterial.Get()) : LineRaw.Get());
		}
	}

	// the finished part keeps its panels, each a little off the next; over the bare part the panels were never fitted,
	// and the work lamps light it
	const FLinearColor Cold(0.92f, 0.97f, 1.0f);
	for (int32 i = 0; i < LineLamps.Num(); ++i)
	{
		const int32 Lamp = LineLamps[i];
		if (!Lights.IsValidIndex(Lamp) || !Lights[Lamp])
		{
			continue;
		}
		const bool bDone = i < Finished;
		if (LinePanels.IsValidIndex(i) && LinePanels[i]) LinePanels[i]->SetVisibility(bDone);
		LightIntensities[Lamp] = bDone ? 2.6f * LineLampShareOf(i) : 0.0f;
		Lights[Lamp]->SetLightColor(Cold);
		Lights[Lamp]->SetAttenuationRadius(380.0f);
		Lights[Lamp]->SetIntensity(LightIntensities[Lamp] * LightScale);
	}
	// the one lamp that stood past the finish is gone: floor 10's lamps are AUnchangedWorkLamp now
	PlaceLineWorkLamp(-1);
	UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 10: finished as far as door %d of %d"), Finished, LineDoors);
}

UMaterialInstanceDynamic* AUnchangedVilla::MakeTint(const FLinearColor& Color)
{
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* Tint = Plain ? UMaterialInstanceDynamic::Create(Plain, this) : nullptr;
	if (Tint)
	{
		Tint->SetVectorParameterValue(TEXT("Color"), Color);
		Tints.Add(Tint);
	}
	return Tint;
}

namespace
{
	/** A paper or board on a wall of floors 7 and 8: the alley cell it hangs in and the side of it the wall is on */
	struct FWallPaper { const TCHAR* Id; int32 X; int32 Row; TCHAR Side; bool bBoard; };
	const FWallPaper Floor7Papers[] =
	{
		{ TEXT("F7_BOARD"), 12, 15, 'W', true },
		// The common notice is the first thing in the hall: on the east wall, a step and a half from the
		// stair door, on the side walked along. What it forbids costs a flower read or unread, so it is where it cannot
		// well be missed, and before the nailed paper on the wall across (EV-7-C1)
		{ TEXT("F7_COMMON"), 17, 13, 'E', true },
		// beside it, the one report of something that catches whoever does as the notice says: a look back from a dark
		// cell (it hung in the west alley, before the first dark cell)
		{ TEXT("EV-7-N7"), 17, 14, 'E', false },
		{ TEXT("EV-7-N1"), 12, 17, 'W', false },   // beside the floor's board: board line 1 holds and line 4 does not
		{ TEXT("EV-7-N2"), 13, 15, 'N', false },   // the way back over fresh prints
		{ TEXT("EV-7-C1"), 14, 14, 'W', false },   // its: the struck-out 07-3, signed by a fourth man
		{ TEXT("EV-7-N4"), 2, 16, 'N', false },    // the long west alley: two rows of prints
		{ TEXT("EV-7-N5"), 3, 20, 'N', false },    // on the way to the south-west stair: prints going up it
		{ TEXT("EV-7-N6"), 0, 2, 'E', false },     // the west houses: prints at a door
		{ TEXT("EV-7-C2"), 0, 3, 'W', false },     // its: 09조, who never came up
		{ TEXT("EV-7-N8"), 19, 15, 'E', false },   // the yard: 13조's letter, read from the end
		{ TEXT("EV-7-N10"), 1, 16, 'S', false },   // every third word
		{ TEXT("EV-7-W1"), 4, 11, 'S', false },    // the waybill on the box in the wall, by the north-west stair
		{ TEXT("EV-7-MAP"), 17, 12, 'E', false },  // by the stair door: 13조's sketch, with no shortcut on it
		{ TEXT("EV-7-T1"), 28, 11, 'S', false },   // the left half of 11조's note
	};
	const FWallPaper Floor8Papers[] =
	{
		// Floor 8's own board hangs where floor 8 is come onto: by the east stair door, and at the top of each of the four
		// stairs inside, facing whoever steps off them. One board in five places: a photo of any is a photo of it
		{ TEXT("F8_BOARD"), 31, 14, 'W', true },
		{ TEXT("F8_BOARD"), 3, 5, 'N', true },      // north-west stair
		{ TEXT("F8_BOARD"), 3, 26, 'S', true },     // south-west
		{ TEXT("F8_BOARD"), 28, 5, 'N', true },     // north-east
		{ TEXT("F8_BOARD"), 27, 26, 'S', true },    // south-east
		{ TEXT("F8_COMMON"), 30, 15, 'S', true },
		{ TEXT("EV-8-N1"), 31, 16, 'W', false },   // by the boards: walked on under a green lamp
		{ TEXT("EV-8-N2"), 29, 15, 'S', false },   // looked at, it went out
		{ TEXT("EV-8-N3"), 2, 8, 'W', false },     // two from one sender in a row
		// What catches a walker on this floor is told beside the board, at every one of the five places the floor is
		// come onto: down the stair that was come up (08-5), the lamp that blinks (08-6).
		// One record in five places, as the board is: a photo of any is a photo of it
		{ TEXT("EV-8-N5"), 28, 15, 'S', false },   // by the east stair door
		{ TEXT("EV-8-N6"), 27, 15, 'S', false },
		{ TEXT("EV-8-N5"), 2, 5, 'N', false },     // north-west stair
		{ TEXT("EV-8-N6"), 4, 5, 'N', false },
		{ TEXT("EV-8-N5"), 1, 26, 'S', false },    // south-west
		{ TEXT("EV-8-N6"), 2, 26, 'S', false },
		{ TEXT("EV-8-N5"), 29, 5, 'N', false },    // north-east
		{ TEXT("EV-8-N6"), 27, 5, 'N', false },
		{ TEXT("EV-8-N5"), 28, 26, 'S', false },   // south-east
		{ TEXT("EV-8-N6"), 29, 26, 'S', false },
		{ TEXT("EV-8-N8"), 12, 18, 'W', false },   // before the bridge: what was written of us yesterday
		{ TEXT("EV-8-C1"), 2, 7, 'W', false },     // its: 05조
		{ TEXT("EV-8-C2"), 20, 18, 'E', false },   // its, by the bridge: 12조 대원 1, who was on floor 7 at the time
		{ TEXT("EV-8-T1"), 31, 27, 'W', false },   // the right half of 11조's note, from day 12, by the south-east stair
		{ TEXT("EV-8-M1"), 12, 17, 'W', false },   // its, day 12: what we did yesterday, beside 11조's word on it
	};

	/** A letter of floor 7's chalk: the alley cell it is written in, the side of it the wall is on (0 north, 1 east,
	 *  2 south, 3 west) and the letter */
	struct FChalkSpot { int32 X; int32 R; int32 Side; const TCHAR* Letter; };

	/** A house-number sign of floors 7 and 8 (the management's, screwed to the wall): the alley cell, the side of it the
	 *  wall is on (0 north, 1 east, 2 south, 3 west; -1 for one hung from the ceiling across the cell, facing Hang) and
	 *  its two lines */
	struct FHouseSign { int32 X; int32 R; int32 Side; FVector2D Hang; FString Text; };

	/**
	 *  Where the house-number signs go, worked out on the plan. At every T where an alley meets another, on the wall
	 *  facing whoever comes up the stem: the doors each way, by the shortest way from there. On floor 7, one hung in each
	 *  mouth of the yard: the doors that way. The plan is mirrored in the game (Floor7ChalkSpots), so left and right are
	 *  taken in the building's own axes, as the walker sees them
	 */
	TArray<FHouseSign> HouseSigns(int32 Floor, TConstArrayView<FVector2D> Doors, TConstArrayView<int32> Rooms)
	{
		const auto Open = [Floor](int32 X, int32 R) { return UnchangedMaze::IsWalkable(UnchangedMaze::At(Floor, X, R)) && !UnchangedMaze::IsShortcut(Floor, X, R); };
		const auto IsYard = [Floor](int32 X, int32 R) { return UnchangedMaze::At(Floor, X, R) == UnchangedMaze::ECell::Yard; };
		// the shortcut is no way to any door, but it is a way out of the alley it opens on: where it does, that is a T too,
		// and the sign there tells the doors are along the alley, not down it
		const auto Walkable = [Floor](int32 X, int32 R) { return UnchangedMaze::IsWalkable(UnchangedMaze::At(Floor, X, R)); };
		const int32 DX[] = { 0, 1, 0, -1 };
		const int32 DR[] = { -1, 0, 1, 0 };
		const int32 N = UnchangedMaze::Size;
		const auto Index = [N](int32 X, int32 R) { return R * N + X; };
		const auto Distances = [&](int32 X0, int32 R0)
		{
			TArray<int32> Dist;
			Dist.Init(MAX_int32, N * N);
			TArray<FIntPoint> Queue = { FIntPoint(X0, R0) };
			Dist[Index(X0, R0)] = 0;
			for (int32 Head = 0; Head < Queue.Num(); ++Head)
			{
				const FIntPoint C = Queue[Head];
				for (int32 D = 0; D < 4; ++D)
				{
					const int32 X = C.X + DX[D], R = C.Y + DR[D];
					if (X >= 0 && X < N && R >= 0 && R < N && Open(X, R) && Dist[Index(X, R)] == MAX_int32)
					{
						Dist[Index(X, R)] = Dist[Index(C.X, C.Y)] + 1;
						Queue.Add(FIntPoint(X, R));
					}
				}
			}
			return Dist;
		};
		// the cell in front of each door, and how far every cell is from it
		TArray<TArray<int32>> FromDoor;
		for (const FVector2D& Door : Doors)
		{
			const int32 X = FMath::FloorToInt32(Door.X / 100.0f), R = UnchangedMaze::RowOf(FMath::FloorToInt32(Door.Y / 100.0f));
			FromDoor.Add(Open(X, R) ? Distances(X, R) : TArray<int32>());
		}
		const auto Numbers = [&](const TArray<int32>& Which)
		{
			TArray<FString> Out;
			for (const int32 i : Which)
			{
				Out.Add(FString::Printf(TEXT("%d%02d"), Floor, Rooms[i]));
			}
			return FString::Join(Out, TEXT(" · "));
		};
		// plan directions in the building's axes: X east, the rows south (the building's Y runs north)
		const auto World = [&](int32 D) { return FIntPoint(DX[D], -DR[D]); };

		TArray<FHouseSign> Signs;
		for (int32 R = 0; R < N; ++R)
		{
			for (int32 X = 0; X < N; ++X)
			{
				if (!Open(X, R) || IsYard(X, R))
				{
					continue;
				}
				int32 Ways = 0, Wall = -1;
				for (int32 D = 0; D < 4; ++D)
				{
					if (Walkable(X + DX[D], R + DR[D])) ++Ways; else Wall = D;
				}
				const int32 Stem = (Wall + 2) % 4;
				if (Ways != 3 || IsYard(X + DX[Stem], R + DR[Stem]))
				{
					continue;
				}
				// facing the wall, the right hand is the wall's direction turned a quarter (the building's yaw)
				const FIntPoint Face = World(Wall);
				const FIntPoint Right(-Face.Y, Face.X);
				TArray<int32> Left, RightSide;
				for (int32 i = 0; i < FromDoor.Num(); ++i)
				{
					if (FromDoor[i].IsEmpty() || FromDoor[i][Index(X, R)] == MAX_int32)
					{
						continue;
					}
					int32 Best = MAX_int32, BestD = -1;
					for (int32 D = 0; D < 4; ++D)
					{
						const int32 NX = X + DX[D], NR = R + DR[D];
						if (Open(NX, NR) && FromDoor[i][Index(NX, NR)] < Best)
						{
							Best = FromDoor[i][Index(NX, NR)];
							BestD = D;
						}
					}
					if (BestD >= 0 && World(BestD) == Right) RightSide.Add(i);
					else if (BestD >= 0 && World(BestD) == FIntPoint(-Right.X, -Right.Y)) Left.Add(i);
				}
				if (!Left.IsEmpty() && !RightSide.IsEmpty())
				{
					Signs.Add({ X, R, Wall, FVector2D::ZeroVector, FString::Printf(TEXT("\u2190 %s\n%s \u2192"), *Numbers(Left), *Numbers(RightSide)) });
				}
			}
		}

		// floor 7: the yard's mouths. Each door is listed at the one mouth nearest to it (both, if two are as near), so a
		// number is never on two signs. The shortcut is on no sign: the doors past it go by the long way
		if (Floor == UnchangedMaze::FirstFloor)
		{
			struct FMouth { int32 X; int32 R; int32 D; TArray<int32> Doors; };
			TArray<FMouth> Mouths;
			for (int32 R = 0; R < N; ++R)
			{
				for (int32 X = 0; X < N; ++X)
				{
					if (!Open(X, R) || IsYard(X, R))
					{
						continue;
					}
					for (int32 D = 0; D < 4; ++D)
					{
						if (IsYard(X + DX[D], R + DR[D]))
						{
							Mouths.Add({ X, R, D, {} });
						}
					}
				}
			}
			for (int32 i = 0; i < FromDoor.Num(); ++i)
			{
				if (FromDoor[i].IsEmpty())
				{
					continue;
				}
				int32 Nearest = MAX_int32;
				for (const FMouth& Mouth : Mouths)
				{
					Nearest = FMath::Min(Nearest, FromDoor[i][Index(Mouth.X, Mouth.R)]);
				}
				for (FMouth& Mouth : Mouths)
				{
					if (Nearest != MAX_int32 && FromDoor[i][Index(Mouth.X, Mouth.R)] == Nearest)
					{
						Mouth.Doors.Add(i);
					}
				}
			}
			for (const FMouth& Mouth : Mouths)
			{
				if (!Mouth.Doors.IsEmpty())
				{
					const FIntPoint Toward = World(Mouth.D);
					Signs.Add({ Mouth.X, Mouth.R, -1, FVector2D(Toward.X, Toward.Y), Numbers(Mouth.Doors) });
				}
			}
		}
		return Signs;
	}

	/**
	 *  Where floor 7's chalk goes, worked out on the plan. From the central stair door with the walker's left hand on the
	 *  wall, each stretch between two turns has one letter on the left-hand wall, so a letter comes with every corner
	 *  turned: 어두울때뒤돌지마 over the first eight. Its own letters: the opposite, 뒤돌아봐, one to a stretch on the
	 *  right-hand wall of whoever walks out with the right hand on the wall instead; and on the far wall of some stretches
	 *  of the left-hand way a letter of no word at all, so that whether a letter is a clue is not told by how it looks.
	 *  The eighth letter is 47 steps from the door, past where the footsteps may first come (35 m): they are kept to as
	 *  anywhere else on the way
	 */
	TArray<FChalkSpot> Floor7ChalkSpots()
	{
		const int32 Floor = UnchangedMaze::FirstFloor;
		// the shortcut is on nobody's map, and the chalk does not lead into it
		const auto Open = [Floor](int32 X, int32 R) { return UnchangedMaze::IsWalkable(UnchangedMaze::At(Floor, X, R)) && !UnchangedMaze::IsShortcut(Floor, X, R); };
		const int32 DX[] = { 0, 1, 0, -1 };
		const int32 DR[] = { -1, 0, 1, 0 };
		struct FStep { int32 X; int32 R; int32 Dir; int32 Left; int32 Right; int32 Front; };
		// a walk from the cell outside the stair door, facing out of it, with one hand on the wall (Hand 3 left, 1 right),
		// cut into the stretches between turns
		const auto Walk = [&](int32 Hand, int32 Steps)
		{
			TArray<TArray<FStep>> Stretches;
			int32 X = 17, R = 12, Dir = 2;
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				const int32 Side = (Dir + Hand) % 4;
				if (Open(X + DX[Side], R + DR[Side]))
				{
					Dir = Side;
				}
				else if (!Open(X + DX[Dir], R + DR[Dir]))
				{
					const int32 Other = (Dir + 4 - Hand) % 4;
					Dir = Open(X + DX[Other], R + DR[Other]) ? Other : (Dir + 2) % 4;
				}
				X += DX[Dir];
				R += DR[Dir];
				const int32 LeftNow = (Dir + 3) % 4;
				const int32 RightNow = (Dir + 1) % 4;
				if (Stretches.IsEmpty() || Stretches.Last().Last().Dir != Dir)
				{
					Stretches.AddDefaulted();
				}
				Stretches.Last().Add({ X, R, Dir, Open(X + DX[LeftNow], R + DR[LeftNow]) ? -1 : LeftNow, Open(X + DX[RightNow], R + DR[RightNow]) ? -1 : RightNow,
					Open(X + DX[Dir], R + DR[Dir]) ? -1 : Dir });
			}
			return Stretches;
		};

		// Not on a door: a letter there read as a stamp on the door, not chalk on the wall. Nor on a paper, nor on the wall the central
		// stair door is in, which stands on the cell line half into the alley, where a letter would sink into it
		TArray<FVector2D> Doors;
		for (const FDoorSpot& Door : DoorSpots)
		{
			Doors.Add(UnchangedMaze::PlaceDoor(Floor, FVector2D(Door.Location), Door.Yaw));
		}
		const auto OnDoor = [&](int32 X, int32 R, int32 Side)
		{
			// nor where a paper hangs
			static const TCHAR SideLetter[] = { TEXT('N'), TEXT('E'), TEXT('S'), TEXT('W') };
			for (const FWallPaper& Paper : Floor7Papers)
			{
				if (Paper.X == X && Paper.Row == R && Paper.Side == SideLetter[Side])
				{
					return true;
				}
			}
			const int32 WallX = X + DX[Side];
			const int32 WallY = UnchangedMaze::CellYOf(R + DR[Side]);
			if (Side == 0 && WallY == Stairwell.Y0 && WallX >= Stairwell.X0 && WallX < Stairwell.X1)
			{
				return true;
			}
			const FVector2D Face((X + 0.5f) * Cell + DX[Side] * 47.0f, (UnchangedMaze::CellYOf(R) + 0.5f) * Cell - DR[Side] * 47.0f);
			return Doors.ContainsByPredicate([&Face](const FVector2D& Door) { return FVector2D::Distance(Face, Door) < 80.0f; });
		};

		TArray<FChalkSpot> Spots;
		const auto PutFirst = [&Spots, &OnDoor](const TArray<FStep>& Stretch, bool bLeft, const TCHAR* Letter)
		{
			for (const FStep& At : Stretch)
			{
				if (const int32 Side = bLeft ? At.Left : At.Right; Side >= 0 && !OnDoor(At.X, At.R, Side))
				{
					Spots.Add({ At.X, At.R, Side, Letter });
					return true;
				}
			}
			// a stretch with nothing along the hand's side, as the first is under the stairwell's door wall: the wall the
			// hand comes up against at its end, where it turns
			if (const FStep& End = Stretch.Last(); End.Front >= 0 && !OnDoor(End.X, End.R, End.Front))
			{
				Spots.Add({ End.X, End.R, End.Front, Letter });
				return true;
			}
			return false;
		};
		const auto PutLastAcross = [&Spots, &OnDoor](const TArray<FStep>& Stretch, bool bLeft, const TCHAR* Letter)
		{
			for (int32 i = Stretch.Num() - 1; i >= 0; --i)
			{
				if (const int32 Side = bLeft ? Stretch[i].Left : Stretch[i].Right; Side >= 0 && !OnDoor(Stretch[i].X, Stretch[i].R, Side))
				{
					Spots.Add({ Stretch[i].X, Stretch[i].R, Side, Letter });
					return;
				}
			}
		};

		const TCHAR* const Letters[] = { TEXT("어"), TEXT("두"), TEXT("울"), TEXT("때"), TEXT("뒤"), TEXT("돌"), TEXT("지"), TEXT("마") };
		const TCHAR* const Nothing[] = { TEXT("문"), TEXT("끝"), TEXT("손"), TEXT("나") };
		// The plan's X runs east and its rows south, but the building's Y is north: seen in the game the plan is mirrored,
		// and the hand the plan calls right is the walker's left. The real letters go with the walker's left hand (Hand 1
		// here, the plan's right), its opposite with the walker's right (Hand 3)
		int32 Next = 0, Other = 0;
		for (const TArray<FStep>& Stretch : Walk(1, 80))
		{
			if (Next >= UE_ARRAY_COUNT(Letters))
			{
				break;
			}
			if (PutFirst(Stretch, false, Letters[Next]))
			{
				// out of the yard, every stretch has a letter of no word on the wall across
				if (Next >= 3 && Other < UE_ARRAY_COUNT(Nothing))
				{
					PutLastAcross(Stretch, true, Nothing[Other++]);
				}
				++Next;
			}
		}
		const TCHAR* const Opposite[] = { TEXT("뒤"), TEXT("돌"), TEXT("아"), TEXT("봐") };
		int32 Wrong = 0;
		for (const TArray<FStep>& Stretch : Walk(3, 40))
		{
			if (Wrong < UE_ARRAY_COUNT(Opposite) && PutFirst(Stretch, true, Opposite[Wrong]))
			{
				++Wrong;
			}
		}
		return Spots;
	}
}

void AUnchangedVilla::BuildMazeFloor(int32 FloorNumber)
{
	const FVector Up = FloorUp(FloorNumber);
	LightBuildFloor = FloorNumber;

	// the stairs from the lobby end on the lower of the two floors; the east ones pass it and end on the upper
	const bool bLower = FloorNumber == UnchangedMaze::FirstFloor;

	// Shared 7/8 finishes; keep the existing shell and gameplay collision.
	UMaterialInterface* MazeWall = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_Wall_Block_V2.M_F78_Wall_Block_V2"));
	UMaterialInterface* MazeFloor = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_ConcreteDust_NaturalV5_2026.M_F78_ConcreteDust_NaturalV5_2026"));
	UMaterialInterface* MazeCeilingFinish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_Ceiling_Concrete_V2.M_F78_Ceiling_Concrete_V2"));
	if (!MazeWall) MazeWall = WallMaterial;
	if (!MazeFloor) MazeFloor = FloorMaterial;
	UMaterialInterface* CleanShortcut = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_ConcreteClean_DarkV5_2026.M_F78_ConcreteClean_DarkV5_2026"));
	if (!CleanShortcut) CleanShortcut = MakeTint(FLinearColor(0.5f, 0.5f, 0.48f));
	if (!MazeCeilingFinish) MazeCeilingFinish = MazeWall;

	enum class EKind : uint8 { None, Walk, Shaft, Opening, Well, Car };
	const auto InRect = [](const FCellRect& Rect, int32 X, int32 Y)
	{
		return X >= Rect.X0 && X < Rect.X1 && Y >= Rect.Y0 && Y < Rect.Y1;
	};
	const auto KindAt = [&](int32 X, int32 Y) -> EKind
	{
		if (InRect(EastStairwell, X, Y) || (bLower && InRect(Stairwell, X, Y)))
		{
			return EKind::Well;
		}
		switch (UnchangedMaze::At(FloorNumber, X, UnchangedMaze::RowOf(Y)))
		{
		case UnchangedMaze::ECell::Alley:
		case UnchangedMaze::ECell::Yard: return EKind::Walk;
		case UnchangedMaze::ECell::Stair: return EKind::Shaft;
		case UnchangedMaze::ECell::Void: return EKind::Opening;
		case UnchangedMaze::ECell::Car: return EKind::Car;
		default: return EKind::None;
		}
	};
	// the stairs between the two floors stand in a shaft that is open from floor 7's ground to floor 8's ceiling
	const auto HeightOf = [bLower](EKind Kind) -> float
	{
		return Kind == EKind::Well || (Kind == EKind::Shaft && bLower) ? Storey : Kind == EKind::Car ? MazeCarCeiling : MazeCeiling;
	};
	// where a stair is stepped onto: its low end on floor 7, its high end on floor 8
	const auto IsWayIn = [bLower](int32 X, int32 Row, int32 StairX, int32 StairRow)
	{
		for (const UnchangedMaze::FInnerStair& Stair : UnchangedMaze::InnerStairs())
		{
			if (Stair.Contains(StairX, StairRow))
			{
				return X >= Stair.X0 && X <= Stair.X1 && Row == (bLower ? Stair.LowRow : Stair.HighRow);
			}
		}
		return false;
	};

	const int32 MinX = 0;
	const int32 MaxX = EastStairwell.X1;
	const int32 MinY = -UnchangedMaze::Size / 2;
	const int32 MaxY = UnchangedMaze::Size / 2;

	// ground and ceiling, one box per run of cells in a row
	for (int32 Y = MinY; Y < MaxY; ++Y)
	{
		TArray<int32> Ground;
		TArray<int32> CleanGround;
		TArray<int32> Roof;
		for (int32 X = MinX; X < MaxX; ++X)
		{
			const EKind Kind = KindAt(X, Y);
			if (Kind == EKind::Walk)
			{
				if (bLower && UnchangedMaze::IsShortcut(FloorNumber, X, UnchangedMaze::RowOf(Y)))
					CleanGround.Add(X);
				else
					Ground.Add(X);
				// floor 7's yard looks up through floor 8's opening
				if (!(bLower && UnchangedMaze::IsUnderOpening(X, UnchangedMaze::RowOf(Y))))
				{
					Roof.Add(X);
				}
			}
			else if (!bLower && (Kind == EKind::Shaft || Kind == EKind::Opening))
			{
				Roof.Add(X);
			}
			else if (Kind == EKind::Car)
			{
				Ground.Add(X);
				if (!IsPreview())
				{
					AddBox(FVector((X + 0.5f) * Cell, (Y + 0.5f) * Cell, MazeCarCeiling + WallThickness * 0.5f) + Up, FVector(Cell, Cell, WallThickness), MazeCeilingFinish);
				}
			}
		}
		// The bridge keeps its original continuous floor collision and puzzle cells.
		// Place a thin, butted wooden deck just above it only over the opening.
		if (!bLower)
		{
			for (int32 X : Ground)
			{
				if (UnchangedMaze::IsUnderOpening(X, UnchangedMaze::RowOf(Y)))
					AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_BridgeDeck100_V2_UE.SM_F78_BridgeDeck100_V2_UE"), FVector((X + 0.5f) * Cell, (Y + 0.5f) * Cell, 0.25f) + Up, 0.0f, false);
			}
		}
		for (const FIntPoint& Run : ConsecutiveRuns(Ground))
		{
			AddBox(FVector((Run.X + Run.Y) * Cell * 0.5f, (Y + 0.5f) * Cell, -WallThickness * 0.5f) + Up, FVector((Run.Y - Run.X) * Cell, Cell, WallThickness), MazeFloor);
		}
		for (const FIntPoint& Run : ConsecutiveRuns(CleanGround))
		{
			AddBox(FVector((Run.X + Run.Y) * Cell * 0.5f, (Y + 0.5f) * Cell, -WallThickness * 0.5f) + Up, FVector((Run.Y - Run.X) * Cell, Cell, WallThickness), CleanShortcut ? CleanShortcut : MazeFloor);
		}
		if (!IsPreview())
		{
			for (const FIntPoint& Run : ConsecutiveRuns(Roof))
			{
				AddBox(FVector((Run.X + Run.Y) * Cell * 0.5f, (Y + 0.5f) * Cell, MazeCeiling + WallThickness * 0.5f) + Up, FVector((Run.Y - Run.X) * Cell, Cell, WallThickness), MazeCeilingFinish);
			}
		}
	}

	// A wall stands just outside the cell it closes, so an alley keeps its full metre.
	// Keyed by: along X, the line it stands on, the side of that line, bottom, top
	using FWall = TTuple<bool, int32, int32, int32, int32, uint8>;
	TMap<FWall, TArray<int32>> Walls;
	struct FRail { bool bAlongX; int32 Line; int32 Side; int32 Along; };
	TArray<FRail> Rails;

	struct FSide { int32 DX, DY; bool bAlongX; int32 LineOffset; int32 Side; };
	const FSide Sides[] =
	{
		{ 0, -1, true, 0, -1 },
		{ 0, 1, true, 1, 1 },
		{ -1, 0, false, 0, -1 },
		{ 1, 0, false, 1, 1 },
	};

	for (int32 Y = MinY; Y < MaxY; ++Y)
	{
		for (int32 X = MinX; X < MaxX; ++X)
		{
			const EKind Mine = KindAt(X, Y);
			if (Mine == EKind::None)
			{
				continue;
			}
			for (const FSide& Side : Sides)
			{
				// the side of a well its door is on is built whole by AddDoorway
				if (Mine == EKind::Well && (InRect(EastStairwell, X, Y) ? Side.DX == -1 : Side.DY == -1))
				{
					continue;
				}

				const EKind Theirs = KindAt(X + Side.DX, Y + Side.DY);
				const int32 Line = (Side.bAlongX ? Y : X) + Side.LineOffset;
				const int32 Along = Side.bAlongX ? X : Y;
				const auto Add = [&](float Bottom, float Top)
				{
					Walls.FindOrAdd(FWall(Side.bAlongX, Line, Side.Side, FMath::RoundToInt32(Bottom), FMath::RoundToInt32(Top), Mine == EKind::Well ? 1 : Theirs == EKind::Well ? 2 : 0)).Add(Along);
				};

				if (Theirs == EKind::None)
				{
					// round floor 8's opening the wall runs on down to floor 7's ceiling
					Add(Mine == EKind::Opening ? MazeCeiling - Storey : 0.0f, HeightOf(Mine));
				}
				else if (Mine == EKind::Walk && Theirs == EKind::Shaft)
				{
					if (!IsWayIn(X, UnchangedMaze::RowOf(Y), X + Side.DX, UnchangedMaze::RowOf(Y + Side.DY)))
					{
						Add(0.0f, HeightOf(EKind::Shaft));
					}
					else if (bLower)
					{
						// over the way in: the shaft is taller than the alley it opens from
						Add(MazeCeiling, Storey);
					}
				}
				else if (Mine == EKind::Walk && Theirs == EKind::Well)
				{
					// an alley that runs along a stairwell is walled off from it; the side with the door is AddDoorway's
					const bool bDoorSide = InRect(EastStairwell, X + Side.DX, Y + Side.DY) ? Side.DX == 1 : Side.DY == 1;
					if (!bDoorSide)
					{
						Add(0.0f, Storey);
					}
				}
				else if (Mine == EKind::Walk && Theirs == EKind::Car)
				{
					// the car's doorway is open from the ground to the alley's ceiling; above it, up to the car's
					Add(MazeCeiling, MazeCarCeiling);
				}
				else if (Mine == EKind::Walk && Theirs == EKind::Opening)
				{
					// a rail to lean on, and under it the edge of the floor down to floor 7's ceiling
					Rails.Add({ Side.bAlongX, Line, Side.Side, Along });
					Add(MazeCeiling - Storey, 0.0f);
				}
			}
		}
	}
	// Pipes and cable bundles run along the tops of the alley walls (order D12). One instance set per piece, no collision.
	// The art's back is its local Y = 0 and it stands out along +Y, so it is turned to face the alley
	const auto MakeRun = [this](const TCHAR* Path) -> UInstancedStaticMeshComponent*
	{
		UStaticMesh* Piece = LoadObject<UStaticMesh>(nullptr, Path);
		if (!Piece)
		{
			return nullptr;
		}
		UInstancedStaticMeshComponent* Run = MakeComponent<UInstancedStaticMeshComponent>();
		Run->SetStaticMesh(Piece);
		Run->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Run->SetCastShadow(false);
		Run->SetupAttachment(RootComponent);
		Run->RegisterComponent();
		return Run;
	};
	UInstancedStaticMeshComponent* Pipes = MakeRun(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_Conduit200_UE.SM_F78_Conduit200_UE"));
	UInstancedStaticMeshComponent* Cables = MakeRun(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_CableBundle200_UE.SM_F78_CableBundle200_UE"));
	// kept clear: the walls the coloured fixtures hang on (within a metre and a half of their lamps)
	const TArray<FVector2D> FixtureLamps = bLower
		? TArray<FVector2D>{ FVector2D(1600.0f, 0.0f), FVector2D(950.0f, 650.0f), FVector2D(2750.0f, -450.0f) }
		: TArray<FVector2D>{ FVector2D(1650.0f, -250.0f), FVector2D(850.0f, 550.0f), FVector2D(2650.0f, -950.0f) };
	UMaterialInterface* StairShellWall = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Stairs/Materials/M_Stair_Wall.M_Stair_Wall"));
	if (!StairShellWall) StairShellWall = MazeWall;
	for (const TPair<FWall, TArray<int32>>& Wall : Walls)
	{
		const bool bAlongX = Wall.Key.Get<0>();
		const float Offset = Wall.Key.Get<1>() * Cell + Wall.Key.Get<2>() * WallThickness * 0.5f;
		const float Bottom = Wall.Key.Get<3>();
		const float Top = Wall.Key.Get<4>();
		for (const FIntPoint& Run : ConsecutiveRuns(Wall.Value))
		{
			const float Middle = (Run.X + Run.Y) * Cell * 0.5f;
			const float Length = (Run.Y - Run.X) * Cell;
			const FVector Center = bAlongX ? FVector(Middle, Offset, (Bottom + Top) * 0.5f) : FVector(Offset, Middle, (Bottom + Top) * 0.5f);
			const FVector Size = bAlongX ? FVector(Length, WallThickness, Top - Bottom) : FVector(WallThickness, Length, Top - Bottom);
			const uint8 WellSide = Wall.Key.Get<5>();
			AddBox(Center + Up, Size, WellSide == 1 ? StairShellWall : MazeWall);
			if (WellSide == 2)
			{
				// This wall is shared with a 7/8 alley. Its stair-facing finish is
				// a non-colliding skin, keeping the alley's block finish intact.
				const float Face = Offset + Wall.Key.Get<2>() * (WallThickness * 0.5f + 0.15f);
				const FVector SkinCenter = bAlongX ? FVector(Middle, Face, (Bottom + Top) * 0.5f) : FVector(Face, Middle, (Bottom + Top) * 0.5f);
				const FVector SkinSize = bAlongX ? FVector(Length, 0.2f, Top - Bottom) : FVector(0.2f, Length, Top - Bottom);
				if (UStaticMeshComponent* Skin = AddArt(TEXT("/Engine/BasicShapes/Cube.Cube"), SkinCenter + Up, 0.0f, false))
				{
					Skin->SetRelativeScale3D(SkinSize / 100.0f);
					Skin->SetMaterial(0, StairShellWall);
				}
			}
			// only full alley walls of two metres or more; about one in three gets cables, one in six a pipe
			const int32 Pick = FMath::Abs(Run.X * 7 + Run.Y * 13 + Wall.Key.Get<1>() * 31 + Wall.Key.Get<2>()) % 6;
			UInstancedStaticMeshComponent* Into = Pick < 2 ? Cables : Pick == 2 ? Pipes : nullptr;
			if (Into && Length >= 200.0f && Bottom <= 0.0f && Top >= MazeCeiling)
			{
				const int32 Side = Wall.Key.Get<2>();
				const float Face = Offset - Side * WallThickness * 0.5f;
				// the alley is on the side of the face away from the wall
				const float Yaw = bAlongX ? (Side > 0 ? 180.0f : 0.0f) : (Side > 0 ? 90.0f : -90.0f);
				const float Z = Into == Cables ? MazeCeiling - 6.0f : MazeCeiling - 14.0f;
				const int32 Pieces = FMath::FloorToInt32(Length / 200.0f);
				for (int32 i = 0; i < Pieces; ++i)
				{
					const float Along = Middle + (i - (Pieces - 1) * 0.5f) * 200.0f;
					const FVector2D Spot = bAlongX ? FVector2D(Along, Face) : FVector2D(Face, Along);
					// the whole two metres of the piece, not only its middle: the sodium lamp's arm reaches up the wall
					const FVector2D Half = bAlongX ? FVector2D(100.0f, 0.0f) : FVector2D(0.0f, 100.0f);
					if (FixtureLamps.ContainsByPredicate([&](const FVector2D& Lamp)
						{
							const float T = FMath::Clamp(FVector2D::DotProduct(Lamp - (Spot - Half), Half * 2.0f) / (Half * 2.0f).SizeSquared(), 0.0f, 1.0f);
							return FVector2D::Distance(Lamp, Spot - Half + Half * 2.0f * T) < 150.0f;
						}))
					{
						continue;
					}
					Into->AddInstance(FTransform(FRotator(0.0f, Yaw, 0.0f), FVector(Spot.X, Spot.Y, Z) + Up));
				}
			}
		}
	}
	// Sparse, non-interactive repairs to the unfinished alley walls. These four
	// places are clear of the doors, the recorded notes and the coloured clues.
	struct FWallPatch { const TCHAR* Mesh; FVector Point; float Yaw; };
	const FWallPatch Patches7[] = {
		{ TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_WallPlywoodPatch_UE.SM_F78_WallPlywoodPatch_UE"), FVector(950.0f, 1301.0f, 110.0f), 0.0f },
		{ TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_WallCorrugatedPatch_UE.SM_F78_WallCorrugatedPatch_UE"), FVector(1201.0f, 750.0f, 110.0f), -90.0f },
	};
	const FWallPatch Patches8[] = {
		{ TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_WallCorrugatedPatch_UE.SM_F78_WallCorrugatedPatch_UE"), FVector(2199.0f, 750.0f, 110.0f), 90.0f },
		{ TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_WallPlywoodPatch_UE.SM_F78_WallPlywoodPatch_UE"), FVector(1050.0f, -1399.0f, 110.0f), 0.0f },
	};
	for (const FWallPatch& Patch : bLower ? TConstArrayView<FWallPatch>(Patches7) : TConstArrayView<FWallPatch>(Patches8))
		AddArt(Patch.Mesh, Patch.Point + Up, Patch.Yaw, false);

	for (const FRail& Rail : Rails)
	{
		const float Offset = Rail.Line * Cell + Rail.Side * 3.0f;
		const float Middle = (Rail.Along + 0.5f) * Cell;
		const FVector RailFoot = (Rail.bAlongX ? FVector(Middle, Offset, 0.0f) : FVector(Offset, Middle, 0.0f)) + Up;
		if (AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_BridgeRail100_V2_UE.SM_F78_BridgeRail100_V2_UE"), RailFoot, Rail.bAlongX ? 0.0f : 90.0f, false))
		{
			// Invisible replacement retains the full original body-blocking envelope.
			UBoxComponent* Guard = MakeComponent<UBoxComponent>();
			Guard->SetupAttachment(RootComponent);
			Guard->SetRelativeLocation(RailFoot + FVector(0.0f, 0.0f, 55.0f));
			Guard->SetBoxExtent(Rail.bAlongX ? FVector(Cell * 0.5f, 3.0f, 55.0f) : FVector(3.0f, Cell * 0.5f, 55.0f));
			Guard->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Guard->RegisterComponent();
		}
		else AddBox(RailFoot + FVector(0.0f, 0.0f, 55.0f), Rail.bAlongX ? FVector(Cell, 6.0f, 110.0f) : FVector(6.0f, Cell, 110.0f), MazeWall);
	}

	// --- the two stairwells ---------------------------------------------------

	const FLinearColor Green(0.15f, 1.0f, 0.35f);
	if (bLower)
	{
		// the stairs from the lobby come out here, into what is left of the stair lobby
		AddDoorway(Stairwell.X0, Stairwell.X1, Stairwell.Y0, Storey, Up, true, 0.0f, MazeWall);
		// the flight on up is boarded off where it starts, like the east one on floor 8; past the boards it climbs to a
		// landing behind floor 8's bricked-up door
		BuildStairLevel(false, Up, false, false, MazeFloor);
		{
			const float FlightMax = (Stairwell.X0 + Stairwell.X1) * Cell * 0.5f - StairSpine * 0.5f;
			AddStairBarricade(FVector(FlightMax - StairFlightWidth * 0.5f, Stairwell.Y0 * Cell + StairLanding, 0.0f) + Up,
				FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), StairFlightWidth);
		}
		AddStairDoor(StairDoorSpot(false, 55.0f) + Up, 90.0f, 90.0f);
		AddStairFloorSign(false, FloorNumber, Up);
		AddStairLights(Up);
		ExitLights.Add(Lights.Num());
		// weaker than floors 4 to 6 (0.35): at 1.5 it turned the wall with the boards green, and green on this floor is the
		// waiting door's colour
		AddLight(StairDoorSpot(false, 0.0f, 60.0f, 195.0f) + Up, 0.2f, Green, 380.0f);
		// the alleys' ceiling leaves no wall over the door: the sign is beside it, on the wall to the west, its top at the door's
		AddNeon(ExitPictogram, StairDoorSpot(false, -ExitBesideDoor, WallThickness * 0.5f + 0.5f, 200.0f) + Up, -90.0f, FLinearColor(0.1f, 1.0f, 0.35f), 0.15f, 0.03f, 1.0f);
		ExitSignSpots.Add(FTransform(FRotator(0.0f, -90.0f, 0.0f), StairDoorSpot(false, 0.0f, WallThickness * 0.5f + 0.5f) + Up));
	}
	else
	{
		// floor 8's door to those stairs was bricked up: they reach a landing behind it and are taped off below
		AddBox(StairDoorSpot(false, 0.0f, 2.0f, 105.0f) + Up, FVector(110.0f, 4.0f, 210.0f), MakeTint(FLinearColor(0.20f, 0.08f, 0.05f)));
		// The original plate remains behind the visual for collision and as a fallback.
		AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_BrickedDoor_V2_UE.SM_F78_BrickedDoor_V2_UE"), StairDoorSpot(false, 0.0f, 9.0f, 0.0f) + Up, 180.0f, false);
		// behind it, the landing floor 7's taped-off flight comes up to, and no flight on from it
		BuildStairLevel(false, Up, false, true, MazeFloor);
	}

	AddDoorway(EastStairwell.Y0, EastStairwell.Y1, EastStairwell.X0, Storey, Up, false, 0.0f, MazeWall);
	// The east stairs go on past floor 8 as a building's would, to a landing on floor 9 whose door is walled up. On floor 8
	// the flight up is boarded off where it starts (AddStairBarricade)
	BuildStairLevel(true, Up, false, false, MazeFloor);
	if (!bLower)
	{
		const float FlightMax = (EastStairwell.Y0 + EastStairwell.Y1) * Cell * 0.5f - StairSpine * 0.5f;
		AddStairBarricade(FVector(EastStairwell.X0 * Cell + StairLanding, FlightMax - StairFlightWidth * 0.5f, 0.0f) + Up,
			FVector(0.0f, 1.0f, 0.0f), FVector(1.0f, 0.0f, 0.0f), StairFlightWidth);
	}
	AddStairDoor(StairDoorSpot(true, 55.0f) + Up, 180.0f, -90.0f, true);
	AddStairFloorSign(true, FloorNumber, Up);
	if (bLower)
	{
		// floor 7's door on the east stairs opens onto a wall. From the alley behind it there is no door at all
		AddBox(StairDoorSpot(true, 0.0f, WallThickness * 0.5f - 3.0f, 105.0f) + Up, FVector(6.0f, 110.0f, 210.0f), MazeWall);
	}
	else
	{
		ExitLights.Add(Lights.Num());
		AddLight(StairDoorSpot(true, 0.0f, 50.0f, 195.0f) + Up, 0.2f, Green, 380.0f);
		// beside the door as on floor 7, to the south: the board is on the wall to the north
		AddNeon(ExitPictogram, StairDoorSpot(true, -ExitBesideDoor, WallThickness * 0.5f + 0.5f, 200.0f) + Up, 180.0f, FLinearColor(0.1f, 1.0f, 0.35f), 0.15f, 0.03f, 1.0f);
		ExitSignSpots.Add(FTransform(FRotator(0.0f, 180.0f, 0.0f), StairDoorSpot(true, 0.0f, WallThickness * 0.5f + 0.5f) + Up));
	}

	// --- the four stairs between the two floors ---------------------------------

	if (bLower)
	{
		// twenty steps over five metres, each a solid block from the ground up: nothing to walk under
		const int32 Steps = StairSteps;
		const float Rise = Storey / Steps;
		for (const UnchangedMaze::FInnerStair& Stair : UnchangedMaze::InnerStairs())
		{
			const float X0 = Stair.X0 * Cell;
			const float X1 = (Stair.X1 + 1) * Cell;
			const bool bNorth = Stair.HighRow < Stair.LowRow;
			const float LowY = bNorth ? UnchangedMaze::CellYOf(Stair.Row1) * Cell : (UnchangedMaze::CellYOf(Stair.Row0) + 1) * Cell;
			const float Tread = (Stair.Row1 - Stair.Row0 + 1) * Cell / Steps;
			for (int32 i = 0; i < Steps; ++i)
			{
				const float Top = Rise * (i + 1);
				AddBox(FVector((X0 + X1) * 0.5f, LowY + (bNorth ? 1.0f : -1.0f) * Tread * (i + 0.5f), Top * 0.5f) + Up, FVector(X1 - X0, Tread, Top), MazeFloor);
				// Thin visual finish is sunk into the original step; footprint cues remain above it.
				if (FMath::IsNearlyEqual(X1 - X0, 200.0f, 1.0f) && FMath::IsNearlyEqual(Tread, 25.0f, 1.0f))
				{
					AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_StairTread200_UE.SM_F78_StairTread200_UE"), FVector((X0 + X1) * 0.5f, LowY + (bNorth ? 1.0f : -1.0f) * Tread * (i + 0.5f), Top - 2.4f) + Up, 0.0f, false);
				}
			}
		}
	}

	// --- light: a dim lamp every few metres, and three signs to steer by ------------

	const FLinearColor Sick = MazeLampWhite;
	TArray<FIntPoint> Lamps;
	// the lamp has a fitting: a bulkhead light on the ceiling over it, along the alley, its face (the art's +Y) turned down
	UInstancedStaticMeshComponent* Fittings = MakeRun(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_BulkheadLight_UE.SM_F78_BulkheadLight_UE"));
	for (int32 Row = 0; Row < UnchangedMaze::Size; ++Row)
	{
		for (int32 X = 0; X < UnchangedMaze::Size; ++X)
		{
			if (!UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, X, Row)))
			{
				continue;
			}
			const bool bNearOne = Lamps.ContainsByPredicate([X, Row](const FIntPoint& Lamp) { return FMath::Abs(Lamp.X - X) + FMath::Abs(Lamp.Y - Row) < 5; });
			if (!bNearOne)
			{
				Lamps.Add(FIntPoint(X, Row));
				const FVector Where = FVector((X + 0.5f) * Cell, (UnchangedMaze::CellYOf(Row) + 0.5f) * Cell, MazeCeiling - 20.0f) + Up;
				AddLight(Where, 0.8f, Sick, 460.0f, false);
				if (Fittings)
				{
					const bool bAlleyAlongX = UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, X - 1, Row)) || UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, X + 1, Row));
					const FVector Along = bAlleyAlongX ? FVector(1.0f, 0.0f, 0.0f) : FVector(0.0f, 1.0f, 0.0f);
					const FVector Down(0.0f, 0.0f, -1.0f);
					const FRotator Turn = FMatrix(Along, Down, FVector::CrossProduct(Along, Down), FVector::ZeroVector).Rotator();
					Fittings->AddInstance(FTransform(Turn, FVector(Where.X, Where.Y, MazeCeiling + Up.Z)));
				}
				FMazeLamp& Lamp = MazeLamps.AddDefaulted_GetRef();
				Lamp.Floor = FloorNumber;
				Lamp.Light = Lights.Num() - 1;
				Lamp.Location = Where;
			}
		}
	}

	// Keep the original coloured navigation lights and replace their floating
	// placeholder blocks with fixtures mounted on the closest real wall.
	struct FSign { FVector2D Spot; FLinearColor Color; };
	const FSign Signs7[] =
	{
		{ FVector2D(1600.0f, 0.0f), FLinearColor(1.0f, 0.12f, 0.3f) },
		{ FVector2D(950.0f, 650.0f), FLinearColor(0.1f, 0.6f, 1.0f) },
		{ FVector2D(2950.0f, -450.0f), FLinearColor(1.0f, 0.7f, 0.15f) },
	};
	const FSign Signs8[] =
	{
		{ FVector2D(1650.0f, -250.0f), FLinearColor(1.0f, 0.12f, 0.3f) },
		{ FVector2D(950.0f, 550.0f), FLinearColor(0.1f, 0.6f, 1.0f) },
		{ FVector2D(2650.0f, -950.0f), FLinearColor(1.0f, 0.7f, 0.15f) },
	};
	TArray<FVector2D> ChalkFaces;
	for (const FChalkSpot& Spot : Floor7ChalkSpots())
	{
		const int32 SX = Spot.Side == 1 ? 1 : Spot.Side == 3 ? -1 : 0;
		const int32 SR = Spot.Side == 0 ? -1 : Spot.Side == 2 ? 1 : 0;
		ChalkFaces.Add(FVector2D((Spot.X + 0.5f) * Cell + SX * 47.0f, (UnchangedMaze::CellYOf(Spot.R) + 0.5f) * Cell - SR * 47.0f));
	}
	int32 SignKind = 0;
	for (const FSign& Sign : bLower ? TConstArrayView<FSign>(Signs7) : TConstArrayView<FSign>(Signs8))
	{
		float Best = TNumericLimits<float>::Max();
		FVector WallFace = FVector::ZeroVector;
		float Facing = 0.0f;
		for (int32 Row = 0; Row < UnchangedMaze::Size; ++Row)
		{
			for (int32 X = 0; X < UnchangedMaze::Size; ++X)
			{
				if (!UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, X, Row))) continue;
				for (int32 Side = 0; Side < 4; ++Side)
				{
					const int32 DX = Side == 0 ? 1 : Side == 1 ? -1 : 0;
					const int32 DR = Side == 2 ? -1 : Side == 3 ? 1 : 0;
					if (X + DX < 0 || X + DX >= UnchangedMaze::Size || Row + DR < 0 || Row + DR >= UnchangedMaze::Size) continue;
					if (UnchangedMaze::At(FloorNumber, X + DX, Row + DR) != UnchangedMaze::ECell::Solid) continue;
					// not the stairwells: the wall with their door stands on the cell line, not outside the cell, and a
					// fixture placed by the cell edge sank into it (floor 7's hydrant showed only its handle)
					if (InRect(Stairwell, X + DX, UnchangedMaze::CellYOf(Row + DR)) || InRect(EastStairwell, X + DX, UnchangedMaze::CellYOf(Row + DR))) continue;
					const FVector Candidate((X + 0.5f) * Cell + DX * 47.0f,
						(UnchangedMaze::CellYOf(Row) + 0.5f) * Cell - DR * 47.0f, 0.0f);
					// The central-yard and stair-entrance walls carry papers and boards.
					// Their reserved wall-cell centres must stay clear of the bulky fixture, and so must the chalk
					// (Floor7ChalkSpots): the red one went up on the yard's east wall, over a letter
					static const FVector2D Reserved7[] = {
						{1203,50}, {1203,-150}, {1350,97}, {1403,150},
						{1797,250}, {1797,150}, {1797,350}, {1997,50} };
					bool bReserved = false;
					if (bLower) for (const FVector2D& Note : Reserved7)
						if (FVector2D::DistSquared(FVector2D(Candidate), Note) < FMath::Square(80.0f)) { bReserved = true; break; }
					if (bLower && !bReserved) for (const FVector2D& Note : ChalkFaces)
						if (FVector2D::DistSquared(FVector2D(Candidate), Note) < FMath::Square(80.0f)) { bReserved = true; break; }
					// The plan can change: reserve the actual current paper and board
					// positions on both floors instead of only old floor 7 coordinates.
					if (!bReserved) for (const FWallPaper& Paper : bLower ? TConstArrayView<FWallPaper>(Floor7Papers) : TConstArrayView<FWallPaper>(Floor8Papers))
					{
						const int32 PaperDX = Paper.Side == 'E' ? 1 : Paper.Side == 'W' ? -1 : 0;
						const int32 PaperDR = Paper.Side == 'N' ? -1 : Paper.Side == 'S' ? 1 : 0;
						const FVector2D PaperFace((Paper.X + 0.5f) * Cell + PaperDX * 48.0f,
							(UnchangedMaze::CellYOf(Paper.Row) + 0.5f) * Cell - PaperDR * 48.0f);
						if (FVector2D::DistSquared(FVector2D(Candidate), PaperFace) < FMath::Square(80.0f)) { bReserved = true; break; }
					}
					if (bReserved) continue;
					const float Distance = FVector2D::DistSquared(FVector2D(Candidate), Sign.Spot);
					if (Distance < Best) { Best = Distance; WallFace = Candidate; Facing = Side == 0 ? 180.0f : Side == 1 ? 0.0f : Side == 2 ? -90.0f : 90.0f; }
				}
			}
		}
		if (Best < TNumericLimits<float>::Max())
		{
			const TCHAR* MeshPath = SignKind == 0 ? TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_22_hydrant_box") :
				SignKind == 1 ? TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_AlarmBellBlue_V2_UE.SM_F78_AlarmBellBlue_V2_UE") :
				TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_SodiumWallLamp_V2_UE.SM_F78_SodiumWallLamp_V2_UE");
			AddArt(MeshPath, WallFace + Up + FVector(0,0,SignKind == 0 ? 125.0f : 190.0f), SignKind == 0 ? Facing : Facing - 90.0f, false);
			// Remove any previously laid cable or conduit crossing this actual fixture.
			for (UInstancedStaticMeshComponent* Run : { Pipes, Cables })
			{
				if (!Run) continue;
				for (int32 Index = Run->GetInstanceCount() - 1; Index >= 0; --Index)
				{
					FTransform Instance;
					if (!Run->GetInstanceTransform(Index, Instance, false)) continue;
					const FVector Half = Instance.GetRotation().GetAxisX() * 100.0f;
					const FVector2D Start(Instance.GetLocation() - Half);
					const FVector2D Segment(Half * 2.0f);
					const float T = FMath::Clamp(FVector2D::DotProduct(FVector2D(WallFace) - Start, Segment) / Segment.SizeSquared(), 0.0f, 1.0f);
					if (FVector2D::DistSquared(FVector2D(WallFace), Start + Segment * T) < FMath::Square(70.0f))
						Run->RemoveInstance(Index);
				}
			}
		}
		// After a maze edit an old light anchor can be inside a solid wall.
		// Keep valid anchors, but bring a buried light out in front of its fixture.
		FVector2D LightSpot = Sign.Spot;
		float FixtureIntensity = 3.0f;
		if (!UnchangedMaze::IsWalkableAt(FloorNumber, LightSpot) && Best < TNumericLimits<float>::Max())
		{
			const FVector IntoAlley = FRotator(0.0f, Facing, 0.0f).RotateVector(FVector(35.0f, 0.0f, 0.0f));
			LightSpot = FVector2D(WallFace + IntoAlley);
			// It was occluded by a solid wall; preserve a legible cue without
			// flooding the narrow alley now that it is exposed.
			FixtureIntensity = 0.55f;
		}
		AddLight(FVector(LightSpot.X, LightSpot.Y, MazeCeiling - 30.0f) + Up, FixtureIntensity, Sign.Color, 650.0f, false);
		++SignKind;
	}

	// as on floors 2 to 6: a plate with the number, not the glowing cyan sign that lit the whole wall
	if (auto* Plate = AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"), FVector(1201.0f, -300.0f, 160.0f) + Up, 0.0f, false))
	{
		Plate->SetRelativeScale3D(FVector(1.8f));
	}
	AddLabel(FTransform(FRotator::ZeroRotator, FVector(1203.0f, -300.0f, 160.0f) + Up), bLower ? TEXT("7F") : TEXT("8F"), 10);

	// --- stand-ins: the nine doors where every floor has them, the board, what is left of the elevators ---------

	UMaterialInstanceDynamic* DoorTint = MakeTint(FLinearColor(0.09f, 0.07f, 0.06f));
	for (const FDoorSpot& Spot : DoorSpots)
	{
		const FRotator Facing(0.0f, Spot.Yaw, 0.0f);
		// half a metre along its wall from where the floors below have it: a corner cut the door in half otherwise
		const FVector2D Moved = UnchangedMaze::PlaceDoor(FloorNumber, FVector2D(Spot.Location), Spot.Yaw);
		const FVector Place(Moved.X, Moved.Y, Spot.Location.Z);
		const FString RoomLabel = FString::Printf(TEXT("%d%02d"), FloorNumber, Spot.Room);
		if (IsPreview())
		{
			AddBox(Place + Facing.RotateVector(FVector(3.0f, 0.0f, 102.0f)) + Up, FVector(6.0f, 96.0f, 204.0f), DoorTint, Facing);
			AddLabel(FTransform(Facing, Place + Facing.RotateVector(FVector(7.0f, 0.0f, 180.0f)) + Up), RoomLabel, 16.0f);
		}
		// the same door every floor below has: cargo is left in front of it, and it can be looked over
		else if (AUnchangedDeliveryDoor* Door = SpawnPart<AUnchangedDeliveryDoor>(Place + Up, Spot.Yaw, RoomLabel))
		{
			Door->DoorId = FName(*FString::Printf(TEXT("F%d_%s"), FloorNumber, *RoomLabel));
			Door->SetLabel(RoomLabel);
			Door->ConfigureFloor78Finish();

			// floor 8: its notes on the doors that take cargo that day, a little off the middle of the door
			static const TMap<FString, FName> DoorNotes =
			{
				{ TEXT("804"), TEXT("EV-8-D1") },
				{ TEXT("805"), TEXT("EV-8-D4") }, { TEXT("808"), TEXT("EV-8-D5") }, { TEXT("809"), TEXT("EV-8-D6") },
			};
			if (const FName* NoteId = DoorNotes.Find(RoomLabel))
			{
				if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(Place + Facing.RotateVector(FVector(8.0f, 24.0f, 0.0f)) + Up, Spot.Yaw, NoteId->ToString()))
				{
					Note->SetEvidenceId(*NoteId);
				}
			}
		}
	}

	// The boards and the papers on the alley walls (Docs/기획/확정_정리.md): each hangs on the wall of one alley cell,
	// told by its cell and the side of it the wall is on. The common notice is the same text on both floors; the floor's
	// own board is beside it. Floor 7's are on the yard's north wall, seen on the way in from the central stairs; floor
	// 8's by the east stair door. The papers that need more than reading (the chalk, what shows under the green lamp,
	// the torn note's other half, the door notes) come with the puzzles
	{
		for (const FWallPaper& Paper : bLower ? TConstArrayView<FWallPaper>(Floor7Papers) : TConstArrayView<FWallPaper>(Floor8Papers))
		{
			const int32 DX = Paper.Side == 'E' ? 1 : Paper.Side == 'W' ? -1 : 0;
			const int32 DRow = Paper.Side == 'N' ? -1 : Paper.Side == 'S' ? 1 : 0;
			if (!UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, Paper.X, Paper.Row))
				|| UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, Paper.X + DX, Paper.Row + DRow)))
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("Floor %d: %s is not against a wall at %d,%d %c"), FloorNumber, Paper.Id, Paper.X, Paper.Row, Paper.Side);
				continue;
			}
			// on the wall's face, turned to the alley (rows run south, so north is +Y)
			const FVector Spot((Paper.X + 0.5f) * Cell + DX * 48.0f, (UnchangedMaze::CellYOf(Paper.Row) + 0.5f) * Cell - DRow * 48.0f, 0.0f);
			const float Yaw = Paper.Side == 'E' ? 180.0f : Paper.Side == 'W' ? 0.0f : Paper.Side == 'N' ? -90.0f : 90.0f;
			if (Paper.bBoard)
			{
				if (AUnchangedNoticeBoard* Board = SpawnPart<AUnchangedNoticeBoard>(Spot + Up, Yaw))
				{
					Board->BoardId = Paper.Id;
					Board->ConfigureFloorThreeBoard();
				}
			}
			else
			{
				// The waybill belongs to a parcel embedded in the wall, with its
				// interactable paper kept in front of the parcel's visible face.
				FVector PaperSpot = Spot;
				if (FCString::Strcmp(Paper.Id, TEXT("EV-7-W1")) == 0)
				{
					AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_EmbeddedParcel_UE.SM_F78_EmbeddedParcel_UE"), Spot + Up + FVector(0,0,140), Yaw - 90.0f, false);
					PaperSpot += FRotator(0.0f, Yaw, 0.0f).RotateVector(FVector(12.0f, 0.0f, 0.0f));
				}
				if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(PaperSpot + Up, Yaw, Paper.Id))
				{
					Note->SetEvidenceId(Paper.Id);
				}
				// its papers are nailed up, with one silver nail through the top (stand-in: a small bright block). The note about
				// yesterday (EV-8-M1) hangs from day 12 only, and its nail with it (StartMazeDay)
				static const TSet<FName> Nailed = { TEXT("EV-7-C1"), TEXT("EV-7-C2"), TEXT("EV-8-C1"), TEXT("EV-8-M1") };
				if (Nailed.Contains(Paper.Id))
				{
					UStaticMeshComponent* Nail = MakeComponent<UStaticMeshComponent>();
					UStaticMesh* NailMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_NoteNail_UE.SM_F78_NoteNail_UE"));
					Nail->SetStaticMesh(NailMesh ? NailMesh : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
					if (!NailMesh) Nail->SetMaterial(0, MakeTint(FLinearColor(0.82f, 0.84f, 0.86f)));
					Nail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Nail->SetupAttachment(RootComponent);
					// a nail's own shadow on the wall came out as a dark smear the size of a thumb
					Nail->SetCastShadow(false);
					Nail->SetRelativeLocation(Spot + Up + FRotator(0.0f, Yaw, 0.0f).RotateVector(FVector(2.5f, 0.0f, 152.8f)));
					Nail->SetRelativeRotation(FRotator(0.0f, Yaw - 90.0f, 0.0f));
					Nail->SetRelativeScale3D(FVector(NailMesh ? 1.0f : 0.016f));
					Nail->RegisterComponent();
					if (FCString::Strcmp(Paper.Id, TEXT("EV-8-M1")) == 0)
					{
						MazeMemoNail = Nail;
						Nail->SetVisibility(false);
					}
				}
			}
		}
	}

	LayHouseSigns(FloorNumber, Up);
	if (bLower)
	{
		LayChalk(Up);
	}
	else
	{
		// the lamp on the way to 807 that is green every day, and 11조's letter on the wall under it
		const FDoorSpot* Spot807 = nullptr;
		for (const FDoorSpot& Spot : DoorSpots)
		{
			Spot807 = Spot.Room == 7 ? &Spot : Spot807;
		}
		if (Spot807)
		{
			const FVector2D Door = UnchangedMaze::PlaceDoor(FloorNumber, FVector2D(Spot807->Location), Spot807->Yaw);
			float Best = TNumericLimits<float>::Max();
			for (int32 i = 0; i < MazeLamps.Num(); ++i)
			{
				const float D = FVector2D::Distance(FVector2D(MazeLamps[i].Location), Door);
				// on the way to the door, not over it: a few metres off
				if (MazeLamps[i].Floor == FloorNumber && D > 250.0f && D < Best)
				{
					Best = D;
					MazeFixedGreen = i;
				}
			}
		}
		if (MazeLamps.IsValidIndex(MazeFixedGreen))
		{
			const FVector LampAt = MazeLamps[MazeFixedGreen].Location;
			const int32 LX = FMath::FloorToInt32(LampAt.X / Cell);
			const int32 LRow = UnchangedMaze::RowOf(FMath::FloorToInt32(LampAt.Y / Cell));
			// the nearest wall face to the lamp's cell
			float Best = TNumericLimits<float>::Max();
			FVector NoteAt = FVector::ZeroVector;
			float NoteYaw = 0.0f;
			struct FSide { int32 DX; int32 DR; float Yaw; };
			const FSide NoteSides[] = { { 1, 0, 180.0f }, { -1, 0, 0.0f }, { 0, -1, -90.0f }, { 0, 1, 90.0f } };
			for (int32 R = LRow - 2; R <= LRow + 2; ++R)
			{
				for (int32 X = LX - 2; X <= LX + 2; ++X)
				{
					if (!UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, X, R)))
					{
						continue;
					}
					for (const FSide& S : NoteSides)
					{
						if (UnchangedMaze::IsWalkable(UnchangedMaze::At(FloorNumber, X + S.DX, R + S.DR)))
						{
							continue;
						}
						const FVector At((X + 0.5f) * Cell + S.DX * 48.0f, (UnchangedMaze::CellYOf(R) + 0.5f) * Cell - S.DR * 48.0f, 0.0f);
						const float D = FVector2D::Distance(FVector2D(At), FVector2D(LampAt));
						if (D < Best)
						{
							Best = D;
							NoteAt = At;
							NoteYaw = S.Yaw;
						}
					}
				}
			}
			if (Best < TNumericLimits<float>::Max())
			{
				MazeGreenNote = SpawnPart<AUnchangedExplorerNote>(NoteAt + Up, NoteYaw, TEXT("EV-8-N7"));
				if (MazeGreenNote)
				{
					MazeGreenNote->SetEvidenceId(TEXT("EV-8-N7"));
				}
			}
		}
	}

	if (bLower)
	{
		// The west car runs again from the alleys' first day (the lobby's car comes up to floor 7, ElevatorBackFromDay) and
		// opens onto the yard; the east one stays taped shut
		UMaterialInstanceDynamic* Steel = MakeTint(FLinearColor(0.25f, 0.27f, 0.28f));
		UMaterialInstanceDynamic* Tape = MakeTint(FLinearColor(0.9f, 0.75f, 0.05f));
		AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_LiftFrame_V2_UE.SM_F78_LiftFrame_V2_UE"), FVector(1400.0f, -498.0f, 0.0f) + Up, 0.0f, false);
		if (AUnchangedElevatorCabin* Cabin = SpawnPart<AUnchangedElevatorCabin>(FVector(1400.0f, -600.0f, 0.0f) + Up, 90.0f, TEXT("Elevator")))
		{
			Cabin->Setup(FloorNumber, 0);
		}
		for (const float CarX : { 1800.0f })
		{
			// Reuse the finished lobby leaves at their real 56cm width.  The frame is
			// fitted below the maze's 220cm ceiling; the existing seal stays in front.
			UStaticMeshComponent* Frame = AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_LiftFrame_V2_UE.SM_F78_LiftFrame_V2_UE"), FVector(CarX, -498.0f, 0.0f) + Up, 0.0f, false);
			UStaticMeshComponent* LeafA = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftLeaf_D"), FVector(CarX - 28.0f, -498.0f, 106.0f) + Up, 90.0f, false);
			UStaticMeshComponent* LeafB = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftLeaf_D"), FVector(CarX + 28.0f, -498.0f, 106.0f) + Up, 90.0f, false);
			if (!Frame || !LeafA || !LeafB)
			{
				// A missing asset must still leave a visibly closed car.
				if (Frame) Frame->SetVisibility(false);
				if (LeafA) LeafA->SetVisibility(false);
				if (LeafB) LeafB->SetVisibility(false);
				AddBox(FVector(CarX, -498.0f, 105.0f) + Up, FVector(110.0f, 4.0f, 210.0f), Steel);
			}
			else
			{
				UBoxComponent* ClosedCar = MakeComponent<UBoxComponent>();
				ClosedCar->SetupAttachment(RootComponent);
				ClosedCar->SetRelativeLocation(FVector(CarX, -498.0f, 105.0f) + Up);
				ClosedCar->SetBoxExtent(FVector(55.0f, 2.0f, 105.0f));
				ClosedCar->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
				ClosedCar->RegisterComponent();
			}
			// the same taped seal as every other shut car (floor 6's); two plain strips if the art is missing
			if (UStaticMeshComponent* Seal = AddArt(TEXT("/Game/Unchanged/Art/Floor06/Meshes/SM_F6_LiftSeal"), FVector(CarX, -495.0f, 0.0f) + Up, 90.0f, false))
			{
				Seal->SetRelativeScale3D(FVector(100.0f)); // Blender metre-scale source
				Seal->SetCastShadow(false);
			}
			else
			{
				AddBox(FVector(CarX, -495.0f, 95.0f) + Up, FVector(126.0f, 3.0f, 7.0f), Tape, FRotator(0.0f, 0.0f, 0.0f));
				AddBox(FVector(CarX, -495.0f, 135.0f) + Up, FVector(126.0f, 3.0f, 7.0f), Tape, FRotator(0.0f, 0.0f, 0.0f));
			}
		}

		// building material nobody used, heaped in the yard
		if (AddArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_MaterialPile_V2_UE.SM_F78_MaterialPile_V2_UE"), FVector(1600.0f, -200.0f, 0.0f) + Up, 0.0f, false))
		{
			// a blocking box the size of the heap itself, so the body stops where the boards and blocks are
			UBoxComponent* Blocker = MakeComponent<UBoxComponent>();
			Blocker->SetupAttachment(RootComponent);
			Blocker->SetRelativeLocation(FVector(1600.0f, -200.0f, 55.0f) + Up);
			Blocker->SetBoxExtent(FVector(95.0f, 95.0f, 55.0f));
			Blocker->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Blocker->RegisterComponent();
		}
		else
		{
			AddBox(FVector(1600.0f, -200.0f, 55.0f) + Up, FVector(190.0f, 190.0f, 110.0f), MakeTint(FLinearColor(0.2f, 0.19f, 0.17f)));
		}
	}

	LightBuildFloor = 1;

	if (IsPreview())
	{
		AddLabel(FTransform(FRotator(0.0f, -90.0f, 0.0f), FVector(1600.0f, -900.0f, 420.0f) + Up), FString::Printf(TEXT("%dF"), FloorNumber), 140.0f);
	}
}

FVector AUnchangedVilla::MazeBehind(const FVector& Local, float Distance) const
{
	FVector From = Local;
	for (int32 i = MazeTrail.Num() - 1; i >= 0; --i)
	{
		const float Step = FVector::Dist(From, MazeTrail[i]);
		if (Step >= Distance && Step > KINDA_SMALL_NUMBER)
		{
			return FMath::Lerp(From, MazeTrail[i], Distance / Step);
		}
		Distance -= Step;
		From = MazeTrail[i];
	}
	return From;
}

// A print's size on the floor, and whether it is a right boot: the one on the right of the way it heads
static FVector MazePrintScale(const UInstancedStaticMeshComponent* Prints)
{
	const bool bArt = Prints->GetStaticMesh() && Prints->GetStaticMesh()->GetName().StartsWith(TEXT("SM_F78_Footprint_L_UE"));
	return bArt ? FVector(0.32f, 0.13f, 1.0f) : FVector(0.32f, 0.13f, 0.008f);
}

static bool IsRightFoot(const FVector2D& Heading, const FVector2D& Aside)
{
	return Heading.X * Aside.Y - Heading.Y * Aside.X > 0.0f;
}

void AUnchangedVilla::AddMazePrint(UInstancedStaticMeshComponent* Left, TObjectPtr<UInstancedStaticMeshComponent>& Right, const FTransform& Where, bool bRightFoot)
{
	UInstancedStaticMeshComponent* Into = Left;
	if (bRightFoot && Left->GetStaticMesh() && Left->GetStaticMesh()->GetName().StartsWith(TEXT("SM_F78_Footprint_L_UE")))
	{
		if (!Right)
		{
			if (UStaticMesh* RightArt = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_Footprint_R_UE.SM_F78_Footprint_R_UE")))
			{
				Right = MakeComponent<UInstancedStaticMeshComponent>();
				Right->SetStaticMesh(RightArt);
				Right->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Right->SetCastShadow(false);
				Right->SetupAttachment(RootComponent);
				Right->RegisterComponent();
			}
		}
		if (Right)
		{
			Into = Right;
		}
	}
	Into->AddInstance(Where);
}

void AUnchangedVilla::StopMazeFollower()
{
	MazeFollowTime = -1.0f;
	MazeLookTime = 0.0f;
	if (MazeSteps && MazeSteps->IsPlaying())
	{
		MazeSteps->FadeOut(0.3f, 0.0f);
	}
}

void AUnchangedVilla::LayMazePrints(const FVector& Local, float Gap, float Aside)
{
	if (!MazePrints)
	{
		MazePrints = MakeComponent<UInstancedStaticMeshComponent>();
		UStaticMesh* PrintArt = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_Footprint_L_UE.SM_F78_Footprint_L_UE"));
		MazePrints->SetStaticMesh(PrintArt ? PrintArt : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		if (!PrintArt) MazePrints->SetMaterial(0, MakeTint(FLinearColor(0.62f, 0.58f, 0.5f)));
		MazePrints->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MazePrints->SetCastShadow(false);
		MazePrints->SetupAttachment(RootComponent);
		MazePrints->RegisterComponent();
	}
	if (MazePrints->GetInstanceCount() + (MazePrintsRight ? MazePrintsRight->GetInstanceCount() : 0) > 2000)
	{
		MazePrints->ClearInstances();
		if (MazePrintsRight)
		{
			MazePrintsRight->ClearInstances();
		}
	}

	float Length = 0.0f;
	for (int32 i = 1; i < MazeTrail.Num(); ++i)
	{
		Length += FVector::Dist(MazeTrail[i - 1], MazeTrail[i]);
	}
	if (Length < Gap)
	{
		return;
	}

	// The follower's prints are laid in components of their own, which wear off (MazePrintSeconds). The prints up a stair
	// (LayStairPrints) stay in MazePrints all day: the stair's rule is judged by them
	UInstancedStaticMeshComponent* Batch = MakeComponent<UInstancedStaticMeshComponent>();
	Batch->SetStaticMesh(MazePrints->GetStaticMesh());
	Batch->SetMaterial(0, MazePrints->GetMaterial(0));
	Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Batch->SetCastShadow(false);
	Batch->SetupAttachment(RootComponent);
	Batch->RegisterComponent();
	TObjectPtr<UInstancedStaticMeshComponent> BatchRight;

	// one print a stride, left and right in turn, from as far back as the way is remembered up to where they stopped.
	// Aside puts the whole row that far to one side of the way: a second row beside the first
	const float Stride = 58.0f;
	int32 Foot = 0;
	for (float Back = FMath::Min(Length, Gap + 4000.0f); Back >= Gap; Back -= Stride, ++Foot)
	{
		const FVector Spot = MazeBehind(Local, Back);
		const FVector Ahead = MazeBehind(Local, FMath::Max(0.0f, Back - 30.0f));
		const FVector2D Heading = FVector2D(Ahead.X - Spot.X, Ahead.Y - Spot.Y).GetSafeNormal();
		if (Heading.IsNearlyZero())
		{
			continue;
		}

		// no prints on the stairs between the floors: the steps are bare
		const int32 Floor = 1 + FMath::FloorToInt32((Spot.Z - 90.0f + StoreyHeight * 0.5f) / StoreyHeight);
		const int32 CellX = FMath::FloorToInt32(Spot.X / Cell);
		const int32 Row = UnchangedMaze::RowOf(FMath::FloorToInt32(Spot.Y / Cell));
		if (!UnchangedMaze::IsWalkable(UnchangedMaze::At(Floor, CellX, Row)))
		{
			continue;
		}

		const FVector2D Normal(-Heading.Y, Heading.X);
		const FVector2D Side = Normal * (((Foot % 2) ? 9.0f : -9.0f) + Aside);
		const FVector Place(Spot.X + Side.X, Spot.Y + Side.Y, FloorUp(Floor).Z + 0.5f);
		AddMazePrint(Batch, BatchRight, FTransform(FRotator(0.0f, FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X)), 0.0f), Place, MazePrintScale(MazePrints)),
			IsRightFoot(Heading, Normal * ((Foot % 2) ? 1.0f : -1.0f)));
	}
	const double Now = GetWorld()->GetTimeSeconds();
	MazePrintBatches.Add(Batch);
	MazePrintBatchAt.Add(Now);
	if (BatchRight)
	{
		MazePrintBatches.Add(BatchRight);
		MazePrintBatchAt.Add(Now);
	}
}

void AUnchangedVilla::ClearMazePrintBatches()
{
	for (UInstancedStaticMeshComponent* Batch : MazePrintBatches)
	{
		if (Batch)
		{
			Batch->DestroyComponent();
		}
	}
	MazePrintBatches.Reset();
	MazePrintBatchAt.Reset();
}

void AUnchangedVilla::LayHouseSigns(int32 FloorNumber, const FVector& Up)
{
	// The management's house-number plates: a steel plate screwed to the wall above head height, white figures on it
	const int32 DX[] = { 0, 1, 0, -1 };
	const int32 DR[] = { -1, 0, 1, 0 };
	const float FaceYaw[] = { -90.0f, 180.0f, 90.0f, 0.0f };
	UMaterialInterface* Letters = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F7_ChalkWidget.M_F7_ChalkWidget"));
	UMaterialInstanceDynamic* Plate = MakeTint(FLinearColor(0.08f, 0.16f, 0.22f));
	TArray<FVector2D> Doors;
	TArray<FVector2D> DoorFaces;
	TArray<int32> Rooms;
	for (const FDoorSpot& Door : DoorSpots)
	{
		const FVector2D Place = UnchangedMaze::PlaceDoor(FloorNumber, FVector2D(Door.Location), Door.Yaw);
		DoorFaces.Add(Place);
		const float Radians = FMath::DegreesToRadians(Door.Yaw);
		// the cell in front of the door
		Doors.Add(Place + FVector2D(FMath::Cos(Radians), FMath::Sin(Radians)) * 50.0f);
		Rooms.Add(Door.Room);
	}
	const auto Put = [&](const FVector& Spot, float Yaw, const FString& Text)
	{
		const FRotator Turn(0.0f, Yaw, 0.0f);
		// as wide as its text, measured in the font it is drawn in: a plate where many doors part says them all
		const FSlateFontInfo Font = UnchangedFont::Get(TEXT("Bold"), 64);
		FVector2D TextSize(0.0f, 0.0f);
		if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
		{
			TextSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
		}
		else
		{
			TArray<FString> Lines;
			Text.ParseIntoArray(Lines, TEXT("\n"));
			for (const FString& Line : Lines)
			{
				TextSize.X = FMath::Max(TextSize.X, Line.Len() * 44.0f);
			}
			TextSize.Y = Lines.Num() * 96.0f;
		}
		const float Width = FMath::Max(560.0f, TextSize.X + 80.0f);
		const float Height = FMath::Max(220.0f, TextSize.Y + 40.0f);
		AddBox(Spot + Up - Turn.RotateVector(FVector(1.5f, 0.0f, 0.0f)), FVector(2.0f, Width * 0.1f, Height * 0.1f), Plate, Turn);
		UWidgetComponent* Sign = MakeComponent<UWidgetComponent>();
		Sign->SetupAttachment(RootComponent);
		Sign->SetWidgetSpace(EWidgetSpace::World);
		Sign->SetDrawSize(FVector2D(Width, Height));
		Sign->SetPivot(FVector2D(0.5f, 0.5f));
		Sign->SetBackgroundColor(FLinearColor::Transparent);
		Sign->SetTwoSided(false);
		Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sign->SetCastShadow(false);
		Sign->SetRelativeLocation(Spot + Up + Turn.RotateVector(FVector(0.2f, 0.0f, 0.0f)));
		Sign->SetRelativeRotation(Turn);
		Sign->SetRelativeScale3D(FVector(1.0f, 0.1f, 0.1f));
		// and if the measure fell short, the figures shrink to the plate rather than run off it
		const TSharedRef<STextBlock> Figures = SNew(STextBlock).Text(FText::FromString(Text)).Font(Font).Justification(ETextJustify::Center)
			.ColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.88f, 1.0f));
		// a scale box asks the Slate application for its scale, which the cook does not have
		if (FSlateApplication::IsInitialized())
		{
			Sign->SetSlateWidget(SNew(SBox).Padding(FMargin(30.0f, 12.0f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Figures]
			]);
		}
		else
		{
			Sign->SetSlateWidget(SNew(SBox).Padding(FMargin(30.0f, 12.0f)).HAlign(HAlign_Center).VAlign(VAlign_Center)[Figures]);
		}
		if (Letters) Sign->SetMaterial(0, Letters);
		Sign->RegisterComponent();
		Sign->RequestRedraw();
	};
	for (const FHouseSign& Sign : HouseSigns(FloorNumber, Doors, Rooms))
	{
		const FVector Middle((Sign.X + 0.5f) * Cell, (UnchangedMaze::CellYOf(Sign.R) + 0.5f) * Cell, 0.0f);
		if (Sign.Side >= 0)
		{
			// not over a door: a plate there reads as the door's own. Nor over a stair door, under its exit sign: whoever
			// comes through it has the wall at their back
			const FVector2D Face(Middle.X + DX[Sign.Side] * 48.0f, Middle.Y - DR[Sign.Side] * 48.0f);
			if (DoorFaces.ContainsByPredicate([&Face](const FVector2D& Door) { return FVector2D::Distance(Door, Face) < 90.0f; })
				|| FVector2D::Distance(FVector2D(StairDoorSpot(false, 0.0f, WallThickness * 0.5f)), Face) < 120.0f
				|| FVector2D::Distance(FVector2D(StairDoorSpot(true, 0.0f, WallThickness * 0.5f)), Face) < 120.0f)
			{
				continue;
			}
			Put(Middle + FVector(DX[Sign.Side] * 48.0f, -DR[Sign.Side] * 48.0f, 188.0f), FaceYaw[Sign.Side], Sign.Text);
		}
		else
		{
			// hung from the ceiling across the mouth, its face to the yard
			Put(Middle + FVector(Sign.Hang.X * 45.0f, Sign.Hang.Y * 45.0f, 204.0f), FMath::RadiansToDegrees(FMath::Atan2(Sign.Hang.Y, Sign.Hang.X)), Sign.Text);
		}
	}
}

void AUnchangedVilla::LayChalk(const FVector& Up)
{
	// Floor 7's chalk (Floor7ChalkSpots), at the height of a hand on the wall
	const int32 DX[] = { 0, 1, 0, -1 };
	const int32 DR[] = { -1, 0, 1, 0 };
	const float FaceYaw[] = { -90.0f, 180.0f, 90.0f, 0.0f };   // a paper on the wall on that side, turned to the alley
	struct FWallStep { int32 X; int32 R; int32 Side; };
	// lit, as chalk is: a widget's own material is unlit, and the letters glowed in the dark like signs
	UMaterialInterface* ChalkMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F7_ChalkWidget.M_F7_ChalkWidget"));

	const auto Write = [&](const FWallStep& At, const TCHAR* Letter)
	{
		const FVector Spot((At.X + 0.5f) * Cell + DX[At.Side] * 47.0f, (UnchangedMaze::CellYOf(At.R) + 0.5f) * Cell - DR[At.Side] * 47.0f, 95.0f);
		// TextRender's default font has no Korean glyphs. Draw these marks with
		// the same Korean font as the tablet, as a small world-space inscription.
		UWidgetComponent* Chalk = MakeComponent<UWidgetComponent>();
		Chalk->SetupAttachment(RootComponent);
		Chalk->SetWidgetSpace(EWidgetSpace::World);
		Chalk->SetDrawSize(FVector2D(256.0f, 256.0f));
		Chalk->SetPivot(FVector2D(0.5f, 0.5f));
		Chalk->SetBackgroundColor(FLinearColor::Transparent);
		Chalk->SetTwoSided(false);
		Chalk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Chalk->SetCastShadow(false);
		Chalk->SetRelativeLocation(Spot + Up);
		Chalk->SetRelativeRotation(FRotator(0.0f, FaceYaw[At.Side], 0.0f));
		Chalk->SetRelativeScale3D(FVector(1.0f, 24.0f / 256.0f, 24.0f / 256.0f));
		Chalk->SetSlateWidget(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(FText::FromString(Letter)).Font(UnchangedFont::Get(TEXT("Bold"), 150))
			.ColorAndOpacity(FLinearColor(0.8f, 0.78f, 0.65f, 1.0f))
		]);
		if (ChalkMaterial) Chalk->SetMaterial(0, ChalkMaterial);
		Chalk->RegisterComponent();
		Chalk->RequestRedraw();
	};
	for (const FChalkSpot& Spot : Floor7ChalkSpots())
	{
		Write({ Spot.X, Spot.R, Spot.Side }, Spot.Letter);
	}
}

void AUnchangedVilla::StartMazeDay(int32 Day)
{
	MazeDay = Day;
	if (MazeMemoNail)
	{
		MazeMemoNail->SetVisibility(Day >= 12);
	}
	MazeFresh.Reset();
	MazeFreshDir.Reset();
	MazeBackOnPrints = 0.0f;
	MazeSecondAt = -1.0;
	bMazeSecond = false;
	bMazeClimbingPrinted = false;
	ClearMazePrintBatches();
	MazeFreshAt = -1.0;
	MazeCameUpStair = INDEX_NONE;
	MazeOnStair = INDEX_NONE;
	MazeLastGround = 0;
	if (MazePrints)
	{
		MazePrints->ClearInstances();
	}
	if (MazePrintsRight)
	{
		MazePrintsRight->ClearInstances();
	}

	// A few of floor 7's own lamps are out today, never two side by side (they hang five cells apart at least).
	// 3, 4, 5 over the three days; the numbers are to be tuned by walking them
	for (const int32 Light : MazeDarkLights)
	{
		if (LightLampFactors.IsValidIndex(Light))
		{
			LightLampFactors[Light] = 1.0f;
		}
	}
	MazeDarkLights.Reset();
	TArray<int32> Seven;
	for (const FMazeLamp& Lamp : MazeLamps)
	{
		// not by the stair door, where the board is read
		if (Lamp.Floor == UnchangedMaze::FirstFloor && FVector2D::Distance(FVector2D(Lamp.Location), FVector2D(StairDoorSpot(false))) > 600.0f)
		{
			Seven.Add(Lamp.Light);
		}
	}
	FRandomStream Pick(Day * 7919);
	const int32 Dark = FMath::Clamp(3 + (Day - MazeGreenFirstDay), 3, 5);
	for (int32 i = 0; i < Dark && Seven.Num() > 0; ++i)
	{
		const int32 Light = Seven[Pick.RandRange(0, Seven.Num() - 1)];
		Seven.Remove(Light);
		MazeDarkLights.Add(Light);
		if (LightLampFactors.IsValidIndex(Light))
		{
			LightLampFactors[Light] = 0.03f;
		}
	}
	if (!GetWorldTimerManager().IsTimerActive(FlickerTimer))
	{
		ApplyLightScale(LightScale);
	}

	// one of the four stairs between the floors has prints going up its first step on floor 7, a different one each day
	MazePrintedStair = Day <= MazeGreenFirstDay ? 0 : Day == MazeGreenFirstDay + 1 ? 2 : 1;
	LayStairPrints(MazePrintedStair);
}

void AUnchangedVilla::LayStairPrints(int32 Which)
{
	if (!UnchangedMaze::InnerStairs().IsValidIndex(Which))
	{
		return;
	}
	const UnchangedMaze::FInnerStair& Stair = UnchangedMaze::InnerStairs()[Which];
	LayMazePrints(FVector::ZeroVector, 1.0e9f);  // makes the component if there is none yet; lays nothing
	// from the alley onto the stair's first step: three strides, the last on the step itself
	const bool bNorth = Stair.LowRow > Stair.Row1;
	const float X = (Stair.X0 + Stair.X1 + 1) * Cell * 0.5f;
	const float Edge = bNorth ? UnchangedMaze::CellYOf(Stair.Row1) * Cell : (UnchangedMaze::CellYOf(Stair.Row0) + 1) * Cell;
	const float Up = bNorth ? 1.0f : -1.0f;
	const float Yaw = bNorth ? 90.0f : -90.0f;
	for (int32 i = 0; i < 4; ++i)
	{
		const float Y = Edge - Up * (150.0f - i * 50.0f);
		const float Z = i == 3 ? FloorUp(UnchangedMaze::FirstFloor).Z + 18.0f : FloorUp(UnchangedMaze::FirstFloor).Z + 0.5f;
		AddMazePrint(MazePrints, MazePrintsRight, FTransform(FRotator(0.0f, Yaw, 0.0f), FVector(X + ((i % 2) ? 9.0f : -9.0f), Y, Z), MazePrintScale(MazePrints)),
			IsRightFoot(FVector2D(0.0f, Up), FVector2D((i % 2) ? 1.0f : -1.0f, 0.0f)));
	}
}

TArray<FVector> AUnchangedVilla::GetMazeFreshPrints() const
{
	TArray<FVector> Out;
	Out.Reserve(MazeFresh.Num());
	for (const FVector& Print : MazeFresh)
	{
		Out.Add(GetActorTransform().TransformPosition(Print));
	}
	return Out;
}

bool AUnchangedVilla::IsMazeDarkAt(const FVector& World, int32 Floor) const
{
	return Floor == UnchangedMaze::FirstFloor && IsMazeDark(GetActorTransform().InverseTransformPosition(World), Floor);
}

bool AUnchangedVilla::IsMazeDark(const FVector& Local, int32 Floor) const
{
	// the cell is lit by the nearest of the alley's lamps: dark when that one is out
	int32 Nearest = INDEX_NONE;
	float Best = TNumericLimits<float>::Max();
	for (const FMazeLamp& Lamp : MazeLamps)
	{
		const float D = FVector2D::DistSquared(FVector2D(Lamp.Location), FVector2D(Local));
		if (Lamp.Floor == Floor && D < Best)
		{
			Best = D;
			Nearest = Lamp.Light;
		}
	}
	return MazeDarkLights.Contains(Nearest);
}

void AUnchangedVilla::TickMaze(UUnchangedDeliverySubsystem* Delivery, const APlayerController* PC, const APawn* Pawn, int32 Lowest, int32 Highest)
{
	const float DeltaSeconds = 0.1f;
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	const int32 CellX = FMath::FloorToInt32(Local.X / Cell);
	const int32 Row = UnchangedMaze::RowOf(FMath::FloorToInt32(Local.Y / Cell));
	const double Now = GetWorld()->GetTimeSeconds();

	// The follower's prints wear off. Gone from the floor, they are no longer there to be walked back over: a way taken
	// wrong can be gone back along once they have worn off
	for (int32 i = MazePrintBatches.Num() - 1; i >= 0; --i)
	{
		if (Now - MazePrintBatchAt[i] >= MazePrintSeconds)
		{
			if (MazePrintBatches[i])
			{
				MazePrintBatches[i]->DestroyComponent();
			}
			MazePrintBatches.RemoveAt(i);
			MazePrintBatchAt.RemoveAt(i);
		}
	}
	if (MazeFreshAt >= 0.0 && Now - MazeFreshAt >= MazePrintSeconds)
	{
		MazeFresh.Reset();
		MazeFreshDir.Reset();
		MazeBackOnPrints = 0.0f;
		MazeFreshAt = -1.0;
	}

	if (Delivery->GetCurrentDay() != MazeDay)
	{
		StartMazeDay(Delivery->GetCurrentDay());
	}

	// among the alleys, or on one of the stairs between the two floors. The stairwells have the stairs' own rule
	const bool bOnGround = Lowest == Highest && UnchangedMaze::IsFloor(Lowest) && UnchangedMaze::IsWalkable(UnchangedMaze::At(Lowest, CellX, Row));
	const bool bBetween = UnchangedMaze::IsFloor(Lowest) && UnchangedMaze::At(UnchangedMaze::FirstFloor, CellX, Row) == UnchangedMaze::ECell::Stair;
	TickMazeGreen(Delivery, PC, Local, Lowest, bOnGround);
	TickDoorPrints(Delivery, Local, bOnGround ? Lowest : 0);

	// Floor 7: the stair the prints went up today is not climbed. Judged when floor 8 is reached by it from floor 7
	// Floor 8: the stair that was come up by is not gone down by. Both are judged on reaching the other floor's alleys
	const TConstArrayView<UnchangedMaze::FInnerStair> Stairs = UnchangedMaze::InnerStairs();
	if (bBetween)
	{
		for (int32 i = 0; i < Stairs.Num(); ++i)
		{
			if (Stairs[i].Contains(CellX, Row))
			{
				MazeOnStair = i;
			}
		}
		if (MazeOnStair == MazePrintedStair && MazeLastGround == UnchangedMaze::FirstFloor)
		{
			bMazeClimbingPrinted = true;
		}
	}
	else if (bOnGround)
	{
		if (MazeLastGround == UnchangedMaze::FirstFloor && Lowest == UnchangedMaze::LastFloor && MazeOnStair != INDEX_NONE)
		{
			if (!bMazeClimbingPrinted)
			{
				Delivery->MazeNote(PlayerId, TEXT("printedStair"), false);
			}
			if (bMazeClimbingPrinted)
			{
				Delivery->MazeHarm(PlayerId, UnchangedRuleId::PrintedStair,
					LOCTEXT("HarmedPrintedStair", "발자국이 찍힌 계단을 다 올랐다. 마지막 단에서 뒤꿈치가 한 번 당겨졌다가 놓였다.\n꽃 한 송이가 시들었다."));
			}
			MazeCameUpStair = MazeOnStair;
			Delivery->SetCameUpStair(MazeCameUpStair);
		}
		else if (MazeLastGround == UnchangedMaze::LastFloor && Lowest == UnchangedMaze::FirstFloor && MazeOnStair != INDEX_NONE && MazeOnStair == MazeCameUpStair)
		{
			Delivery->MazeHarm(PlayerId, UnchangedRuleId::NotDownTheWayUp,
				LOCTEXT("HarmedDownTheWayUp", "올라온 계단으로 내려왔다. 마지막 단을 내려서자 계단 위에서 한 단 내려서는 소리가 났다. 무릎이 한 번 꺾였다가 펴졌다.\n꽃 한 송이가 시들었다."));
			MazeCameUpStair = INDEX_NONE;
			Delivery->SetCameUpStair(INDEX_NONE);
		}
		// down a stair that was not the one come up, with one to compare it with
		if (MazeLastGround == UnchangedMaze::LastFloor && Lowest == UnchangedMaze::FirstFloor && MazeOnStair != INDEX_NONE && MazeCameUpStair != INDEX_NONE)
		{
			Delivery->MazeNote(PlayerId, TEXT("downWayUp"), false);
		}
		bMazeClimbingPrinted = false;
		MazeOnStair = INDEX_NONE;
		MazeLastGround = Lowest;
	}

	// Floor 7: the way on nobody's map. Three steps into it, a flower (two cells from where it was stepped into)
	if (bOnGround && UnchangedMaze::IsShortcut(Lowest, CellX, Row))
	{
		if (MazeShortcutEntry.X == -1)
		{
			MazeShortcutEntry = FIntPoint(CellX, Row);
		}
		else if (MazeShortcutEntry.X >= 0 && FMath::Max(FMath::Abs(CellX - MazeShortcutEntry.X), FMath::Abs(Row - MazeShortcutEntry.Y)) >= 2)
		{
			MazeShortcutEntry = FIntPoint(-100, -100);   // judged once for this way in
			Delivery->MazeHarm(PlayerId, UnchangedRuleId::OffTheMap,
				LOCTEXT("HarmedOffTheMap", "먼지 하나 없는 골목을 세 걸음 들어섰다. 양쪽 벽이 어깨에 닿을 만큼 좁아졌다가 물러났다. 소매가 벽에 쓸려 하얗게 묻어났다.\n꽃 한 송이가 시들었다."));
		}
	}
	else if (bOnGround)
	{
		MazeShortcutEntry = FIntPoint(-1, -1);
	}

	// Floor 8: the bridge over the opening is crossed with cargo in hand. Judged at its middle
	const bool bBridgeMiddle = bOnGround && Lowest == UnchangedMaze::LastFloor && CellX == 16 && Row == 18;
	if (bBridgeMiddle && !bMazeBridgeJudged)
	{
		bMazeBridgeJudged = true;
		if (Delivery->CountCarried(PlayerId) > 0)
		{
			Delivery->MazeNote(PlayerId, TEXT("bridgeEmpty"), false);
		}
		if (Delivery->CountCarried(PlayerId) == 0)
		{
			Delivery->MazeHarm(PlayerId, UnchangedRuleId::BridgeCarrying,
				LOCTEXT("HarmedBridgeEmpty", "빈손으로 다리 가운데를 지났다. 발밑의 판이 한 번 아래로 처졌다가 올라왔다. 손이 허공을 한 번 쥐었다.\n꽃 한 송이가 시들었다."));
		}
	}
	else if (!(bOnGround && Lowest == UnchangedMaze::LastFloor && CellX == 16 && Row >= 16 && Row <= 20))
	{
		bMazeBridgeJudged = false;
	}

	// Floor 8 (board line 1): on the bridge the opening is not looked down into. A second of the eyes well
	// below the level counts; a glance at one's feet while walking does not
	const bool bOnBridge = bOnGround && Lowest == UnchangedMaze::LastFloor && CellX == 16 && Row >= 17 && Row <= 19;
	const float Pitch = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
	MazeLookingDown = bOnBridge && Pitch < -40.0f ? (MazeLookingDown >= 0.0f ? MazeLookingDown + DeltaSeconds : MazeLookingDown) : 0.0f;
	if (MazeLookingDown >= 1.0f)
	{
		MazeLookingDown = -1000.0f;   // once until the eyes come up again
		Delivery->MazeHarm(PlayerId, UnchangedRuleId::NoLookDown,
			LOCTEXT("HarmedLookDown", "다리 위에서 아래를 내려다보았다. 마당의 바닥이 한순간 가까워졌다. 난간을 쥔 손이 미끄러졌다가 다시 잡혔다.\n꽃 한 송이가 시들었다."));
	}

	// Floor 8: a door whose bell is to ring today rings when the player comes near it
	if (bOnGround && Lowest == UnchangedMaze::LastFloor)
	{
		const TArray<FName> Bells = Delivery->GetUnrungBellDoors();
		for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It && Bells.Num() > 0; ++It)
		{
			const FVector At = GetActorTransform().InverseTransformPosition(It->GetActorLocation());
			if (Bells.Contains(It->DoorId) && FMath::Abs(At.Z - Local.Z) < 250.0f && FVector::Dist2D(At, Local) < Delivery->GetBellNearCm())
			{
				Delivery->RingBell(PlayerId, It->DoorId);
			}
		}
	}

	if (!bOnGround && !bBetween)
	{
		if (MazeFollowTime >= 0.0f)
		{
			StopMazeFollower();
		}
		MazeTrail.Reset();
		return;
	}

	float Stepped = 0.0f;
	if (MazeTrail.IsEmpty() || FVector::DistSquared(MazeTrail.Last(), Local) > FMath::Square(50.0f))
	{
		if (!MazeTrail.IsEmpty() && bOnGround)
		{
			Stepped = FVector::Dist(MazeTrail.Last(), Local);
			MazeWalked += Stepped;
			if (MazeGreen == INDEX_NONE)
			{
				MazeGreenWalked += Stepped;
			}
		}
		MazeTrail.Add(Local);
		if (MazeTrail.Num() > 400)
		{
			MazeTrail.RemoveAt(0, MazeTrail.Num() - 400);
		}
	}

	// looking back: the way just walked is in view, wherever on it the thing is. Floor 7 judges setting cargo down by it.
	// For that alone, whoever at a door turns their back to it has looked behind them too, though the alley they came by
	// turns the corner there: a door at a T is come up to from the side. The steps behind are only watched down the way
	const FVector Back = MazeBehind(Local, 250.0f) - Local;
	const FVector View = GetActorTransform().InverseTransformVector(PC->GetControlRotation().Vector());
	const FVector2D Facing = FVector2D(View.X, View.Y).GetSafeNormal();
	const bool bLooking = Back.SizeSquared2D() > FMath::Square(100.0f)
		&& FVector2D::DotProduct(Facing, FVector2D(Back.X, Back.Y).GetSafeNormal()) > 0.5f;
	bool bBackToDoor = false;
	if (!bLooking && bOnGround)
	{
		for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It; ++It)
		{
			const FVector At = GetActorTransform().InverseTransformPosition(It->GetActorLocation());
			const FVector2D Away = FVector2D(Local - At);
			if (FMath::Abs(At.Z - Local.Z) < 250.0f && Away.SizeSquared() < FMath::Square(250.0f)
				&& FVector2D::DotProduct(Facing, Away.GetSafeNormal()) > 0.5f)
			{
				bBackToDoor = true;
				break;
			}
		}
	}
	if ((bLooking || bBackToDoor) && bOnGround)
	{
		Delivery->NoteLookedBack(PlayerId);
	}

	// Both floors: the newest prints are not walked back over. A few steps on them are allowed for, not five. Back over is
	// against the way they point: following them, or crossing them, is not going back (otherwise a door come up to by
	// one alley and left by another, with steps answered near it, can leave no way on that keeps off them at all)
	if (bOnGround && MazeFresh.Num() > 0 && Stepped > 0.0f && MazeTrail.Num() >= 2)
	{
		const FVector2D Move = FVector2D(Local - MazeTrail[MazeTrail.Num() - 2]).GetSafeNormal();
		bool bOnPrints = false;
		for (int32 i = 0; i < MazeFresh.Num() && !bOnPrints; ++i)
		{
			const FVector& P = MazeFresh[i];
			bOnPrints = FVector::DistSquared2D(P, Local) < FMath::Square(45.0f) && FMath::Abs(P.Z - Local.Z) < 150.0f
				&& MazeFreshDir.IsValidIndex(i) && FVector2D::DotProduct(Move, MazeFreshDir[i]) < -0.3f;
		}
		MazeBackOnPrints = bOnPrints ? MazeBackOnPrints + Stepped : 0.0f;
		if (MazeBackOnPrints > MazeBackOverCm)
		{
			MazeFresh.Reset();
			MazeFreshDir.Reset();
			MazeBackOnPrints = 0.0f;
			Delivery->MazeHarm(PlayerId, UnchangedRuleId::NotBackOverPrints,
				LOCTEXT("HarmedBackOverPrints", "발자국을 밟고 몇 걸음 되돌아갔다. 발밑의 자국이 내 걸음보다 하나 많아졌다. 발목이 무거워졌다가 가벼워졌다.\n꽃 한 송이가 시들었다."));
		}
	}

	if (MazeFollowTime < 0.0f)
	{
		float Length = 0.0f;
		for (int32 i = 1; i < MazeTrail.Num() && Length < MazeFollowFrom; ++i)
		{
			Length += FVector::Dist(MazeTrail[i - 1], MazeTrail[i]);
		}

		const AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC);
		const bool bReading = Player && Player->IsTabletOpen();
		// not within a few steps of the floor's stair door: past it the stairs' own rule says the opposite.
		// Floor 7's is the central one; floor 8's is the east one (its central door is bricked up, and floor 7 has no way through to the east stairs)
		const FVector2D Flat(Local.X, Local.Y);
		const FVector2D StairDoor = FVector2D(StairDoorSpot(Lowest != UnchangedMaze::FirstFloor));
		// floor 7's elevator door is let off the same way: whoever steps out of the car is not met by steps at once
		const bool bByStairs = FVector2D::Distance(Flat, StairDoor) < 800.0f
			|| (Lowest == UnchangedMaze::FirstFloor && FVector2D::Distance(Flat, FVector2D(1400.0f, -600.0f)) < 800.0f);
		// Floor 7: prints in two rows mean a second one. It comes a moment after the player has turned to go on, however
		// little has been walked
		const bool bSecond = MazeSecondAt > 0.0 && Now >= MazeSecondAt;
		// the stairs between the two floors are part of the alleys: it follows up and down them too (the stairwells behind
		// the stair doors keep their own rule, and the opposite one).
		// They come whether the floor's board has been photographed or not: what is broken costs a flower
		// from the first time, read or unread. A rule that holds only once the board has been seen would be one more
		// thing to keep apart from the rest
		if (!(bOnGround || bBetween) || bReading || !Delivery->CanBeFollowed()
			|| (!bSecond && (bByStairs || Now < MazeQuietUntil || MazeWalked < MazeNextWalk || Length < MazeFollowFrom)))
		{
			return;
		}

		bMazeSecond = bSecond;
		MazeSecondAt = -1.0;
		MazeFollowTime = 0.0f;
		MazeLookTime = 0.0f;
		MazeFollowBack = -Facing;
		bMazeLookedInDark = false;
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Unchanged/Audio/SW_Follow.SW_Follow")))
		{
			if (!MazeAttenuation)
			{
				MazeAttenuation = NewObject<USoundAttenuation>(this);
				MazeAttenuation->Attenuation.bAttenuate = true;
				MazeAttenuation->Attenuation.bSpatialize = true;
				// The steps start 14 m back. With the replaced recording (a step a second, no louder than the worker's
				// own) they were lost under the worker's steps for most of the eight seconds: full loudness out to 3 m and a
				// long fall-off past it, so they are heard from the start and grow as they come
				MazeAttenuation->Attenuation.AttenuationShapeExtents = FVector(300.0f, 0.0f, 0.0f);
				MazeAttenuation->Attenuation.FalloffDistance = 3500.0f;
			}
			const FVector Start = GetActorTransform().TransformPosition(MazeBehind(Local, MazeFollowFrom));
			if (!MazeSteps)
			{
				MazeSteps = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Start, FRotator::ZeroRotator, 1.6f, 1.0f, 0.0f, MazeAttenuation, nullptr, false);
			}
			else
			{
				MazeSteps->SetWorldLocation(Start);
				MazeSteps->Play();
			}
		}
		Delivery->MazeFollowerHeard(PlayerId);
		return;
	}

	// It comes along the way the player came, and arrives when the time is up however far the player has walked on
	MazeFollowTime += DeltaSeconds;
	const float Left = FMath::Max(0.0f, 1.0f - MazeFollowTime / MazeFollowSeconds);
	const float Gap = FMath::Max(60.0f, MazeFollowFrom * Left);
	if (MazeSteps)
	{
		MazeSteps->SetWorldLocation(GetActorTransform().TransformPosition(MazeBehind(Local, Gap)));
		MazeSteps->SetVolumeMultiplier(FMath::Lerp(1.6f, 3.0f, 1.0f - Left));
		if (!MazeSteps->IsPlaying())
		{
			MazeSteps->Play();
		}
	}

	// stopped and looking back: the look that counts. A look on the move does not (setting cargo down on floor 7 is
	// judged by bLooking above, as it was: that rule says to look, not to stop)
	const APawn* Walker = PC->GetPawn();
	const bool bTurnedRound = MazeFollowTime >= 0.0f && FVector2D::DotProduct(Facing, MazeFollowBack) > 0.5f;
	const bool bWatching = (bLooking || bTurnedRound) && Walker && Walker->GetVelocity().SizeSquared2D() < FMath::Square(MazeLookStillSpeed);

	// Floor 7: in a cell whose lamp is out, looking back does not stop it. The prints are seen coming on, a stride at a time
	const bool bDark = Lowest == UnchangedMaze::FirstFloor && bOnGround && IsMazeDark(Local, Lowest);
	if (bWatching && bDark)
	{
		bMazeLookedInDark = true;
		MazeLookTime = 0.0f;
		if (FMath::Fmod(MazeFollowTime, 0.5f) < DeltaSeconds)
		{
			LayMazePrints(Local, Gap);
		}
	}
	else
	{
		MazeLookTime = bWatching ? MazeLookTime + DeltaSeconds : MazeLookTime;
	}

	const bool bSeen = MazeLookTime >= MazeLookSeconds;
	if (!bSeen && MazeFollowTime < MazeFollowSeconds)
	{
		return;
	}

	// What is seen on looking back is the point of it: the prints stop inside the straight stretch behind the player, never
	// out of sight round the last corner
	float Shown = Gap;
	if (bSeen)
	{
		const FVector2D Straight = FVector2D(MazeBehind(Local, 60.0f) - Local).GetSafeNormal();
		float Reach = 60.0f;
		while (Reach < Gap)
		{
			const FVector2D Next = FVector2D(MazeBehind(Local, Reach + 30.0f) - MazeBehind(Local, Reach)).GetSafeNormal();
			if (FVector2D::DotProduct(Next, Straight) < 0.8f)
			{
				break;
			}
			Reach += 30.0f;
		}
		Shown = FMath::Max(60.0f, FMath::Min(Gap, Reach - 60.0f));
	}
	const float Shown2 = bSeen ? Shown : 45.0f;
	LayMazePrints(Local, Shown2);

	// the newest prints, for the way back over them
	MazeFresh.Reset();
	MazeFreshDir.Reset();
	for (float D = Shown2; D < Shown2 + 3000.0f; D += 50.0f)
	{
		MazeFresh.Add(MazeBehind(Local, D));
		MazeFreshDir.Add(FVector2D(MazeBehind(Local, FMath::Max(0.0f, D - 30.0f)) - MazeBehind(Local, D)).GetSafeNormal());
	}
	MazeFreshAt = Now;
	MazeBackOnPrints = 0.0f;

	// Floor 7, now and then: the prints are in two rows, and the second comes three seconds after
	const bool bWasSecond = bMazeSecond;
	bMazeSecond = false;
	if (bSeen && !bWasSecond && Lowest == UnchangedMaze::FirstFloor && FMath::FRand() < MazeTwoRowsChance)
	{
		LayMazePrints(Local, Shown2 + 40.0f, 26.0f);
		MazeSecondAt = Now + MazeSecondAfterSeconds;
	}

	StopMazeFollower();
	MazeQuietUntil = Now + MazeQuietSeconds;
	MazeWalked = 0.0f;
	MazeNextWalk = FMath::FRandRange(MazeWalkMin, MazeWalkMax);
	if (bSeen)
	{
		Delivery->MazeFollowerSeen(PlayerId, FMath::Max(1, FMath::RoundToInt32(Shown / 65.0f)));
	}
	else if (bMazeLookedInDark)
	{
		Delivery->MazeHarm(PlayerId, UnchangedRuleId::DarkCell,
			LOCTEXT("HarmedDarkCell", "어두운 칸에서 돌아봤다. 발자국이 멎지 않고 한 걸음씩 다가와 발끝에서 끊겼다. 어깨가 한 번 무거워졌다가 가벼워졌다.\n꽃 한 송이가 시들었다."));
	}
	else if (bWasSecond)
	{
		Delivery->MazeHarm(PlayerId, UnchangedRuleId::TwoRows,
			LOCTEXT("HarmedTwoRows", "앞을 보고 걷는데 뒤에서 걸음이 다시 났다가 멎었다. 어깨가 한 번 무거워졌다가 가벼워졌다.\n꽃 한 송이가 시들었다."));
	}
	else
	{
		Delivery->MazeFollowerCaught(PlayerId);
	}
}

void AUnchangedVilla::TickDoorPrints(UUnchangedDeliverySubsystem* Delivery, const FVector& Local, int32 Floor)
{
	// Floor 7: prints that came up to a door before the player. Seen from close by, and gone once the player has been far off
	const TArray<FName> Doors = Delivery->GetDoorsWithPrints();
	const FString Key = FString::JoinBy(Doors, TEXT(","), [](const FName& N) { return N.ToString(); });
	if (Key != MazeDoorPrintsKey)
	{
		MazeDoorPrintsKey = Key;
		MazeDoorPrintsNear.Reset();
		if (!MazeDoorPrints)
		{
			MazeDoorPrints = MakeComponent<UInstancedStaticMeshComponent>();
			UStaticMesh* PrintArt = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_Footprint_L_UE.SM_F78_Footprint_L_UE"));
			MazeDoorPrints->SetStaticMesh(PrintArt ? PrintArt : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			if (!PrintArt) MazeDoorPrints->SetMaterial(0, MakeTint(FLinearColor(0.62f, 0.58f, 0.5f)));
			MazeDoorPrints->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			MazeDoorPrints->SetCastShadow(false);
			MazeDoorPrints->SetupAttachment(RootComponent);
			MazeDoorPrints->RegisterComponent();
		}
		MazeDoorPrints->ClearInstances();
		if (MazeDoorPrintsRight)
		{
			MazeDoorPrintsRight->ClearInstances();
		}
		for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It; ++It)
		{
			if (!Doors.Contains(It->DoorId))
			{
				continue;
			}
			// four strides up the alley to the door, the last at its sill
			const FVector At = GetActorTransform().InverseTransformPosition(It->GetActorLocation());
			const FVector Out = GetActorTransform().InverseTransformVector(It->GetActorForwardVector()).GetSafeNormal2D();
			const FVector Aside(-Out.Y, Out.X, 0.0f);
			for (int32 i = 0; i < 4; ++i)
			{
				const FVector Place = At + Out * (35.0f + i * 55.0f) + Aside * ((i % 2) ? 9.0f : -9.0f) + FVector(0.0f, 0.0f, 0.5f);
				AddMazePrint(MazeDoorPrints, MazeDoorPrintsRight, FTransform((-Out).Rotation(), Place, MazePrintScale(MazeDoorPrints)),
					IsRightFoot(FVector2D(-Out), FVector2D(Aside) * ((i % 2) ? 1.0f : -1.0f)));
			}
		}
	}

	if (Floor == 0)
	{
		return;
	}
	for (TActorIterator<AUnchangedDeliveryDoor> It(GetWorld()); It; ++It)
	{
		if (!Doors.Contains(It->DoorId))
		{
			continue;
		}
		const FVector At = GetActorTransform().InverseTransformPosition(It->GetActorLocation());
		if (FMath::Abs(At.Z - Local.Z) > 250.0f)
		{
			continue;
		}
		const float Distance = FVector::Dist2D(At, Local);
		if (Distance < 400.0f)
		{
			MazeDoorPrintsNear.Add(It->DoorId);
		}
		else if (Distance > Delivery->GetDoorPrintsGoneCm() && MazeDoorPrintsNear.Contains(It->DoorId))
		{
			Delivery->ClearDoorPrints(It->DoorId);
		}
	}
}

bool AUnchangedVilla::GetMazeGreen(FVector& OutLocation) const
{
	if (!MazeLamps.IsValidIndex(MazeGreen))
	{
		return false;
	}
	OutLocation = GetActorTransform().TransformPosition(MazeLamps[MazeGreen].Location);
	return true;
}

void AUnchangedVilla::PutOutMazeGreen()
{
	if (MazeLamps.IsValidIndex(MazeGreen))
	{
		const int32 Light = MazeLamps[MazeGreen].Light;
		if (Lights.IsValidIndex(Light) && Lights[Light])
		{
			Lights[Light]->SetLightColor(MazeLampWhite);
			LightLampFactors[Light] = 1.0f;
		}
		if (!GetWorldTimerManager().IsTimerActive(FlickerTimer))
		{
			ApplyLightScale(LightScale);
		}
	}
	if (MazeGreenBulb)
	{
		MazeGreenBulb->SetVisibility(false);
	}
	MazeGreen = INDEX_NONE;
	MazeGreenStare = 0.0f;
	bMazeGreenUnder = false;
	bMazeGreenBlinks = false;
	MazeGreenWalked = 0.0f;
	MazeGreenNextWalk = FMath::FRandRange(MazeGreenWalkMin, MazeGreenWalkMax);
}

void AUnchangedVilla::TickMazeGreen(UUnchangedDeliverySubsystem* Delivery, const APlayerController* PC, const FVector& Local, int32 Floor, bool bOnGround)
{
	const float DeltaSeconds = 0.1f;
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const FVector2D Flat(Local.X, Local.Y);

	if (const int32 Day = Delivery->GetCurrentDay(); Day != MazeGreenDay)
	{
		MazeGreenDay = Day;
		MazeGreensToday = 0;
		MazeBlinksToday = 0;
		bMazeFixedLitToday = false;
		PutOutMazeGreen();
	}

	// 11조's letter under the fixed lamp reads differently while it is green: only the red letters are left
	if (MazeGreenNote)
	{
		const FName Shown = MazeGreen != INDEX_NONE && MazeGreen == MazeFixedGreen ? FName(TEXT("EV-8-N7G")) : FName(TEXT("EV-8-N7"));
		if (MazeGreenNote->EvidenceId != Shown)
		{
			MazeGreenNote->SetEvidenceId(Shown);
		}
	}

	// off the alleys of floors 7 and 8 (in a stairwell, on the stairs between them, on another floor): nothing is lit
	if (!bOnGround)
	{
		if (MazeGreen != INDEX_NONE)
		{
			PutOutMazeGreen();
		}
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector ViewLocal = GetActorTransform().InverseTransformPosition(ViewLocation);
	const FVector ViewDir = GetActorTransform().InverseTransformVector(ViewRotation.Vector());
	const auto InSight = [this, PC, &ViewLocation](const FVector& LampLocal)
	{
		const FVector Lamp = GetActorTransform().TransformPosition(LampLocal);
		const FVector Short = Lamp + (ViewLocation - Lamp).GetSafeNormal() * 15.0f;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(UnchangedMazeGreen), false, PC->GetPawn());
		FHitResult Hit;
		return !GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, Short, ECC_Visibility, Params);
	};

	if (MazeGreen == INDEX_NONE)
	{
		const AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC);
		// Floor 8: the lamp on the way to 807 is lit every day before the player gets there, once. 11조's letter is under it
		const bool bFixed = Floor == UnchangedMaze::LastFloor && MazeLamps.IsValidIndex(MazeFixedGreen) && !bMazeFixedLitToday
			&& Delivery->CanBeFollowed()
			&& FVector2D::Distance(FVector2D(MazeLamps[MazeFixedGreen].Location), Flat) < 1600.0f;
		const int32 Limit = MazeGreensFirstDay + MazeGreensMore * FMath::Max(0, MazeGreenDay - MazeGreenFirstDay);
		if (!bFixed && (MazeGreenWalked < MazeGreenNextWalk || MazeGreensToday >= Limit || !Delivery->CanBeFollowed() || (Player && Player->IsTabletOpen())))
		{
			return;
		}

		// one of the alley's lamps a little way ahead, in plain view
		const FVector2D Facing = FVector2D(ViewDir.X, ViewDir.Y).GetSafeNormal();
		TArray<int32> Ahead;
		for (int32 i = 0; i < MazeLamps.Num(); ++i)
		{
			const FMazeLamp& Lamp = MazeLamps[i];
			const FVector2D To = FVector2D(Lamp.Location.X, Lamp.Location.Y) - Flat;
			const float Distance = To.Size();
			if (Lamp.Floor == Floor && !MazeDarkLights.Contains(Lamp.Light) && Distance >= MazeGreenFromMin && Distance <= MazeGreenFromMax
				&& FVector2D::DotProduct(To / Distance, Facing) > 0.8f && InSight(Lamp.Location))
			{
				Ahead.Add(i);
			}
		}
		if (bFixed)
		{
			MazeGreen = MazeFixedGreen;
			bMazeFixedLitToday = true;
			bMazeGreenBlinks = false;
		}
		else
		{
			if (Ahead.IsEmpty())
			{
				return;
			}
			MazeGreen = Ahead[FMath::RandRange(0, Ahead.Num() - 1)];
			++MazeGreensToday;
			// Floor 8, from the second day: one or two of them blink. Those are not put out by looking; they are gone round
			const int32 Blinks = FMath::Clamp(MazeGreenDay - MazeGreenFirstDay, 0, 2);
			bMazeGreenBlinks = Floor == UnchangedMaze::LastFloor && MazeBlinksToday < Blinks && FMath::FRand() < 0.5f;
			MazeBlinksToday += bMazeGreenBlinks ? 1 : 0;
		}
		MazeGreenStare = 0.0f;
		bMazeGreenUnder = false;

		const FMazeLamp& Lamp = MazeLamps[MazeGreen];
		if (Lights.IsValidIndex(Lamp.Light) && Lights[Lamp.Light])
		{
			Lights[Lamp.Light]->SetLightColor(MazeLampGreen);
			LightLampFactors[Lamp.Light] = 2.5f;
		}
		// Replace the active lamp with a ceiling-mounted shade and green glass cage.
		if (!MazeGreenBulb)
		{
			MazeGreenBulb = MakeComponent<UStaticMeshComponent>();
			UStaticMesh* GreenLamp = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_GreenCagedLamp.SM_F78_GreenCagedLamp"));
			MazeGreenBulb->SetStaticMesh(GreenLamp);
			if (!GreenLamp) UE_LOG(LogProjectUnchanged, Warning, TEXT("Missing green lamp model"));
			MazeGreenBulb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			MazeGreenBulb->SetCastShadow(false);
			MazeGreenBulb->SetupAttachment(RootComponent);
			MazeGreenBulb->RegisterComponent();
		}
		MazeGreenBulb->SetRelativeLocation(Lamp.Location);
		MazeGreenBulb->SetRelativeScale3D(FVector::OneVector);
		MazeGreenBulb->SetVisibility(true);
		if (!GetWorldTimerManager().IsTimerActive(FlickerTimer))
		{
			ApplyLightScale(LightScale);
		}
		Delivery->MazeGreenLit(PlayerId);
		return;
	}

	const FMazeLamp& Lamp = MazeLamps[MazeGreen];
	const FVector2D LampFlat(Lamp.Location.X, Lamp.Location.Y);
	const float Distance = FVector2D::Distance(Flat, LampFlat);

	// walked under it and on with it still lit
	bMazeGreenUnder |= Distance < MazeGreenUnderCm;
	if (bMazeGreenUnder && Distance > MazeGreenPastCm)
	{
		PutOutMazeGreen();
		Delivery->MazeGreenPassed(PlayerId);
		return;
	}
	// turned away from and left far behind without going under it: it is not that lamp's way any more
	if (!bMazeGreenUnder && Distance > MazeGreenFromMax * 2.0f)
	{
		PutOutMazeGreen();
		return;
	}

	// looked at, it dims; looked away from, it is as bright as it was and the count starts over. On floor 8 it does not go
	// out for an empty hand: it dims a little and comes back
	const FVector ToLamp = (Lamp.Location - ViewLocal).GetSafeNormal();
	const bool bWatching = FVector::DotProduct(ToLamp, ViewDir) > 0.975f && InSight(Lamp.Location);
	MazeGreenStare = bWatching ? MazeGreenStare + DeltaSeconds : 0.0f;
	if (bMazeGreenBlinks)
	{
		// looked at, it does not dim: it grows brighter, and then it is too late
		if (MazeGreenStare >= MazeGreenStareSeconds)
		{
			PutOutMazeGreen();
			Delivery->MazeHarm(PlayerId, UnchangedRuleId::BlinkingGreen,
				LOCTEXT("HarmedBlinkingGreen", "깜빡이는 초록 불을 바라보고 서 있었다. 불은 꺼지지 않고 점점 환해졌다. 눈앞이 한 번 하얘졌다가 돌아왔다.\n꽃 한 송이가 시들었다."));
			return;
		}
		// two short flashes and then dark, once a second: a stutter no steady lamp has, told apart at a glance from one
		// being put out by looking
		const float Beat = FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.0);
		const bool bFlash = Beat < 0.12 || (Beat >= 0.24 && Beat < 0.36);
		const float Blink = bFlash ? 2.5f + MazeGreenStare : 0.0f;
		if (Lights.IsValidIndex(Lamp.Light) && Lights[Lamp.Light] && LightLampFactors[Lamp.Light] != Blink)
		{
			LightLampFactors[Lamp.Light] = Blink;
			if (!GetWorldTimerManager().IsTimerActive(FlickerTimer))
			{
				ApplyLightScale(LightScale);
			}
		}
		return;
	}
	const bool bEmptyOnEight = Floor == UnchangedMaze::LastFloor && Delivery->CountCarried(PlayerId) == 0;
	if (bEmptyOnEight && MazeGreenStare >= MazeGreenStareSeconds * 0.5f)
	{
		MazeGreenStare = 0.0f;
	}
	if (MazeGreenStare >= MazeGreenStareSeconds)
	{
		PutOutMazeGreen();
		Delivery->MazeGreenOut(PlayerId);
		return;
	}
	const float Glow = FMath::Lerp(2.5f, 0.4f, MazeGreenStare / MazeGreenStareSeconds);
	if (Lights.IsValidIndex(Lamp.Light) && Lights[Lamp.Light] && LightLampFactors[Lamp.Light] != Glow)
	{
		LightLampFactors[Lamp.Light] = Glow;
		if (!GetWorldTimerManager().IsTimerActive(FlickerTimer))
		{
			ApplyLightScale(LightScale);
		}
	}
}

void AUnchangedVilla::DebugOpenMaze(int32 FloorNumber)
{
	bMazeOpen = true;
	RefreshStairDoors();

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	// floor 7 is entered from the central stairs, floor 8 from the east ones
	const bool bUpper = FloorNumber == UnchangedMaze::LastFloor;
	const FVector Spot = (bUpper ? StairDoorSpot(true, 0.0f, 50.0f, 100.0f) : FVector(1600.0f, 250.0f, 100.0f)) + FloorUp(bUpper ? UnchangedMaze::LastFloor : UnchangedMaze::FirstFloor);
	Pawn->SetActorLocation(GetActorTransform().TransformPosition(Spot), false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(FRotator(0.0f, bUpper ? 180.0f : -90.0f, 0.0f) + GetActorRotation());
	UE_LOG(LogProjectUnchanged, Log, TEXT("Debug: floors 7 and 8 opened, player put on floor %d"), bUpper ? UnchangedMaze::LastFloor : UnchangedMaze::FirstFloor);
}

void AUnchangedVilla::DebugGoToLine()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	// in front of the car, facing up the corridor
	Pawn->SetActorLocation(GetActorTransform().TransformPosition(FVector(1400.0f, -400.0f, 100.0f) + FloorUp(LineFloor)), false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(FRotator(0.0f, 90.0f, 0.0f) + GetActorRotation());
	UE_LOG(LogProjectUnchanged, Log, TEXT("Debug: player put on floor %d"), LineFloor);
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GUnchangedLineCommand(
	TEXT("Unchanged.Line"), TEXT("Unchanged.Line: puts the player in front of floor 10's elevator, to walk its blockout"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		for (TActorIterator<AUnchangedVilla> It(World); It; ++It)
		{
			It->DebugGoToLine();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GUnchangedMazeWalkCommand(
	TEXT("Unchanged.MazeWalk"), TEXT("Unchanged.MazeWalk <metres>: the footsteps of floors 7 and 8 next come once this much has been walked there"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		for (TActorIterator<AUnchangedVilla> It(World); It && Args.Num() > 0; ++It)
		{
			It->DebugSetMazeWalk(FCString::Atof(*Args[0]));
		}
	}));

static FAutoConsoleCommandWithWorld GUnchangedMazeStepsNowCommand(
	TEXT("Unchanged.MazeStepsNow"), TEXT("Unchanged.MazeStepsNow: the footsteps of floors 7 and 8 come now, whatever has been walked and however lately they last came"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		for (TActorIterator<AUnchangedVilla> It(World); It; ++It)
		{
			It->DebugMazeStepsNow();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GUnchangedMazeGreenWalkCommand(
	TEXT("Unchanged.MazeGreenWalk"), TEXT("Unchanged.MazeGreenWalk <metres>: the next green lamp of floors 7 and 8 comes on once this much has been walked there"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		for (TActorIterator<AUnchangedVilla> It(World); It && Args.Num() > 0; ++It)
		{
			It->DebugSetMazeGreenWalk(FCString::Atof(*Args[0]));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GUnchangedMazeCommand(
	TEXT("Unchanged.Maze"), TEXT("Unchanged.Maze [7|8]: unlocks the stair doors of floors 7 and 8 and puts the player on that floor (default 7)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		for (TActorIterator<AUnchangedVilla> It(World); It; ++It)
		{
			It->DebugOpenMaze(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : UnchangedMaze::FirstFloor);
		}
	}));
#endif

void AUnchangedVilla::BuildFloodedFloor(int32 FloorNumber)
{
	const FVector Up = FloorDeck(FloorNumber);
	const FUnchangedContent Content = UnchangedDemoContent::Make();
	const FName FloorId(*FString::Printf(TEXT("F%d"), FloorNumber));

	const FUnchangedFloorDefinition* FloorDef = Content.Floors.FindByPredicate([FloorId](const FUnchangedFloorDefinition& F) { return F.FloorId == FloorId; });
	const float LowCm = FloorDef && FloorDef->WaterLowCm > 0.0f ? FloorDef->WaterLowCm : Content.WaterLowCm;
	const float LineCm = FloorDef && FloorDef->WaterRiseSeconds > 0.0f ? FloorDef->WaterHighCm : 0.0f;
	const bool bShelves = FloorDef && FloorDef->bShelves;
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));

	// a strip of paint on a wall, in the frame of the door or board it belongs to
	const auto AddPaint = [this, Cube](const FVector& Location, const FVector& Scale, const FLinearColor& Color) -> UStaticMeshComponent*
	{
		if (!MarkMaterial || IsPreview())
		{
			return nullptr;
		}
		UStaticMeshComponent* Paint = MakeComponent<UStaticMeshComponent>();
		Paint->SetStaticMesh(Cube);
		Paint->SetupAttachment(RootComponent);
		Paint->SetRelativeLocation(Location);
		Paint->SetRelativeScale3D(Scale);
		Paint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Paint->SetCastShadow(false);
		Paint->RegisterComponent();
		if (UMaterialInstanceDynamic* MID = Paint->CreateDynamicMaterialInstance(0, MarkMaterial))
		{
			MID->SetVectorParameterValue(TEXT("Color"), Color);
		}
		return Paint;
	};
	const float SecondLineCm = FloorDef && FloorDef->SecondLineFromDay > 0 ? LineCm + 16.0f : 0.0f;
	const auto AddSecondLine = [this, &AddPaint](const FVector& Location, const FVector& Scale)
	{
		if (UStaticMeshComponent* Line = AddPaint(Location, Scale, FLinearColor(0.75f, 0.03f, 0.02f)))
		{
			Line->SetVisibility(false);
			// the copied line: the water does not show it, only the real one below ("아래 줄만 물에 비친다")
			Line->bHiddenInSceneCapture = true;
			SecondLines.Add(Line);
		}
	};

	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!WaterSurface && WaterMaterial && !IsPreview())
	{
		WaterSurface = UMaterialInstanceDynamic::Create(WaterMaterial.Get(), this);
	}
	UMaterialInterface* Water = WaterSurface ? WaterSurface.Get() : WaterMaterial.Get();

	// the corridor in pieces that touch but never overlap: two sheets of water over each other would show as a darker patch.
	// the stairwells and the elevator cars stay dry
	const FCellRect Pieces[] =
	{
		{ 0, -16, 2, 16 }, { 30, -16, 32, 16 }, { 2, -1, 30, 1 }, { 12, -5, 20, -1 }, { 14, 1, 18, 4 },
		{ 2, 14, 8, 16 }, { 24, 14, 30, 16 }, { 2, -16, 8, -14 }, { 24, -16, 30, -14 },
	};
	for (const FCellRect& Piece : Pieces)
	{
		// The water is one fine net of vertices, 5 cm apart and on the same lines under every piece, so the material can
		// move the surface itself: the swell, the rings and the slow heave are the water rising and falling, not things laid
		// over it, and one piece meets the next without a step. The editor's preview keeps one quad a piece
		if (!IsPreview())
		{
			const float Step = 5.0f;
			const int32 AlongX = FMath::RoundToInt32((Piece.X1 - Piece.X0) * Cell / Step) + 1;
			const int32 AlongY = FMath::RoundToInt32((Piece.Y1 - Piece.Y0) * Cell / Step) + 1;
			TArray<int32> Triangles;
			TArray<FVector> Vertices;
			TArray<FVector2D> UVs;
			UKismetProceduralMeshLibrary::CreateGridMeshWelded(AlongX, AlongY, Triangles, Vertices, UVs, Step);
			TArray<FVector> Normals;
			TArray<FProcMeshTangent> Tangents;
			Normals.Init(FVector::UpVector, Vertices.Num());
			Tangents.Init(FProcMeshTangent(1.0f, 0.0f, 0.0f), Vertices.Num());
			// the library lays its grid out around the origin
			const FVector Middle((Piece.X0 + Piece.X1) * Cell * 0.5f, (Piece.Y0 + Piece.Y1) * Cell * 0.5f, 0.0f);
			for (int32 i = 0; i < Vertices.Num(); ++i)
			{
				Vertices[i] += Middle;
				UVs[i] = FVector2D(Vertices[i].X, Vertices[i].Y) / 100.0;
			}

			UProceduralMeshComponent* Net = MakeComponent<UProceduralMeshComponent>();
			Net->SetupAttachment(RootComponent);
			Net->SetRelativeLocation(FVector(0.0f, 0.0f, LowCm) + Up);
			Net->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Net->SetCastShadow(false);
			// the surface is lifted knee high by a swell: keep it drawn when only its lifted part is in view
			Net->SetBoundsScale(2.0f);
			Net->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, TArray<FLinearColor>(), Tangents, false);
			if (Water)
			{
				Net->SetMaterial(0, Water);
			}
			Net->RegisterComponent();
			WaterPlanes.Add(Net);
			WaterPlaneFloors.Add(FloorNumber);
			continue;
		}

		UStaticMeshComponent* Sheet = MakeComponent<UStaticMeshComponent>();
		Sheet->SetStaticMesh(Plane);
		Sheet->SetupAttachment(RootComponent);
		Sheet->SetRelativeLocation(FVector((Piece.X0 + Piece.X1) * Cell * 0.5f, (Piece.Y0 + Piece.Y1) * Cell * 0.5f, LowCm) + Up);
		Sheet->SetRelativeScale3D(FVector((Piece.X1 - Piece.X0) * Cell / 100.0f, (Piece.Y1 - Piece.Y0) * Cell / 100.0f, 1.0f));
		Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sheet->SetCastShadow(false);
		if (Water)
		{
			Sheet->SetMaterial(0, Water);
		}
		Sheet->RegisterComponent();
		WaterPlanes.Add(Sheet);
		WaterPlaneFloors.Add(FloorNumber);
	}

	for (const FDoorSpot& Spot : DoorSpots)
	{
		const FName DoorId(*FString::Printf(TEXT("F%d_%d%02d"), FloorNumber, FloorNumber, Spot.Room));
		const FUnchangedDoorDefinition* Door = Content.Doors.FindByPredicate([DoorId](const FUnchangedDoorDefinition& D) { return D.DoorId == DoorId; });
		const FRotator Facing(0.0f, Spot.Yaw, 0.0f);

		// The stand the cargo goes on: blocks against the wall on the hinge side of the door, where the deeper floor has its
		// shelf. A low one is under whenever the water is high. Nothing stands in front of the door itself: the doors are
		// on end walls two metres wide, so there is half a metre on either side and the corridor in front stays clear
		// (where the cargo goes on shelves the stand is part of the floor and stays under even that floor's lowest water)
		const float Height = bShelves ? 22.0f : Door && Door->bLowSill ? Content.LowSillCm : Content.SillCm;
		const bool bAlongY = FMath::IsNearlyZero(FMath::Fmod(FMath::Abs(Spot.Yaw), 180.0f));
		const FVector StandSpot = Spot.Location + Facing.RotateVector(FVector(1.0f + AUnchangedCargoStand::DepthCm * 0.5f, 78.0f, 0.0f)) + Up;
		if (bShelves || IsPreview())
		{
			// under water for good where the cargo goes on shelves: part of the building, nothing to aim at
			UStaticMeshComponent* PreviewStand = nullptr;
			if (IsPreview() && FloorNumber == FloodedFloor)
			{
				const TCHAR* Path = Height < 30.0f ? TEXT("/Game/Unchanged/Art/Floor05/Meshes/SM_F5_Stand_Low_V3") : TEXT("/Game/Unchanged/Art/Floor05/Meshes/SM_F5_Stand_High_V3");
				PreviewStand = AddArt(Path, StandSpot, Spot.Yaw, false);
				if (PreviewStand) PreviewStand->SetRelativeScale3D(FVector(1, 1, Height / (Height < 30.0f ? 23.0f : 38.0f)));
			}
			if (!PreviewStand) AddBox(StandSpot + FVector(0.0f, 0.0f, Height * 0.5f), bAlongY ? FVector(AUnchangedCargoStand::DepthCm, AUnchangedCargoStand::WidthCm, Height) : FVector(AUnchangedCargoStand::WidthCm, AUnchangedCargoStand::DepthCm, Height), WallMaterial);
		}
		else if (AUnchangedCargoStand* Stand = SpawnPart<AUnchangedCargoStand>(StandSpot, Spot.Yaw, TEXT("STAND")))
		{
			Stand->DoorId = DoorId;
			Stand->SetHeight(Height);
			if (FloorNumber == FloodedFloor) Stand->ConfigureFloorFiveVisual();
		}

		// a painted line along the front of the stand's top, clear of the box that goes behind it, so whether the water is over it can be told from down the corridor
		if (Door && !Door->bOffPlan && MarkMaterial)
		{
			UStaticMeshComponent* Line = MakeComponent<UStaticMeshComponent>();
			Line->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Line->SetupAttachment(RootComponent);
			Line->SetRelativeLocation(StandSpot + Facing.RotateVector(FVector(AUnchangedCargoStand::DepthCm * 0.5f - 5.0f, 0.0f, Height + 0.15f)));
			const float MarkWidth = FloorNumber == FloodedFloor ? 0.05f : 0.08f;
			Line->SetRelativeScale3D(bAlongY ? FVector(MarkWidth, AUnchangedCargoStand::WidthCm / 100.0f, 0.004f) : FVector(AUnchangedCargoStand::WidthCm / 100.0f, MarkWidth, 0.004f));
			Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Line->SetCastShadow(false);
			Line->RegisterComponent();
			if (UMaterialInstanceDynamic* MID = Line->CreateDynamicMaterialInstance(0, MarkMaterial))
			{
				MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.9f, 0.66f, 0.03f));
				SillMarks.Add(MID);
				SillMarkDoors.Add(DoorId);
				SillMarkStates.Add(0);
			}
		}

		// the shelf the cargo goes on, at chest height on the hinge side, clear of any water this floor has seen
		if (bShelves)
		{
			const FVector ShelfSpot = Spot.Location + Facing.RotateVector(FVector(16.0f, 78.0f, 105.0f)) + Up;
			if (!AddArt(TEXT("/Game/Unchanged/Art/Floor06/Meshes/SM_F6_WallShelf"), ShelfSpot, Spot.Yaw, false))
				AddBox(ShelfSpot, bAlongY ? FVector(30.0f, 46.0f, 4.0f) : FVector(46.0f, 30.0f, 4.0f), WallMaterial);
		}

		// the office's red line: when the water is over it, the floor is to be left
		if (LineCm > 0.0f)
		{
			AddPaint(Spot.Location + Facing.RotateVector(FVector(1.2f, -82.0f, LineCm)) + Up, bAlongY ? FVector(0.012f, 0.5f, 0.025f) : FVector(0.5f, 0.012f, 0.025f), FLinearColor(0.75f, 0.03f, 0.02f));
			if (SecondLineCm > 0.0f)
			{
				AddSecondLine(Spot.Location + Facing.RotateVector(FVector(1.2f, -82.0f, SecondLineCm)) + Up, bAlongY ? FVector(0.012f, 0.5f, 0.025f) : FVector(0.5f, 0.012f, 0.025f));
			}
		}

		// where the rings spread from at the foot of a door that can ripple; M_Water draws them in its own surface
		if (Door && Door->RipplesFromDay > 0 && !IsPreview())
		{
			RippleSpots.Add(Spot.Location + Up);
			RippleDoors.Add(DoorId);
			RippleFloors.Add(FloorNumber);
			RippleStrengths.Add(0.0f);
		}
	}

	// Boxes adrift where the way through the floor passes them: one on the bar, one in the west wing.
	// Both stairs come out east of the board, so whatever floats lies west of it: the notes about it are read first
	const struct { const TCHAR* Id; FVector Location; float Yaw; } Boxes[] =
	{
		{ TEXT("F5_BOX_A"), FVector(330.0f, -45.0f, 0.0f), 20.0f },
		{ TEXT("F5_BOX_B"), FVector(60.0f, 760.0f, 0.0f), 75.0f },
	};
	for (const auto& Spot : Boxes)
	{
		if (FloorNumber != FloodedFloor)
		{
			break;
		}
		if (AUnchangedFloatingBox* Box = SpawnPart<AUnchangedFloatingBox>(Spot.Location + Up, Spot.Yaw, Spot.Id))
		{
			Box->BoxId = Spot.Id;
			Box->FloorZ = Box->GetActorLocation().Z;
		}
	}

	// Sheets of paper on the water, none on the first day: the slip about them is read with nothing afloat,
	// and the day after they lie along every corridor
	const struct { const TCHAR* Id; FVector Location; float Yaw; } Papers[] =
	{
		{ TEXT("F5_PAPER_A"), FVector(600.0f, -40.0f, 0.0f), 40.0f },
		{ TEXT("F5_PAPER_B"), FVector(2250.0f, 35.0f, 0.0f), 110.0f },
		{ TEXT("F5_PAPER_C"), FVector(2850.0f, -30.0f, 0.0f), 15.0f },
		{ TEXT("F5_PAPER_D"), FVector(120.0f, 1050.0f, 0.0f), 70.0f },
		{ TEXT("F5_PAPER_E"), FVector(90.0f, -900.0f, 0.0f), 150.0f },
		{ TEXT("F5_PAPER_F"), FVector(3080.0f, 800.0f, 0.0f), 25.0f },
		{ TEXT("F5_PAPER_G"), FVector(3110.0f, -1000.0f, 0.0f), 95.0f },
	};
	for (const auto& Spot : Papers)
	{
		if (FloorNumber != FloodedFloor)
		{
			break;
		}
		if (AUnchangedFloatingPaper* Paper = SpawnPart<AUnchangedFloatingPaper>(Spot.Location + Up, Spot.Yaw, Spot.Id))
		{
			Paper->BoxId = Spot.Id;
			Paper->FloorZ = Paper->GetActorLocation().Z;
		}
	}

	// the board as the water under it shows it: in the water at the foot of the board's wall, where its reflection is
	// seen. It stood in the middle of the corridor (y 40), so the reflection itself, aimed at or framed, was never it (12-02)
	if (AUnchangedReflectedBoard* Mirror = SpawnPart<AUnchangedReflectedBoard>(FVector(1000.0f, 75.0f, 0.0f) + Up, -90.0f, TEXT("MIRROR")))
	{
		Mirror->BoardId = FName(*FString::Printf(TEXT("MIRROR%d_BOARD"), FloorNumber));
		Mirror->FloorId = FloorId;
		Mirror->FloorZ = Mirror->GetActorLocation().Z;
	}

	// a second stand beside some doors, from the day the content says: on the other side of the door, higher, dry, and without a line
	for (const FDoorSpot& Spot : DoorSpots)
	{
		const FName DoorId(*FString::Printf(TEXT("F%d_%d%02d"), FloorNumber, FloorNumber, Spot.Room));
		const FUnchangedDoorDefinition* Door = Content.Doors.FindByPredicate([DoorId](const FUnchangedDoorDefinition& D) { return D.DoorId == DoorId; });
		if (Door && Door->FakeSillFromDay > 0 && !IsPreview())
		{
			// on a floor with shelves the thing that is one too many is a shelf, on the other side of the door and far too low
			const FVector Spot2 = Spot.Location + FRotator(0.0f, Spot.Yaw, 0.0f).RotateVector(bShelves ? FVector(16.0f, -78.0f, 0.0f) : FVector(1.0f + AUnchangedCargoStand::DepthCm * 0.5f, -78.0f, 0.0f)) + Up;
			if (AUnchangedFakeSill* Sill = SpawnPart<AUnchangedFakeSill>(Spot2, Spot.Yaw, TEXT("SILL")))
			{
				Sill->DoorId = DoorId;
				if (FloorNumber == FloodedFloor && !bShelves) Sill->ConfigureFloorFiveVisual();
				if (bShelves)
				{
					Sill->MakeShelf();
					// floor 6: what is twice, the water shows only once (the copied shelf stays out of the water's picture)
					TInlineComponentArray<UPrimitiveComponent*> Parts(Sill);
					for (UPrimitiveComponent* Part : Parts)
					{
						Part->bHiddenInSceneCapture = true;
						Part->MarkRenderStateDirty();
					}
				}
			}
		}

		// A flower lying at the far end of a door's own shelf, from the day the content says; the cargo goes beside it,
		// nearer the door. It shows and hides itself by the day and by whether it has been taken
		if (Door && Door->ShelfFlowerFromDay > 0 && bShelves && !IsPreview())
		{
			const FVector OnShelf = Spot.Location + FRotator(0.0f, Spot.Yaw, 0.0f).RotateVector(AUnchangedShelfFlower::ShelfOffset()) + Up;
			if (AUnchangedShelfFlower* Flower = SpawnPart<AUnchangedShelfFlower>(OnShelf, Spot.Yaw, TEXT("FLOWER")))
			{
				Flower->DoorId = DoorId;
			}
		}
	}

	// the red line beside the boards too, where it is read about
	if (LineCm > 0.0f)
	{
		AddPaint(FVector(900.0f, 98.8f, LineCm) + Up, FVector(3.2f, 0.012f, 0.025f), FLinearColor(0.75f, 0.03f, 0.02f));
		if (SecondLineCm > 0.0f)
		{
			AddSecondLine(FVector(900.0f, 98.8f, SecondLineCm) + Up, FVector(3.2f, 0.012f, 0.025f));
		}
	}

	// the swell runs on this floor; M_Water raises it out of the surface itself
	if (!IsPreview() && FloorNumber == FloodedFloor)
	{
		SurgeFloor = FloorNumber;
	}
}

void AUnchangedVilla::DumpWaterMirror(const FString& Name) const
{
	if (UTextureRenderTarget2D* Picture = WaterMirror ? WaterMirror->GetPicture() : nullptr)
	{
		UKismetRenderingLibrary::ExportRenderTarget(const_cast<AUnchangedVilla*>(this), Picture, FPaths::ProjectSavedDir() / TEXT("Shots"), Name + TEXT(".hdr"));
		UE_LOG(LogProjectUnchanged, Display, TEXT("Water mirror picture written: %s.hdr (%dx%d)"), *Name, Picture->SizeX, Picture->SizeY);
	}
	else
	{
		UE_LOG(LogProjectUnchanged, Display, TEXT("Water mirror has no picture: nobody stands on a flooded floor"));
	}
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GUnchangedMirrorDumpCommand(
	TEXT("Unchanged.MirrorDump"), TEXT("Unchanged.MirrorDump [name]: writes what the water's mirror camera sees to Saved/Shots/<name>.hdr"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		for (TActorIterator<AUnchangedVilla> It(World); It; ++It)
		{
			It->DumpWaterMirror(Args.Num() > 0 ? Args[0] : TEXT("mirror"));
		}
	}));
#endif

void AUnchangedVilla::HideFromWaterMirror(float SurfaceZ)
{
	if (!WaterMirror)
	{
		return;
	}
	WaterMirror->HiddenComponents.Reset();
	WaterMirror->HiddenActors.Reset();

	// The camera stands under the surface and looks up through it: whatever lies wholly below would be in its way.
	// What only reaches below (a wall down to the floor, a stand) is left in; its foot shows where no water is drawn
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts)
	{
		if (Part->Bounds.Origin.Z + Part->Bounds.BoxExtent.Z <= SurfaceZ + 1.0f)
		{
			WaterMirror->HideComponent(Part);
		}
	}
	// the water itself
	for (UMeshComponent* Sheet : WaterPlanes)
	{
		WaterMirror->HideComponent(Sheet);
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() != this)
		{
			continue;
		}
		FVector Origin, Extent;
		It->GetActorBounds(false, Origin, Extent);
		if (Origin.Z + Extent.Z <= SurfaceZ + 1.0f)
		{
			WaterMirror->HiddenActors.Add(*It);
		}
	}
}

void AUnchangedVilla::RefreshWater(UUnchangedDeliverySubsystem* Delivery, APawn* Pawn, const FString& PlayerId)
{
	// the surface follows the height the rules go by; the rules move it slowly, so this only sets it
	for (int32 i = 0; i < WaterPlanes.Num(); ++i)
	{
		const float Height = Delivery->GetWaterHeight(Delivery->GetFloorIdByNumber(WaterPlaneFloors[i]));
		FVector Location = WaterPlanes[i]->GetRelativeLocation();
		const float Z = FloorDeck(WaterPlaneFloors[i]).Z + Height;
		if (!FMath::IsNearlyEqual(Location.Z, Z, 0.01f))
		{
			Location.Z = Z;
			WaterPlanes[i]->SetRelativeLocation(Location);
		}
	}

	// What the water shows: while the player stands on a flooded floor a camera under its surface draws the corridor,
	// and the water's material lays that picture over itself
	const FName MirrorFloorId = Delivery->GetPlayerFloor(PlayerId);
	const int32 MirrorFloor = !Pawn || !WaterSurface || !Delivery->IsFloorFlooded(MirrorFloorId) ? 0
		: MirrorFloorId == Delivery->GetFloorIdByNumber(DeepFloor) ? DeepFloor : FloodedFloor;
	if (MirrorFloor != 0)
	{
		if (!WaterMirror)
		{
			WaterMirror = MakeComponent<UUnchangedWaterMirrorComponent>();
			WaterMirror->SetupAttachment(RootComponent);
			WaterMirror->RegisterComponent();
		}
		const float Surface = FloorDeck(MirrorFloor).Z + Delivery->GetWaterHeight(MirrorFloorId);
		WaterMirror->WaterZ = GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, Surface)).Z;
		if (MirrorFloor != WaterMirrorFloor)
		{
			WaterMirrorFloor = MirrorFloor;
			HideFromWaterMirror(WaterMirror->WaterZ);
		}
		WaterMirror->SetMirroring(true);
		if (UTextureRenderTarget2D* Picture = WaterMirror->GetPicture())
		{
			WaterSurface->SetTextureParameterValue(TEXT("Mirror"), Picture);
			WaterSurface->SetScalarParameterValue(TEXT("MirrorOn"), 1.0f);
		}
	}
	else if (WaterMirror && WaterMirror->IsMirroring())
	{
		WaterMirror->SetMirroring(false);
		WaterMirrorFloor = 0;
		if (WaterSurface)
		{
			WaterSurface->SetScalarParameterValue(TEXT("MirrorOn"), 0.0f);
		}
	}

	// Where the walker stands in the water: M_Water parts the surface round their legs and shows less of their
	// reflection right under them, so the feet are seen to be in the water and not on it
	if (WaterSurface)
	{
		const bool bWading = Pawn && Delivery->IsFloorFlooded(Delivery->GetPlayerFloor(PlayerId));
		const FVector At = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
		if (bWading || bWaderShown)
		{
			WaterSurface->SetVectorParameterValue(TEXT("Wader"), FLinearColor(At.X, At.Y, 0.0f, bWading ? 1.0f : 0.0f));
		}
		bWaderShown = bWading;
	}

	// Water that nobody is walking through settles, and what it shows stops swimming: a door's number or the board can be
	// read in it after a second of standing still. Walking stirs it up again
	if (WaterSurface && Pawn && Delivery->IsFloorFlooded(Delivery->GetPlayerFloor(PlayerId)))
	{
		const float Bend = FMath::FInterpConstantTo(MirrorBendShown, Pawn->GetVelocity().Size2D() > 40.0f ? 0.08f : 0.02f, 0.1f, 0.06f);
		if (Bend != MirrorBendShown)
		{
			MirrorBendShown = Bend;
			WaterSurface->SetScalarParameterValue(TEXT("MirrorBend"), Bend);
		}
	}

	// A ring on the water at each stride of someone wading, closer together and stronger at a run. Standing still starts
	// none, so the surface settles: the same thing the board seen in the water asks of the player.
	if (WaterSurface && Pawn && Delivery->IsFloorFlooded(Delivery->GetPlayerFloor(PlayerId)))
	{
		const float Speed = Pawn->GetVelocity().Size2D();
		const double Now = GetWorld()->GetTimeSeconds();
		const double Stride = Speed > 420.0f ? 0.24 : 0.38;
		if (Speed > 40.0f && Now - LastStepRingSeconds >= Stride)
		{
			LastStepRingSeconds = Now;
			const FVector At = Pawn->GetActorLocation();
			// x, y: where; z: when it began, on the clock the material's Time reads; w: how strong
			WaterSurface->SetVectorParameterValue(*FString::Printf(TEXT("Ring%d"), NextStepRing),
				FLinearColor(At.X, At.Y, Now, FMath::GetMappedRangeValueClamped(FVector2D(40.0f, 600.0f), FVector2D(0.55f, 1.0f), Speed)));
			NextStepRing = (NextStepRing + 1) % StepRingCount;
		}
	}

	// rings swell and die away over a second or so rather than switching on
	for (int32 i = 0; i < RippleSpots.Num(); ++i)
	{
		const float Target = Delivery->IsDoorRippling(RippleDoors[i]) ? 1.0f : 0.0f;
		const float Strength = FMath::FInterpConstantTo(RippleStrengths[i], Target, 0.1f, 0.9f);
		if (Strength != RippleStrengths[i] || Strength > 0.0f)
		{
			RippleStrengths[i] = Strength;
			// The rings are part of the water's own surface (Door0..Door5 in M_Water). Both flooded floors share the one
			// surface, so only the floor the player stands on is written: the other floor's doors must not ring through
			// this one's water
			if (WaterSurface && i < 6)
			{
				const bool bHere = Delivery->GetPlayerFloor(PlayerId) == Delivery->GetFloorIdByNumber(RippleFloors[i]);
				const FVector Foot = GetActorTransform().TransformPosition(RippleSpots[i]);
				WaterSurface->SetVectorParameterValue(*FString::Printf(TEXT("Door%d"), i), FLinearColor(Foot.X, Foot.Y, bHere ? Strength : 0.0f, 0.0f));
			}
		}
	}

	// the line on a sill goes dull the moment the rules count that sill as under
	for (int32 i = 0; i < SillMarks.Num(); ++i)
	{
		const int8 State = Delivery->IsSillUnder(SillMarkDoors[i]) ? 1 : 0;
		if (State != SillMarkStates[i] && SillMarks[i])
		{
			SillMarkStates[i] = State;
			SillMarks[i]->SetVectorParameterValue(TEXT("Color"), State ? FLinearColor(0.05f, 0.045f, 0.02f) : FLinearColor(0.9f, 0.66f, 0.03f));
		}
	}

	// The swell: the floor's water gathers to the middle of the bar, stands up there, falls and runs out from it in a
	// ring, like water let out of a dam: a churned front with the water high behind it. It reaches every corridor;
	// only the dead ends at the four tips of the H are out of its way
	if (SurgeFloor != 0)
	{
		const FName SurgeFloorId = Delivery->GetFloorIdByNumber(SurgeFloor);
		const bool bSurging = Delivery->IsSurging(SurgeFloorId);
		const float T = Delivery->GetSurgeProgress(SurgeFloorId);
		// From the middle of the bar to the far end of a wing by the way the water has to run: along the bar (15 m), then
		// down the wing (16 m). Measured straight across the plan it came into the wings through the walls
		const float Path = 3100.0f;
		const float Reach = T * Path;

		// It grows out of the mound over the first second while the mound sinks (M_Water keeps the mound for as long as
		// SurgeGather lasts), and is lower the further it has run: over a walker's head in the bar, chest high at the wings' ends
		const float Rise = bSurging ? FMath::Clamp(T / 0.08f, 0.0f, 1.0f) * FMath::Lerp(1.0f, 0.62f, T) * FMath::Clamp((1.0f - T) / 0.05f, 0.0f, 1.0f) : 0.0f;

		// Gathering: the floor's water runs in and sinks over the seconds before; once the flood is off it fills again behind the front
		const float Gather = Delivery->GetSurgeGather(SurgeFloorId);
		const bool bGatherChanged = Gather > 0.0f || SurgeGatherShown > 0.0f;
		SurgeGatherShown = Gather > 0.0f ? Gather : FMath::Max(0.0f, SurgeGatherShown - SurgeFadeStep * (bSurging ? 0.8f : 3.0f));
		if (WaterSurface && bGatherChanged)
		{
			WaterSurface->SetScalarParameterValue(TEXT("SurgeGather"), SurgeGatherShown);
		}
		if (WaterSurface && (bSurging || bSurgeShown || bGatherChanged))
		{
			// M_Water's Surge6: a ring (4) from x, y, as far out as SurgeRadius, w how strong. Surge0..5 are swells that
			// run down one corridor, which nothing uses now
			const FVector Middle = GetActorTransform().TransformPosition(FVector(1600.0f, 0.0f, 0.0f));
			WaterSurface->SetVectorParameterValue(TEXT("Surge6"), FLinearColor(Middle.X, Middle.Y, 4.0f, Rise));
			WaterSurface->SetScalarParameterValue(TEXT("SurgeRadius"), Reach);
		}
		bSurgeShown = bSurging;

		// Whoever the front reaches in the corridors is caught by it, except in the four dead ends. The run that plays the
		// game gets out of its way like anyone (UUnchangedAutoPlay::TickShelter): it is not let off, since a recording
		// in which the water goes over the walker and costs nothing shows a game that is not this one
		if (bSurging && Pawn && Rise > 0.3f && Delivery->GetPlayerFloor(PlayerId) == SurgeFloorId)
		{
			const FVector2D Local(GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation()));
			const float Out = SurgePathTo(Local);
			if (!IsOutOfSurge(Local) && Out >= SurgeCrestSeen - 30.0f && Out <= Reach + 30.0f)
			{
				Delivery->HitBySurge(PlayerId, SurgeFloorId);
			}
		}
		SurgeCrestSeen = bSurging ? Reach : 0.0f;
	}

	// the second lines are there from their day on
	if (SecondLines.Num() > 0)
	{
		const bool bShown = Delivery->HasSecondLine(Delivery->GetFloorIdByNumber(DeepFloor));
		if (SecondLines[0]->IsVisible() != bShown)
		{
			for (UStaticMeshComponent* Line : SecondLines)
			{
				Line->SetVisibility(bShown);
			}
		}
	}

	// The reflection that strays is the walker's own body in the water (the mirror camera's picture) stepping two
	// strides ahead
	if (UFieldAgentAppearanceComponent* Body = Pawn ? Pawn->FindComponentByClass<UFieldAgentAppearanceComponent>() : nullptr)
	{
		Body->SetMirrorAhead(Delivery->IsReflectionAway(Delivery->GetPlayerFloor(PlayerId)) ? 150.0f : 0.0f);
	}
	// ankle-deep water slows every step
	if (AFieldAgentCharacter* Walker = Cast<AFieldAgentCharacter>(Pawn))
	{
		Walker->SetWading(Delivery->IsFloorFlooded(Delivery->GetPlayerFloor(PlayerId)));
	}
}

void AUnchangedVilla::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;

	WaterPlanes.Reset();
	WaterPlaneFloors.Reset();
	SurgeFloor = 0;
	SecondLines.Reset();
	RippleSpots.Reset();
	RippleDoors.Reset();
	RippleFloors.Reset();
	RippleStrengths.Reset();
	SillMarks.Reset();
	SillMarkDoors.Reset();
	SillMarkStates.Reset();

	StairDoors.Reset();
	LatePostedBoards.Reset();
	StairDoorFloors.Reset();
	StairDoorEast.Reset();
	NeonMaterials.Reset();
	NeonMaterialSign.Reset();
	NeonMaterialStrength.Reset();
	NeonLights.Reset();
	NeonLightStrength.Reset();
	NeonLightFloors.Reset();
	NeonFlicker.Reset();
	ExitSignSpots.Reset();
	NeonOutUntil.Reset();
	Lights.Reset();
	LightIntensities.Reset();
	FloorThreeTubeMaterials.Reset();
	FloorAir = nullptr;
	FloorAirFloor = -1;
	FloorLens = nullptr;
	FloorMotes.Reset();
	LineWorkLamp = nullptr;
	LineWorkLampStand.Reset();
	LightFloors.Reset();
	LightLampFactors.Reset();
	FloorLamps.Reset();
	FloorLampsOut.Reset();
	LampBlinks.Reset();
	ExitLights.Reset();
	StairLights.Reset();
	Tints.Reset();
	MazePrints = nullptr;
	MazePrintsRight = nullptr;
	MazeSteps = nullptr;
	MazeLamps.Reset();
	MazeGreen = INDEX_NONE;
	MazeGreenBulb = nullptr;
	MazeDoorPrints = nullptr;
	MazeDoorPrintsRight = nullptr;
	MazeDoorPrintsKey.Reset();
	MazeGreenNote = nullptr;
	MazeFixedGreen = INDEX_NONE;
	MazeMemoNail = nullptr;
	MazeDarkLights.Reset();
	MazeDay = 0;
	MazeTrail.Reset();
	MazeFollowTime = -1.0f;

	const FLinearColor Warm(1.0f, 0.82f, 0.6f);

	AddPostProcess();

	if (IsPreview())
	{
		AddPreviewLighting();
		AddLabel(FTransform(FRotator(0.0f, -90.0f, 0.0f), FVector(700.0f, -520.0f, 470.0f)), TEXT("1F"), 140.0f);
	}

	// --- 1F lobby ---------------------------------------------------------
	// A bounded grade keeps print and material detail readable without changing upstairs rule cues.
	UBoxComponent* LobbyLookBounds = MakeComponent<UBoxComponent>();
	LobbyLookBounds->SetupAttachment(RootComponent);
	LobbyLookBounds->SetRelativeLocation((LobbyMin + LobbyMax) * 0.5f);
	LobbyLookBounds->SetBoxExtent((LobbyMax - LobbyMin) * 0.5f);
	LobbyLookBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LobbyLookBounds->RegisterComponent();
	UPostProcessComponent* LobbyLook = MakeComponent<UPostProcessComponent>();
	LobbyLook->SetupAttachment(LobbyLookBounds);
	LobbyLook->bUnbound = false;
	LobbyLook->Priority = 10.0f;
	LobbyLook->BlendRadius = 45.0f;
	FPostProcessSettings& LobbyGrade = LobbyLook->Settings;
	LobbyGrade.bOverride_FilmGrainIntensity = true;
	LobbyGrade.FilmGrainIntensity = 0.035f;
	LobbyGrade.bOverride_SceneFringeIntensity = true;
	LobbyGrade.SceneFringeIntensity = 0.0f;
	LobbyGrade.bOverride_BloomIntensity = true;
	LobbyGrade.BloomIntensity = 0.03f;
	LobbyGrade.bOverride_BloomThreshold = true;
	LobbyGrade.BloomThreshold = 1.5f;
	LobbyGrade.bOverride_VignetteIntensity = true;
	LobbyGrade.VignetteIntensity = 0.12f;
	// Restrained colour separation for the inhabited-looking ground floor. Keep the player's
	// exposure preference and upstairs' established rule lighting; only the local grade changes.
	LobbyGrade.bOverride_ColorSaturation = true;
	LobbyGrade.ColorSaturation = FVector4(0.91f, 0.91f, 0.91f, 1.0f);
	LobbyGrade.bOverride_ColorContrast = true;
	LobbyGrade.ColorContrast = FVector4(1.02f, 1.02f, 1.02f, 1.0f);
	LobbyGrade.bOverride_ColorGainShadows = true;
	LobbyGrade.ColorGainShadows = FVector4(0.96f, 0.99f, 1.025f, 1.0f);
	LobbyGrade.bOverride_ColorGainHighlights = true;
	LobbyGrade.ColorGainHighlights = FVector4(1.025f, 1.0f, 0.97f, 1.0f);
	LobbyLook->RegisterComponent();

	// Lobby C changes only the ground floor's finish; upstairs keeps its authored rule cues.
	UMaterialInterface* PreviousWall = WallMaterial;
	UMaterialInterface* PreviousFloor = FloorMaterial;
	if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Materials/M_LobbyWorld_Wall"))) WallMaterial = Finish;
	if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Materials/M_LobbyWorld_Floor"))) FloorMaterial = Finish;
	AddLobbyRoom();
	BuildStairFoyer();
	// Authored 12cm stone skirting and a plain plaster junction; separate real geometry,
	// with openings left clear at both exits, the lift and management office.
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbySkirting_E"), FVector::ZeroVector, 0.0f, false);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyCeilingTrim_E"), FVector::ZeroVector, 0.0f, false);
	if (auto* Returns = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftReturns_E"), FVector::ZeroVector, 0.0f, false))
		Returns->SetMaterial(0, WallMaterial);
	// Broad, overlapping fluorescent light: the precise arrangement must remain readable
	// in corners. Exposure and lighting on the rule floors remain unchanged.
	const FLinearColor LobbyFluorescent(1.0f, 0.94f, 0.83f);
	auto AddLobbyFluorescent = [&](const FVector& Position, float Intensity, float Radius, float Yaw = 0.0f)
	{
		// the glow round the housing: a line as long as the tubes, lying along them (a lamp's length runs along its own
		// up axis, so it is pitched over), close under the fixture and too weak to burn a spot into the ceiling
		AddLight(FVector(Position.X, Position.Y, 220.0f), Intensity * LobbyGlowShare, LobbyFluorescent, 170.0f, false);
		UPointLightComponent* Light = Lights.Last();
		Light->SetSourceRadius(2.0f);
		Light->SetSourceLength(110.0f);
		Light->SetRelativeRotation(FRotator(90.0f, Yaw, 0.0f));

		// the tubes' light: a strip the size of the fixture facing the floor. Nothing goes up from it, so the ceiling is
		// lit by what comes back off the floor and walls, evenly, as under a real fixture
		URectLightComponent* Tubes = MakeComponent<URectLightComponent>();
		Tubes->SetupAttachment(Light);
		Tubes->SetRelativeTransform(FTransform(FRotator(-90.0f, Yaw, 0.0f), FVector(Position.X, Position.Y, 227.0f)).GetRelativeTransform(Light->GetRelativeTransform()));
		Tubes->SetIntensityUnits(ELightUnits::Candelas);
		Tubes->SetIntensity(Intensity * LobbyTubeShare);
		Tubes->SetLightColor(LobbyFluorescent);
		Tubes->SetAttenuationRadius(Radius);
		Tubes->SetSourceWidth(14.0f);
		Tubes->SetSourceHeight(116.0f);
		Tubes->SetMobility(EComponentMobility::Movable);
		Tubes->RegisterComponent();
		if (UStaticMeshComponent* Tube = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyFluorescent_E"), FVector(Position.X, Position.Y, 234.5f), Yaw, false))
		{
			// The local point-light approximation must not project its own housing onto the ceiling.
			Tube->SetCastShadow(false);
		}
	};
	AddLobbyFluorescent(FVector(400.0f, 0.0f, 215.0f), 14.0f, 760.0f);
	AddLobbyFluorescent(FVector(1050.0f, 0.0f, 215.0f), 13.0f, 780.0f);
	AddLobbyFluorescent(FVector(125.0f, 320.0f, 215.0f), 8.0f, 590.0f, 90.0f);
	AddLobbyFluorescent(FVector(730.0f, 320.0f, 215.0f), 7.0f, 600.0f);
	AddLobbyFluorescent(FVector(1210.0f, 330.0f, 215.0f), 6.0f, 540.0f);
	AddLobbyFluorescent(FVector(300.0f, -350.0f, 215.0f), 6.0f, 590.0f);

	// mailboxes on the west wall beside the elevator, a bench by the front door: nobody waits here, but it was built as if they would
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyMailBank_D"), FVector(0.0f, 330.0f, 0.0f), 0.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_12_waiting_bench"), FVector(800.0f, -460.0f, 0.0f), 90.0f);
	// Everyday objects with repeated, deliberately precise placement. Clear the walking routes.
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbySortingStand_D"), FVector(0.0f, 155.0f, 0.0f), 0.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyUmbrellaRack_D"), FVector(470.0f, -476.0f, 0.0f), 90.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_09_closed_umbrella"), FVector(535.0f, -460.0f, 0.0f), 0.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_05_entrance_plant"), FVector(1020.0f, 445.0f, 0.0f), 0.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_01_lobby_plant"), FVector(70.0f, -420.0f, 0.0f), 0.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_21_fire_extinguisher"), FVector(1365.0f, 50.0f, 0.0f), 180.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_22_hydrant_box"), FVector(1388.0f, -40.0f, 50.0f), 180.0f);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_23_alarm_bell"), FVector(1390.0f, -40.0f, 175.0f), 180.0f);
	if (UStaticMeshComponent* Mat = AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_20_door_mat"), FVector(300.0f, -420.0f, 0.15f), 90.0f))
	{
		Mat->SetRelativeScale3D(FVector(1.0f, 1.0f, 0.15f));
	}
	AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_UtilityCabinet"), FVector(1380.0f, 450.0f, LobbyMax.Z - 86.0f), 180.0f, false);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyOfficeSign_D"), FVector(1155.0f, -159.5f, 224.0f), 90.0f, false);


	// Quiet office fittings instead of welcome/office neon. The functional exit sign remains.
	const FLinearColor ExitGreen(0.1f, 1.0f, 0.35f);
	// Printed running-person exit pictogram; keep the other floor signs unchanged.
	ExitSignSpots.Add(FTransform(FRotator(0.0f, 180.0f, 0.0f), FVector(1399.0f, 250.0f, 0.0f)));
	if (!AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_LobbyExitPictogram"), FVector(1399.0f, 250.0f, 222.0f), 180.0f, false))
		AddNeon(TEXT("SM_ExitSign"), FVector(1399.0f, 250.0f, 222.0f), 180.0f, ExitGreen, 0.6f, 0.0f);

	// the stairs' rules hang beside their door, read before the first step
	// south of the door: north of it the stairwell's own wall stands 20 into the lobby from y 400 on, and a board there is half inside it
	if (IsPreview())
	{
		AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_StairNoticeSticker"), FVector(1398.0f, 120.0f, 0.0f), 180.0f, false);
	}
	else if (AUnchangedNoticeBoard* StairBoard = SpawnPart<AUnchangedNoticeBoard>(FVector(1398.0f, 120.0f, 0.0f), 180.0f))
	{
		StairBoard->BoardId = TEXT("STAIR_NOTICE");
	}

	// table for the book
	if (!AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyBookTable_C"), FVector(600.0f, -450.0f, 0.0f), 0.0f))
		AddBox(FVector(600.0f, -450.0f, 37.5f), FVector(90.0f, 90.0f, 75.0f), WallMaterial);

	// management office in the south-east corner: nobody works in it, the ledger lies open on the desk
	{
		const float X0 = OfficeMin.X, X1 = LobbyMax.X, Y0 = LobbyMin.Y, Y1 = OfficeMin.Y;
		const float H = LobbyMax.Z;
		AddBox(FVector(X0 - WallThickness * 0.5f, (Y0 + Y1) * 0.5f, H * 0.5f), FVector(WallThickness, Y1 - Y0, H), WallMaterial);
		const float GapMin = 1100.0f, GapMax = 1210.0f;
		AddBox(FVector((X0 - WallThickness + GapMin) * 0.5f, Y1 + WallThickness * 0.5f, H * 0.5f), FVector(GapMin - X0 + WallThickness, WallThickness, H), WallMaterial);
		AddBox(FVector((GapMax + X1) * 0.5f, Y1 + WallThickness * 0.5f, H * 0.5f), FVector(X1 - GapMax, WallThickness, H), WallMaterial);
		AddBox(FVector((GapMin + GapMax) * 0.5f, Y1 + WallThickness * 0.5f, (210.0f + H) * 0.5f), FVector(GapMax - GapMin, WallThickness, H - 210.0f), WallMaterial);
		if (!AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_13_office_desk"), FVector(1250.0f, -430.0f, 0.0f), 90.0f))
		{
			AddBox(FVector(1250.0f, -430.0f, 37.0f), FVector(131.591f, 97.973f, 74.0f), WallMaterial);
		}
		AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_03_filing_cabinet"), FVector(1360.0f, -235.0f, 0.0f), 180.0f);
		AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyDeskItems_D"), FVector(1300.0f, -432.0f, 74.0f), 0.0f, false);
		AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_02_office_bookcase"), FVector(1000.0f, -390.0f, 0.0f), 0.0f);
		AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_04_office_chair"), FVector(1320.0f, -335.0f, 0.0f), -90.0f);
		AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_15_file_cluster"), FVector(1210.0f, -460.0f, 74.0f), 90.0f);
		// Cleaning equipment belongs in the office, never alongside the emergency exit.
		AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_OfficeCleaningCupboard_E"), FVector(952.0f, -242.0f, 0.0f), 0.0f);
		AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_OfficePedalBin_E"), FVector(1165.0f, -408.0f, 0.0f), 180.0f);
		AddLobbyFluorescent(FVector(1200.0f, -340.0f, 215.0f), 8.0f, 440.0f);
	}

	LobbyStart = SpawnPart<APlayerStart>(FVector(400.0f, -150.0f, 100.0f), 90.0f);

	if (auto* Counter = SpawnPart<AUnchangedCargoCounter>(FVector(700.0f, 420.0f, 0.0f), -90.0f)) Counter->SetLabel(TEXT(""));

	if (AUnchangedNoticeBoard* Board = SpawnPart<AUnchangedNoticeBoard>(FVector(300.0f, 498.0f, 0.0f), -90.0f))
	{
		Board->BoardId = TEXT("F1_BOARD");
		Board->SetLabel(TEXT(""));
	}
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyNoticeFrame_C"), FVector(300.0f, 495.7f, 160.0f), -90.0f, false);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyNotices_D"), FVector(300.0f, 491.5f, 160.0f), -90.0f, false);
	AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyNoticeHeader_D"), FVector(300.0f, 493.0f, 210.0f), -90.0f, false);

	// on the floor under the office's notice board: whoever picks it up has the notice in front of them once more
	SpawnPart<AUnchangedRecoveredBook>(FVector(300.0f, 462.0f, LobbyMin.Z), 70.0f);

	if (AUnchangedLedger* Ledger = SpawnPart<AUnchangedLedger>(FVector(1250.0f, -430.0f, 75.0f), 90.0f, TEXT("LEDGER")))
	{
		Ledger->SetEvidenceId(UUnchangedDeliverySubsystem::LedgerId);
		Ledger->SetLabel(TEXT(""));
		// from day 15 the team's line is written at the foot of the right-hand page where the delivery line is. Measured
		// on the open book itself (its art), which the reader faces from the office's open side (+Y)
		FBox Book(ForceInit);
		TInlineComponentArray<UStaticMeshComponent*> BookParts(Ledger);
		for (const UStaticMeshComponent* Part : BookParts)
		{
			if (Part && Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().Contains(TEXT("Ledger")))
			{
				Book += Part->Bounds.GetBox();
			}
		}
		if (!Book.IsValid)
		{
			Book = Ledger->GetComponentsBoundingBox(true);
		}
		const FVector TowardReader = GetActorTransform().TransformVectorNoScale(FVector(0.0f, 1.0f, 0.0f));
		const FVector ReaderRight = FVector::CrossProduct(FVector::UpVector, TowardReader).GetSafeNormal() * -1.0f;
		{
			const int32 Line = 0;
			const FVector Centre = Book.GetCenter();
			// the art's box takes in the binders standing on the desk too: the page is a book's thickness over the desk
			const FVector OnPage = FVector(Centre.X, Centre.Y, Book.Min.Z + 4.5f) + ReaderRight * 9.0f + TowardReader * 4.0f;
			FActorSpawnParameters Params;
			Params.Owner = this;
			// it lies in the book's own box
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AUnchangedLedgerLine* Written = GetWorld()->SpawnActor<AUnchangedLedgerLine>(OnPage, Ledger->GetActorRotation(), Params))
			{
				Written->Line = Line;
				Written->LayOnPage(TowardReader);
				Written->AttachToActor(Ledger, FAttachmentTransformRules::KeepWorldTransform);
				UE_LOG(LogProjectUnchanged, Log, TEXT("Ledger line %d at %s (book %s)"), Line, *OnPage.ToString(), *Book.ToString());
			}
		}
	}
	// the front door on the south wall, away from the stair door on the east wall
	if (IsPreview())
		AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_LobbyEntrance_Approved"), FVector(300.0f, -498.0f, 0.0f), 90.0f, false);
	else
		SpawnPart<AUnchangedExitDoor>(FVector(300.0f, -498.0f, 0.0f), 90.0f);

	// Approved text-free common entrance: actual depth is visible through the glass.
	// This closed exterior dressing is not a new playable area; TryExit remains the transition.
	AddArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Entrance_ExteriorDepth"), FVector(300.0f, -498.0f, 0.0f), 90.0f, false);
	AddLight(FVector(225.0f, -918.0f, 245.0f), 4.0f, FLinearColor(0.76f, 0.80f, 0.83f), 430.0f, true);
	AddLight(FVector(335.0f, -610.0f, 215.0f), 1.5f, FLinearColor(0.76f, 0.72f, 0.60f), 270.0f, true);

	WallMaterial = PreviousWall;
	FloorMaterial = PreviousFloor;

	// --- delivery floors -----------------------------------------------------

	BuildFloor(2, true);
	BuildFloor(3, false);
	BuildFloor(4, false);
	BuildFloor(5, false);
	BuildFloor(6, false);
	BuildMazeFloor(UnchangedMaze::FirstFloor);
	BuildMazeFloor(UnchangedMaze::LastFloor);
	BuildFloodedFloor(FloodedFloor);
	BuildFloodedFloor(DeepFloor);
	// floor 9: floor 2's plan again, above the alleys
	BuildFloor(9, false);
	{
		const struct { const TCHAR* Id; FVector Location; float Yaw; } Floor9Notes[] =
		{
			{ TEXT("EV-9-N1"), FVector(650.0f, -1598.0f, 0.0f), 90.0f },   // where floor 2's first note hangs: on photographing twice
			// where it always hung, by the stair door (on the door's wall, face at y 390): on walking with the camera up
			{ TEXT("EV-9-N2"), FVector(1500.0f, 388.0f, 0.0f), -90.0f },
		};
		for (const auto& Spot : Floor9Notes)
		{
			if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(Spot.Location + FloorDeck(9), Spot.Yaw, Spot.Id))
			{
				Note->SetEvidenceId(Spot.Id);
			}
		}
	}

	// floor 10: the blockout of the one corridor. No cargo goes there yet, so no day's elevator stops at it
	BuildLineFloor(LineFloor);

	// an ordinary notice to residents, in both stairwells at floor 5's landing: whichever stairs are climbed, it is passed
	const auto FinishStairNotice = [](AUnchangedNoticeBoard* Notice)
	{
		if (UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Stairs/Materials/M_Stair_Notice5.M_Stair_Notice5")))
		{
			Notice->SetVisualArt(TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_StairNoticeSticker"), FVector::ZeroVector);
			if (UStaticMeshComponent* Art = Notice->GetArtComponent()) Art->SetMaterial(0, Print);
		}
	};
	if (AUnchangedNoticeBoard* Notice = SpawnPart<AUnchangedNoticeBoard>(FVector(StairLane(false, false) + StairFlightWidth * 0.5f - 2.0f, Stairwell.Y0 * Cell + StairLanding * 0.5f, 0.0f) + FloorUp(FloodedFloor), 180.0f))
	{
		Notice->BoardId = TEXT("STAIR5_NOTICE");
		FinishStairNotice(Notice);
		LatePostedBoards.Add(Notice);
	}
	if (AUnchangedNoticeBoard* Notice = SpawnPart<AUnchangedNoticeBoard>(FVector(EastStairwell.X0 * Cell + StairLanding * 0.5f, StairLane(true, false) + StairFlightWidth * 0.5f - 2.0f, 0.0f) + FloorUp(FloodedFloor), -90.0f))
	{
		Notice->BoardId = TEXT("STAIR5_NOTICE");
		FinishStairNotice(Notice);
		LatePostedBoards.Add(Notice);
	}
	RefreshStairDoors();

	// explorer notes hang beside the door they talk about: floor 2 teaches, so a clue is found on the way to its delivery.
	// they stay hidden until their day
	if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(FVector(650.0f, -1598.0f, 0.0f) + FloorUp(2), 90.0f, TEXT("EV-2-N1")))
	{
		Note->SetEvidenceId(TEXT("EV-2-N1"));
	}
	if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(FVector(650.0f, 1598.0f, 0.0f) + FloorUp(2), -90.0f, TEXT("EV-2-N2")))
	{
		Note->SetEvidenceId(TEXT("EV-2-N2"));
	}
	if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(FVector(2550.0f, -1598.0f, 0.0f) + FloorUp(2), 90.0f, TEXT("EV-2-N3")))
	{
		Note->SetEvidenceId(TEXT("EV-2-N3"));
	}
	// floor 3 is visited twice: day 3's notes are taken along that evening, day 4 brings new ones
	const struct { const TCHAR* Id; FVector Location; float Yaw; } Floor3Notes[] =
	{
		{ TEXT("EV-3-N1"), FVector(850.0f, 98.0f, 0.0f), -90.0f },
		// About 301's wet mat, on the wing's wall five metres short of it: beside the door it could only be read from the mat
		{ TEXT("EV-3-N2"), FVector(198.0f, 1050.0f, 0.0f), 180.0f },
		{ TEXT("EV-3-N4"), FVector(2200.0f, 98.0f, 0.0f), -90.0f },      // on the way out of the elevators
		{ TEXT("EV-3-N5"), FVector(1160.0f, 98.0f, 0.0f), -90.0f },     // between the board and the plan, from the first visit: the photo that was never stuck under it
	};
	for (const auto& Spot : Floor3Notes)
	{
		if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(Spot.Location + FloorUp(3), Spot.Yaw, Spot.Id))
		{
			Note->SetEvidenceId(Spot.Id);
		}
	}

	// floor 3's thing doesn't understand writing yet, so the pieces end up wherever it dropped them.
	// EV-3-T1 carries the rule about lit doors and lies on the way out of the elevator, so it is seen before the first delivery
	const struct { const TCHAR* Id; FVector Location; float Yaw; } TornPages[] =
	{
		{ TEXT("EV-3-T1"), FVector(1470.0f, -320.0f, 0.0f), 25.0f },
		{ TEXT("EV-3-T2"), FVector(3120.0f, -40.0f, 0.0f), 70.0f },
		{ TEXT("EV-3-T3"), FVector(140.0f, -1530.0f, 0.0f), 200.0f },
		{ TEXT("EV-3-T4"), FVector(70.0f, 30.0f, 0.0f), 310.0f },
		{ TEXT("EV-3-T5"), FVector(3060.0f, 1530.0f, 0.0f), 140.0f },
		// The report on the pages turning behind 302 and 304, torn in two. The upper piece lies on the bar before the west
		// wing on day 3; the lower one is dropped by the board overnight and lies there on day 4, on the way to those doors
		{ TEXT("EV-3-N3"), FVector(700.0f, 40.0f, 0.0f), 35.0f },
		{ TEXT("EV-3-T6"), FVector(900.0f, -40.0f, 0.0f), 160.0f },
	};
	for (const auto& Page : TornPages)
	{
		if (AUnchangedTornPage* Torn = SpawnPart<AUnchangedTornPage>(Page.Location + FloorUp(3), Page.Yaw, Page.Id))
		{
			Torn->SetEvidenceId(Page.Id);
		}
	}

	// --- floor 4: the plan is off by one door ---------------------------------

	// a door on the bar, where no floor has flats; the evacuation plan doesn't show it
	if (IsPreview())
	{
		// the viewport's picture of it: the floor's finished door, its plate a hand lower than the others'
		const FVector At = FVector(550.0f, 98.0f, 0.0f) + FloorUp(4);
		const FRotator Turn(0.0f, -90.0f, 0.0f);
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Door_Mechanical"), At, -90.0f, false);
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_DoorFrame"), At, -90.0f, false);
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"), At + Turn.RotateVector(FVector(5.1f, 0, 160)), -90.0f, false);
		AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Doorbell"), At + Turn.RotateVector(FVector(-1, -65, 135)), -90.0f, false);
		AddLabel(FTransform(Turn, At + Turn.RotateVector(FVector(6.2f, 0, 160))), TEXT("410"), 6.5f);
	}
	else if (AUnchangedDeliveryDoor* Door = SpawnPart<AUnchangedDeliveryDoor>(FVector(550.0f, 98.0f, 0.0f) + FloorUp(4), -90.0f, TEXT("410")))
	{
		Door->DoorId = TEXT("F4_X");
		Door->SetLabel(TEXT("410"));
		// the same finished door as the floor's flats (it was still the old placeholder box)
		Door->ConfigureFloorTwoDoor(false);
		Door->ConfigureFloorThreeFinish();
	}

	const struct { const TCHAR* Id; FVector Location; float Yaw; } Floor4Notes[] =
	{
		{ TEXT("EV-4-N1"), FVector(1160.0f, 98.0f, 0.0f), -90.0f },     // between the board and the plan
		{ TEXT("EV-4-N2"), FVector(2.0f, 300.0f, 0.0f), 0.0f },         // west wing, by 403 and its shoes
		{ TEXT("EV-4-N3"), FVector(2600.0f, -98.0f, 0.0f), 90.0f },     // day 6, far side of the bar
		{ TEXT("EV-4-N4"), FVector(300.0f, -98.0f, 0.0f), 90.0f },      // west end of the bar: the lamps over the doors
		{ TEXT("EV-4-N5"), FVector(2.0f, -300.0f, 0.0f), 0.0f },        // day 6, west wing: the box with no number
		{ TEXT("EV-4-N6"), FVector(3198.0f, 700.0f, 0.0f), 180.0f },    // east wing, on the way to 406 and its empty plate
		{ TEXT("EV-4-N7"), FVector(2200.0f, 98.0f, 0.0f), -90.0f },     // on the bar, out of the elevator hall: the steps that stopped sounding
	};
	for (const auto& Spot : Floor4Notes)
	{
		if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(Spot.Location + FloorUp(4), Spot.Yaw, Spot.Id))
		{
			Note->SetEvidenceId(Spot.Id);
		}
	}

	// floor 4 still erases at random, like floor 3
	const struct { const TCHAR* Id; FVector Location; float Yaw; } Floor4Pages[] =
	{
		{ TEXT("EV-4-T4"), FVector(2000.0f, 40.0f, 0.0f), 80.0f },      // the blinking lamps: top half on the bar,
		{ TEXT("EV-4-T5"), FVector(120.0f, -1450.0f, 0.0f), 160.0f },   // bottom half at the far end of the west wing
	};
	for (const auto& Page : Floor4Pages)
	{
		if (AUnchangedTornPage* Torn = SpawnPart<AUnchangedTornPage>(Page.Location + FloorUp(4), Page.Yaw, Page.Id))
		{
			Torn->SetEvidenceId(Page.Id);
		}
	}

	// --- floor 5: the water ---------------------------------------------------

	// high on the wall, well clear of the water
	const struct { const TCHAR* Id; FVector Location; float Yaw; } Floor5Notes[] =
	{
		{ TEXT("EV-5-N1"), FVector(1160.0f, 98.0f, 0.0f), -90.0f },     // between the board and the plan
		{ TEXT("EV-5-N2"), FVector(500.0f, 1598.0f, 0.0f), -90.0f },    // north-west tip, by 502 and its ripples
		{ TEXT("EV-5-N3"), FVector(2600.0f, -98.0f, 0.0f), 90.0f },     // far side of the bar, on the way in from the east stairs
		{ TEXT("EV-5-N5"), FVector(3198.0f, -700.0f, 0.0f), 180.0f },   // east wing, on the way to 509: three workers on one sheet
		{ TEXT("EV-5-N6"), FVector(860.0f, 98.0f, 0.0f), -90.0f },      // beside the board, before the sheet of paper on the water is reached
		{ TEXT("EV-5-N7"), FVector(2000.0f, 98.0f, 0.0f), -90.0f },     // day 8, the company's case sheet
		{ TEXT("EV-5-N8"), FVector(3198.0f, 1200.0f, 0.0f), 180.0f },   // day 8, east wing on the way to 506 and its two stands: two photos
		{ TEXT("EV-5-N9"), FVector(740.0f, 98.0f, 0.0f), -90.0f },      // west of the board: 09조's records were not torn here, and sheets the team never hung are on the walls
		// What the thing on this floor hung itself, in the shape of our reports. It moves whole lines and does not know which
		// belong together: a report made of floor 3's lines, and beside the company's case sheet one line of it five times
		{ TEXT("EV-5-C2"), FVector(2300.0f, -98.0f, 0.0f), 90.0f },     // day 8, on the bar after where 10조's report hung, on the way in from the east stairs
		// 11조's report of a sheet signed by a team that never came this high: the day before the sheets themselves turn up
		{ TEXT("EV-5-N10"), FVector(3198.0f, -350.0f, 0.0f), 180.0f },
		// day 8, west wing: another report it put together, of floor 4's lines about shoes, on a floor that stands in water
		{ TEXT("EV-5-C4"), FVector(198.0f, 600.0f, 0.0f), 180.0f },
		{ TEXT("EV-5-C3"), FVector(2120.0f, 98.0f, 0.0f), -90.0f },     // day 8, beside where the case sheet hung that it took its line from
		// east of the plan and of the stair lobby's opening (x 1400 to 1800 has no wall: at 1600 it hung in the air)
		{ TEXT("EV-5-N11"), FVector(1880.0f, 98.0f, 0.0f), -90.0f },    // 09조's second hidden sheet, the board's fourth line in the words it wrote twice
	};
	for (const auto& Spot : Floor5Notes)
	{
		if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(Spot.Location + FloorDeck(FloodedFloor), Spot.Yaw, Spot.Id))
		{
			Note->SetEvidenceId(Spot.Id);
		}
	}

	// A dozen sheets in two rows on the west wing's wall, each with the first line of 09조's report and nothing else, some
	// hung askew: it knows that we stick paper on walls and not what the paper is for. All twelve are one record
	for (int32 i = 0; i < 12; ++i)
	{
		const float Tilts[] = { -4.0f, 3.0f, 0.0f, 9.0f, -2.0f, 5.0f, 2.0f, -7.0f, 0.0f, 4.0f, -3.0f, 11.0f };
		const FVector Spot(2.0f, -815.0f + 46.0f * (i % 6), i < 6 ? 18.0f : -18.0f);
		if (AUnchangedExplorerNote* Sheet = SpawnPart<AUnchangedExplorerNote>(Spot + FloorDeck(FloodedFloor), 0.0f, TEXT("EV-5-C1")))
		{
			Sheet->SetEvidenceId(TEXT("EV-5-C1"));
			Sheet->AddActorLocalRotation(FRotator(0.0f, 0.0f, Tilts[i]));
		}
	}

	// --- floor 6: everything twice, one of each in the wrong place ---------------

	// What the thing on this floor copied hangs on the wall like the rest, and the water does not show it: the water's
	// mirror camera draws every part of the corridor, so these are kept out of its picture one by one
	const auto KeepOutOfWater = [](AActor* Copied)
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(Copied);
		for (UPrimitiveComponent* Part : Parts)
		{
			Part->bHiddenInSceneCapture = true;
			Part->MarkRenderStateDirty();
		}
	};

	// a second board beside the office's, at the same height; nothing shows under it in the water
	if (AUnchangedNoticeBoard* Copy = SpawnPart<AUnchangedNoticeBoard>(FVector(780.0f, 98.0f, 0.0f) + FloorDeck(DeepFloor), -90.0f))
	{
		Copy->BoardId = TEXT("F6_BOARD2");
		Copy->ConfigureFloorSixBoard();
		KeepOutOfWater(Copy);
	}

	// a tenth door on the bar with 605's number; its plate hangs beside it
	if (AUnchangedDeliveryDoor* Door = SpawnPart<AUnchangedDeliveryDoor>(FVector(2700.0f, -98.0f, 0.0f) + FloorDeck(DeepFloor), 90.0f, TEXT("605")))
	{
		Door->DoorId = TEXT("F6_X");
		Door->SetLabel(TEXT("605"));
		Door->ConfigureFloorTwoDoor(false, false);
		// the copied door, like the copied board: not in the water
		KeepOutOfWater(Door);
	}

	// floor 4: the shoe missing from a door each day lies on the bar, askew, toe to the wall
	const struct { const TCHAR* DoorId; FVector Location; float Yaw; } StrayShoes[] =
	{
		{ TEXT("F4_401"), FVector(700.0f, -62.0f, 0.0f), 115.0f },
		{ TEXT("F4_402"), FVector(1900.0f, -62.0f, 0.0f), 70.0f },
	};
	for (const auto& Spot : StrayShoes)
	{
		if (AUnchangedStrayShoe* Shoe = SpawnPart<AUnchangedStrayShoe>(Spot.Location + FloorUp(4), Spot.Yaw))
		{
			Shoe->DoorId = Spot.DoorId;
			Shoe->SetSplitShoeArt();
		}
	}

	const struct { const TCHAR* Id; FVector Location; float Yaw; } Floor6Notes[] =
	{
		{ TEXT("EV-6-N1"), FVector(890.0f, 98.0f, 0.0f), -90.0f },       // between the two boards: six lines out of order
		{ TEXT("EV-6-N2"), FVector(2.0f, 200.0f, 0.0f), 0.0f },          // west wing by 603: the two shelves,
		{ TEXT("EV-6-N2B"), FVector(2.0f, 260.0f, 0.0f), 0.0f },         // and the same sheet saying the opposite
		{ TEXT("EV-6-N3"), FVector(2300.0f, 98.0f, 0.0f), -90.0f },      // on the bar, before the tenth door: two 605s,
		{ TEXT("EV-6-N4"), FVector(1160.0f, 98.0f, 0.0f), -90.0f },      // by the plan: 10조 on the box whose waybill has its boxes swapped,
		// the stair lobby's north wall is the stair door's, which stands on the cell line (its face at y 390, not 400):
		// at y 398 these hung inside it. West of the door (x 1645 to 1755), inside the lobby (x 1400 on)
		{ TEXT("EV-6-N5"), FVector(1500.0f, 388.0f, 0.0f), -90.0f },     // day 10, stair lobby: the flower on 604's shelf,
		{ TEXT("EV-6-N5B"), FVector(1440.0f, 388.0f, 0.0f), -90.0f },
		// 13조 on its way up: how many of them there were, for floor 7 to be read against
		{ TEXT("EV-6-N9"), FVector(1580.0f, 388.0f, 0.0f), -90.0f },
		{ TEXT("EV-6-N6"), FVector(3198.0f, 500.0f, 0.0f), 180.0f },     // east wing: the reflection that walked off,
		// Not pairs. A report from floor 5 copied onto this floor's wall, where what it speaks of does not happen; 12조's
		// entry on what following it cost; and from day 10 a sheet on its own that says the opposite of the office's board
		{ TEXT("EV-6-C1"), FVector(2.0f, -300.0f, 0.0f), 0.0f },
		{ TEXT("EV-6-N7"), FVector(3198.0f, -500.0f, 0.0f), 180.0f },
		{ TEXT("EV-6-C2"), FVector(2200.0f, -98.0f, 0.0f), 90.0f },
	};
	for (const auto& Spot : Floor6Notes)
	{
		if (AUnchangedExplorerNote* Note = SpawnPart<AUnchangedExplorerNote>(Spot.Location + FloorDeck(DeepFloor), Spot.Yaw, Spot.Id))
		{
			Note->SetEvidenceId(Spot.Id);
			// the sheets whose number ends in B, and the ones numbered C, are what the thing hung: "이 종이는 물에 비치지 않는다"
			if (FString(Spot.Id).EndsWith(TEXT("B")) || FString(Spot.Id).StartsWith(TEXT("EV-6-C")))
			{
				KeepOutOfWater(Note);
			}
		}
	}

	// --- lobby elevator ------------------------------------------------------

	// a 2m car against the west wall, the same size as the cabin cells upstairs; its doors face the lobby
	{
		UMaterialInterface* SavedWall = WallMaterial;
		if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Materials/M_LobbyWorld_Wall"))) WallMaterial = Finish;
		const float Height = LobbyMax.Z;
		for (const float Side : { -1.0f, 1.0f })
		{
			AddBox(FVector(105.0f, Side * (Cell + WallThickness * 0.5f), Height * 0.5f), FVector(210.0f, WallThickness, Height), WallMaterial);
		}
		AddDoorway(-1, 1, 2, Height, FVector::ZeroVector, false);
		// Each cabin now lights its own interior from its modelled ceiling diffuser.

		if (AUnchangedElevatorCabin* Cabin = SpawnPart<AUnchangedElevatorCabin>(FVector(Cell, 0.0f, 0.0f), 0.0f, TEXT("Elevator")))
		{
			Cabin->Setup(1, 0);
		}
		WallMaterial = SavedWall;
	}
}

#undef LOCTEXT_NAMESPACE
