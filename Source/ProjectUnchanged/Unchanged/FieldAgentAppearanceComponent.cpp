#include "FieldAgentAppearanceComponent.h"
#include "FieldAgentAnimInstance.h"
#include "ProjectUnchangedCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/Engine.h"
#include "UObject/ConstructorHelpers.h"
UFieldAgentAppearanceComponent::UFieldAgentAppearanceComponent()
{
 PrimaryComponentTick.bCanEverTick=true;
 static ConstructorHelpers::FObjectFinder<USkeletalMesh> Asset(TEXT("/Game/Unchanged/Characters/FieldAgent/SK_FieldAgent.SK_FieldAgent"));
 AgentMesh=Asset.Object;
}
void UFieldAgentAppearanceComponent::BeginPlay()
{
 Super::BeginPlay();
 auto* Character=Cast<AProjectUnchangedCharacter>(GetOwner());
 auto* Mesh=AgentMesh.Get();
 if(!Character||!Mesh){UE_LOG(LogTemp,Warning,TEXT("FieldAgent: imported mesh unavailable; keeping template character."));return;}
 auto* Capsule=Character->GetCapsuleComponent(); Capsule->SetCapsuleSize(30.f,81.5f);
 auto* Camera=Character->GetFirstPersonCameraComponent();
 Camera->AttachToComponent(Capsule,FAttachmentTransformRules::KeepRelativeTransform);
 Camera->SetRelativeLocationAndRotation(FVector(18.f,0.f,73.f),FRotator::ZeroRotator);
 Camera->bEnableFirstPersonScale=false; Camera->bEnableFirstPersonFieldOfView=false;
 auto* WorldMesh=Character->GetMesh();
 WorldMesh->SetSkeletalMesh(Mesh); WorldMesh->SetRelativeLocationAndRotation(FVector(0,0,-81.5f),FRotator::ZeroRotator);
 WorldMesh->SetRelativeScale3D(FVector::OneVector); WorldMesh->SetAnimInstanceClass(UFieldAgentAnimInstance::StaticClass());
 WorldMesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 WorldMesh->FirstPersonPrimitiveType=EFirstPersonPrimitiveType::None;
 auto* FirstPerson=Character->GetFirstPersonMesh();
 FirstPerson->SetSkeletalMesh(Mesh); FirstPerson->SetRelativeTransform(FTransform::Identity);
 FirstPerson->SetAnimInstanceClass(UFieldAgentAnimInstance::StaticClass());
 FirstPerson->HideBoneByName(TEXT("head"),EPhysBodyOp::PBO_None);
 FirstPerson->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 ReviewArm=NewObject<USpringArmComponent>(Character,TEXT("FieldAgentReviewArm"));
 ReviewArm->SetupAttachment(Capsule);
 ReviewArm->SetRelativeLocation(FVector(0,0,30));
 ReviewArm->TargetArmLength=260.f;
 ReviewArm->ProbeSize=12.f;
 ReviewArm->bUsePawnControlRotation=false;
 ReviewArm->SetAbsolute(false,true,false);
 ReviewArm->RegisterComponent();
 ReviewCamera=NewObject<UCameraComponent>(Character,TEXT("FieldAgentReviewCamera"));
 ReviewCamera->SetupAttachment(ReviewArm,USpringArmComponent::SocketName);
 ReviewCamera->bAutoActivate=false;
 ReviewCamera->SetFieldOfView(65.f);
 ReviewCamera->RegisterComponent();
 ReviewCamera->Deactivate();
 UE_LOG(LogTemp,Display,TEXT("FieldAgent: 163cm character, first-person body and idle/walk installed."));
}

void UFieldAgentAppearanceComponent::CycleView()
{
 auto* Character=Cast<AProjectUnchangedCharacter>(GetOwner());
 if(!Character||!ReviewCamera)return;
 ViewMode=(ViewMode+1)%3;
 const bool bExternal=ViewMode!=0;
 Character->GetFirstPersonCameraComponent()->SetActive(!bExternal);
 ReviewCamera->SetActive(bExternal);
 Character->GetFirstPersonMesh()->SetVisibility(!bExternal);
 Character->GetMesh()->SetOwnerNoSee(!bExternal);
 if(GEngine)GEngine->AddOnScreenDebugMessage(7901,4.f,FColor::Cyan,
  ViewMode==0?TEXT("V: First person"):ViewMode==1?TEXT("V: Third person - rear"):TEXT("V: Third person - front"));
 UE_LOG(LogTemp,Display,TEXT("FieldAgent view mode: %d"),ViewMode);
}

void UFieldAgentAppearanceComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
 Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
 auto* Character=Cast<AProjectUnchangedCharacter>(GetOwner());
 if(!Character||!ReviewArm)return;
 FRotator View=Character->GetControlRotation();
 if(ViewMode==2){View.Yaw+=180.f;View.Pitch=-View.Pitch;}
 ReviewArm->SetWorldRotation(View);
}




