// ProjectUnchanged - interactable greybox actors

#include "UnchangedInteractables.h"
#include "UnchangedWaybill.h"
#include "Components/WidgetComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedPlayerController.h"
#include "UnchangedPhotoFraming.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/BoxComponent.h"
#include "Components/WidgetComponent.h"
#include "UnchangedFont.h"
#include "Widgets/Text/STextBlock.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "ProjectUnchanged.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	// Existing paid parcel art uses the engine cube's 100cm centred bounds.
	// This keeps each delivery's size, photo bounds and authored label positions intact.
	void ApplyExistingParcelArt(UStaticMeshComponent* Part, bool bWet)
	{
		UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, bWet
			? TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_18_parcel_wet")
			: TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_17_parcel_standard"));
		if (!Part || !Model || Part->GetStaticMesh() == Model) return;
		Part->SetStaticMesh(Model);
		Part->EmptyOverrideMaterials();
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}


AUnchangedInteractable::AUnchangedInteractable()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetTextRenderColor(FColor(220, 210, 190));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AUnchangedInteractable::SetVisualArt(const TCHAR* MeshPath, const FVector& Offset, bool bHideDebugLabel)
{
 if (UStaticMesh* Visual = LoadObject<UStaticMesh>(nullptr, MeshPath))
 {
  if (!Art)
  {
   Art = NewObject<UStaticMeshComponent>(this);
   Art->SetupAttachment(Root);
   Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   Art->RegisterComponent();
  }
  Art->SetStaticMesh(Visual);
  Art->SetRelativeLocation(Offset);
  Mesh->SetVisibility(false);
  if (bHideDebugLabel) Label->SetText(FText::GetEmpty());
 }
}

void AUnchangedDeliveryDoor::ConfigureFloorTwoDoor(bool bDigital, bool bUseFloorTwoGapLight)
{
 // User chose conventional keyed hardware for every floor-2 apartment.
 SetVisualArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Door_Mechanical"), FVector::ZeroVector, false);
 if (!Art) return;
 const auto Detail = [this](const TCHAR* Name, FVector At)
 {
  if (auto* Visual = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Unchanged/Art/Floor02/Meshes/%s"), Name)))
  {
   auto* Part = NewObject<UStaticMeshComponent>(this);
   Part->SetupAttachment(Root); Part->SetStaticMesh(Visual); Part->SetRelativeLocation(At);
   Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); Part->RegisterComponent();
  }
 };
 // floor 4's off-plan door looks like the rest, but its plate is a hand lower ("문패가 다른 집보다 한 뼘쯤 낮게")
 const bool bSidePlate = DoorId == TEXT("F6_X");
 const float PlateZ = bSidePlate ? 150.0f : DoorId == TEXT("F4_X") ? 160.0f : 180.0f;
 Detail(TEXT("SM_F2_DoorFrame"), FVector::ZeroVector);
 Detail(TEXT("SM_F2_NumberPlate"), FVector(5.1f,bSidePlate ? -68.0f : 0.0f,PlateZ));
 Detail(TEXT("SM_F2_Doorbell"), FVector(-1.0f,-65,135));
 PlaceLabel(PlateZ, 6.2f, 6.5f);

 // A wide, shallow aperture at the threshold; the spherical glow stays
 // only on floors that have not received their final door art yet.
 if (bUseFloorTwoGapLight && !FloorTwoGapLight)
 {
  FloorTwoGapLight = NewObject<URectLightComponent>(this, TEXT("FloorTwoGapLight"));
  FloorTwoGapLight->SetupAttachment(Root);
  FloorTwoGapLight->SetRelativeLocation(FVector(6.2f, 0.0f, 0.9f));
  FloorTwoGapLight->SetRelativeRotation(FRotator(-4.0f, 0.0f, 0.0f));
  FloorTwoGapLight->SetIntensityUnits(ELightUnits::Candelas);
  FloorTwoGapLight->SetIntensity(2.2f);
  FloorTwoGapLight->SetLightColor(FLinearColor(1.0f, 0.73f, 0.42f));
  FloorTwoGapLight->SetSourceWidth(90.0f);
  FloorTwoGapLight->SetSourceHeight(0.18f);
  FloorTwoGapLight->SetBarnDoorAngle(70.0f);
  FloorTwoGapLight->SetBarnDoorLength(8.0f);
  FloorTwoGapLight->SetAttenuationRadius(125.0f);
  FloorTwoGapLight->SetCastShadows(true);
  FloorTwoGapLight->SetMobility(EComponentMobility::Movable);
  FloorTwoGapLight->SetVisibility(false);
  FloorTwoGapLight->RegisterComponent();
 }
 if (bUseFloorTwoGapLight && !FloorTwoGapSlit)
 {
  if (auto* Slit = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_DoorGapSlit")))
  {
   FloorTwoGapSlit = NewObject<UStaticMeshComponent>(this, TEXT("FloorTwoGapSlit"));
   FloorTwoGapSlit->SetupAttachment(Root);
   FloorTwoGapSlit->SetStaticMesh(Slit);
   FloorTwoGapSlit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   FloorTwoGapSlit->SetCastShadow(false);
   FloorTwoGapSlit->SetVisibility(false);
   FloorTwoGapSlit->RegisterComponent();
  }
 }
}

void AUnchangedDeliveryDoor::ConfigureFloorTenFilm(bool bFinished)
{
	if (!Art) return;
	const TCHAR* Path = bFinished ? TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_DoorFilm") : TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_DoorPaint");
	UMaterialInterface* Finish = LoadObject<UMaterialInterface>(nullptr, Path);
	if (!Finish) return;
	for (int32 Slot = 0; Slot < Art->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Existing = Art->GetMaterial(Slot);
		if (Existing && (Existing->GetName() == TEXT("M_F2_DoorPaint") || Existing->GetName() == TEXT("M_F10_DoorFilm"))) Art->SetMaterial(Slot, Finish);
	}
}

void AUnchangedDeliveryDoor::ConfigureFloorThreeFinish()
{
	if (Art)
	{
		for (int32 Slot = 0; Slot < Art->GetNumMaterials(); ++Slot)
		{
			auto* Existing = Art->GetMaterial(Slot);
			if (Existing && Existing->GetName() == TEXT("M_F2_DoorPaint"))
				if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_DoorPaint"))) Art->SetMaterial(Slot, Finish);
		}
	}
	if (FloorTwoGapLight)
	{
		// as bright as floor 2's: the rule is read from this light alone, under a dark corridor
		FloorTwoGapLight->SetIntensity(2.2f);
		FloorTwoGapLight->SetAttenuationRadius(125.0f);
	}
}

void AUnchangedDeliveryDoor::ConfigureFloor78Finish()
{
 ConfigureFloorTwoDoor(false, false);
 UMaterialInterface* Rust = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_Door_Rust_V2.M_F78_Door_Rust_V2"));
 if (!Rust) return;
 if (Art)
 {
  for (int32 Slot = 0; Slot < Art->GetNumMaterials(); ++Slot)
  {
   UMaterialInterface* Original = Art->GetMaterial(Slot);
   if (Original && Original->GetName() == TEXT("M_F2_DoorPaint")) Art->SetMaterial(Slot, Rust);
  }
 }
 TArray<UStaticMeshComponent*> Parts;
 GetComponents<UStaticMeshComponent>(Parts);
 for (UStaticMeshComponent* Part : Parts)
 {
  if (Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == TEXT("SM_F2_DoorFrame"))
   for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot) Part->SetMaterial(Slot, Rust);
 }
}

void AUnchangedInteractable::SetLabel(const FString& Text)
{
	Label->SetText(FText::FromString(Text));
	// Hiding a floating debug label must keep the interaction's authored display name.
	if (Text.IsEmpty()) return;
	DisplayName = FText::Format(LOCTEXT("RoomName", "{0}호"), FText::FromString(Text));
}

void AUnchangedInteractable::SetBox(const FVector& SizeCm, const FLinearColor& Color)
{
	// the engine cube is 100cm and centered on its pivot
	Mesh->SetRelativeScale3D(SizeCm / 100.0f);
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, SizeCm.Z * 0.5f));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMaterial(TEXT("/Game/Unchanged/Art/Materials/M_RealSurface.M_RealSurface"));
	if (BaseMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, BaseMaterial.Object);
	}

	// tinted in BeginPlay since dynamic material instances can't be made in the constructor
	Tint = Color;
}

void AUnchangedInteractable::UsePaintedMetal()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Painted(TEXT("/Game/Unchanged/Art/Materials/MI_PaintedMetal.MI_PaintedMetal"));
	if (Painted.Succeeded())
	{
		Mesh->SetMaterial(0, Painted.Object);
	}
}

void AUnchangedInteractable::PlaceLabel(float Height, float FrontOffset, float WorldSize)
{
	Label->SetRelativeLocation(FVector(FrontOffset, 0.0f, Height));
	Label->SetWorldSize(WorldSize);
}

void AUnchangedInteractable::BeginPlay()
{
	Super::BeginPlay();
	if (const AUnchangedNoticeBoard* Board = Cast<AUnchangedNoticeBoard>(this); Board && Board->BoardId == TEXT("STAIR_NOTICE"))
	{
		ArtPath = TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_StairNoticeSticker");
		Label->SetText(FText::GetEmpty());
	}

	if (IsA<AUnchangedExitDoor>())
	{
		ArtPath = TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_LobbyEntrance_Approved");
		Label->SetText(FText::GetEmpty());
		// Resize the existing aim/blocking box, keeping the same exit gameplay actor.
		Mesh->SetRelativeScale3D(FVector(0.10f, 1.80f, 2.25f));
		Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 112.5f));
	}

	if (!ArtPath.IsEmpty())
	{
		if (UStaticMesh* ArtMesh = LoadObject<UStaticMesh>(nullptr, *ArtPath))
		{
			Art = NewObject<UStaticMeshComponent>(this, TEXT("Art"));
			Art->SetupAttachment(Root);
			Art->SetStaticMesh(ArtMesh);
			Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Art->RegisterComponent();
			// Only the ledger's visible art changes; its evidence, aim box and photo point stay authored.
			if (IsA<AUnchangedLedger>())
			{
				if (UStaticMesh* LedgerArt = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_14_ledger_open")))
				{
					Art->SetStaticMesh(LedgerArt);
					Art->SetRelativeLocation(FVector(0.0f, 0.0f, -0.8f));
					Art->SetRelativeScale3D(FVector(1.0f, 1.0f, 0.4f));
				}
			}
			// hidden, the box still blocks and still takes the aim
			Mesh->SetVisibility(false);
		}
	}

	if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), Tint);
	}
}

FVector AUnchangedInteractable::GetPhotoPoint() const
{
	return Mesh->Bounds.Origin;
}

UUnchangedDeliverySubsystem* AUnchangedInteractable::GetDelivery() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
}

// ---------------------------------------------------------------------------

AUnchangedCargoCounter::AUnchangedCargoCounter()
{
	SetBox(FVector(80.0f, 260.0f, 100.0f), FLinearColor(0.25f, 0.2f, 0.15f));
	PlaceLabel(60.0f, 41.0f, 24.0f);
	Label->SetText(FText::FromString(TEXT("CARGO")));
	ArtPath = TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyCounter_C");
	DisplayName = LOCTEXT("CounterName", "관리실 카운터");

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	for (int32 i = 0; i < MaxBoxes; ++i)
	{
		UStaticMeshComponent* Box = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("CargoBox%d"), i));
		UStaticMeshComponent* Plate = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("CargoLabel%d"), i));
		for (UStaticMeshComponent* Part : { Box, Plate })
		{
			Part->SetupAttachment(Root);
			Part->SetStaticMesh(Mesh->GetStaticMesh());
			Part->SetMaterial(0, Mesh->GetMaterial(0));
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetVisibility(false);
		}
		Plate->SetCastShadow(false);

		UTextRenderComponent* Number = CreateDefaultSubobject<UTextRenderComponent>(*FString::Printf(TEXT("CargoNumber%d"), i));
		Number->SetupAttachment(Root);
		Number->SetHorizontalAlignment(EHTA_Center);
		Number->SetVerticalAlignment(EVRTA_TextCenter);
		Number->SetWorldSize(6.5f);
		Number->SetTextRenderColor(FColor(18, 18, 18));
		Number->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Number->SetVisibility(false);

		Boxes.Add(Box);
		BoxLabels.Add(Plate);
		BoxNumbers.Add(Number);
	}
}

void AUnchangedCargoCounter::BeginPlay()
{
	Super::BeginPlay();

	for(int32 I=0;I<MaxBoxes;++I)
 	{
 		auto* W=NewObject<UWidgetComponent>(this,*FString::Printf(TEXT("PhysicalWaybill%d"),I));
 		W->SetupAttachment(Root);W->SetWidgetSpace(EWidgetSpace::World);
 		W->SetDrawSize(FVector2D(768,512));W->SetPivot(FVector2D(.5,.5));
 		W->SetBackgroundColor(FLinearColor::Transparent);W->SetTwoSided(false);
 		W->SetCollisionEnabled(ECollisionEnabled::NoCollision);W->SetCastShadow(false);
 		W->SetManuallyRedraw(true);W->RegisterComponent();WaybillLabels.Add(W);
 	}
 	for (UStaticMeshComponent* Box : Boxes)
	{
		ApplyExistingParcelArt(Box, false);
		if (UMaterialInstanceDynamic* MID = Box->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.36f, 0.25f, 0.14f));
		}
	}
	for (UStaticMeshComponent* Plate : BoxLabels)
	{
		if (UMaterialInstanceDynamic* MID = Plate->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.82f, 0.8f, 0.74f));
		}
	}
}

void AUnchangedCargoCounter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (!Delivery)
	{
		return;
	}

	// what waits on the counter: today's cargo nobody has collected yet
	TArray<const FUnchangedDelivery*> Waiting;
	FString Signature;
	for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
	{
		if (D.Day == Delivery->GetCurrentDay() && D.Status == EUnchangedDeliveryStatus::Pending && Waiting.Num() < MaxBoxes)
		{
			Waiting.Add(&D);
			Signature += D.DeliveryId.ToString() + TEXT("|");
		}
	}
	if (Signature == ShownBoxes)
	{
		return;
	}
	ShownBoxes = Signature;
	// the counter's top is 100 up; the side that faces whoever collects is local +X
	const float Top = 101.0f;
	for (int32 i = 0; i < MaxBoxes; ++i)
	{
		const bool bShown = i < Waiting.Num();
		Boxes[i]->SetVisibility(bShown);
		BoxLabels[i]->SetVisibility(bShown);
		BoxNumbers[i]->SetVisibility(bShown);
		if(WaybillLabels.IsValidIndex(i))WaybillLabels[i]->SetVisibility(bShown);
		if (!bShown)
		{
			continue;
		}

		const FUnchangedDelivery& D = *Waiting[i];
		// Different deliveries, but someone has squared every front edge to the same line.
		const FVector Size(26.0f + (i * 7) % 9, 30.0f + (i * 5) % 8, 18.0f + (i * 11) % 9);
		const FVector Spot(24.0f - Size.X * 0.5f, (i - (Waiting.Num() - 1) * 0.5f) * 41.0f, Top);
		const FRotator Facing = FRotator::ZeroRotator;

		Boxes[i]->SetRelativeLocation(Spot + FVector(0.0f, 0.0f, Size.Z * 0.5f));
		Boxes[i]->SetRelativeRotation(Facing);
		Boxes[i]->SetRelativeScale3D(Size / 100.0f);

		// The label is on top with the room number. The box floor 4 hands out has a label with nothing where the number goes;
		// the one floor 6 copied looks like the box it copies, number and all: what is wrong with it is in the waybill's boxes
		const bool bCopy = D.bLabelErased && D.CargoDescription.Contains(TEXT("똑같은 상자"));
		const bool bOnSide = bCopy && D.LabelNote.Contains(TEXT("옆면"));
		FString Number = D.bLabelErased ? FString() : Delivery->GetDoorLabel(D.DoorId);
		if (bCopy)
		{
			// it is the copy of another box, number and all: the cargo it copies is named in its description ("C-606과 똑같은 상자")
			int32 At = D.CargoDescription.Find(TEXT("C-"));
			Number = At != INDEX_NONE ? D.CargoDescription.Mid(At + 2, 3) : FString();
		}

		if (bOnSide)
		{
			const FVector Face = Spot + Facing.RotateVector(FVector(Size.X * 0.5f + 0.2f, 0.0f, Size.Z * 0.5f));
			BoxLabels[i]->SetRelativeLocation(Face);
			BoxLabels[i]->SetRelativeRotation(Facing);
			BoxLabels[i]->SetRelativeScale3D(FVector(0.4f, 16.0f, 11.0f) / 100.0f);
			BoxNumbers[i]->SetRelativeLocation(Face + Facing.RotateVector(FVector(0.5f, 0.0f, 0.0f)));
			BoxNumbers[i]->SetRelativeRotation(Facing);
		}
		else
		{
			const FVector Lid = Spot + FVector(0.0f, 0.0f, Size.Z + 0.2f);
			BoxLabels[i]->SetRelativeLocation(Lid);
			BoxLabels[i]->SetRelativeRotation(Facing);
			BoxLabels[i]->SetRelativeScale3D(FVector(11.0f, 16.0f, 0.4f) / 100.0f);
			// lying flat, its top edge away from whoever stands at the counter
			BoxNumbers[i]->SetRelativeLocation(Lid + FVector(0.0f, 0.0f, 0.5f));
			BoxNumbers[i]->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
		}
		// The imported box already carries one blank paper waybill. Print on that surface;
		// a second floating plate would wrongly look like another clue. The centroid was
		// measured from source UV colours, in the normalized 100cm mesh coordinates.
		if (Boxes[i]->GetStaticMesh() && Boxes[i]->GetStaticMesh()->GetName() == TEXT("SM_Tripo_17_parcel_standard"))
		{
			BoxLabels[i]->SetVisibility(false);
			BoxNumbers[i]->SetWorldSize(FMath::Min(Size.X, Size.Y) * 0.105f);
			if (bOnSide)
			{
				// Turn the whole parcel so its sole waybill lies on the front side, as the rule requires.
				Boxes[i]->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
				Boxes[i]->SetRelativeScale3D(FVector(Size.Z, Size.Y, Size.X) / 100.0f);
				BoxNumbers[i]->SetRelativeLocation(Spot + FVector(0.0f, 0.0f, Size.Z * 0.5f) + Facing.RotateVector(FVector(Size.X * 0.495f, Size.Y * 0.268f, -Size.Z * 0.261f)));
				BoxNumbers[i]->SetRelativeRotation(Facing);
			}
			else
			{
				BoxNumbers[i]->SetRelativeLocation(Spot + Facing.RotateVector(FVector(Size.X * 0.261f, Size.Y * 0.268f, Size.Z * 0.995f)));
				BoxNumbers[i]->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
			}
		}
		BoxNumbers[i]->SetText(FText::FromString(Number));
 		if(WaybillLabels.IsValidIndex(i))
 		{
 			auto* W=WaybillLabels[i].Get();
 			W->SetRelativeLocationAndRotation(BoxNumbers[i]->GetRelativeLocation(),BoxNumbers[i]->GetRelativeRotation());
 			const float Width=Size.Y*.278f,Height=Size.X*.325f;
 			W->SetRelativeScale3D(FVector(1.f,Width/768.f,Height/512.f));
 			W->SetSlateWidget(UnchangedWaybill::Label(Delivery,D));W->RequestRedraw();
 			BoxNumbers[i]->SetVisibility(false);
 		}
	}
}

FText AUnchangedCargoCounter::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->HasErasedCargo(UUnchangedDeliverySubsystem::GetPlayerId(PC))
		? LOCTEXT("CounterReturnPrompt", "E 문에 둘 수 없는 화물 되돌려 놓기")
		: LOCTEXT("CounterPrompt", "E 화물 수령");
}

void AUnchangedCargoCounter::Interact(EUnchangedInput Input, APlayerController* PC)
{
 	if (Input == EUnchangedInput::Primary || Input == EUnchangedInput::Place)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
			if (Delivery->HasErasedCargo(PlayerId))
			{
				Delivery->ReturnCargo(PlayerId);
			}
			else
			{
				Delivery->PickupCargo(PlayerId);
			}
		}
	}
}

// ---------------------------------------------------------------------------

AUnchangedNoticeBoard::AUnchangedNoticeBoard()
{
	SetBox(FVector(4.0f, 120.0f, 80.0f), FLinearColor(0.8f, 0.78f, 0.7f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
	PlaceLabel(215.0f, 3.0f, 18.0f);
	Label->SetText(FText::FromString(TEXT("NOTICE")));
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	DisplayName = LOCTEXT("NoticeName", "게시판");
}

void AUnchangedNoticeBoard::ConfigureFloorThreeBoard()
{
 const TCHAR* BoardMesh = BoardId == TEXT("F10_PAPER") ? TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Note_N1") :
  BoardId == TEXT("F10_BOARD") ? TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_NoticeBoard") :
  BoardId == TEXT("F4_BOARD") ? TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_NoticeBoard") : TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_NoticeBoard");
 SetVisualArt(BoardMesh, FVector(0,0,BoardId == TEXT("F10_PAPER") ? 140 : 160));
 if (BoardId == TEXT("F10_BOARD") && Art)
 {
  // Preserve the accepted frame. Cover its small stock paper with felt, then
  // add one properly sized printed sheet slightly in front of the board.
  if (auto* Felt = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor02/Materials/M_F2_BoardFelt")))
   for (int32 i=0; i<Art->GetNumMaterials(); ++i)
    if (auto* Existing=Art->GetMaterial(i); Existing && Existing->GetName().StartsWith(TEXT("M_F3_Note_"))) Art->SetMaterial(i,Felt);
  if (auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
  {
   FloorTenPaper = NewObject<UStaticMeshComponent>(this, TEXT("FloorTenPaper"));
   FloorTenPaper->SetupAttachment(Root); FloorTenPaper->SetStaticMesh(Cube);
   FloorTenPaper->SetRelativeLocation(FVector(3.4f,0.0f,160.0f));
   FloorTenPaper->SetRelativeScale3D(FVector(0.0015f,0.50f,0.68f));
   FloorTenPaper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   FloorTenPaper->SetCastShadow(false); FloorTenPaper->RegisterComponent();
  }
 }
 // The maze walls are only one metre wide. Fit the 125.6 cm board inside
 // the wall panel and move its back clear of the plaster, without moving the aim box.
 if (Art && (BoardId == TEXT("F7_COMMON") || BoardId == TEXT("F8_COMMON") || BoardId == TEXT("F7_BOARD") || BoardId == TEXT("F8_BOARD")))
 {
  Art->SetRelativeScale3D(FVector(1.0f, 0.68f, 0.85f));
  Art->SetRelativeLocation(FVector(1.5f, 0.0f, 160.0f));
 }
 if (auto* Delivery=GetDelivery())
  NoticeStateHandle=Delivery->OnStateChanged.AddUObject(this,&AUnchangedNoticeBoard::RefreshFloorThreePosting);
 RefreshFloorThreePosting();
}


void AUnchangedNoticeBoard::ConfigureFloorFiveBoard()
{
    SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_NoticeBoard"), FVector(0, 0, 160));
    UMaterialInterface* WallPosting = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor05/Materials/M_F5_Note_01"));
    UMaterialInterface* ReflectionPosting = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor05/Materials/M_F5_Note_02"));
    if (!Art || !Art->GetStaticMesh() || !WallPosting || !ReflectionPosting) return;

    int32 PostingSlot = INDEX_NONE;
    for (int32 Index = 0; Index < Art->GetNumMaterials(); ++Index)
    {
        const UMaterialInterface* Existing = Art->GetMaterial(Index);
        if (Existing && Existing->GetName().StartsWith(TEXT("M_F3_Note_")))
        {
            PostingSlot = Index;
            break;
        }
    }
    if (PostingSlot == INDEX_NONE) return;
    Art->SetMaterial(PostingSlot, WallPosting);

    // Only the water's scene capture sees the real notice; the interaction
    // targets and their evidence IDs remain the original gameplay objects.
    UStaticMeshComponent* MirrorArt = NewObject<UStaticMeshComponent>(this, TEXT("FloorFiveMirrorBoard"));
    if (!MirrorArt) return;
    MirrorArt->SetupAttachment(RootComponent);
    MirrorArt->SetStaticMesh(Art->GetStaticMesh());
    MirrorArt->SetRelativeTransform(Art->GetRelativeTransform());
    MirrorArt->SetMaterial(PostingSlot, ReflectionPosting);
    MirrorArt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MirrorArt->SetCastShadow(false);
    MirrorArt->bVisibleInSceneCaptureOnly = true;
    MirrorArt->RegisterComponent();
    Art->bHiddenInSceneCapture = true;
    Art->MarkRenderStateDirty();
}

void AUnchangedNoticeBoard::ConfigureFloorSixBoard()
{
    SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_NoticeBoard"), FVector(0, 0, 160));
    const TCHAR* Path = BoardId == TEXT("F6_BOARD2")
        ? TEXT("/Game/Unchanged/Art/Floor06/Materials/M_F6_Note_02")
        : TEXT("/Game/Unchanged/Art/Floor06/Materials/M_F6_Note_01");
    UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, Path);
    if (!Art || !Print) return;
    for (int32 i = 0; i < Art->GetNumMaterials(); ++i)
    {
        const UMaterialInterface* Existing = Art->GetMaterial(i);
        if (Existing && Existing->GetName().StartsWith(TEXT("M_F3_Note_"))) Art->SetMaterial(i, Print);
    }
}

void AUnchangedNoticeBoard::RefreshFloorThreePosting()
{
 if (!Art) return;
 const auto* Delivery=GetDelivery();
 if (BoardId == TEXT("F10_BOARD") || BoardId == TEXT("F10_PAPER"))
 {
  const FName Record = Delivery ? Delivery->ResolveBoard(BoardId) : NAME_None;
  const FString Suffix = Record.ToString().StartsWith(TEXT("EV-10-")) ? Record.ToString().RightChop(6) : (BoardId == TEXT("F10_BOARD") ? TEXT("01") : TEXT("02"));
  const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_Print_%s"), *Suffix);
  if (UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, *Path))
  {
   if (BoardId == TEXT("F10_BOARD") && FloorTenPaper) FloorTenPaper->SetMaterial(0, Print);
   else for (int32 i = 0; i < Art->GetNumMaterials(); ++i)
    if (UMaterialInterface* Existing = Art->GetMaterial(i); Existing && (Existing->GetName().StartsWith(TEXT("M_F3_Note_")) || Existing->GetName().StartsWith(TEXT("M_F10_Print_")))) Art->SetMaterial(i, Print);
  }
  return;
 }
 // The linked floors share a notice; the 8th-floor board changes with the day.
 if (BoardId == TEXT("F7_COMMON") || BoardId == TEXT("F8_COMMON") || BoardId == TEXT("F7_BOARD") || BoardId == TEXT("F8_BOARD"))
 {
  const TCHAR* Key = (BoardId == TEXT("F7_COMMON") || BoardId == TEXT("F8_COMMON")) ? TEXT("78_01") :
   BoardId == TEXT("F7_BOARD") ? TEXT("7_01") :
   (Delivery && Delivery->ResolveBoard(BoardId) == TEXT("EV-8-02")) ? TEXT("8_02") : TEXT("8_01");
  const FString PrintPath = FString::Printf(TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_Print_%s"), Key);
  if (UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, *PrintPath))
   for (int32 i = 0; i < Art->GetNumMaterials(); ++i)
    if (UMaterialInterface* Existing = Art->GetMaterial(i); Existing && (Existing->GetName().StartsWith(TEXT("M_F3_Note_")) || Existing->GetName().StartsWith(TEXT("M_F78_Print_")))) Art->SetMaterial(i, Print);
  return;
 }
 if (BoardId != TEXT("F3_BOARD") && BoardId != TEXT("F4_BOARD")) return;
 const bool bFloorFour=BoardId==TEXT("F4_BOARD");
 const bool bDamaged=Delivery && Delivery->ResolveBoard(BoardId)==(bFloorFour ? TEXT("EV-4-02") : TEXT("EV-3-02"));
 const TCHAR* Path = bFloorFour ? (bDamaged ? TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_Note_02") : TEXT("/Game/Unchanged/Art/Floor04/Materials/M_F4_Note_01")) : (bDamaged ? TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Note_02") : TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Note_01"));
 auto* Material=LoadObject<UMaterialInterface>(nullptr,Path);
 if (!Material) return;
 for(int32 i=0;i<Art->GetNumMaterials();++i)
  if(auto* Existing=Art->GetMaterial(i);Existing && (Existing->GetName().StartsWith(TEXT("M_F3_Note_")) || Existing->GetName().StartsWith(TEXT("M_F4_Note_")))) Art->SetMaterial(i,Material);
}

void AUnchangedNoticeBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
 if(auto* Delivery=GetDelivery()) Delivery->OnStateChanged.Remove(NoticeStateHandle);
 Super::EndPlay(EndPlayReason);
}

FText AUnchangedNoticeBoard::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("NoticePrompt", "E 읽기  ·  C 카메라로 촬영해야 태블릿에 남음");
}

void AUnchangedNoticeBoard::Interact(EUnchangedInput Input, APlayerController* PC)
{
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC);
	if (Input == EUnchangedInput::Primary && Delivery && Player)
	{
		// floor 10's board counts its readers (OpenBoard); every other board is just what is posted today
		const FName Record = Delivery->OpenBoard(UUnchangedDeliverySubsystem::GetPlayerId(PC), BoardId);
		if (BoardId == TEXT("F10_BOARD") && Record == TEXT("EV-10-01X") && Art)
		{
			if (auto* Print = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_Print_01X")))
			{
				if (FloorTenPaper) FloorTenPaper->SetMaterial(0, Print);
			}
		}
		Player->OpenDocument(Record);
	}
}

void AUnchangedNoticeBoard::OnPhotographed(APlayerController* PC)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->PhotographBoard(UUnchangedDeliverySubsystem::GetPlayerId(PC), BoardId);
	}
}

// ---------------------------------------------------------------------------

AUnchangedFloorMapBoard::AUnchangedFloorMapBoard()
{
	SetBox(FVector(4.0f, 70.0f, 50.0f), FLinearColor(0.35f, 0.62f, 0.45f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
	PlaceLabel(198.0f, 3.0f, 12.0f);
	Label->SetText(FText::FromString(TEXT("EXIT MAP")));
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	DisplayName = LOCTEXT("FloorMapName", "대피 안내도");
}

// ---------------------------------------------------------------------------

AUnchangedDeliveryDoor::AUnchangedDeliveryDoor()
{
	SetBox(FVector(8.0f, 100.0f, 210.0f), FLinearColor(0.18f, 0.2f, 0.22f));
	UsePaintedMetal();
	PlaceLabel(180.0f, 5.0f, 20.0f);

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	GapLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GapLight"));
	GapLight->SetupAttachment(Root);
	GapLight->SetRelativeLocation(FVector(14.0f, 0.0f, 3.0f));
	GapLight->SetIntensityUnits(ELightUnits::Candelas);
	GapLight->SetIntensity(6.0f);
	GapLight->SetLightColor(FLinearColor(1.0f, 0.75f, 0.45f));
	GapLight->SetAttenuationRadius(160.0f);
	GapLight->SetCastShadows(false);
	GapLight->SetVisibility(false);

	// a cardboard box a little off square, beside the middle of the door; it blocks nothing
	Parcel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Parcel"));
	Parcel->SetupAttachment(Root);
	Parcel->SetStaticMesh(Mesh->GetStaticMesh());
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Cardboard(TEXT("/Game/Unchanged/Art/Materials/M_RealSurface.M_RealSurface"));
	if (Cardboard.Succeeded())
	{
		Parcel->SetMaterial(0, Cardboard.Object);
	}
	Parcel->SetRelativeScale3D(FVector(0.34f, 0.26f, 0.2f));
	Parcel->SetRelativeLocation(FVector(22.0f, 18.0f, 10.0f));
	Parcel->SetRelativeRotation(FRotator(0.0f, 11.0f, 0.0f));
	Parcel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parcel->SetVisibility(false);

	// a bare bulb over the lintel; only floors whose doors have lamps show it
	DoorLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("DoorLamp"));
	DoorLamp->SetupAttachment(Root);
	DoorLamp->SetRelativeLocation(FVector(26.0f, 0.0f, 218.0f));
	DoorLamp->SetIntensityUnits(ELightUnits::Candelas);
	DoorLamp->SetIntensity(2.2f);
	DoorLamp->SetLightColor(FLinearColor(1.0f, 0.86f, 0.62f));
	DoorLamp->SetAttenuationRadius(230.0f);
	DoorLamp->SetCastShadows(false);
	DoorLamp->SetVisibility(false);

	DoorLampBulb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorLampBulb"));
	DoorLampBulb->SetupAttachment(Root);
	DoorLampBulb->SetStaticMesh(Mesh->GetStaticMesh());
	if (Cardboard.Succeeded())
	{
		DoorLampBulb->SetMaterial(0, Cardboard.Object);
	}
	DoorLampBulb->SetRelativeScale3D(FVector(0.07f, 0.16f, 0.07f));
	DoorLampBulb->SetRelativeLocation(FVector(8.0f, 0.0f, 224.0f));
	DoorLampBulb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DoorLampBulb->SetVisibility(false);

	SillBox = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SillBox"));
	SillBox->SetupAttachment(Root);
	SillBox->SetStaticMesh(Mesh->GetStaticMesh());
	if (Cardboard.Succeeded())
	{
		SillBox->SetMaterial(0, Cardboard.Object);
	}
	SillBox->SetRelativeScale3D(FVector(0.3f, 0.3f, 0.18f));
	SillBox->SetRelativeLocation(FVector(22.0f, -24.0f, 31.0f));
	SillBox->SetRelativeRotation(FRotator(0.0f, -7.0f, 0.0f));
	SillBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SillBox->SetVisibility(false);

	// The shelf (UnchangedVilla: 16 out from the wall, 78 to the hinge side, 105 up, 30 deep and 46 wide) and the
	// box on it, with a hand to spare all round. Only traces see it; it is switched on where the floor has shelves
	ShelfAim = CreateDefaultSubobject<UBoxComponent>(TEXT("ShelfAim"));
	ShelfAim->SetupAttachment(Root);
	ShelfAim->SetRelativeLocation(FVector(18.0f, 78.0f, 118.0f));
	ShelfAim->SetBoxExtent(FVector(26.0f, 34.0f, 30.0f));
	ShelfAim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShelfAim->SetCollisionResponseToAllChannels(ECR_Ignore);
	ShelfAim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	ShelfAim->SetCanEverAffectNavigation(false);
	ShelfAim->SetHiddenInGame(true);

	// The door's own number, hung exactly where the plate is and seen by the water's mirror camera alone
	// (UnchangedWaterMirror): on a flooded floor the plate on the wall is kept out of that camera's picture, so what the
	// water shows under a plate is this one. It is a real reflection, upside down and bent by every ripple
	MirrorLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MirrorLabel"));
	MirrorLabel->SetupAttachment(Root);
	MirrorLabel->SetHorizontalAlignment(EHTA_Center);
	MirrorLabel->SetVerticalAlignment(EVRTA_TextCenter);
	MirrorLabel->SetTextRenderColor(FColor(235, 230, 215));
	// A lit plate in these corridors is a dim grey, and what the water gives back of it is dimmer still: the number could
	// not be read. This one does not take the corridor's light, so it is the plainest thing in the water under the door
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PlainText(TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"));
	if (PlainText.Succeeded())
	{
		MirrorLabel->SetTextMaterial(PlainText.Object);
	}
	MirrorLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MirrorLabel->SetVisibility(false);
	MirrorLabel->bVisibleInSceneCaptureOnly = true;
}

FText AUnchangedDeliveryDoor::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const bool bCarrying = Delivery && Delivery->IsCarryingFor(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId);

	// the shoe picked up on this floor belongs here
	if (Delivery && Delivery->IsOneShoe(DoorId) && Delivery->GetCarriedShoe(UUnchangedDeliverySubsystem::GetPlayerId(PC)) == DoorId)
	{
		return bCarrying
			? LOCTEXT("DoorPromptShoeCargo", "E 신발 맞춰 놓기  ·  R 노크  ·  F 화물 두기")
			: LOCTEXT("DoorPromptShoe", "E 신발 맞춰 놓기  ·  R 노크");
	}

	if (Delivery && Delivery->HasShelf(DoorId))
	{
		// R still sets the box down into the water, and still harms: it is what the copied board tells the player to do.
		// The prompt does not offer it, so nobody presses it only because the screen listed it
		return bCarrying
			? LOCTEXT("DoorPromptShelf", "E 문에 손대기  ·  F 선반에 올리기")
			: LOCTEXT("DoorPromptShelfEmpty", "E 문에 손대기");
	}
	if (Delivery && Delivery->HasStand(DoorId))
	{
		// cargo goes on the stand beside the door, and the stand is what is aimed at: the door offers no placing at all,
		// so nobody sets a box down in the water by aiming a hand's width off
		return LOCTEXT("DoorPromptStand", "E 조사  ·  R 노크");
	}
	return bCarrying
		? LOCTEXT("DoorPromptCargo", "E 조사  ·  R 노크  ·  F 화물 두기")
		: LOCTEXT("DoorPrompt", "E 조사  ·  R 노크");
}

bool AUnchangedDeliveryDoor::IsShelfAim(const UPrimitiveComponent* Component) const
{
	return Component && Component == ShelfAim.Get();
}

void AUnchangedDeliveryDoor::Interact(EUnchangedInput Input, APlayerController* PC)
{
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (!Delivery)
	{
		return;
	}

	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);

	switch (Input)
	{
	case EUnchangedInput::Primary:
		if (!Delivery->ReturnShoe(PlayerId, DoorId))
		{
			Delivery->InvestigateDoor(PlayerId, DoorId);
		}
		break;
	case EUnchangedInput::Knock:
		Delivery->KnockDoor(PlayerId, DoorId);
		break;
	case EUnchangedInput::Place:
		if (Delivery->HasStand(DoorId))
		{
			if (Delivery->IsCarryingFor(PlayerId, DoorId))
			{
				Delivery->ShowFieldNote(PlayerId, LOCTEXT("DoorPlaceOnStand", "문 앞 바닥은 물에 잠겨 있다. 화물은 문 옆 받침에 올린다."));
			}
			break;
		}
		Delivery->DeliverToDoor(PlayerId, DoorId);
		break;
	}
}

void AUnchangedDeliveryDoor::OnPhotographed(APlayerController* PC)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->PhotographDoor(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId);
	}
}

bool AUnchangedDeliveryDoor::IsDeliveryPhotoFramed(const APlayerController* PC) const
{
	if (!PC || !Label || !Parcel || !Label->IsVisible() || !Parcel->IsVisible()) return false;
	int32 Width = 0, Height = 0;
	PC->GetViewportSize(Width, Height);
	if (Width <= 0 || Height <= 0 || !PC->PlayerCameraManager) return false;

	FVector Eye;
	FRotator Rotation;
	PC->GetPlayerViewPoint(Eye, Rotation);
	// The whole picture counts, not only what is inside the drawn viewfinder: a box at the foot of a door and a number
	// above it are a tall thing to get into one photo from a corridor's width away
	const FTransform View(Rotation, Eye);
	const double TanWide = FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
	const double TanHigh = TanWide * Height / Width;
	const auto InPicture = [&](const FVector& Point, double Slack)
	{
		return FVector::DistSquared(Eye, Point) <= FMath::Square(700.0f)
			&& UnchangedPhotoFraming::Roughly(View.InverseTransformPosition(Point), TanWide, TanHigh, Slack);
	};
	const auto Visible = [&](const FVector& Point)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DeliveryPhoto), false, PC->GetPawn());
		FHitResult Hit;
		return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Params) || Hit.GetActor() == this;
	};

	const FVector Number = Label->Bounds.Origin;
	const FVector Box = Parcel->Bounds.Origin;
	if (!Visible(Number) || !Visible(Box)) return false;
	// The number: its middle in the picture. The box: its middle in or a little past the edge, or any corner of it in
	if (!InPicture(Number, 0.0)) return false;
	if (InPicture(Box, UnchangedPhotoFraming::ParcelSlack)) return true;
	const FBox Bounds = Parcel->Bounds.GetBox();
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		if (InPicture(FVector(Corner & 1 ? Bounds.Max.X : Bounds.Min.X, Corner & 2 ? Bounds.Max.Y : Bounds.Min.Y, Corner & 4 ? Bounds.Max.Z : Bounds.Min.Z), 0.0))
		{
			return true;
		}
	}
	return false;
}

void AUnchangedDeliveryDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const bool bDoorLit = Delivery && Delivery->IsDoorLit(DoorId);
	GapLight->SetVisibility(bDoorLit && !FloorTwoGapLight);
	if (FloorTwoGapLight) FloorTwoGapLight->SetVisibility(bDoorLit);
	if (FloorTwoGapSlit) FloorTwoGapSlit->SetVisibility(bDoorLit);
	if (!Delivery)
	{
		return;
	}

	if (!bShelfAimSet)
	{
		bShelfAimSet = true;
		ShelfAim->SetCollisionEnabled(Delivery->HasShelf(DoorId) ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}

	// what was delivered here today stays in front of the door, on the sill where the floor has sills
	if (const bool bCargo = Delivery->IsCargoAtDoor(DoorId); bCargo != bParcelShown)
	{
		bParcelShown = bCargo;
		if (bCargo) ApplyExistingParcelArt(Parcel, false);
		Parcel->SetVisibility(bCargo);
		if (bCargo)
		{
			// on the shelf, on the stand beside the door, or on the floor in front of it
			Parcel->SetRelativeLocation(Delivery->HasShelf(DoorId) ? FVector(16.0f, 78.0f, 117.0f)
				: Delivery->HasStand(DoorId) ? FVector(16.0f, 78.0f, Delivery->GetSillHeight(DoorId) + 10.0f)
				: FVector(22.0f, 18.0f, 10.0f));
			if (!ParcelMaterial)
			{
				ParcelMaterial = Parcel->CreateDynamicMaterialInstance(0);
			}
			if (ParcelMaterial)
			{
				ParcelMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.42f, 0.31f, 0.2f));
			}
		}
	}

	// a door that mimics another wears that number from its day on
	const FString Shown = Delivery->GetDoorLabel(DoorId);
	if ((!Shown.IsEmpty() || Delivery->IsPlateBlank(DoorId)) && Shown != ShownLabel)
	{
		ShownLabel = Shown;
		SetLabel(Shown);
	}
	// flooded floors: a box that was on the sill before anyone came, and the door's own number on the water
	if (const float Sill = Delivery->GetSillHeight(DoorId); Sill > 0.0f)
	{
		if (const bool bTaken = Delivery->IsSillTaken(DoorId); bTaken != SillBox->IsVisible())
		{
			if (bTaken) ApplyExistingParcelArt(SillBox, true);
			SillBox->SetRelativeLocation(FVector(16.0f, 78.0f, Sill + 9.0f));
			SillBox->SetVisibility(bTaken);
			if (UMaterialInstanceDynamic* BoxMaterial = bTaken ? SillBox->CreateDynamicMaterialInstance(0) : nullptr)
			{
				// the same cardboard as the cargo, a shade darker where the water has been at it
				BoxMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.34f, 0.25f, 0.16f));
			}
		}
		if (Delivery->FindDoor(DoorId))
		{
			if (const FString True = Delivery->GetMirrorLabel(DoorId); MirrorShown != True)
			{
				MirrorShown = True;
				MirrorLabel->SetText(FText::FromString(MirrorShown));
			}
			if (!MirrorLabel->IsVisible())
			{
				MirrorLabel->SetRelativeLocation(Label->GetRelativeLocation());
				// half as large again as the plate: what the water gives back is further off than the wall and broken by every
				// ripple, and at the plate's own size the number was a smear
				// The floor-5 door art uses a smaller physical plate than the old placeholder.
				// Retain the original reflected number size, which is a readable gameplay clue.
				const float MirrorSize = DoorId.ToString().StartsWith(TEXT("F5_"))
					? FMath::Max(Label->WorldSize * 1.5f, 30.0f) : Label->WorldSize * 1.5f;
				MirrorLabel->SetWorldSize(MirrorSize);
				MirrorLabel->SetVisibility(true);
				Label->bHiddenInSceneCapture = true;
				Label->MarkRenderStateDirty();
			}
		}
	}

	// the lamp over the door, on floors that have them: out when its turn has come, and blinking with the corridor's
	if (const bool bHasLamp = Delivery->HasDoorLamp(DoorId); bHasLamp || DoorLamp->IsVisible())
	{
		bool bOn = bHasLamp && !Delivery->IsDoorLampOut(DoorId);
		if (const FUnchangedDoorDefinition* Def = bOn ? Delivery->FindDoor(DoorId) : nullptr; Def && Delivery->AreLampsBlinking(Def->FloorId))
		{
			bOn = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.6) > 0.25;
		}
		DoorLamp->SetVisibility(bHasLamp);
		// a dim bulb: floor 4 is darker than floor 3, and nine lit doors at full strength made the corridor bright
		DoorLamp->SetIntensity(bOn ? 0.7f : 0.0f);
		DoorLamp->SetAttenuationRadius(170.0f);
		DoorLampBulb->SetVisibility(bHasLamp);
		if (bOn != bDoorLampShownOn || !DoorLampMaterial)
		{
			bDoorLampShownOn = bOn;
			if (!DoorLampMaterial)
			{
				DoorLampMaterial = DoorLampBulb->CreateDynamicMaterialInstance(0);
			}
			if (DoorLampMaterial)
			{
				DoorLampMaterial->SetVectorParameterValue(TEXT("Color"), bOn ? FLinearColor(6.0f, 5.2f, 3.6f) : FLinearColor(0.03f, 0.03f, 0.03f));
			}
		}
	}

	// floor 9 keeps count of how far the worker is from each door: the photo owed, the door left, what is said near it
	if (Delivery->IsFloor9Door(DoorId))
	{
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->GetPawn())
		{
			const FVector Offset = PC->GetPawn()->GetActorLocation() - GetActorLocation();
			Delivery->NoteFloor9DoorDistance(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId, FMath::Abs(Offset.Z) < 250.0f ? Offset.Size2D() : 1.0e6f);
		}
	}

	if (!Delivery->IsDoorOffPlan(DoorId))
	{
		return;
	}

	// a little wider than the others and freshly painted: off by a hand, the way this floor is off
	if (!bOffPlanLook)
	{
		bOffPlanLook = true;
		Mesh->SetRelativeScale3D(FVector(0.08f, 1.04f, 2.12f));
		Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 106.0f));
		// a copy made by something that doesn't know where things go: the plate hangs beside the door, not over it
		if (Delivery->HasShelf(DoorId))
		{
			Label->SetRelativeLocation(FVector(Art ? 6.2f : 5.0f, -68.0f, 150.0f));
		}
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.215f, 0.235f));
		}
	}

	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->GetPawn())
	{
		const FVector Offset = PC->GetPawn()->GetActorLocation() - GetActorLocation();
		const bool bNear = Offset.Size2D() < OffPlanReach && FMath::Abs(Offset.Z) < 150.0f;
		Delivery->NoteDoorProximity(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId, bNear);
	}
}

// ---------------------------------------------------------------------------

AUnchangedExplorerNote::AUnchangedExplorerNote()
{
	SetBox(FVector(2.0f, 22.0f, 28.0f), FLinearColor(0.75f, 0.7f, 0.55f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 140.0f));
	// no word floats over the paper: the sheet is found by looking, and named by the prompt once it is aimed at
	Label->SetText(FText::GetEmpty());
	// paper on a wall is aimed at and photographed, never walked into: a sheet's edge would stop whoever walked along the
	// wall it hangs on (floor 7's alleys are a metre wide)
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	DisplayName = LOCTEXT("NoteName", "누군가의 메모");
}

void AUnchangedExplorerNote::SetEvidenceId(FName Id)
{
	EvidenceId = Id;
	if (Id.ToString().StartsWith(TEXT("EV-3-")) || Id.ToString().StartsWith(TEXT("EV-4-")))
	{
		const FString Suffix = Id.ToString().RightChop(5);
		const int32 Floor = Id.ToString().StartsWith(TEXT("EV-4-")) ? 4 : 3;
		const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor%02d/Meshes/SM_F%d_Note_%s"), Floor, Floor, *Suffix);
		SetVisualArt(*Path, IsA<AUnchangedTornPage>() ? FVector::ZeroVector : FVector(0,0,140));
		if (Art) { Mesh->SetCastShadow(false); Art->SetCastShadow(false); }
	}
	// Floor 5 records have individual prints; N8 uses its real photo pair.
	if (Id.ToString().StartsWith(TEXT("EV-5-")))
	{
		const FString Suffix = Id.ToString().RightChop(5);
		const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor05/Materials/M_F5_Note_%s"), *Suffix);
		if (UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Note_N1"), FVector(0,0,140));
			if (Art)
			{
				Art->SetMaterial(0, Print);
				if (Id == TEXT("EV-5-N8")) Art->SetRelativeScale3D(FVector(1.0f, 1.25f, 0.5f));
				Mesh->SetCastShadow(false);
				Art->SetCastShadow(false);
			}
		}
	}
	// Floor 10's notes use the verbatim evidence, including its intentional gaps.
	if (Id.ToString().StartsWith(TEXT("EV-10-")))
	{
		const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor10/Materials/M_F10_Print_%s"), *Id.ToString().RightChop(6));
		if (auto* Print = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Note_N1"), FVector(0,0,140));
			if (Art) { Art->SetMaterial(0, Print); Mesh->SetCastShadow(false); Art->SetCastShadow(false); }
		}
	}
	// Floor 9's records get their own prints once they are made (Floor09/Materials/M_F9_Note_N1..N3)
	if (Id.ToString().StartsWith(TEXT("EV-9-")))
	{
		const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor09/Materials/M_F9_Note_%s"), *Id.ToString().RightChop(5));
		if (UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Note_N1"), FVector(0,0,140));
			if (Art)
			{
				Art->SetMaterial(0, Print);
				Mesh->SetCastShadow(false);
				Art->SetCastShadow(false);
			}
		}
	}
	// The paired floor-6 notes share the real printed records; the caller keeps
	// copied notes out of the water capture after all components are created.
	if (Id.ToString().StartsWith(TEXT("EV-6-")))
	{
		const FString Suffix = Id.ToString().RightChop(5);
		const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor06/Materials/M_F6_Note_%s"), *Suffix);
		if (UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Note_N1"), FVector(0,0,140));
			if (Art)
			{
				Art->SetMaterial(0, Print);
				Mesh->SetCastShadow(false);
				Art->SetCastShadow(false);
			}
		}
	}
	// Floor 7/8 paper matches the current evidence data. EV-8-M1 is generated
	// from the player's actions at runtime and must never use a fixed print.
	if ((Id.ToString().StartsWith(TEXT("EV-7-")) || Id.ToString().StartsWith(TEXT("EV-8-"))) && Id != TEXT("EV-8-M1"))
	{
		const FString Key = Id.ToString().RightChop(3).Replace(TEXT("-"), TEXT("_"));
		const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_Print_%s"), *Key);
		if (UMaterialInterface* Print = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Note_N1"), FVector(0,0,140));
			if (Art) { Art->SetMaterial(0, Print); Mesh->SetCastShadow(false); Art->SetCastShadow(false); }
		}
	}
	// The physical sketch and its tablet photograph use exactly the same
	// route image. The note's existing collision and evidence ID stay in place.
	if (Id == TEXT("EV-7-MAP"))
	{
		UMaterialInterface* MapPrint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_Map13_Readable"));
		if (MapPrint)
		{
			SetVisualArt(TEXT("/Game/Unchanged/Art/Floor78/Meshes/SM_F78_MapPaper13"), FVector(0, 0, 140));
			if (Art)
			{
				Art->SetMaterial(0, MapPrint);
				Art->SetRelativeScale3D(FVector::OneVector);
				Mesh->SetCastShadow(false);
				Art->SetCastShadow(false);
			}
		}
	}
	// Day 12's document is written from the player's actual previous actions.
	// A transparent world-space widget keeps its physical ink in sync with that record.
	if (Id == TEXT("EV-8-M1") && !FindComponentByClass<UWidgetComponent>())
	{
		SetVisualArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Note_N1"), FVector(0,0,140));
		if (Art)
		{
			if (UMaterialInterface* Paper = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/Floor78/Materials/M_F78_AgedPaperTape"))) Art->SetMaterial(0, Paper);
			Art->SetCastShadow(false); Mesh->SetCastShadow(false);
		}
		UWidgetComponent* Ink = NewObject<UWidgetComponent>(this, TEXT("Floor78DynamicNoteInk"));
		Ink->SetupAttachment(RootComponent);
		Ink->SetWidgetSpace(EWidgetSpace::World);
		Ink->SetDrawSize(FVector2D(768, 1024)); Ink->SetPivot(FVector2D(.5f, .5f));
		Ink->SetRelativeLocation(FVector(2.5f, 0.0f, 140.0f));
		Ink->SetRelativeScale3D(FVector(1.0f, 20.0f/768.0f, 24.0f/1024.0f));
		Ink->SetBackgroundColor(FLinearColor::Transparent); Ink->SetTwoSided(false);
		Ink->SetCollisionEnabled(ECollisionEnabled::NoCollision); Ink->SetCastShadow(false);
		Ink->SetManuallyRedraw(true); Ink->RegisterComponent();
	}
	// The printed text comes from the same evidence rows used by the tablet.
	// Keep the original aiming box, photo point and collection behaviour.
	for (int32 Note = 1; Note <= 3; ++Note)
	{
		if (Id == FName(*FString::Printf(TEXT("EV-2-N%d"), Note)))
		{
			const FString Path = FString::Printf(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Note_N%d"), Note);
			SetVisualArt(*Path, FVector(0.0f, 0.0f, 140.0f));
			if (Art)
			{
				// The invisible thick aim box must not cast a block-shaped paper shadow.
				Mesh->SetCastShadow(false);
				Art->SetCastShadow(false);
			}
			break;
		}
	}
	RefreshVisibility();
}

void AUnchangedExplorerNote::BeginPlay()
{
	Super::BeginPlay();

	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedExplorerNote::RefreshVisibility);
	}
	RefreshVisibility();
}

void AUnchangedExplorerNote::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->OnStateChanged.Remove(StateHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool AUnchangedExplorerNote::IsInteractable() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->IsRecordAvailable(EvidenceId) && !Delivery->IsRecordTakenAway(EvidenceId)
		&& (AfterTaken.IsNone() || Delivery->IsRecordTakenAway(AfterTaken));
}

void AUnchangedExplorerNote::RefreshVisibility()
{
	const bool bVisible = IsInteractable();
	if (bVisible && EvidenceId == TEXT("EV-8-M1"))
	{
		if (UWidgetComponent* Ink = FindComponentByClass<UWidgetComponent>())
		{
			const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
			const FUnchangedEvidence* Record = Delivery ? Delivery->FindEvidence(EvidenceId) : nullptr;
			if (Record)
			{
				Ink->SetSlateWidget(SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBrush")).Padding(FMargin(90, 110, 90, 60))
					[SNew(STextBlock).Text(FText::FromString(Record->RawText)).Font(UnchangedFont::Get(TEXT("Regular"), 26))
					.ColorAndOpacity(FLinearColor(.025f, .023f, .02f)).AutoWrapText(true)]);
				Ink->RequestRedraw();
			}
		}
	}
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}

FText AUnchangedExplorerNote::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->IsRecordCaptured(EvidenceId)
		? LOCTEXT("NoteReread", "E 다시 읽기  ·  촬영함")
		: LOCTEXT("NotePrompt", "E 읽기  ·  C 카메라로 촬영해 회수");
}

void AUnchangedExplorerNote::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC); Player && Input == EUnchangedInput::Primary)
	{
		Player->OpenDocument(EvidenceId);
	}
}

void AUnchangedExplorerNote::OnPhotographed(APlayerController* PC)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->CaptureRecord(UUnchangedDeliverySubsystem::GetPlayerId(PC), EvidenceId);
	}
}

// ---------------------------------------------------------------------------

AUnchangedTornPage::AUnchangedTornPage()
{
	SetBox(FVector(18.0f, 24.0f, 1.0f), FLinearColor(0.8f, 0.76f, 0.62f));
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("TornPageName", "찢긴 종이");
}

// ---------------------------------------------------------------------------

AUnchangedLedger::AUnchangedLedger()
{
	// lies open on the desk
	SetBox(FVector(30.0f, 42.0f, 4.0f), FLinearColor(0.32f, 0.12f, 0.1f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 2.0f));
	PlaceLabel(30.0f, 0.0f, 8.0f);
	Label->SetText(FText::FromString(TEXT("LEDGER")));
	ArtPath = TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLedger_C");
	DisplayName = LOCTEXT("LedgerName", "세대 대장");
}

FText AUnchangedLedger::GetPrompt(const APlayerController* PC) const
{
	// the office keeps its book; only the photo leaves
	return LOCTEXT("LedgerPrompt", "E 읽기  ·  C 카메라로 촬영");
}

void AUnchangedLedger::OnPhotographed(APlayerController* PC)
{
	// The ledger is the first thing the job asks for, and what it says (no household since completion, deliveries
	// continue) is where the unease begins. Photographed without having been opened, it opens: the camera comes down
	// and the page is in front of the worker once, so nobody leaves the office with it unread
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const bool bUnread = Delivery && !Delivery->HasRead(UUnchangedDeliverySubsystem::GetPlayerId(PC), EvidenceId);
	Super::OnPhotographed(PC);
	if (AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC); Player && bUnread)
	{
		Player->SetCameraRaised(false);
		Player->OpenDocument(EvidenceId);
	}
}

// ---------------------------------------------------------------------------

AUnchangedLedgerLine::AUnchangedLedgerLine()
{
	PrimaryActorTick.bCanEverTick = true;
	// a slab the size of the open book, lying on the page: aimed at anywhere on it, not seen. The one line is the only
	// thing on the page that is struck, so there is nothing to pick out and hold the aim on
	SetBox(FVector(14.0f, 26.0f, 2.0f), FLinearColor(0.1f, 0.1f, 0.1f));
	Mesh->SetVisibility(false);
	Label->SetText(FText::GetEmpty());
	// the ink, lying on the page (LayOnPage turns it): 640 x 64 at a scale that makes it a written line, 15 cm long
	Ink = CreateDefaultSubobject<UWidgetComponent>(TEXT("Ink"));
	Ink->SetupAttachment(Root);
	Ink->SetRelativeLocation(FVector(0.0f, 0.0f, 0.3f));
	Ink->SetWidgetSpace(EWidgetSpace::World);
	Ink->SetWidgetClass(UUnchangedLedgerInk::StaticClass());
	Ink->SetDrawSize(FVector2D(640.0f, 64.0f));
	Ink->SetRelativeScale3D(FVector(0.024f));
	Ink->SetBlendMode(EWidgetBlendMode::Transparent);
	Ink->SetTwoSided(false);
	Ink->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DisplayName = LOCTEXT("LedgerLineName", "세대 대장");
}

void AUnchangedLedgerLine::LayOnPage(const FVector& TowardReader)
{
	// a text render faces its +X and its lines run along its -Y: +X up off the page, and its own up away from the reader
	const FVector Away = -TowardReader.GetSafeNormal2D();
	// the strip that is aimed at lies along the line too
	SetActorRotation(FRotationMatrix::MakeFromXZ(TowardReader.GetSafeNormal2D(), FVector::UpVector).Rotator());
	// a world widget, like a text render, faces its +X with its top along +Z
	Ink->SetWorldRotation(FRotationMatrix::MakeFromXZ(FVector::UpVector, Away).Rotator());
}

TSharedRef<SWidget> UUnchangedLedgerInk::RebuildWidget()
{
	// dark ink, left to right, in the game's typeface
	const TWeakObjectPtr<AUnchangedLedgerLine> Weak = Line;
	return SNew(STextBlock)
		.Font(UnchangedFont::Get("Regular", 34.0f))
		.ColorAndOpacity(FLinearColor(0.05f, 0.04f, 0.035f))
		.Text_Lambda([this]() { return Line.IsValid() ? Line->GetInkText() : FText::GetEmpty(); });
}

void AUnchangedLedgerLine::BeginPlay()
{
	Super::BeginPlay();
	Refresh();
}

void AUnchangedLedgerLine::Refresh()
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const bool bShown = Delivery && Delivery->AreLedgerTwinsShown();
	InkText = FText::FromString(bShown ? Delivery->GetLedgerLineText(Line) : FString());
	if (UUnchangedLedgerInk* Widget = Cast<UUnchangedLedgerInk>(Ink->GetWidget()))
	{
		Widget->Line = this;
	}
	if (Ink->IsVisible() != bShown)
	{
		Ink->SetVisibility(bShown);
	}
	if (GetActorEnableCollision() != bShown)
	{
		SetActorEnableCollision(bShown);
	}
}

bool AUnchangedLedgerLine::IsInteractable() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->AreLedgerTwinsShown();
}

FText AUnchangedLedgerLine::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (!Delivery || !Delivery->CanStrikeLedger() || Delivery->IsLedgerLineStruck(Line))
	{
		return LOCTEXT("LedgerLineRead", "E 읽기");
	}
	if (Holder.Get() == PC && PC)
	{
		const float Done = FMath::Clamp((float)((FPlatformTime::Seconds() - HoldStartedAt) / StrikeSeconds), 0.0f, 1.0f);
		const int32 Marks = FMath::RoundToInt32(Done * 5.0f);
		return FText::Format(LOCTEXT("LedgerLineStriking", "줄을 지우는 중  {0}"), FText::FromString(FString::ChrN(Marks, TEXT('■')) + FString::ChrN(5 - Marks, TEXT('□'))));
	}
	return LOCTEXT("LedgerLineStrike", "E 읽기  ·  E 길게 누르기: 이 줄 지우기");
}

void AUnchangedLedgerLine::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (Input != EUnchangedInput::Primary || !PC)
	{
		return;
	}
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (Delivery && Delivery->CanStrikeLedger() && !Delivery->IsLedgerLineStruck(Line))
	{
		// held long enough it strikes, let go at once it reads (Tick)
		Holder = PC;
		HoldStartedAt = FPlatformTime::Seconds();
		return;
	}
	if (AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC))
	{
		Player->OpenDocument(UUnchangedDeliverySubsystem::LedgerId);
	}
}

void AUnchangedLedgerLine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Refresh();
	APlayerController* PC = Holder.Get();
	if (!PC)
	{
		return;
	}
	const AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC);
	const double Held = FPlatformTime::Seconds() - HoldStartedAt;
	const bool bStill = PC->IsInputKeyDown(EKeys::E) && Player && Player->GetFocused() == this;
	if (!bStill)
	{
		Holder.Reset();
		// a tap is the ledger's own E: the page opens
		if (Held < 0.35 && Player)
		{
			const_cast<AUnchangedPlayerController*>(Player)->OpenDocument(UUnchangedDeliverySubsystem::LedgerId);
		}
		return;
	}
	if (Held >= StrikeSeconds)
	{
		Holder.Reset();
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			Delivery->StrikeLedgerLine(UUnchangedDeliverySubsystem::GetPlayerId(PC), Line);
		}
	}
}

// ---------------------------------------------------------------------------

AUnchangedDoorMat::AUnchangedDoorMat()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMaterial(TEXT("/Game/Unchanged/Art/Materials/M_RealSurface.M_RealSurface"));
	if (BaseMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, BaseMaterial.Object);
	}
	// 70 x 100 cm, a finger thick; front faces +X like the door it lies before
	Mesh->SetRelativeScale3D(FVector(0.7f, 1.0f, 0.015f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 0.75f));

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(RootComponent);
	// smaller than the mat: brushing its edge is not standing on it
	Trigger->SetBoxExtent(FVector(15.0f, 25.0f, 40.0f));
	Trigger->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
	Trigger->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
}

void AUnchangedDoorMat::SetDoorId(FName Id)
{
	DoorId = Id;
	if (Id.ToString().StartsWith(TEXT("F3_")))
	{
		if (auto* Model = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Mat")))
		{
			Mesh->SetStaticMesh(Model); Mesh->SetRelativeScale3D(FVector(1)); Mesh->SetRelativeLocation(FVector::ZeroVector);
			Mesh->EmptyOverrideMaterials(); Material = Mesh->CreateDynamicMaterialInstance(0);
		}

	}
	Refresh();
}

void AUnchangedDoorMat::BeginPlay()
{
	Super::BeginPlay();

	Material = Mesh->CreateDynamicMaterialInstance(0);
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AUnchangedDoorMat::HandleOverlap);
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedDoorMat::Refresh);
	}
	Refresh();
}

void AUnchangedDoorMat::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->OnStateChanged.Remove(StateHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AUnchangedDoorMat::Refresh()
{
	const UUnchangedDeliverySubsystem* Delivery = GetWorld() ? GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
	const bool bHere = Delivery && Delivery->HasMat(DoorId);
	SetActorHiddenInGame(!bHere);
	Trigger->SetGenerateOverlapEvents(bHere);

	// a wet mat reads darker, with no rain to explain it
	if (Material)
	{
		const bool bWet = Delivery && Delivery->IsMatWet(DoorId);
		Material->SetVectorParameterValue(TEXT("Color"), bWet ? FLinearColor(0.07f, 0.06f, 0.05f) : FLinearColor(0.32f, 0.26f, 0.2f));
		Material->SetScalarParameterValue(TEXT("Wet"), bWet ? 1.0f : 0.0f);
	}
}

void AUnchangedDoorMat::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (Controller && Delivery)
	{
		Delivery->StepOnMat(UUnchangedDeliverySubsystem::GetPlayerId(Controller), DoorId);
	}
}

// ---------------------------------------------------------------------------

AUnchangedStrayShoe::AUnchangedStrayShoe()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;

	// the same sole and raised heel as the shoes by the doors, lying a little askew where nobody would have left it
	SetBox(FVector(27.0f, 9.0f, 3.0f), FLinearColor(0.78f, 0.76f, 0.7f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.5f));
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("StrayShoeName", "신발 한 짝");

	Heel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Heel"));
	Heel->SetupAttachment(Root);
	Heel->SetStaticMesh(Mesh->GetStaticMesh());
	Heel->SetMaterial(0, Mesh->GetMaterial(0));
	Heel->SetRelativeLocation(FVector(9.5f, 0.0f, 6.0f));
	Heel->SetRelativeScale3D(FVector(8.0f, 9.0f, 9.0f) / 100.0f);
	Heel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AUnchangedStrayShoe::SetSplitShoeArt()
{
	SetVisualArt(TEXT("/Game/Unchanged/Art/SharedProps/Meshes/SM_Tripo_Shoe_Right"), FVector::ZeroVector);
	if (Art)
	{
		Heel->SetVisibility(false);
		// Invisible, generous pick-up target covers the whole single shoe.
		Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 5.0f));
		Mesh->SetRelativeScale3D(FVector(27.0f, 11.0f, 10.0f) / 100.0f);
	}
}

bool AUnchangedStrayShoe::IsInteractable() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->IsStrayShoeOut(DoorId);
}

FText AUnchangedStrayShoe::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("StrayShoePrompt", "E 신발 줍기");
}

void AUnchangedStrayShoe::Interact(EUnchangedInput Input, APlayerController* PC)
{
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (Input == EUnchangedInput::Primary && Delivery)
	{
		Delivery->TakeStrayShoe(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId);
	}
}

void AUnchangedStrayShoe::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bHere = IsInteractable();
	if (bHere == IsHidden())
	{
		SetActorHiddenInGame(!bHere);
		SetActorEnableCollision(bHere);
	}
}

AUnchangedDoorShoes::AUnchangedDoorShoes()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMaterial(TEXT("/Game/Unchanged/Art/Materials/M_RealSurface.M_RealSurface"));

	// two shoes side by side; each a flat sole with the heel raised at the corridor end (+X), so toes point at the door
	const struct { const TCHAR* Name; FVector Center; FVector Size; } Pieces[] =
	{
		{ TEXT("LeftSole"), FVector(0.0f, -7.0f, 1.5f), FVector(27.0f, 9.0f, 3.0f) },
		{ TEXT("LeftHeel"), FVector(9.5f, -7.0f, 6.0f), FVector(8.0f, 9.0f, 9.0f) },
		{ TEXT("RightSole"), FVector(0.0f, 7.0f, 1.5f), FVector(27.0f, 9.0f, 3.0f) },
		{ TEXT("RightHeel"), FVector(9.5f, 7.0f, 6.0f), FVector(8.0f, 9.0f, 9.0f) },
	};
	for (const auto& Piece : Pieces)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Piece.Name);
		Part->SetupAttachment(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (CubeMesh.Succeeded())
		{
			Part->SetStaticMesh(CubeMesh.Object);
		}
		if (BaseMaterial.Succeeded())
		{
			Part->SetMaterial(0, BaseMaterial.Object);
		}
		Part->SetRelativeLocation(Piece.Center);
		Part->SetRelativeScale3D(Piece.Size / 100.0f);
		Parts.Add(Part);
	}
}

void AUnchangedDoorShoes::SetSplitShoeArt()
{
	UStaticMesh* Left = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/SharedProps/Meshes/SM_Tripo_Shoe_Left"));
	UStaticMesh* Right = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/SharedProps/Meshes/SM_Tripo_Shoe_Right"));
	if (!Left || !Right) return; // The two-shoe fallback also preserves the missing-shoe rule.
	for (UStaticMeshComponent* Part : Parts) Part->DestroyComponent();
	Parts.Empty();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		auto* Shoe = NewObject<UStaticMeshComponent>(this);
		Shoe->SetupAttachment(Pivot);
		Shoe->SetStaticMesh(Side == 0 ? Left : Right);
		Shoe->SetRelativeLocation(FVector(0.0f, Side == 0 ? -7.0f : 7.0f, 0.0f));
		Shoe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shoe->RegisterComponent();
		Parts.Add(Shoe);
	}
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	bShownOne = Delivery && Delivery->IsOneShoe(DoorId);
	Parts[1]->SetVisibility(!bShownOne);
}

void AUnchangedDoorShoes::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	const bool bHere = Delivery && Delivery->HasShoes(DoorId);
	SetActorHiddenInGame(!bHere);
	if (!bHere)
	{
		return;
	}

	// looked at from close enough to tell which way they point
	bool bWatched = false;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FVector ToShoes = GetActorLocation() - ViewLocation;
		const bool bInView = ToShoes.Size() < 1500.0f && FVector::DotProduct(ViewRotation.Vector(), ToShoes.GetSafeNormal()) > FMath::Cos(FMath::DegreesToRadians(40.0f));
		// standing at the door looking at it, the shoes fall below the frame but are still in front of the player
		const bool bAtDoor = ToShoes.Size2D() < 300.0f && FVector::DotProduct(ViewRotation.Vector().GetSafeNormal2D(), ToShoes.GetSafeNormal2D()) > FMath::Cos(FMath::DegreesToRadians(50.0f));
		bWatched = bInView || bAtDoor;
	}
	if (bWatched != bWasWatched)
	{
		bWasWatched = bWatched;
		Delivery->SetShoesWatched(DoorId, bWatched);
	}

	// the right shoe is the one that goes missing
	const bool bOne = Delivery->IsOneShoe(DoorId);
	if (bOne != bShownOne)
	{
		bShownOne = bOne;
		// Each half is a shoe (or its fallback pieces); hide only the missing right shoe.
		for (int32 i = Parts.Num() / 2; i < Parts.Num(); ++i)
		{
			Parts[i]->SetVisibility(!bOne);
		}
	}

	const bool bOut = Delivery->IsShoesOut(DoorId);
	if (bOut != bShownOut)
	{
		bShownOut = bOut;
		Pivot->SetRelativeRotation(FRotator(0.0f, bOut ? 180.0f : 0.0f, 0.0f));
	}
}

void AUnchangedDoorShoes::SetActorTickEnabled(bool bEnabled)
{
	Super::SetActorTickEnabled(bEnabled);

	UUnchangedDeliverySubsystem* Delivery = GetWorld() ? GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
	if (!bEnabled && bWasWatched && Delivery)
	{
		bWasWatched = false;
		Delivery->SetShoesWatched(DoorId, false);
	}
}

void AUnchangedDoorShoes::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld() ? GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr)
	{
		Delivery->SetShoesWatched(DoorId, false);
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------

namespace
{
	// car interior in its own frame: X from the back wall to the doors, Y across
	constexpr float CarHalf = 100.0f;

	// the leaves run just inside the door wall, which sits from 90 to 110
	constexpr float LeafX = 86.0f;
	constexpr float LeafWidth = 56.0f;
	constexpr float LeafHeight = 212.0f;

	// the panel is set back from the doors, so whoever presses a button doesn't stand in their way
	constexpr float PanelX = 10.0f;

	// TEMP: timings for the slice, tune in playtests
	constexpr float DoorSeconds = 1.2f;
	constexpr float SameFloorSeconds = 1.0f;
	constexpr float TravelSeconds = 1.6f;
	constexpr float TravelPerFloorSeconds = 0.6f;
	constexpr float ChimeGapSeconds = 2.0f;
	constexpr float HoldSeconds = 7.0f;
	constexpr float EmptyDoorHoldSeconds = 5.0f;

	const FLinearColor ButtonDark(0.12f, 0.12f, 0.11f);
	const FLinearColor ButtonLit(0.95f, 0.62f, 0.2f);
}

AUnchangedElevatorButton::AUnchangedElevatorButton()
{
	SetBox(FVector(0.8f, 4.9f, 4.9f), ButtonDark);
	PlaceLabel(2.45f, 0.8f, 2.6f);
	DisplayName = LOCTEXT("ElevatorButtonName", "엘리베이터 버튼");
	// the panel behind takes the aim; the buttons only light up
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AUnchangedElevatorButton::MakePanel()
{
	bPanel = true;
	Mesh->SetRelativeScale3D(FVector(0.02f, 0.30f, 0.52f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 26.0f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetVisibility(false); // The modelled steel panel is visual; this box is the generous aim target.
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("ElevatorPanelName", "엘리베이터 패널");
	if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.2f, 0.19f));
	}
}

void AUnchangedElevatorButton::MakeHallDoor(float Width, float Height)
{
	bHallDoor = true;
	Mesh->SetRelativeScale3D(FVector(0.02f, Width / 100.0f, Height / 100.0f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, Height * 0.5f));
	// seen through and walked through: the leaves behind it do the blocking, this only takes the aim
	Mesh->SetVisibility(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("ElevatorHallDoorName", "엘리베이터");
}

void AUnchangedElevatorButton::MakeDoorButton(bool bOpen)
{
	bDoorOpen = bOpen;
	bDoorClose = !bOpen;
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// the marks every car has; the label's font has no arrows
	Label->SetText(FText::FromString(bOpen ? TEXT("< >") : TEXT("> <")));
	const TCHAR* ButtonArtPath = bOpen ? TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftOpenButton_D") : TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCloseButton_D");
	if (UStaticMesh* ButtonMesh = LoadObject<UStaticMesh>(nullptr, ButtonArtPath))
	{
		Mesh->SetStaticMesh(ButtonMesh);
		Mesh->SetRelativeScale3D(FVector::OneVector);
		Mesh->SetRelativeLocation(FVector::ZeroVector);
		Mesh->EmptyOverrideMaterials();
		Label->SetText(FText::GetEmpty());
	}
	DisplayName = bOpen ? LOCTEXT("ElevatorOpenName", "열림 버튼") : LOCTEXT("ElevatorCloseName", "닫힘 버튼");
}

bool AUnchangedElevatorButton::IsLobbyCall() const
{
	return LobbyCallArea && Cabin.IsValid() && Cabin->GetFloorNumber() == 1;
}

void AUnchangedElevatorButton::RefreshLobbyCallArea()
{
	if (LobbyCallArea)
	{
		LobbyCallArea->SetCollisionEnabled(IsLobbyCall() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void AUnchangedElevatorButton::MakeHallCall(bool bUp)
{
	bHallCall = true;
	if (bUp)
	{
		LobbyCallArea = NewObject<UBoxComponent>(this, TEXT("LobbyCallArea"));
		LobbyCallArea->SetupAttachment(Root);
		LobbyCallArea->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));
		LobbyCallArea->SetBoxExtent(FVector(4.0f, 21.0f, 34.0f));
		LobbyCallArea->SetCollisionResponseToAllChannels(ECR_Ignore);
		LobbyCallArea->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		LobbyCallArea->SetGenerateOverlapEvents(false);
		LobbyCallArea->SetCanEverAffectNavigation(false);
		RefreshLobbyCallArea();
		LobbyCallArea->RegisterComponent();
	}
	const TCHAR* Path = bUp ? TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCallUp_E") : TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCallDown_E");
	if (UStaticMesh* CallMesh = LoadObject<UStaticMesh>(nullptr, Path))
	{
		Mesh->SetStaticMesh(CallMesh);
		Mesh->SetRelativeScale3D(FVector::OneVector);
		Mesh->SetRelativeLocation(FVector::ZeroVector);
		Mesh->EmptyOverrideMaterials();
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("ElevatorHallCallName", "승강기 호출 버튼");
}

bool AUnchangedElevatorButton::IsInteractable() const
{
	return bPanel || bDoorOpen || bDoorClose || bHallCall || (bHallDoor && Cabin.IsValid() && Cabin->IsSealed());
}

void AUnchangedElevatorButton::SetFloor(int32 InFloor)
{
	FloorNumber = InFloor;
	Label->SetText(FText::AsNumber(InFloor));
	if (UStaticMesh* ButtonMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftButton_D")))
	{
		Mesh->SetStaticMesh(ButtonMesh);
		Mesh->SetRelativeScale3D(FVector::OneVector);
		Mesh->SetRelativeLocation(FVector::ZeroVector);
		Mesh->EmptyOverrideMaterials();
	}
	DisplayName = FText::Format(LOCTEXT("ElevatorButtonFloor", "{0}층 버튼"), InFloor);
}

void AUnchangedElevatorButton::SetLit(bool bLit)
{
	if (bHallCall)
	{
		for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
			if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(i))
				MID->SetScalarParameterValue(TEXT("Called"), bLit ? 1.0f : 0.0f);
		return;
	}
	if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), bLit ? ButtonLit : ButtonDark);
	}
	Label->SetTextRenderColor(bLit ? FColor(255, 214, 140) : FColor(220, 210, 190));
}

FVector AUnchangedElevatorButton::GetFaceLocation() const
{
	return GetActorTransform().TransformPosition(FVector(0.8f, 0.0f, 2.45f));
}

FText AUnchangedElevatorButton::GetPrompt(const APlayerController* PC) const
{
	if (bHallCall)
		return Cabin.IsValid() && Cabin->IsSealed()
			? LOCTEXT("ElevatorHallCallSealed", "E 운행 상태 확인")
			: LOCTEXT("ElevatorHallCallPrompt", "E 승강기 호출");
	if (bHallDoor)
	{
		return LOCTEXT("ElevatorHallDoorPrompt", "E 엘리베이터 살펴보기");
	}
	if (bDoorOpen || bDoorClose)
	{
		return bDoorOpen ? LOCTEXT("ElevatorOpenPrompt", "E 열림") : LOCTEXT("ElevatorClosePrompt", "E 닫힘");
	}
	if (!Cabin.IsValid() || !Cabin->IsIdle())
	{
		return FText::GetEmpty();
	}
	const int32 To = Cabin->GetPanelDestination();
	return To == Cabin->GetFloorNumber()
		? FText::Format(LOCTEXT("ElevatorPanelAgain", "E {0}층 다시 누르기"), To)
		: FText::Format(LOCTEXT("ElevatorPanelPrompt", "E {0}층으로 이동"), To);
}

void AUnchangedElevatorButton::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (bHallCall)
	{
		if (Input == EUnchangedInput::Primary && Cabin.IsValid())
		{
			if (Cabin->IsSealed())
			{
				if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
					Delivery->InspectSealedElevator(UUnchangedDeliverySubsystem::GetPlayerId(PC));
			}
			else
			{
				// floor 10: a call keeps the car standing open a while
				if (Cabin->GetFloorNumber() == 10)
				{
					if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
					{
						Delivery->F10HoldCar();
					}
				}
				if (Cabin->CallFromHall(PC)) SetLit(true);
			}
		}
		return;
	}
	if (bHallDoor)
	{
		UUnchangedDeliverySubsystem* Delivery = GetDelivery();
		if (Input == EUnchangedInput::Primary && Delivery && IsInteractable())
		{
			Delivery->InspectSealedElevator(UUnchangedDeliverySubsystem::GetPlayerId(PC));
		}
		return;
	}
	if (Input == EUnchangedInput::Primary && Cabin.IsValid() && (bDoorOpen || bDoorClose))
	{
		SetLit(true);
		Cabin->PressDoorButton(bDoorOpen, PC);
		return;
	}
	if (Input == EUnchangedInput::Primary && Cabin.IsValid() && bPanel)
	{
		// The panel is one generous target: never send an accidental adjacent floor press.
		// A double chime still selects the current floor so that the player can retry.
		Cabin->PressButton(Cabin->GetPanelDestination(), PC);
	}
}

// ---------------------------------------------------------------------------

AUnchangedElevatorCabin::AUnchangedElevatorCabin()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMaterial(TEXT("/Game/Unchanged/Art/Materials/M_RealSurface.M_RealSurface"));

	const auto MakeBox = [&](const TCHAR* Name, const FVector& Size, const FVector& Location)
	{
		UStaticMeshComponent* Box = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Box->SetupAttachment(Root);
		if (CubeMesh.Succeeded())
		{
			Box->SetStaticMesh(CubeMesh.Object);
		}
		if (BaseMaterial.Succeeded())
		{
			Box->SetMaterial(0, BaseMaterial.Object);
		}
		Box->SetRelativeScale3D(Size / 100.0f);
		Box->SetRelativeLocation(Location);
		Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		return Box;
	};

	LeftDoor = MakeBox(TEXT("LeftDoor"), FVector(4.0f, LeafWidth, LeafHeight), FVector(LeafX, -LeafWidth * 0.5f, LeafHeight * 0.5f));
	RightDoor = MakeBox(TEXT("RightDoor"), FVector(4.0f, LeafWidth, LeafHeight), FVector(LeafX, LeafWidth * 0.5f, LeafHeight * 0.5f));

	// on the side wall; the buttons stand just in front of it
	Panel = MakeBox(TEXT("Panel"), FVector(30.0f, 2.0f, 76.0f), FVector(PanelX, CarHalf - 1.0f, 122.0f));
	Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const auto MakeText = [&](const TCHAR* Name, const FVector& Location, float Yaw, float Size, const FColor& Color)
	{
		UTextRenderComponent* Text = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Root);
		Text->SetRelativeLocation(Location);
		Text->SetRelativeRotation(FRotator(0.0f, Yaw, 0.0f));
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetTextRenderColor(Color);
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Text;
	};

	Indicator = MakeText(TEXT("Indicator"), FVector(79.3f, 0.0f, 222.0f), 180.0f, 9.0f, FColor(255, 170, 70));
	HallSign = MakeText(TEXT("HallSign"), FVector(112.0f, 0.0f, 223.0f), 0.0f, 14.0f, FColor(220, 210, 190));
	HallSign->SetText(FText::FromString(TEXT("ELEVATOR")));
	HallIndicator = MakeText(TEXT("HallIndicator"), FVector(121.6f, 87.0f, 146.0f), 0.0f, 5.8f, FColor(255, 180, 88));
	// the hall's floor number is a lit display: it shows on its own in a dark hall (floor 3) as it does in a bright one
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LitDigits(TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"));
	if (LitDigits.Succeeded())
	{
		HallIndicator->SetTextMaterial(LitDigits.Object);
	}
	CabinLight = CreateDefaultSubobject<URectLightComponent>(TEXT("CabinLight"));
	CabinLight->SetupAttachment(Root);
	CabinLight->SetRelativeLocation(FVector(-7.5f, 0.0f, 223.8f));
	CabinLight->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	CabinLight->SetIntensityUnits(ELightUnits::Candelas);
	CabinLight->SetIntensity(8.0f);
	CabinLight->SetLightColor(FLinearColor(1.0f, 0.94f, 0.82f));
	CabinLight->SetSourceWidth(74.0f);
	CabinLight->SetSourceHeight(107.0f);
	CabinLight->SetAttenuationRadius(340.0f);
	CabinLight->SetCastShadows(true);
	CabinLight->SetMobility(EComponentMobility::Movable);
}

void AUnchangedElevatorCabin::BeginPlay()
{
	Super::BeginPlay();

	const auto Tint = [](UStaticMeshComponent* Box, const FLinearColor& Color)
	{
		if (UMaterialInstanceDynamic* MID = Box->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};
	// modelled leaves keep the boxes' place and movement; without the art the boxes stay
	if (UStaticMesh* Leaf = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/SM_ElevatorLeaf.SM_ElevatorLeaf")))
	{
		for (UStaticMeshComponent* Door : { LeftDoor.Get(), RightDoor.Get() })
		{
			Door->SetStaticMesh(Leaf);
			Door->EmptyOverrideMaterials();
			Door->SetRelativeScale3D(FVector::OneVector);
		}
	}
	else
	{
		Tint(LeftDoor, FLinearColor(0.5f, 0.5f, 0.47f));
		Tint(RightDoor, FLinearColor(0.5f, 0.5f, 0.47f));
	}

	// the car's lining and the frame on the hall side; looks only, the villa's walls do the blocking
	for (const TCHAR* Path : { TEXT("/Game/Unchanged/Art/SM_ElevatorCar.SM_ElevatorCar"), TEXT("/Game/Unchanged/Art/SM_ElevatorHall.SM_ElevatorHall") })
	{
		if (UStaticMesh* Shell = LoadObject<UStaticMesh>(nullptr, Path))
		{
			UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
			Part->SetupAttachment(Root);
			Part->SetStaticMesh(Shell);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->RegisterComponent();
		}
	}
	Tint(Panel, FLinearColor(0.2f, 0.2f, 0.19f));
	if (UStaticMesh* Art = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftHallPanel_E")))
	{
		auto* CallPanel = NewObject<UStaticMeshComponent>(this, TEXT("HallCallPanel"));
		CallPanel->SetupAttachment(Root);
		CallPanel->SetStaticMesh(Art);
		CallPanel->SetRelativeLocation(FVector(118.4f, 87.0f, 98.0f));
		CallPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CallPanel->RegisterComponent();
	}
	for (const bool bUp : { true, false })
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* Button = GetWorld()->SpawnActor<AUnchangedElevatorButton>(
			GetActorTransform().TransformPosition(FVector(121.0f, 87.0f, bUp ? 123.0f : 111.0f)), GetActorRotation(), Params);
		if (Button)
		{
			Button->Cabin = this;
			Button->MakeHallCall(bUp);
			Button->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
			(bUp ? HallUpButton : HallDownButton) = Button;
		}
	}

	// two columns read left to right from inside, lowest floors at the bottom
	for (int32 Floor = 1; Floor <= ButtonCount; ++Floor)
	{
		const int32 Row = (Floor - 1) / 2;
		const bool bLeft = Floor % 2 == 1;
		const FVector Local(PanelX + (bLeft ? 7.0f : -7.0f), 94.0f, 109.0f + Row * 9.0f);

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AUnchangedElevatorButton* Button = GetWorld()->SpawnActor<AUnchangedElevatorButton>(
			GetActorTransform().TransformPosition(Local), GetActorRotation() + FRotator(0.0f, -90.0f, 0.0f), Params);
		if (!Button)
		{
			continue;
		}
		Button->Cabin = this;
		Button->SetFloor(Floor);
		Button->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		Buttons.Add(Button);
	}

	// one target over the whole panel, so the player never has to aim at a single button
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		// Door open and door close, under the panel as on any car, on every day the elevator runs. These two are aimed at
		// one by one: neither sends the car anywhere
		for (const bool bOpen : { true, false })
		{
			const FVector Local(PanelX + (bOpen ? 7.0f : -7.0f), 94.0f, 92.0f);
			AUnchangedElevatorButton* Button = GetWorld()->SpawnActor<AUnchangedElevatorButton>(
				GetActorTransform().TransformPosition(Local), GetActorRotation() + FRotator(0.0f, -90.0f, 0.0f), Params);
			if (Button)
			{
				Button->Cabin = this;
				Button->MakeDoorButton(bOpen);
				Button->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
				(bOpen ? OpenButton : CloseButton) = Button;
			}
		}
		PanelTarget = GetWorld()->SpawnActor<AUnchangedElevatorButton>(GetActorTransform().TransformPosition(FVector(PanelX, 96.5f, 104.0f)), GetActorRotation() + FRotator(0.0f, -90.0f, 0.0f), Params);
		if (PanelTarget)
		{
			PanelTarget->Cabin = this;
			PanelTarget->MakePanel();
			PanelTarget->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
			Panel->SetVisibility(false);
		}

		// the doors from the hall side, just in front of the tape: looked at while the car is sealed, they say why
		HallDoorTarget = GetWorld()->SpawnActor<AUnchangedElevatorButton>(GetActorTransform().TransformPosition(FVector(114.0f, 0.0f, 0.0f)), GetActorRotation(), Params);
		if (HallDoorTarget)
		{
			HallDoorTarget->Cabin = this;
			HallDoorTarget->MakeHallDoor(LeafWidth * 2.0f, LeafHeight);
			HallDoorTarget->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
			// while the car runs it must not stand in the way of aiming or photographing through the open doorway
			HallDoorTarget->SetActorEnableCollision(bSealed);
		}

		// the building's own notice for the car, on the back wall facing the doors
		Notice = GetWorld()->SpawnActor<AUnchangedNoticeBoard>(GetActorTransform().TransformPosition(FVector(-CarHalf + 2.0f, 0.0f, 0.0f)), GetActorRotation(), Params);
		if (Notice)
		{
			Notice->BoardId = TEXT("EV_NOTICE");
			Notice->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		}
	}

	ApplyLobbyFinish();
	ApplyDoors();
	RefreshIndicator(false);
}

int32 AUnchangedElevatorCabin::GetAimedPanelFloor(const APlayerController* PC) const
{
	if (!PC)
	{
		return INDEX_NONE;
	}
	FVector From;
	FRotator Looking;
	PC->GetPlayerViewPoint(From, Looking);
	const FVector Dir = Looking.Vector();
	int32 Best = INDEX_NONE;
	float BestMiss = 5.5f;
	for (const AUnchangedElevatorButton* Button : Buttons)
	{
		if (!Button)
		{
			continue;
		}
		const FVector Face = Button->GetFaceLocation();
		const float Along = FVector::DotProduct(Face - From, Dir);
		if (Along <= 0.0f || Along > 400.0f)
		{
			continue;
		}
		const float Miss = FVector::Dist(From + Dir * Along, Face);
		if (Miss < BestMiss)
		{
			BestMiss = Miss;
			Best = Button->FloorNumber;
		}
	}
	return Best;
}

void AUnchangedElevatorCabin::PressDeadButton(int32 Floor, APlayerController* PC)
{
	if (State != EState::Idle || !PC || bEscort || bSealed)
	{
		return;
	}
	UnlightButtons();
	if (AUnchangedElevatorButton* Button = GetButton(Floor))
	{
		Button->SetLit(true);
	}
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->ShowFieldNote(UUnchangedDeliverySubsystem::GetPlayerId(PC), LOCTEXT("ElevatorDeadButton", "버튼에 불이 들어왔다가 꺼졌다. 엘리베이터는 움직이지 않는다."));
	}
	GetWorldTimerManager().SetTimer(ButtonTimer, this, &AUnchangedElevatorCabin::UnlightButtons, 0.8f, false);
}

int32 AUnchangedElevatorCabin::GetPanelDestination() const
{
	if (ArrivalChimes >= 2)
	{
		return FloorNumber;
	}
	if (FloorNumber != 1)
	{
		return 1;
	}
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery ? Delivery->GetTodayFloorNumber() : 1;
}

void AUnchangedElevatorCabin::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		for (AUnchangedElevatorButton* Button : Buttons)
		{
			if (Button)
			{
				Button->Destroy();
			}
		}
		if (PanelTarget)
		{
			PanelTarget->Destroy();
		}
		for (AUnchangedElevatorButton* Button : { OpenButton.Get(), CloseButton.Get(), HallUpButton.Get(), HallDownButton.Get() })
		{
			if (Button)
			{
				Button->Destroy();
			}
		}
		if (HallDoorTarget)
		{
			HallDoorTarget->Destroy();
		}
		if (Notice)
		{
			Notice->Destroy();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AUnchangedElevatorCabin::ApplyLobbyFinish()
{
	// The same finished hall and car are used through floor 4; floor 4 has damaged leaves.
	TArray<UStaticMeshComponent*> InteriorParts;
	GetComponents<UStaticMeshComponent>(InteriorParts);
	for (UStaticMeshComponent* Part : InteriorParts)
	{
		const UStaticMesh* Art = Part->GetStaticMesh();
		if (Art && Art->GetName() == TEXT("SM_ElevatorCar"))
		{
			if (UStaticMesh* Interior = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCar_D")))
			{
				Part->SetStaticMesh(Interior);
				Part->SetRelativeScale3D(FVector::OneVector);
				Part->EmptyOverrideMaterials();
			}
		}
	}
	// The finished car is wider than the 112 cm opening on every floor.
	// Close the front returns and header with the car's own finish; otherwise
	// the building wall shows through beside closed doors. The sliding leaves
	// move behind these panels and the central opening retains its width.
	struct FFrontReturn { const TCHAR* Name; FVector Position; FVector Size; };
	const FFrontReturn Returns[] = {
		{ TEXT("CabinFrontLeft"), FVector(82.0f, -78.5f, 106.0f), FVector(1.5f, 45.0f, 212.0f) },
		{ TEXT("CabinFrontRight"), FVector(82.0f, 78.5f, 106.0f), FVector(1.5f, 45.0f, 212.0f) },
		{ TEXT("CabinFrontHeader"), FVector(82.0f, 0.0f, 222.0f), FVector(1.5f, 202.0f, 20.0f) },
	};
	for (const FFrontReturn& Spec : Returns)
	{
		UStaticMeshComponent* Return = FindObject<UStaticMeshComponent>(this, Spec.Name);
		if (FloorNumber >= 1 && FloorNumber <= 10 && !Return)
		{
			if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				Return = NewObject<UStaticMeshComponent>(this, FName(Spec.Name));
				Return->SetupAttachment(Root);
				Return->SetStaticMesh(Cube);
				if (UMaterialInterface* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Unchanged/Art/LobbyC/Materials/M_Lobby_LiftWallD.M_Lobby_LiftWallD")))
					Return->SetMaterial(0, Finish);
				Return->SetRelativeLocation(Spec.Position);
				Return->SetRelativeScale3D(Spec.Size / 100.0f);
				Return->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
				Return->RegisterComponent();
			}
		}
		if (Return)
		{
			Return->SetVisibility(FloorNumber >= 1 && FloorNumber <= 10);
			Return->SetCollisionEnabled(FloorNumber >= 1 && FloorNumber <= 10 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
	}
	if (Notice) Notice->SetLabel(TEXT(""));
	if (bLobbyFinishRequested)
	{
		auto ReplaceMesh = [](UStaticMeshComponent* Part, const TCHAR* Path)
		{
			if (UStaticMesh* Art = LoadObject<UStaticMesh>(nullptr, Path))
			{
				Part->SetStaticMesh(Art);
				Part->SetRelativeScale3D(FVector::OneVector);
				Part->EmptyOverrideMaterials();
			}
		};
		ReplaceMesh(LeftDoor, FloorNumber == 4 ? TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_LiftLeaf_Left") : TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftLeaf_D"));
		ReplaceMesh(RightDoor, FloorNumber == 4 ? TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_LiftLeaf_Right") : TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftLeaf_D"));
		TArray<UStaticMeshComponent*> Parts;
		GetComponents<UStaticMeshComponent>(Parts);
		for (UStaticMeshComponent* Part : Parts)
		{
			const UStaticMesh* Art = Part->GetStaticMesh();
			if (Art && Art->GetName() == TEXT("SM_ElevatorCar")) ReplaceMesh(Part, TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LiftCar_D"));
			else if (Art && Art->GetName() == TEXT("SM_ElevatorHall"))
			{
				// Floor 7 has its own 220 cm frame already in the maze wall.
				// Hide the old hall shell there instead of overlapping two frames.
				if (FloorNumber == 7) Part->SetVisibility(false);
				else ReplaceMesh(Part, TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyLiftHall_D"));
			}
		}
		HallSign->SetVisibility(false);
		if (Notice) Notice->SetLabel(TEXT(""));
	}

}

void AUnchangedElevatorCabin::Setup(int32 InFloor, int32 InCarIndex)
{
	// Floors 1 to 4 share the finished hall; floor 4 has its own damaged leaves.
	bLobbyFinishRequested = (InFloor >= 1 && InFloor <= 4) || InFloor == 7 || InFloor == 9 || InFloor == 10;
	FloorNumber = InFloor;
	CarIndex = InCarIndex;
	if (HasActorBegunPlay()) ApplyLobbyFinish();
	if (HallUpButton) HallUpButton->RefreshLobbyCallArea();
	if (HallUpButton) { HallUpButton->SetActorHiddenInGame(InFloor == ButtonCount); HallUpButton->SetActorEnableCollision(InFloor != ButtonCount); }
	if (HallDownButton) { HallDownButton->SetActorHiddenInGame(InFloor == 1); HallDownButton->SetActorEnableCollision(InFloor != 1); }
	FloorId = FName(*FString::Printf(TEXT("F%d"), InFloor));
	RefreshIndicator(false);
	if (InFloor >= SealedFromFloor && !ComesBack(InFloor))
	{
		Seal();
	}
}

bool AUnchangedElevatorCabin::ShouldBeSealed() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	// floors 4 to 6 and 8 never get their cars back; floor 7 and floor 9 up have theirs from the day the elevator runs again
	if (ComesBack(FloorNumber))
	{
		return !Delivery || !Delivery->IsElevatorBack();
	}
	return FloorNumber >= SealedFromFloor || (Delivery && Delivery->IsElevatorOutOfService());
}

void AUnchangedElevatorCabin::Unseal()
{
	bSealed = false;
	CabinLight->SetVisibility(bFloorActive);
	RefreshIndicator(false);
	if (HallDoorTarget)
	{
		HallDoorTarget->SetActorEnableCollision(false);
	}
	DoorOpen = DoorOpenBeforeSeal;
	ApplyDoors();
	for (UStaticMeshComponent* Tape : Tapes)
	{
		Tape->SetVisibility(false);
	}
}

void AUnchangedElevatorCabin::Seal()
{
	bSealed = true;
	CabinLight->SetVisibility(false);
	RefreshIndicator(false);
	if (HallUpButton) HallUpButton->SetLit(false);
	if (HallDownButton) HallDownButton->SetLit(false);
	if (HallDoorTarget)
	{
		HallDoorTarget->SetActorEnableCollision(true);
	}
	DoorOpenBeforeSeal = DoorOpen;
	State = EState::Idle;
	DoorOpen = 0.0f;
	ApplyDoors();
	if (Tapes.Num() > 0)
	{
		for (UStaticMeshComponent* Tape : Tapes)
		{
			Tape->SetVisibility(true);
		}
		return;
	}

	// floor 4 keeps its own seal; every other shut car, the lobby's included, wears floor 6's taped seal (the plain
	// boxes below are only the fallback if the art is missing)
	{
		const TCHAR* SealPath = FloorNumber == 4
			? TEXT("/Game/Unchanged/Art/Floor04/Meshes/SM_F4_LiftSeal")
			: TEXT("/Game/Unchanged/Art/Floor06/Meshes/SM_F6_LiftSeal");
		if (auto* SealArt = LoadObject<UStaticMesh>(nullptr, SealPath))
		{
			auto* SealPart = NewObject<UStaticMeshComponent>(this);
			SealPart->SetupAttachment(Root); SealPart->SetStaticMesh(SealArt);
			SealPart->SetRelativeLocation(FVector(111.5f, 0.0f, 0.0f));
			if (FloorNumber != 4) SealPart->SetRelativeScale3D(FVector(100.0f)); // Blender metre-scale source
			SealPart->SetCollisionEnabled(ECollisionEnabled::NoCollision); SealPart->SetCastShadow(false); SealPart->RegisterComponent();
			Tapes.Add(SealPart); return;
		}
	}

	// two strips of warning tape across the doorway and one straight over them, a little crooked, on the hall side of the frame
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const struct { float Roll, Z, Length; } Strips[] = { { 34.0f, 112.0f, 150.0f }, { -31.0f, 108.0f, 150.0f }, { 3.0f, 96.0f, 128.0f } };
	for (const auto& Strip : Strips)
	{
		UStaticMeshComponent* Tape = NewObject<UStaticMeshComponent>(this);
		Tape->SetupAttachment(Root);
		Tape->SetStaticMesh(Cube);
		Tape->SetMaterial(0, Panel->GetMaterial(0));
		Tape->SetRelativeLocation(FVector(111.5f, 0.0f, Strip.Z));
		Tape->SetRelativeRotation(FRotator(0.0f, 0.0f, Strip.Roll));
		Tape->SetRelativeScale3D(FVector(0.006f, Strip.Length / 100.0f, 0.07f));
		Tape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tape->SetCastShadow(false);
		Tape->RegisterComponent();
		if (UMaterialInstanceDynamic* MID = Tape->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.62f, 0.04f));
		}
		Tapes.Add(Tape);
	}
}

UUnchangedDeliverySubsystem* AUnchangedElevatorCabin::GetDelivery() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
}

bool AUnchangedElevatorCabin::IsInside(const FVector& WorldLocation) const
{
	// the door plane is the middle of the door wall; a pawn's origin is about 90cm above its feet
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	return Local.X > -CarHalf && Local.X < 100.0f && FMath::Abs(Local.Y) < CarHalf && Local.Z > -50.0f && Local.Z < 250.0f;
}

bool AUnchangedElevatorCabin::IsDoorwayBlocked() const
{
	// a capsule anywhere near the leaves would be shut in them
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
		if (Local.X > 34.0f && Local.X < 140.0f && FMath::Abs(Local.Y) < CarHalf && Local.Z > -50.0f && Local.Z < 250.0f)
		{
			return true;
		}
	}
	return false;
}

TArray<APawn*> AUnchangedElevatorCabin::GatherPawnsInside() const
{
	TArray<APawn*> Inside;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (Pawn && IsInside(Pawn->GetActorLocation()))
		{
			Inside.Add(Pawn);
		}
	}
	return Inside;
}

AUnchangedElevatorButton* AUnchangedElevatorCabin::GetButton(int32 Floor) const
{
	for (AUnchangedElevatorButton* Button : Buttons)
	{
		if (Button && Button->FloorNumber == Floor)
		{
			return Button;
		}
	}
	return nullptr;
}

AUnchangedElevatorCabin* AUnchangedElevatorCabin::FindCar(int32 Floor) const
{
	if (Floor == FloorNumber)
	{
		return const_cast<AUnchangedElevatorCabin*>(this);
	}

	// the same car of the target floor, or the only one there
	AUnchangedElevatorCabin* Any = nullptr;
	for (TActorIterator<AUnchangedElevatorCabin> It(GetWorld()); It; ++It)
	{
		if (It->FloorNumber != Floor)
		{
			continue;
		}
		if (It->CarIndex == CarIndex)
		{
			return *It;
		}
		if (!Any)
		{
			Any = *It;
		}
	}
	return Any;
}

void AUnchangedElevatorCabin::SetFloorActive(bool bActive)
{
	bFloorActive = bActive;
	CabinLight->SetVisibility(bActive && !bSealed);
}

bool AUnchangedElevatorCabin::CallFromHall(APlayerController* PC)
{
	if (!PC || bSealed || ShouldBeSealed() || bEscort || !Riders.IsEmpty() || !GatherPawnsInside().IsEmpty()) return false;
	if (State != EState::Idle && State != EState::ClosingIdle && State != EState::Opening) return false;
	EmptyOpenSeconds = 0.0f;
	if (DoorOpen < 1.0f || State == EState::ClosingIdle)
	{
		// One arrival sound as the empty car opens for boarding. Repeated calls while it is already opening
		// do not ring again, and a hall call must not consume the rider's rule-bearing arrival.
		if (State != EState::Opening)
		{
			if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
			{
				Delivery->OnReaction.Broadcast(UUnchangedDeliverySubsystem::GetPlayerId(PC), EUnchangedReaction::Elevator, NAME_None);
			}
		}
		State = EState::Opening;
	}
	else GetWorldTimerManager().SetTimer(ButtonTimer, this, &AUnchangedElevatorCabin::UnlightButtons, 0.6f, false);
	return true;
}

void AUnchangedElevatorCabin::PressDoorButton(bool bOpen, APlayerController* PC)
{
	GetWorldTimerManager().SetTimer(ButtonTimer, this, &AUnchangedElevatorCabin::UnlightButtons, 0.6f, false);
	if (!PC || bSealed || bEscort || (State != EState::Idle && State != EState::Closing && State != EState::ClosingIdle))
	{
		return;
	}

	if (!bOpen)
	{
		if (State == EState::Idle && DoorOpen > 0.0f && !IsWarningPending()) State = EState::ClosingIdle;
		return;
	}
	EmptyOpenSeconds = 0.0f;
	// Open cancels the automatic departure until the passenger leaves and boards again.
	bAutoDepartureArmed = false;
	AutoBoardingSeconds = 0.0f;
	// Opening a closed or closing car does not select or reset a rule-bearing destination.
	if (State == EState::Closing || State == EState::ClosingIdle || (State == EState::Idle && DoorOpen < 1.0f))
	{
		Destination.Reset();
		State = EState::Opening;
		// the timer above was cleared when the doors began to shut
		GetWorldTimerManager().SetTimer(ButtonTimer, this, &AUnchangedElevatorCabin::UnlightButtons, 0.6f, false);
	}

	// day 14 on floor 9, after the message that asks for this button
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	if (FloorNumber == 9 && Delivery && Delivery->AcceptRide(UUnchangedDeliverySubsystem::GetPlayerId(PC)))
	{
		bEscort = true;
		bEscortNoted = false;
		EscortSeconds = 0.0f;
	}
}

void AUnchangedElevatorCabin::PressButton(int32 Floor, APlayerController* PC)
{
	if (State != EState::Idle || !PC || bEscort || bSealed)
	{
		return;
	}

	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();

	UnlightButtons();
	if (AUnchangedElevatorButton* Button = GetButton(Floor))
	{
		Button->SetLit(true);
	}

	if (Delivery && !Delivery->PressElevatorButton(PlayerId, FloorNumber, Floor))
	{
		GetWorldTimerManager().SetTimer(ButtonTimer, this, &AUnchangedElevatorCabin::UnlightButtons, 0.4f, false);
		return;
	}

	AUnchangedElevatorCabin* Car = FindCar(Floor);
	if (!Car)
	{
		// a floor of the building that has no level: the car has nowhere to go
		if (Delivery)
		{
			Delivery->ShowFieldNote(PlayerId, LOCTEXT("ElevatorNoFloor", "버튼에 불이 들어왔다가 꺼졌다. 엘리베이터는 움직이지 않는다."));
		}
		GetWorldTimerManager().SetTimer(ButtonTimer, this, &AUnchangedElevatorCabin::UnlightButtons, 1.0f, false);
		return;
	}

	Destination = Car;
	DestinationFloor = Floor;
	BeginClosing();
}

void AUnchangedElevatorCabin::BeginClosing()
{
	GetWorldTimerManager().ClearTimer(HoldTimer);
	GetWorldTimerManager().ClearTimer(ButtonTimer);
	State = EState::Closing;
}

void AUnchangedElevatorCabin::Depart()
{
	State = EState::Travelling;

	// whoever is still inside now has not got off at this stop
	ArrivalChimes = 1;
	Riders.Reset();
	for (APawn* Pawn : GatherPawnsInside())
	{
		Riders.Add(Pawn);
	}

	AUnchangedElevatorCabin* Car = Destination.Get();
	const bool bSameFloor = !Car || Car->FloorNumber == FloorNumber;
	if (!bSameFloor)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			for (const TWeakObjectPtr<APawn>& Rider : Riders)
			{
				if (Rider.IsValid())
				{
					Delivery->LeaveFloor(UUnchangedDeliverySubsystem::GetPlayerId(Rider->GetController()), FloorId);
				}
			}
		}
	}

	// floor 9, day 14: gone down without the button that was asked for
	if (!bSameFloor && !bEscort)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			for (const TWeakObjectPtr<APawn>& Rider : Riders)
			{
				if (Rider.IsValid())
				{
					Delivery->RideDeparted(UUnchangedDeliverySubsystem::GetPlayerId(Rider->GetController()), FloorNumber);
				}
			}
		}
	}
	bEscort = false;

	RefreshIndicator(true);
	const float Seconds = bSameFloor ? SameFloorSeconds : TravelSeconds + TravelPerFloorSeconds * FMath::Abs(Car->FloorNumber - FloorNumber);
	GetWorldTimerManager().SetTimer(StepTimer, this, &AUnchangedElevatorCabin::FinishTravel, Seconds, false);
}

void AUnchangedElevatorCabin::FinishTravel()
{
	UnlightButtons();

	AUnchangedElevatorCabin* Car = Destination.Get();
	Destination.Reset();
	TArray<TWeakObjectPtr<APawn>> Moving = MoveTemp(Riders);
	Riders.Reset();

	if (!Car || Car == this)
	{
		Arrive(Moving);
		return;
	}

	// everyone keeps where they stood in the car and which way they faced
	const FTransform From = GetActorTransform();
	const FTransform To = Car->GetActorTransform();
	const float YawDelta = Car->GetActorRotation().Yaw - GetActorRotation().Yaw;
	for (const TWeakObjectPtr<APawn>& Rider : Moving)
	{
		APawn* Pawn = Rider.Get();
		if (!Pawn)
		{
			continue;
		}
		const FVector Arrival = To.TransformPosition(From.InverseTransformPosition(Pawn->GetActorLocation()));
		Pawn->TeleportTo(Arrival, Pawn->GetActorRotation() + FRotator(0.0f, YawDelta, 0.0f));
		if (AController* Controller = Pawn->GetController())
		{
			Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(0.0f, YawDelta, 0.0f));
		}
	}
	Car->Arrive(Moving);

	// The departure landing stays shut until somebody calls it.
	RefreshIndicator(false);
	State = EState::Idle;
	DoorOpen = 0.0f;
	EmptyOpenSeconds = 0.0f;
	ApplyDoors();
}

void AUnchangedElevatorCabin::Arrive(const TArray<TWeakObjectPtr<APawn>>& InRiders)
{
	GetWorldTimerManager().ClearTimer(StepTimer);
	GetWorldTimerManager().ClearTimer(ChimeTimer);
	GetWorldTimerManager().ClearTimer(HoldTimer);
	Destination.Reset();

	Riders = InRiders;
	// Do not automatically send a passenger back before they have left this car.
	bAutoDepartureArmed = Riders.IsEmpty();
	bAutoNoticeShown = false;
	AutoBoardingSeconds = 0.0f;
	State = EState::Arriving;
	DoorOpen = 0.0f;
	ApplyDoors();
	RefreshIndicator(false);

	ArrivalChimes = 1;
	if (Riders.IsEmpty())
	{
		BeginOpening();
		return;
	}

	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		ArrivalChimes = Delivery->ArriveByElevator(FloorNumber);
	}
	ChimesLeft = ArrivalChimes;
	Chime();
}

void AUnchangedElevatorCabin::Chime()
{
	// only the riders hear it; the sound is the same one for every ring
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		for (const TWeakObjectPtr<APawn>& Rider : Riders)
		{
			if (Rider.IsValid())
			{
				Delivery->OnReaction.Broadcast(UUnchangedDeliverySubsystem::GetPlayerId(Rider->GetController()), EUnchangedReaction::Elevator, NAME_None);
			}
		}
	}

	if (--ChimesLeft > 0)
	{
		GetWorldTimerManager().SetTimer(ChimeTimer, this, &AUnchangedElevatorCabin::Chime, ChimeGapSeconds, false);
	}
	else
	{
		GetWorldTimerManager().SetTimer(StepTimer, this, &AUnchangedElevatorCabin::BeginOpening, 0.5f, false);
	}
}

void AUnchangedElevatorCabin::BeginOpening()
{
	State = EState::Opening;
}

void AUnchangedElevatorCabin::HoldExpired()
{
	// nobody pressed anything after the second chime: the doors shut and open again properly
	if (!IsWarningPending() || GatherPawnsInside().IsEmpty())
	{
		return;
	}
	Destination = this;
	DestinationFloor = FloorNumber;
	BeginClosing();
}

void AUnchangedElevatorCabin::UnlightButtons()
{
	for (AUnchangedElevatorButton* Button : Buttons)
	{
		if (Button)
		{
			Button->SetLit(false);
		}
	}
	for (AUnchangedElevatorButton* Button : { OpenButton.Get(), CloseButton.Get(), HallUpButton.Get(), HallDownButton.Get() })
	{
		if (Button)
		{
			Button->SetLit(false);
		}
	}
}

void AUnchangedElevatorCabin::WatchRiders()
{
	UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	for (int32 i = Riders.Num() - 1; i >= 0; --i)
	{
		APawn* Pawn = Riders[i].Get();
		if (!Pawn)
		{
			Riders.RemoveAt(i);
			continue;
		}
		if (IsInside(Pawn->GetActorLocation()))
		{
			continue;
		}

		Riders.RemoveAt(i);
		if (Delivery)
		{
			Delivery->StepOutOfElevator(UUnchangedDeliverySubsystem::GetPlayerId(Pawn->GetController()), FloorNumber, ArrivalChimes);
		}
	}
}

void AUnchangedElevatorCabin::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// from the day the elevator is out, every car is shut and taped, the lobby's too: the way up is the stairs.
	// Never while it is moving or someone stands in it; the day changes with everyone in the lobby
	if (const bool bShould = ShouldBeSealed(); bShould != bSealed)
	{
		bool bOccupied = Riders.Num() > 0;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && !bOccupied; ++It)
		{
			const APawn* Pawn = It->IsValid() ? It->Get()->GetPawn() : nullptr;
			bOccupied = Pawn && IsInside(Pawn->GetActorLocation());
		}
		if (!bShould)
		{
			Unseal();
		}
		else if (State == EState::Idle && !bOccupied)
		{
			Seal();
		}
	}

	// the car's own light is on while its doors are open or someone rides in it: lit behind shut doors, it showed as a
	// thin bright line down the leaves' edge in a dark hall (floor 3)
	{
		bool bSomeoneIn = Riders.Num() > 0;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && !bSomeoneIn; ++It)
		{
			const APawn* Pawn = It->IsValid() ? It->Get()->GetPawn() : nullptr;
			bSomeoneIn = Pawn && IsInside(Pawn->GetActorLocation());
		}
		const bool bLit = bFloorActive && !bSealed && (DoorOpen > 0.01f || bSomeoneIn);
		if (CabinLight->IsVisible() != bLit)
		{
			CabinLight->SetVisibility(bLit);
		}
	}

	// a sealed car never moves and never opens
	if (bSealed)
	{
		return;
	}

	const float Step = DeltaSeconds / DoorSeconds;
	switch (State)
	{
	case EState::ClosingIdle:
		WatchRiders();
		if (IsDoorwayBlocked())
		{
			EmptyOpenSeconds = 0.0f;
			State = EState::Opening;
		}
		else
		{
			DoorOpen = FMath::Max(0.0f, DoorOpen - Step);
			ApplyDoors();
			if (DoorOpen <= 0.0f) { State = EState::Idle; UnlightButtons(); }
		}
		break;

	case EState::Closing:
		// slipping out while the doors shut is still getting off here
		WatchRiders();

		// the ride that was asked for does not leave without the one who asked
		if (bEscort && GatherPawnsInside().IsEmpty())
		{
			Destination.Reset();
			State = EState::Opening;
			break;
		}

		// like a real car, the doors give way to whoever stands in them
		if (IsDoorwayBlocked())
		{
			DoorOpen = FMath::Min(1.0f, DoorOpen + Step);
		}
		else
		{
			DoorOpen = FMath::Max(0.0f, DoorOpen - Step);
			if (DoorOpen <= 0.0f)
			{
				Depart();
			}
		}
		ApplyDoors();
		break;

	case EState::Opening:
		DoorOpen = FMath::Min(1.0f, DoorOpen + Step);
		ApplyDoors();
		if (DoorOpen >= 1.0f)
		{
			State = EState::Idle;
			EmptyOpenSeconds = 0.0f;
			UnlightButtons();
			if (IsWarningPending())
			{
				GetWorldTimerManager().SetTimer(HoldTimer, this, &AUnchangedElevatorCabin::HoldExpired, HoldSeconds, false);
			}
		}
		break;

	case EState::Idle:
	{
		WatchRiders();

		const TArray<APawn*> Inside = GatherPawnsInside();
		InsideSeconds = Inside.IsEmpty() ? 0.0f : InsideSeconds + DeltaSeconds;
		EmptyOpenSeconds = DoorOpen > 0.0f && Inside.IsEmpty() && !IsDoorwayBlocked() ? EmptyOpenSeconds + DeltaSeconds : 0.0f;
		// Floor 10: the car stands open on the corridor while the worker is up there, except once a day when it shuts
		// and is gone a while (board line 4: nothing goes down while its doors are shut)
		if (UUnchangedDeliverySubsystem* Line = FloorNumber == 10 && !bEscort ? GetDelivery() : nullptr; Line && Line->GetCurrentDay() >= 15 && Inside.IsEmpty())
		{
			const APlayerController* Worker = GetWorld()->GetFirstPlayerController();
			const bool bUpHere = Worker && Line->GetPlayerFloor(UUnchangedDeliverySubsystem::GetPlayerId(Worker)) == FName(TEXT("F10"));
			if (Line->F10CarAway())
			{
				if (DoorOpen > 0.0f && !IsDoorwayBlocked())
				{
					UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 10: the car shuts for its day out"));
					GetWorldTimerManager().ClearTimer(HoldTimer);
					State = EState::ClosingIdle;
				}
				break;
			}
			if (bUpHere)
			{
				if (DoorOpen < 1.0f)
				{
					if (DoorOpen <= 0.0f)
					{
						UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 10: the car opens on the corridor again"));
					}
					State = EState::Opening;
				}
				EmptyOpenSeconds = 0.0f;
				break;
			}
		}
		if (!bEscort && EmptyOpenSeconds >= EmptyDoorHoldSeconds)
		{
			GetWorldTimerManager().ClearTimer(HoldTimer);
			State = EState::ClosingIdle;
		}
		UUnchangedDeliverySubsystem* Delivery = GetDelivery();
		if (bEscort)
		{
			// The doors stand open on the corridor with nobody in it. One line, and they shut by themselves. The count
			// only runs while the player is in the car
			EscortSeconds += Inside.IsEmpty() ? 0.0f : DeltaSeconds;
			if (!bEscortNoted && EscortSeconds >= 1.5f && Delivery && !Inside.IsEmpty())
			{
				bEscortNoted = true;
				Delivery->ShowFieldNote(UUnchangedDeliverySubsystem::GetPlayerId(Inside[0]->GetController()), LOCTEXT("ElevatorDipped", "칸이 한 번 내려앉았다."));
			}
			if (EscortSeconds >= 3.0f && !Inside.IsEmpty())
			{
				if (AUnchangedElevatorCabin* Lobby = FindCar(1))
				{
					Destination = Lobby;
					DestinationFloor = 1;
					BeginClosing();
				}
			}
		}
		else if (Delivery && InsideSeconds >= 1.5f)
		{
			for (const APawn* Pawn : Inside)
			{
				Delivery->NoteInElevator(UUnchangedDeliverySubsystem::GetPlayerId(Pawn->GetController()), FloorNumber);
			}
		}

		if (Inside.IsEmpty())
		{
			bAutoDepartureArmed = true;
			bAutoNoticeShown = false;
			AutoBoardingSeconds = 0.0f;
		}
		else if (bAutoDepartureArmed && !bEscort && !IsWarningPending() && !IsDoorwayBlocked())
		{
			APlayerController* PC = Cast<APlayerController>(Inside[0]->GetController());
			const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
			const AUnchangedPlayerController* Worker = Cast<AUnchangedPlayerController>(PC);
			// Reading a tablet and the day-14 open-button choice must not be cut short.
			const bool bWaitingForChoice = Delivery && Delivery->HasPendingRideOffer(PlayerId);
			if (PC && !(Worker && Worker->IsTabletOpen()) && !bWaitingForChoice)
			{
				const int32 To = GetPanelDestination();
				if (To != FloorNumber && FindCar(To))
				{
					if (!bAutoNoticeShown && Delivery)
					{
						bAutoNoticeShown = true;
						Delivery->ShowFieldNote(PlayerId, FText::Format(LOCTEXT("ElevatorAutoDepart", "잠시 후 {0}층으로 이동합니다. 열림 버튼으로 출발을 취소할 수 있습니다."), To));
					}
					AutoBoardingSeconds += DeltaSeconds;
					if (AutoBoardingSeconds >= 6.0f)
					{
						bAutoDepartureArmed = false;
						PressButton(To, PC);
					}
				}
			}
		}
		break;
	}

	default:
		break;
	}
}

void AUnchangedElevatorCabin::ApplyDoors()
{
	const float Offset = LeafWidth * DoorOpen;
	LeftDoor->SetRelativeLocation(FVector(LeafX, -LeafWidth * 0.5f - Offset, LeafHeight * 0.5f));
	RightDoor->SetRelativeLocation(FVector(LeafX, LeafWidth * 0.5f + Offset, LeafHeight * 0.5f));
}

void AUnchangedElevatorCabin::RefreshIndicator(bool bMoving)
{
	Indicator->SetText(FText::FromString(bMoving ? TEXT("-") : FString::FromInt(FloorNumber)));
	HallIndicator->SetText(FText::FromString(bSealed ? TEXT("--") : (bMoving ? TEXT("-") : FString::FromInt(FloorNumber))));
}

// ---------------------------------------------------------------------------

AUnchangedRecoveredBook::AUnchangedRecoveredBook()
{
	SetBox(FVector(24.0f, 17.0f, 4.0f), FLinearColor(0.35f, 0.05f, 0.04f));
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("BookName", "책");
}

void AUnchangedRecoveredBook::BeginPlay()
{
	Super::BeginPlay();
	SetVisualArt(TEXT("/Game/Unchanged/Art/LobbyC/RecoveredBook/SM_RecoveredRedBook/StaticMeshes/SM_RecoveredRedBook"), FVector::ZeroVector);

	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedRecoveredBook::RefreshVisibility);
	}
	RefreshVisibility();
}

void AUnchangedRecoveredBook::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->OnStateChanged.Remove(StateHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool AUnchangedRecoveredBook::IsInteractable() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->GetBookState() == EUnchangedBookState::Placed;
}

void AUnchangedRecoveredBook::RefreshVisibility()
{
	const bool bVisible = IsInteractable();
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}

FText AUnchangedRecoveredBook::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("BookPrompt", "E 줍기");
}

void AUnchangedRecoveredBook::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (Input == EUnchangedInput::Primary)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			Delivery->CollectBook(UUnchangedDeliverySubsystem::GetPlayerId(PC));
		}
	}
}

// ---------------------------------------------------------------------------

AUnchangedStairDoor::AUnchangedStairDoor()
{
	// the actor origin is the hinge, so the door swings from its edge
	const float Width = 110.0f;
	SetBox(FVector(8.0f, Width, 210.0f), FLinearColor(0.12f, 0.16f, 0.12f));
	UsePaintedMetal();
	Mesh->SetRelativeLocation(FVector(0.0f, Width * 0.5f, 105.0f));
	DisplayName = LOCTEXT("StairDoorName", "비상구");

	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	Handle->SetupAttachment(Root);
	Handle->SetStaticMesh(Mesh->GetStaticMesh());
	Handle->SetRelativeLocation(FVector(0.0f, Width - 12.0f, 105.0f));
	Handle->SetRelativeScale3D(FVector(16.0f, 12.0f, 3.0f) / 100.0f);
	Handle->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AUnchangedStairDoor::SetRepairedArt(UStaticMesh* Leaf, UStaticMesh* Arm)
{
	if (!Leaf || !Arm || Art) return;
	Art = NewObject<UStaticMeshComponent>(this, TEXT("RepairedDoorLeaf"));
	Art->SetupAttachment(Root);
	Art->SetStaticMesh(Leaf);
	Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Art->RegisterComponent();
	Mesh->SetVisibility(false);
	Handle->SetVisibility(false);
	Label->SetVisibility(false);
	Tags.AddUnique(TEXT("RepairedLobbyDoor"));
	// This anchor stays on the building while the actor rotates about its hinge.
	USceneComponent* Anchor = NewObject<USceneComponent>(this, TEXT("CloserFixedAnchor"));
	Anchor->SetupAttachment(Root);
	Anchor->SetAbsolute(true, true, true);
	Anchor->RegisterComponent();
	Anchor->SetWorldLocation(GetActorTransform().TransformPosition(FVector(-15.0f, 5.5f, 207.5f)));
	for (const FName Name : { FName(TEXT("CloserArmA")), FName(TEXT("CloserArmB")) })
	{
		UStaticMeshComponent* Link = NewObject<UStaticMeshComponent>(this, Name);
		Link->SetupAttachment(Root);
		Link->SetStaticMesh(Arm);
		Link->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Link->RegisterComponent();
	}
	UpdateCloser();
}

void AUnchangedStairDoor::UpdateCloser()
{
	if (!Tags.Contains(TEXT("RepairedLobbyDoor"))) return;
	USceneComponent* Anchor = nullptr;
	UStaticMeshComponent* Links[2] = { nullptr, nullptr };
	TInlineComponentArray<USceneComponent*> Parts(this);
	for (USceneComponent* Part : Parts)
	{
		if (Part->GetFName() == TEXT("CloserFixedAnchor")) Anchor = Part;
		else if (Part->GetFName() == TEXT("CloserArmA")) Links[0] = Cast<UStaticMeshComponent>(Part);
		else if (Part->GetFName() == TEXT("CloserArmB")) Links[1] = Cast<UStaticMeshComponent>(Part);
	}
	if (!Anchor || !Links[0] || !Links[1]) return;
	const FVector A = GetActorTransform().TransformPosition(FVector(-9.0f, 30.0f, 207.5f));
	const FVector B = Anchor->GetComponentLocation();
	const FVector Delta = B - A;
	const float Distance = FMath::Max(Delta.Size(), 0.01f);
	const FVector Along = Delta / Distance;
	const float Reach = (28.0f * 28.0f - 30.0f * 30.0f + Distance * Distance) / (2.0f * Distance);
	const float Offset = FMath::Sqrt(FMath::Max(0.0f, 28.0f * 28.0f - Reach * Reach));
	const FVector Joint = A + Reach * Along - Offset * FVector(-Along.Y, Along.X, 0.0f);
	const FVector Points[3] = { A, Joint, B };
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector Span = Points[i + 1] - Points[i];
		Links[i]->SetWorldLocationAndRotation(Points[i], Span.Rotation());
		Links[i]->SetWorldScale3D(FVector(Span.Size() / 100.0f, 1.0f, 1.0f));
	}
}

#if WITH_EDITOR
// Local asset regression check: operates only on the tagged test door and never
// changes delivery/save state or unlocks any other door.
static FAutoConsoleCommandWithWorldAndArgs GDoorRepairQA(
	TEXT("Unchanged.DoorRepairQA"), TEXT("Unchanged.DoorRepairQA open|close: test the repaired lobby door without changing progress"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World || !World->IsGameWorld() || Args.Num() != 1) return;
		for (TActorIterator<AUnchangedStairDoor> It(World); It; ++It)
		{
			if (!It->Tags.Contains(TEXT("RepairedLobbyDoor"))) continue;
			if (Args[0] == TEXT("close")) It->Close();
			else if (Args[0] == TEXT("open"))
			{
				if (APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0))
				{
					const FVector From = Player->GetActorLocation();
					It->Open(&From);
				}
			}
		}
	}));
#endif

FText AUnchangedStairDoor::GetPrompt(const APlayerController* PC) const
{
	return bOpen && !bClosing ? LOCTEXT("StairDoorPromptClose", "E 문 닫기") : LOCTEXT("StairDoorPrompt", "E 문 열기");
}

void AUnchangedStairDoor::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (Input != EUnchangedInput::Primary)
	{
		return;
	}

	// an open door is shut by hand, and one swinging shut is caught and opened again
	if (bOpen)
	{
		bClosing = !bClosing;
		AwayTime = 0.0f;
		SetActorTickEnabled(true);
		if (USoundBase* Push = LoadObject<USoundBase>(nullptr, TEXT("/Game/Unchanged/Audio/SW_StairDoor.SW_StairDoor")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Push, GetActorLocation() + FVector(0.0f, 0.0f, 105.0f), 0.6f);
		}
		return;
	}

	if (bUnlocked)
	{
		const APawn* Pusher = PC ? PC->GetPawn() : nullptr;
		const FVector From = Pusher ? Pusher->GetActorLocation() : FVector::ZeroVector;
		Open(Pusher ? &From : nullptr);
	}
	else if (const UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->ShowFieldNote(UUnchangedDeliverySubsystem::GetPlayerId(PC), LOCTEXT("StairDoorLocked", "잠겨 있다."));
	}
}

void AUnchangedStairDoor::Open(const FVector* From)
{
	if (bOpen)
	{
		return;
	}
	bOpen = true;
	ClosedYaw = GetActorRotation().Yaw;
	if (From)
	{
		// the leaf lies along the actor's Y from the hinge; a positive turn carries it toward -X, away from someone standing on +X
		const float Side = FVector::DotProduct(*From - GetActorLocation(), GetActorForwardVector());
		// every stair door is pushed: it swings away from whoever opens it, from either side
		SwingYaw = FMath::Abs(SwingYaw) * (Side >= 0.0f ? 1.0f : -1.0f);
		if (USoundBase* Push = LoadObject<USoundBase>(nullptr, TEXT("/Game/Unchanged/Audio/SW_StairDoor.SW_StairDoor")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Push, GetActorLocation() + FVector(0.0f, 0.0f, 105.0f));
		}
	}
	// Pushed by hand, the leaf stays solid as it swings and where it rests, and its closer shuts it once the way is clear.
	// Opened with nobody pushing (the scripted run opens every door at once and walks through them all day), it is
	// propped: out of the way and left open
	bPropped = From == nullptr;
	bClosing = false;
	AwayTime = 0.0f;
	if (bPropped)
	{
		SetActorEnableCollision(false);
	}
	SetBlocksWalker(false);
	SetActorTickEnabled(true);
}

void AUnchangedStairDoor::SetBlocksWalker(bool bBlocks)
{
	// an open leaf never stands in the way: the player walks through its swing; shut, it is a wall again
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts)
	{
		if (Part && Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		{
			Part->SetCollisionResponseToChannel(ECC_Pawn, bBlocks ? ECR_Block : ECR_Ignore);
		}
	}
}

void AUnchangedStairDoor::Close()
{
	if (!bOpen)
	{
		return;
	}
	// nobody is there to see it: the day changes with the player in the lobby, behind a black screen
	bOpen = false;
	bClosing = false;
	Swung = 0.0f;
	SetActorRotation(FRotator(0.0f, ClosedYaw, 0.0f));
	UpdateCloser();
	SetActorEnableCollision(true);
	SetBlocksWalker(true);
	SetActorTickEnabled(false);
}

void AUnchangedStairDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bClosing)
	{
		// a closer pushes, it does not shove: with someone in the way the leaf rests against them until they step out
		if (IsPlayerInSwing())
		{
			return;
		}
		Swung = FMath::Max(Swung - 2.2f * DeltaSeconds, 0.0f);
		SetActorRotation(FRotator(0.0f, ClosedYaw + SwingYaw * Swung, 0.0f));
	UpdateCloser();
		if (Swung <= 0.0f)
		{
			bOpen = false;
			bClosing = false;
			// a propped door shut by hand is a door again
			bPropped = false;
			SetActorEnableCollision(true);
			SetBlocksWalker(true);
			SetActorTickEnabled(false);
		}
		return;
	}

	Swung = FMath::Min(Swung + 2.0f * DeltaSeconds, 1.0f);
	SetActorRotation(FRotator(0.0f, ClosedYaw + SwingYaw * Swung, 0.0f));
	UpdateCloser();
	if (Swung < 1.0f)
	{
		return;
	}
	if (bPropped)
	{
		SetActorTickEnabled(false);
		return;
	}

	// A door closer, as every stair door has: once whoever came through has gone a few steps, it swings shut by itself.
	// Measured from the middle of the doorway, so standing in it holds the door
	const FVector Doorway = GetActorLocation() + FRotator(0.0f, ClosedYaw, 0.0f).RotateVector(FVector(0.0f, 55.0f, 0.0f));
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bAway = !Player || (FVector::Dist2D(Player->GetActorLocation(), Doorway) > 110.0f && !IsPlayerInSwing()) || FMath::Abs(Player->GetActorLocation().Z - Doorway.Z) > 250.0f;
	AwayTime = bAway ? AwayTime + DeltaSeconds : 0.0f;
	if (AwayTime > 0.25f)
	{
		bClosing = true;
		if (USoundBase* Push = LoadObject<USoundBase>(nullptr, TEXT("/Game/Unchanged/Audio/SW_StairDoor.SW_StairDoor")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Push, GetActorLocation() + FVector(0.0f, 0.0f, 105.0f), 0.6f);
		}
	}
}

bool AUnchangedStairDoor::IsPlayerInSwing() const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || FMath::Abs(Player->GetActorLocation().Z - GetActorLocation().Z - 90.0f) > 150.0f)
	{
		return false;
	}
	// the leaf lies along the closed door's Y from the hinge, about 110 long; a capsule's width more is the reach
	const FVector Local = FRotator(0.0f, ClosedYaw, 0.0f).UnrotateVector(Player->GetActorLocation() - GetActorLocation());
	const float Reach = FVector2D(Local.X, Local.Y).Size();
	constexpr float Leaf = 115.0f;
	constexpr float Body = 40.0f;
	if (Reach > Leaf + Body || Reach < 1.0f)
	{
		return false;
	}
	// the angle the player stands at, measured as the leaf's yaw is (+Y turned by the yaw), and the leaf's own
	const float At = FMath::RadiansToDegrees(FMath::Atan2(-Local.X, Local.Y));
	const float Leafs = SwingYaw * Swung;
	const float Margin = FMath::RadiansToDegrees(FMath::Asin(FMath::Min(Body / Reach, 1.0f)));
	return At >= FMath::Min(0.0f, Leafs) - Margin && At <= FMath::Max(0.0f, Leafs) + Margin;
}

AUnchangedExitDoor::AUnchangedExitDoor()
{
	SetBox(FVector(10.0f, 180.0f, 225.0f), FLinearColor(0.12f, 0.16f, 0.12f));
	PlaceLabel(245.0f, 6.0f, 22.0f);
	Label->SetText(FText::FromString(TEXT("EXIT")));
	ArtPath = TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_LobbyEntrance_Approved");
	DisplayName = LOCTEXT("ExitName", "현관");
}

FText AUnchangedExitDoor::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->GetStage() == EUnchangedStage::DayDone
		? LOCTEXT("ExitPromptDay", "E 퇴근하기")
		: LOCTEXT("ExitPrompt", "E 밖으로 나가기");
}

void AUnchangedExitDoor::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (Input == EUnchangedInput::Primary)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			Delivery->TryExit(UUnchangedDeliverySubsystem::GetPlayerId(PC));
		}
	}
}

#undef LOCTEXT_NAMESPACE

// Unchanged.CheckNotes: every record in the world, where its picture is against the wall behind it and above the floor
// under it. A record more than a few centimetres off its wall, or high in the air, is logged as FLOATING
static FAutoConsoleCommandWithWorld GCheckNotes(TEXT("Unchanged.CheckNotes"), TEXT("Log records whose art is off the wall or floating"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (!World) return;
		int32 Count = 0, Bad = 0;
		for (TActorIterator<AUnchangedExplorerNote> It(World); It; ++It)
		{
			AUnchangedExplorerNote* Note = *It;
			const UStaticMeshComponent* Pic = Note->GetArtComponent();
			const FBox Box = Pic && Pic->IsVisible() ? Pic->Bounds.GetBox() : Note->GetComponentsBoundingBox(false);
			const FVector Centre = Box.GetCenter();
			FCollisionQueryParams Params(TEXT("CheckNotes"), false, Note);
			FHitResult Back, Down;
			const FVector Out = Note->GetActorForwardVector();
			const bool bWall = World->LineTraceSingleByChannel(Back, Centre + Out * 5.0f, Centre - Out * 80.0f, ECC_Visibility, Params);
			const bool bFloor = World->LineTraceSingleByChannel(Down, Centre, Centre - FVector(0, 0, 400.0f), ECC_Visibility, Params);
			const float WallGap = bWall ? Back.Distance - 5.0f : 999.0f;
			const float Height = bFloor ? Down.Distance : 999.0f;
			const bool bLying = Box.GetSize().Z < 3.0f;
			// the waybill on floor 7 is on the face of the box sunk in the wall (the box has no collision), so its wall is
			// the box's depth behind it
			const bool bOnBox = Note->EvidenceId == TEXT("EV-7-W1") && WallGap < 20.0f;
			// a trace that starts inside something reads a gap of -5: the picture is sunk in the wall (hidden records
			// waiting at the origin are not in the world yet)
			const bool bBuried = !Note->IsHidden() && !bLying && WallGap < -1.0f;
			const bool bFloating = bBuried || (bLying ? Height > 6.0f : ((WallGap > 6.0f && !bOnBox) || Height > 260.0f));
			++Count;
			if (bFloating) ++Bad;
			UE_LOG(LogTemp, Display, TEXT("CheckNotes %s %s at %s: wall gap %.1f, above floor %.1f%s"), bBuried ? TEXT("BURIED") : bFloating ? TEXT("FLOATING") : TEXT("ok"),
				*Note->EvidenceId.ToString(), *Centre.ToCompactString(), WallGap, Height, bLying ? TEXT(" (lying)") : bOnBox ? TEXT(" (on the box)") : TEXT(""));
		}
		UE_LOG(LogTemp, Display, TEXT("CheckNotes: %d records, %d floating"), Count, Bad);
	}));
