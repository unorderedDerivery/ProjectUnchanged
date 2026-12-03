// ProjectUnchanged - a box adrift on a flooded floor

#include "UnchangedFloatingBox.h"
#include "UnchangedDeliverySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	// the same cardboard box the counter hands out, as far as anyone can tell
	const FVector BoxSize(38.0f, 28.0f, 22.0f);
}

AUnchangedFloatingBox::AUnchangedFloatingBox()
{
	PrimaryActorTick.bCanEverTick = true;

	SetBox(BoxSize, FLinearColor(0.42f, 0.31f, 0.2f));
	// Something afloat is aimed at and never walked on: the walker wades through it. It blocked the body, and walking
	// into it lifted the worker onto a floating box or sheet and dropped them off again
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Mesh->CanCharacterStepUpOn = ECB_No;
	Label->SetText(FText::GetEmpty());
	DisplayName = LOCTEXT("FloatingBoxName", "상자");
}

void AUnchangedFloatingBox::BeginPlay()
{
	Super::BeginPlay();
	// Preserve the original collision/aim box and all floating behaviour; replace only its appearance.
	// Floating pages inherit this class and must remain paper.
	if (!IsA<AUnchangedFloatingPaper>())
	{
		if (UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_18_parcel_wet")))
		{
			Art = NewObject<UStaticMeshComponent>(this, TEXT("WetParcelArt"));
			Art->SetupAttachment(Root);
			Art->SetStaticMesh(Model);
			Art->SetRelativeTransform(Mesh->GetRelativeTransform());
			Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Art->RegisterComponent();
			Mesh->SetVisibility(false);
		}
	}

	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedFloatingBox::RefreshVisibility);
	}
	RefreshVisibility();
}

void AUnchangedFloatingBox::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Delivery->OnStateChanged.Remove(StateHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool AUnchangedFloatingBox::IsInteractable() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->IsFloatingBoxThere(BoxId);
}

void AUnchangedFloatingBox::RefreshVisibility()
{
	const bool bVisible = IsInteractable();
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
	SetActorTickEnabled(bVisible);
}

void AUnchangedFloatingBox::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const FUnchangedDriftingBox* Def = Delivery ? Delivery->GetFloatingBoxes().FindByPredicate([this](const FUnchangedDriftingBox& B) { return B.BoxId == BoxId; }) : nullptr;
	if (!Def)
	{
		return;
	}

	// rides the water as it rises and falls, bobbing a finger's width and turning a little, never quite still
	Age += DeltaSeconds;
	const float Water = Delivery->GetWaterHeight(Def->FloorId);
	RideCm = RideCm <= 0.0f ? Water : FMath::FInterpConstantTo(RideCm, Water, DeltaSeconds, 1.2f);

	FVector Location = GetActorLocation();
	Location.Z = FloorZ + RideCm - DraughtCm + FMath::Sin(Age * 1.3f) * 0.7f;
	SetActorLocation(Location);
	SetActorRotation(FRotator(FMath::Sin(Age * 0.9f) * 2.0f, GetActorRotation().Yaw + DeltaSeconds * 2.5f, FMath::Sin(Age * 0.7f + 1.0f) * 2.5f));
}

FText AUnchangedFloatingBox::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("FloatingBoxPrompt", "E 줍기");
}

void AUnchangedFloatingBox::Interact(EUnchangedInput Input, APlayerController* PC)
{
	if (Input == EUnchangedInput::Primary)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetDelivery())
		{
			Delivery->TakeFloatingBox(UUnchangedDeliverySubsystem::GetPlayerId(PC), BoxId);
		}
	}
}

AUnchangedFloatingPaper::AUnchangedFloatingPaper()
{
	// The size, the colour and the name of the torn pages picked up off the floors below (AUnchangedTornPage).
	// Down there the thing tore the records; here it wants them read, so it tears nothing and floats what the
	// player has learned to pick up
	SetBox(FVector(18.0f, 24.0f, 1.0f), FLinearColor(0.8f, 0.76f, 0.62f));
	DisplayName = LOCTEXT("FloatingPaperName", "찢긴 종이");
	DraughtCm = 0.2f;
}

FText AUnchangedFloatingPaper::GetPrompt(const APlayerController* PC) const
{
	return LOCTEXT("FloatingPaperPrompt", "E 줍기");
}

#undef LOCTEXT_NAMESPACE
