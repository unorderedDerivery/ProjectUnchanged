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
#include "HAL/IConsoleManager.h"

// look at the raise by hand: holds the tablet part way up (0..1) instead of handing over to the reading UI
static TAutoConsoleVariable<float> CVarTabletHold(TEXT("Unchanged.Debug.TabletHold"),0.f,TEXT("Hold the raised tablet at this much of the raise (0 = off)"));

UFieldAgentTabletComponent::UFieldAgentTabletComponent()
{
 PrimaryComponentTick.bCanEverTick=true;
 // the tablet stops the game while it is up: it still has to come up, and go down again
 PrimaryComponentTick.bTickEvenWhenPaused=true;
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
 // 20 cm out and low enough that only the gloves holding the tablet come into the picture, the coat sleeves stay
 // under its edge (Unchanged.Debug.TabletHold 0.99 holds the raise to look at it)
 Arms->SetRelativeLocation(FVector(20.f,0.f,-158.f));
 Arms->SetSkeletalMesh(ArmsAsset);
 Arms->SetAnimInstanceClass(UFieldAgentAnimInstance::StaticClass());
 Arms->SetOnlyOwnerSee(true);Arms->SetCastShadow(false);
 Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Arms->bHiddenInSceneCapture=true;
 Arms->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 // the bounds the renderer culls by: from the mesh's own (arms spread wide), widened, and never left behind where the arms
 // were when last hidden. With bounds worked out from the pose, the arms were culled as out of view while held up
 Arms->bComponentUseFixedSkelBounds=true;Arms->SetBoundsScale(2.f);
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
 if(const float Hold=CVarTabletHold.GetValueOnGameThread();Hold>0.f&&bTabletRaised)Progress=FMath::Min(Progress,FMath::Min(Hold,.99f));
 auto* C=Cast<AProjectUnchangedCharacter>(GetOwner());if(!C||!Arms||!WorldTablet)return;
 const bool bVisible=Progress>.015f;
 const bool bFirst=C->IsLocallyControlled()&&C->GetFirstPersonCameraComponent()->IsActive();
 // The readable UI replaces the local device once it is raised. Keeping both
 // draws a second black tablet below the UI on narrow viewports.
 const bool bTransition=bVisible&&!IsReady();
 Arms->SetVisibility(bFirst&&bTransition);
 // in first person no body is drawn: only the arms that raise the tablet. The belt (flowers, lantern) rides on this
 // body's hips and keeps its own visibility; reflections and shadows come from the world body
 C->GetFirstPersonMesh()->SetVisibility(false);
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
