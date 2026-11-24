#include "FieldAgentTabletComponent.h"
#include "FieldAgentAnimInstance.h"
#include "ProjectUnchangedCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

UFieldAgentTabletComponent::UFieldAgentTabletComponent()
{
 PrimaryComponentTick.bCanEverTick=true;
 PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
 SetIsReplicatedByDefault(true);
 static ConstructorHelpers::FObjectFinder<USkeletalMesh> A(TEXT("/Game/Unchanged/Characters/FieldAgent/SK_FieldAgent_TabletArms"));
 static ConstructorHelpers::FObjectFinder<UStaticMesh> T(TEXT("/Game/Unchanged/Characters/FieldAgent/SM_FieldTablet"));
 ArmsAsset=A.Object;TabletAsset=T.Object;
}
void UFieldAgentTabletComponent::BeginPlay()
{
 Super::BeginPlay();
 auto* C=Cast<AProjectUnchangedCharacter>(GetOwner());
 if(!C||!ArmsAsset||!TabletAsset)return;
 Arms=NewObject<USkeletalMeshComponent>(C,TEXT("FieldAgentTabletArms"));
 Arms->ComponentTags.Add(TEXT("TabletFirstPerson"));
 Arms->SetupAttachment(C->GetFirstPersonCameraComponent());
 Arms->SetRelativeLocation(FVector(7.f,0.f,-145.f));
 Arms->SetSkeletalMesh(ArmsAsset);
 Arms->SetAnimInstanceClass(UFieldAgentAnimInstance::StaticClass());
 Arms->SetOnlyOwnerSee(true);Arms->SetCastShadow(false);
 Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Arms->bHiddenInSceneCapture=true;
 Arms->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 Arms->RegisterComponent();
 AddTickPrerequisiteComponent(Arms);AddTickPrerequisiteComponent(C->GetMesh());
 auto Create=[&](const TCHAR* Name,bool bFirstPerson,bool bMirror)
 {
  auto* P=NewObject<UStaticMeshComponent>(C,Name);
  P->SetupAttachment(C->GetRootComponent());P->SetStaticMesh(TabletAsset);
  P->SetCollisionEnabled(ECollisionEnabled::NoCollision);P->SetCanEverAffectNavigation(false);
  P->SetOnlyOwnerSee(bFirstPerson);P->SetCastShadow(!bFirstPerson&&!bMirror);
  P->bVisibleInSceneCaptureOnly=bMirror;P->bHiddenInSceneCapture=!bMirror;
  P->SetVisibility(false);P->RegisterComponent();return P;
 };
 FirstPersonTablet=Create(TEXT("TabletFirstPersonDevice"),true,false);
 WorldTablet=Create(TEXT("TabletWorldDevice"),false,false);
 MirrorTablet=Create(TEXT("TabletMirrorDevice"),false,true);
 MirrorTablet->SetLightingChannels(true,true,false);
}
void UFieldAgentTabletComponent::SetRaised(bool bRaised)
{
 if(bTabletRaised==bRaised)return;
 bTabletRaised=bRaised;
 if(!GetOwner()->HasAuthority())ServerSetRaised(bRaised);
}
void UFieldAgentTabletComponent::ServerSetRaised_Implementation(bool bRaised){bTabletRaised=bRaised;}
void UFieldAgentTabletComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(UFieldAgentTabletComponent,bTabletRaised);
}
void UFieldAgentTabletComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn)
{
 Super::TickComponent(Dt,Type,Fn);
 Progress=FMath::FInterpConstantTo(Progress,bTabletRaised?1.f:0.f,Dt,bTabletRaised?1.f/.32f:1.f/.24f);
 auto* C=Cast<AProjectUnchangedCharacter>(GetOwner());if(!C||!Arms||!WorldTablet)return;
 const bool bVisible=Progress>.015f;
 const bool bFirst=C->IsLocallyControlled()&&C->GetFirstPersonCameraComponent()->IsActive();
 // The readable UI replaces the local device once it is raised. Keeping both
 // draws a second black tablet below the UI on narrow viewports.
 const bool bTransition=bVisible&&!IsReady();
 Arms->SetVisibility(bFirst&&bTransition);
 C->GetFirstPersonMesh()->SetVisibility(bFirst&&!bVisible);
 FirstPersonTablet->SetVisibility(bFirst&&bTransition);
 WorldTablet->SetVisibility(bVisible);
 WorldTablet->SetOwnerNoSee(bFirst);
 auto Place=[](UStaticMeshComponent* Device,USkeletalMeshComponent* Hands)
 {
  const FQuat Basis=Hands->GetSocketQuaternion(TEXT("root"));
  const FVector Centre=(Hands->GetSocketLocation(TEXT("hand_L"))+Hands->GetSocketLocation(TEXT("hand_R")))*.5f;
  Device->SetWorldLocationAndRotation(Centre+Basis.RotateVector(FVector(2.5f,0.f,5.f)),Basis*FRotator(-25.f,0.f,0.f).Quaternion());
 };
 Place(FirstPersonTablet,Arms);Place(WorldTablet,C->GetMesh());
 MirrorTablet->SetVisibility(false);
 TInlineComponentArray<USkeletalMeshComponent*> Meshes(C);
 for(auto* M:Meshes)if(M->GetFName()==TEXT("FieldAgentMirrorBody"))
 {
  MirrorTablet->SetVisibility(bVisible&&M->IsVisible());Place(MirrorTablet,M);break;
 }
}
