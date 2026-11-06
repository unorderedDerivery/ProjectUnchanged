// ProjectUnchanged - interactable greybox actors

#include "UnchangedInteractables.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Unchanged"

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

void AUnchangedInteractable::SetLabel(const FString& Text)
{
	Label->SetText(FText::FromString(Text));
	DisplayName = FText::Format(LOCTEXT("RoomName", "{0}호"), FText::FromString(Text));
}

void AUnchangedInteractable::SetBox(const FVector& SizeCm, const FLinearColor& Color)
{
	// the engine cube is 100cm and centered on its pivot
	Mesh->SetRelativeScale3D(SizeCm / 100.0f);
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, SizeCm.Z * 0.5f));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BaseMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, BaseMaterial.Object);
	}

	// tinted in BeginPlay since dynamic material instances can't be made in the constructor
	Tint = Color;
}

void AUnchangedInteractable::PlaceLabel(float Height, float FrontOffset, float WorldSize)
{
	Label->SetRelativeLocation(FVector(FrontOffset, 0.0f, Height));
	Label->SetWorldSize(WorldSize);
}

void AUnchangedInteractable::BeginPlay()
{
	Super::BeginPlay();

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
	DisplayName = LOCTEXT("CounterName", "관리실 카운터");
}

FText AUnchangedCargoCounter::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("CounterPrompt", "E 화물 수령");
}

void AUnchangedCargoCounter::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (Input == EUnchangedInput::Primary)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			Delivery->PickupCargo(UUnchangedDeliverySubsystem::GetPlayerId(PC));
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
	DisplayName = LOCTEXT("NoticeName", "게시판");
}

FText AUnchangedNoticeBoard::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("NoticePrompt", "E 읽기  ·  C 카메라로 촬영해야 태블릿에 남음");
}

void AUnchangedNoticeBoard::Interact(EUnchangedInput Input, APlayerController* PC)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	AUnchangedPlayerController* Player = Cast<AUnchangedPlayerController>(PC);
	if (Input == EUnchangedInput::Primary && Delivery && Player)
	{
		Player->OpenDocument(Delivery->ResolveBoard(BoardId));
	}
}

void AUnchangedNoticeBoard::OnPhotographed(APlayerController* PC)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->CaptureRecord(UUnchangedDeliverySubsystem::GetPlayerId(PC), Delivery->ResolveBoard(BoardId));
	}
}

// ---------------------------------------------------------------------------

AUnchangedDeliveryDoor::AUnchangedDeliveryDoor()
{
	SetBox(FVector(8.0f, 100.0f, 210.0f), FLinearColor(0.18f, 0.2f, 0.22f));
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
}

FText AUnchangedDeliveryDoor::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const bool bCarrying = Delivery && Delivery->IsCarryingFor(UUnchangedDeliverySubsystem::GetPlayerId(PC), DoorId);

	return bCarrying
		? LOCTEXT("DoorPromptCargo", "E 조사  ·  R 노크  ·  F 화물 두기")
		: LOCTEXT("DoorPrompt", "E 조사  ·  R 노크");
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
		Delivery->InvestigateDoor(PlayerId, DoorId);
		break;
	case EUnchangedInput::Knock:
		Delivery->KnockDoor(PlayerId, DoorId);
		break;
	case EUnchangedInput::Place:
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

void AUnchangedDeliveryDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	GapLight->SetVisibility(Delivery && Delivery->IsDoorLit(DoorId));
}

// ---------------------------------------------------------------------------

AUnchangedExplorerNote::AUnchangedExplorerNote()
{
	SetBox(FVector(2.0f, 22.0f, 28.0f), FLinearColor(0.75f, 0.7f, 0.55f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, 140.0f));
	PlaceLabel(170.0f, 2.0f, 10.0f);
	Label->SetText(FText::FromString(TEXT("MEMO")));
	DisplayName = LOCTEXT("NoteName", "누군가의 메모");
}

FText AUnchangedExplorerNote::GetPrompt(const APlayerController* PC) const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->IsRecordCaptured(EvidenceId)
		? LOCTEXT("NoteReread", "E 다시 읽기  ·  촬영해 회수함")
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

AUnchangedElevator::AUnchangedElevator()
{
	SetBox(FVector(10.0f, 160.0f, 220.0f), FLinearColor(0.45f, 0.45f, 0.42f));
	PlaceLabel(245.0f, 6.0f, 20.0f);
	Label->SetText(FText::FromString(TEXT("ELEVATOR")));
	DisplayName = LOCTEXT("ElevatorName", "엘리베이터");
}

FText AUnchangedElevator::GetPrompt(const APlayerController* PC) const
{
	return FText::Format(LOCTEXT("ElevatorPrompt", "E {0}으로 이동"), TargetName);
}

void AUnchangedElevator::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (Input != EUnchangedInput::Primary || !PC)
	{
		return;
	}

	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->LeaveFloor(UUnchangedDeliverySubsystem::GetPlayerId(PC), FloorId);
	}

	if (APawn* Pawn = PC->GetPawn())
	{
		const FRotator TargetRotation(0.0f, TargetYaw, 0.0f);
		Pawn->TeleportTo(TargetLocation, TargetRotation);
		PC->SetControlRotation(TargetRotation);
	}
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

AUnchangedExitDoor::AUnchangedExitDoor()
{
	SetBox(FVector(10.0f, 120.0f, 220.0f), FLinearColor(0.12f, 0.16f, 0.12f));
	PlaceLabel(245.0f, 6.0f, 22.0f);
	Label->SetText(FText::FromString(TEXT("EXIT")));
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
