// ProjectUnchanged - things only a flooded floor has

#include "UnchangedWaterProps.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "Unchanged"

AUnchangedReflectedBoard::AUnchangedReflectedBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	// The water shows the board itself now (UnchangedWaterMirror), so nothing is drawn here: a sheet lying in the water
	// under a board the water already reflects read as a second board. What is left is the place to aim at, as wide as
	// the stretch of water the board can be seen in from anywhere across the corridor
	SetBox(FVector(110.0f, 150.0f, 0.6f), FLinearColor(0.5f, 0.56f, 0.52f));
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
	MirroredBox->SetRelativeScale3D(FVector(30.0f, 36.0f, 24.0f) / 100.0f);
	MirroredBox->SetRelativeLocation(FVector(0.0f, 0.0f, TopCm + 12.0f));
	MirroredBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MirroredBox->bVisibleInSceneCaptureOnly = true;
	MirroredBox->SetVisibility(false);
}

void AUnchangedCargoStand::SetHeight(float HeightCm)
{
	Mesh->SetRelativeScale3D(FVector(DepthCm, WidthCm, HeightCm) / 100.0f);
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, HeightCm * 0.5f));
	TopCm = HeightCm;
	MirroredBox->SetRelativeLocation(FVector(0.0f, 0.0f, TopCm + 12.0f));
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
	if (UMaterialInstanceDynamic* MID = MirroredBox->CreateDynamicMaterialInstance(0))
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
	SetBox(FVector(24.0f, 6.0f, 5.0f), FLinearColor::White);
	Mesh->SetVisibility(false);
	Mesh->SetCastShadow(false);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("ShelfFlowerName", "꽃 한 송이");

	// TEMP SHAPE, to be replaced by the model: one flower about 20 cm long, lying down, that reads as the same flower as
	// the ones in the corner of the screen (Docs/기획/전층_에셋_발주.md). Until it arrives a thin
	// stem and a bud made of the engine's cube hold its place. When the model comes, set it on one component here
	// (or through ArtPath) and delete Stem and Bud; the aiming box above stays as it is
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Game/Unchanged/Art/Materials/M_RealSurface.M_RealSurface"));
	const auto MakePiece = [this](const TCHAR* Name, const FVector& SizeCm, const FVector& Center)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Piece->SetupAttachment(Root);
		Piece->SetStaticMesh(Mesh->GetStaticMesh());
		if (Surface.Succeeded())
		{
			Piece->SetMaterial(0, Surface.Object);
		}
		Piece->SetRelativeScale3D(SizeCm / 100.0f);
		Piece->SetRelativeLocation(Center);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Piece;
	};
	// along the shelf's depth, the bud toward the corridor
	Stem = MakePiece(TEXT("Stem"), FVector(16.0f, 0.8f, 0.8f), FVector(-2.0f, 0.0f, 0.6f));
	Bud = MakePiece(TEXT("Bud"), FVector(4.5f, 3.0f, 2.6f), FVector(8.0f, 0.0f, 1.4f));

	// The water does not show it, like the second board and the copied sheets on this floor (UnchangedVilla.cpp,
	// KeepOutOfWater): the shelf and the box beside it are in the water's picture, and the flower is not
	for (UPrimitiveComponent* Part : TArray<UPrimitiveComponent*>{ Mesh, Stem, Bud })
	{
		Part->bHiddenInSceneCapture = true;
	}
}

void AUnchangedShelfFlower::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInstanceDynamic* MID = Stem->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.07f, 0.16f, 0.06f));
	}
	if (UMaterialInstanceDynamic* MID = Bud->CreateDynamicMaterialInstance(0))
	{
		// the red of the first flower in the corner of the screen
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.40f, 0.01f, 0.02f));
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
