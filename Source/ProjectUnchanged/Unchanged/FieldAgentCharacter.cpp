// ProjectUnchanged - the field agent the player walks as

#include "FieldAgentCharacter.h"
#include "FieldAgentAppearanceComponent.h"
#include "FieldAgentTabletComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "UObject/ConstructorHelpers.h"

AFieldAgentCharacter::AFieldAgentCharacter()
{
	// The base camera initially attaches to the head socket. Supply the same mesh
	// that the appearance component uses before registration, so the socket exists.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> FirstPersonBody(TEXT("/Game/Unchanged/Characters/FieldAgent/SK_FieldAgent.SK_FieldAgent"));
	if (FirstPersonBody.Succeeded()) GetFirstPersonMesh()->SetSkeletalMesh(FirstPersonBody.Object);

	// what the player needs from the start: the input actions, a body that refreshes its bones even when unseen (the tablet
	// and lantern hang off them), and a worker who neither jumps nor steps off an edge
	static ConstructorHelpers::FObjectFinder<UInputAction> Move(TEXT("/Game/Unchanged/Characters/FieldAgent/Input/IA_Move.IA_Move"));
	static ConstructorHelpers::FObjectFinder<UInputAction> Look(TEXT("/Game/Unchanged/Characters/FieldAgent/Input/IA_Look.IA_Look"));
	static ConstructorHelpers::FObjectFinder<UInputAction> MouseLook(TEXT("/Game/Unchanged/Characters/FieldAgent/Input/IA_MouseLook.IA_MouseLook"));
	static ConstructorHelpers::FObjectFinder<UInputAction> Sprint(TEXT("/Game/Unchanged/Characters/FieldAgent/Input/IA_Sprint.IA_Sprint"));
	MoveAction = Move.Object;
	LookAction = Look.Object;
	MouseLookAction = MouseLook.Object;
	SprintAction = Sprint.Object;
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetCharacterMovement()->bCanWalkOffLedges = false;
	GetCharacterMovement()->NavAgentProps.bCanJump = false;

	CreateDefaultSubobject<UFieldAgentAppearanceComponent>(TEXT("FieldAgentAppearance"));
	CreateDefaultSubobject<UFieldAgentTabletComponent>(TEXT("FieldAgentTablet"));
	SpotLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("SpotLight"));
	SpotLight->SetupAttachment(GetFirstPersonCameraComponent());

	SpotLight->SetRelativeLocationAndRotation(FVector(30.0f, 17.5f, -5.0f), FRotator(-18.6f, -1.3f, 5.26f));
	SpotLight->Intensity = 0.5;
	SpotLight->SetIntensityUnits(ELightUnits::Lumens);
	SpotLight->AttenuationRadius = 1050.0f;
	SpotLight->InnerConeAngle = 18.7f;
	SpotLight->OuterConeAngle = 45.24f;
}

void AFieldAgentCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplySpeed();
}

void AFieldAgentCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AFieldAgentCharacter::DoStartSprint);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AFieldAgentCharacter::DoEndSprint);
	}
}

void AFieldAgentCharacter::SetWading(bool bInWater)
{
	if (bWading != bInWater)
	{
		bWading = bInWater;
		ApplySpeed();
	}
}

void AFieldAgentCharacter::ApplySpeed()
{
	GetCharacterMovement()->MaxWalkSpeed = (bSprinting ? SprintSpeed : WalkSpeed) * (bWading ? 0.78f : 1.0f);
}

void AFieldAgentCharacter::DoStartSprint()
{
	bSprinting = true;
	ApplySpeed();
}

void AFieldAgentCharacter::DoEndSprint()
{
	bSprinting = false;
	ApplySpeed();
}
