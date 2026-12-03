// ProjectUnchanged - things only a flooded floor has

#include "UnchangedWaterProps.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/TextRenderComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "Unchanged"

AUnchangedReflectedBoard::AUnchangedReflectedBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	// every frame: the place to aim at follows the eye, as the reflection does
	PrimaryActorTick.TickInterval = 0.0f;

	// The water shows the board itself now (UnchangedWaterMirror), so nothing is drawn here: a sheet lying in the water
	// under a board the water already reflects read as a second board. What is left is the place to aim at. A fixed
	// patch of water was never where the reflection is: that moves with the eye, close to the wall's foot from afar
	// and halfway out from close by. Tick lays the patch over the reflection as the player sees it
	SetBox(FVector(160.0f, 150.0f, 0.6f), FLinearColor(0.5f, 0.56f, 0.52f));
	Mesh->SetVisibility(false);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("ReflectedBoardName", "물에 비친 게시판");
}

void AUnchangedReflectedBoard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Delivery || !Pawn)
	{
		return;
	}

	// it rides just under the water as the water rises and falls
	FVector Location = GetActorLocation();
	Location.Z = FloorZ + Delivery->GetWaterHeight(FloorId) - 1.2f;

	// and lies under the reflection as this eye sees it: the board's four edges seen on the water, plus a hand around
	if (const AUnchangedInteractable* Board = FindRealBoard())
	{
		const FVector Centre = Board->GetPhotoPoint();
		const FVector Across = Board->GetActorRightVector() * BoardHalfWidth;
		const FVector Upward(0.0f, 0.0f, BoardHalfHeight);
		FVector Seen[4];
		if (SeenOnWater(Centre + Upward, Seen[0]) && SeenOnWater(Centre - Upward, Seen[1])
			&& SeenOnWater(Centre + Across, Seen[2]) && SeenOnWater(Centre - Across, Seen[3]))
		{
			FVector Middle;
			SeenOnWater(Centre, Middle);
			Location.X = Middle.X;
			Location.Y = Middle.Y;
			// measured in the actor's own axes, which is how the box is scaled
			const FQuat Turn = GetActorQuat();
			FBox Span(ForceInit);
			for (const FVector& P : Seen) Span += Turn.UnrotateVector(P - Middle);
			const FVector Size = Span.GetSize();
			Mesh->SetRelativeScale3D(FVector(FMath::Max(Size.X + 2.0f * AimMargin, 40.0f), FMath::Max(Size.Y + 2.0f * AimMargin, 40.0f), 0.6f) / 100.0f);
		}
	}
	SetActorLocation(Location);

	// every step sends rings across it
	StillFor = Pawn->GetVelocity().Size2D() > 8.0f ? 0.0f : StillFor + DeltaSeconds;
}

FText AUnchangedReflectedBoard::GetPrompt(const APlayerController* PC) const
{
	return IsCalm()
		? LOCTEXT("ReflectedBoardPrompt", "E 물에 비친 게시판 읽기  ·  C 카메라로 촬영")
		: LOCTEXT("ReflectedBoardBlurred", "물결에 글자가 흐려진다. 가만히 서 있으면 잔잔해진다");
}

void AUnchangedReflectedBoard::Interact(EUnchangedInput Input, APlayerController* PC)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC);
	if (!Delivery || !Player || Input != EUnchangedInput::Primary || !IsCalm())
	{
		return;
	}
	if (const FName Record = Delivery->ResolveBoard(BoardId); !Record.IsNone())
	{
		Player->OpenDocument(Record);
	}
}

const AUnchangedInteractable* AUnchangedReflectedBoard::FindRealBoard() const
{
	if (!RealBoard.IsValid())
	{
		FString Id = BoardId.ToString();
		if (!Id.RemoveFromStart(TEXT("MIRROR")))
		{
			return nullptr;
		}
		const FName Wall(*(TEXT("F") + Id));
		for (TActorIterator<AUnchangedNoticeBoard> It(GetWorld()); It; ++It)
		{
			if (It->BoardId == Wall)
			{
				RealBoard = *It;
				break;
			}
		}
	}
	return RealBoard.Get();
}

bool AUnchangedReflectedBoard::SeenOnWater(const FVector& WallPoint, FVector& OutOnWater) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Delivery || !PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const float Surface = FloorZ + Delivery->GetWaterHeight(FloorId);
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Under(WallPoint.X, WallPoint.Y, 2.0f * Surface - WallPoint.Z);
	if (Eye.Z <= Surface + 1.0f || Under.Z >= Surface)
	{
		return false;
	}
	OutOnWater = Eye + (Under - Eye) * ((Surface - Eye.Z) / (Under.Z - Eye.Z));
	return true;
}

FVector AUnchangedReflectedBoard::GetPhotoPoint() const
{
	// the middle of the reflection as the camera sees it this very frame, not where Tick last put the patch
	FVector OnWater;
	if (const AUnchangedInteractable* Board = FindRealBoard(); Board && SeenOnWater(Board->GetPhotoPoint(), OnWater))
	{
		return OnWater;
	}
	return Super::GetPhotoPoint();
}

void AUnchangedReflectedBoard::OnPhotographed(APlayerController* PC)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->PhotographBoard(UUnchangedDeliverySubsystem::GetPlayerId(PC), BoardId);
	}
}

// ---------------------------------------------------------------------------

AUnchangedCargoStand::AUnchangedCargoStand()
{
	SetBox(FVector(DepthCm, WidthCm, 28.0f), FLinearColor(0.33f, 0.34f, 0.33f));
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("CargoStandName", "받침");

	// a parcel's size, the same cube as the stand; drawn by the water's mirror camera and nowhere else
	MirroredBox = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MirroredBox"));
	MirroredBox->SetupAttachment(RootComponent);
	MirroredBox->SetStaticMesh(Mesh->GetStaticMesh());
	MirroredBox->SetMaterial(0, Mesh->GetMaterial(0));
	MirroredBox->SetRelativeScale3D(FVector(32.0f, 36.0f, 26.0f) / 100.0f);
	MirroredBox->SetRelativeLocation(FVector(0.0f, 0.0f, TopCm + 13.0f));
	MirroredBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MirroredBox->bVisibleInSceneCaptureOnly = true;
	MirroredBox->SetVisibility(false);
}

void AUnchangedCargoStand::SetHeight(float HeightCm)
{
	Mesh->SetRelativeScale3D(FVector(DepthCm, WidthCm, HeightCm) / 100.0f);
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, HeightCm * 0.5f));
	TopCm = HeightCm;
	MirroredBox->SetRelativeLocation(FVector(0.0f, 0.0f, TopCm + 13.0f));
}

void AUnchangedCargoStand::ConfigureFloorFiveVisual()
{
	const TCHAR* Path = TopCm < 30.0f
		? TEXT("/Game/Unchanged/Art/Floor05/Meshes/SM_F5_Stand_Low_V3")
		: TEXT("/Game/Unchanged/Art/Floor05/Meshes/SM_F5_Stand_High_V3");
	SetVisualArt(Path, FVector::ZeroVector);
	if (Art)
	{
		const float SourceHeight = TopCm < 30.0f ? 23.0f : 38.0f;
		Art->SetRelativeScale3D(FVector(1.0f, 1.0f, TopCm / SourceHeight));
	}
}

void AUnchangedCargoStand::BeginPlay()
{
	Super::BeginPlay();
	// the same parcel as one set down at a door (the paid parcel art keeps the engine cube's bounds, so the scale holds):
	// a plain tinted cube was lost in the moving reflection, read as part of the stand or the wall (12-02)
	if (UStaticMesh* Parcel = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_17_parcel_standard")))
	{
		MirroredBox->SetStaticMesh(Parcel);
		MirroredBox->EmptyOverrideMaterials();
	}
	else if (UMaterialInstanceDynamic* MID = MirroredBox->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.72f, 0.5f));
	}
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		MirroredStateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedCargoStand::RefreshMirroredBox);
	}
	RefreshMirroredBox();
}

void AUnchangedCargoStand::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->OnStateChanged.Remove(MirroredStateHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AUnchangedCargoStand::RefreshMirroredBox()
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	MirroredBox->SetVisibility(Delivery && Delivery->IsMirroredBoxDoor(DoorId));
}

FText AUnchangedCargoStand::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->IsCarryingFor(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId)
		? LOCTEXT("CargoStandPromptCargo", "E 조사  ·  F 화물 두기")
		: LOCTEXT("CargoStandPrompt", "E 조사");
}

void AUnchangedCargoStand::Interact(EUnchangedInput Input, APlayerController* PC)
{
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (!Delivery)
	{
		return;
	}
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	if (Input == EUnchangedInput::Primary)
	{
		Delivery->ShowFieldNote(PlayerId, FText::FromString(Delivery->DescribeStand(DoorId)));
	}
	else if (Input == EUnchangedInput::Place)
	{
		// the same as setting cargo down at a door on a dry floor: every rule of the floor is judged here
		Delivery->DeliverToDoor(PlayerId, DoorId);
	}
}

// ---------------------------------------------------------------------------

AUnchangedFakeSill::AUnchangedFakeSill()
{
	// the real stand's footprint, and taller than any real one
	SetBox(FVector(AUnchangedCargoStand::DepthCm, AUnchangedCargoStand::WidthCm, 48.0f), FLinearColor(0.33f, 0.34f, 0.33f));
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("FakeSillName", "받침");
}

void AUnchangedFakeSill::ConfigureFloorFiveVisual()
{
	SetVisualArt(TEXT("/Game/Unchanged/Art/Floor05/Meshes/SM_F5_Stand_High_V3"), FVector::ZeroVector);
	if (Art) Art->SetRelativeScale3D(FVector(1.0f, 1.0f, 48.0f / 38.0f));
}

void AUnchangedFakeSill::MakeShelf()
{
	bShelf = true;
	Mesh->SetRelativeScale3D(FVector(0.28f, 0.44f, 0.04f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 44.0f));
	SetVisualArt(TEXT("/Game/Unchanged/Art/Floor06/Meshes/SM_F6_WallShelf"), FVector(0.0f, 0.0f, 44.0f));
	DisplayName = LOCTEXT("FakeShelfName", "선반");
}

void AUnchangedFakeSill::BeginPlay()
{
	Super::BeginPlay();

	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedFakeSill::RefreshVisibility);
	}
	RefreshVisibility();
}

void AUnchangedFakeSill::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->OnStateChanged.Remove(StateHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool AUnchangedFakeSill::IsInteractable() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->HasFakeSill(DoorId);
}

void AUnchangedFakeSill::RefreshVisibility()
{
	const bool bVisible = IsInteractable();
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}

FText AUnchangedFakeSill::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->IsCarryingFor(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId)
		? LOCTEXT("FakeSillPromptCargo", "E 조사  ·  F 화물 두기")
		: LOCTEXT("FakeSillPrompt", "E 조사");
}

void AUnchangedFakeSill::Interact(EUnchangedInput Input, APlayerController* PC)
{
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (!Delivery)
	{
		return;
	}
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	if (Input == EUnchangedInput::Primary)
	{
		Delivery->ShowFieldNote(PlayerId, bShelf
			? LOCTEXT("FakeShelfLook", "선반이 하나 더 있다. 무릎 높이에 달려 있어서 물이 차면 잠긴다.")
			: LOCTEXT("FakeSillLook", "문 옆에 받침이 하나 더 있다. 반대편 것보다 높아서 물에 잠기지 않는다. 윗면에 선이 없다."));
	}
	else if (Input == EUnchangedInput::Place)
	{
		Delivery->PlaceOnFakeSill(PlayerId, DoorId);
	}
}

// ---------------------------------------------------------------------------

AUnchangedShelfFlower::AUnchangedShelfFlower()
{
	// What is aimed at: a box a little larger than the flower, lying on the shelf's top and never drawn. It reaches from
	// the shelf's far end to just short of where the box goes, so the flower is aimed at on purpose or not at all;
	// nobody walks into it, and it is not in the way of the door, which is what takes the cargo
	SetBox(FVector(30.0f, 14.0f, 12.0f), FLinearColor::White);
	Mesh->SetVisibility(false);
	Mesh->SetCastShadow(false);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("ShelfFlowerName", "꽃 한 송이");

	// The same flower as the first of the ones the worker carries, the red one in the corner of the screen: its own model,
	// laid down along the shelf's depth with the head toward the corridor. BeginPlay sizes and places it from the model's
	// bounds
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LifeFlower(TEXT("/Game/Unchanged/Characters/FieldAgent/Equipment/Meshes/SM_LifeFlower01_Tripo.SM_LifeFlower01_Tripo"));
	Flower = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flower"));
	Flower->SetupAttachment(Root);
	if (LifeFlower.Succeeded())
	{
		Flower->SetStaticMesh(LifeFlower.Object);
	}
	Flower->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flower->SetCanEverAffectNavigation(false);

	// The water does not show it, like the second board and the copied sheets on this floor (UnchangedVilla.cpp,
	// KeepOutOfWater): the shelf and the box beside it are in the water's picture, and the flower is not
	for (UPrimitiveComponent* Part : TArray<UPrimitiveComponent*>{ Mesh, Flower })
	{
		Part->bHiddenInSceneCapture = true;
	}
}

void AUnchangedShelfFlower::BeginPlay()
{
	Super::BeginPlay();

	// The model stands upright (z) about its own pivot. Laid down: a quarter turn that sends its top toward the corridor
	// (+x), scaled to 20 cm from stem to head, its middle over the aiming box and its underside on the shelf
	if (const UStaticMesh* Model = Flower->GetStaticMesh())
	{
		const FBox Box = Model->GetBoundingBox();
		const FVector Size = Box.GetSize();
		const float Scale = Size.Z > KINDA_SMALL_NUMBER ? FlowerLengthCm / Size.Z : 1.0f;
		const FRotator Lying(-90.0f, 0.0f, 0.0f);
		const FVector Middle = Lying.RotateVector(Box.GetCenter() * Scale);
		Flower->SetRelativeScale3D(FVector(Scale));
		Flower->SetRelativeRotation(Lying);
		Flower->SetRelativeLocation(FVector(0.0f, 0.0f, Size.X * Scale * 0.5f + 0.1f) - Middle);
	}
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedShelfFlower::RefreshVisibility);
	}
	RefreshVisibility();
}

void AUnchangedShelfFlower::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->OnStateChanged.Remove(StateHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool AUnchangedShelfFlower::IsInteractable() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->HasShelfFlower(DoorId);
}

void AUnchangedShelfFlower::RefreshVisibility()
{
	// there from the day the content says, and gone for the rest of the day once it has been picked up
	const bool bVisible = IsInteractable();
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}

FText AUnchangedShelfFlower::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("ShelfFlowerPrompt", "E 꽃 집기");
}

void AUnchangedShelfFlower::Interact(EUnchangedInput Input, APlayerController* PC)
{
	// E and nothing else, cargo in hand or not: F aimed here sets nothing down and picks nothing up
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery(); Delivery && Input == EUnchangedInput::Primary)
	{
		Delivery->TakeShelfFlower(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId);
	}
}

#undef LOCTEXT_NAMESPACE
