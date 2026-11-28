#include "FieldAgentAppearanceComponent.h"
#include "FieldAgentAnimInstance.h"
#include "ProjectUnchangedCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/StaticMeshComponent.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedPlayerController.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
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
 // hidden from its own first-person view, but still there for reflections and shadows: the water shows whoever stands in it
 WorldMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
 auto* FirstPerson=Character->GetFirstPersonMesh();
 FirstPerson->SetSkeletalMesh(Mesh); FirstPerson->SetRelativeTransform(FTransform::Identity);
 FirstPerson->SetAnimInstanceClass(UFieldAgentAnimInstance::StaticClass());
 FirstPerson->HideBoneByName(TEXT("head"),EPhysBodyOp::PBO_None);
 FirstPerson->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 MirrorBody=NewObject<USkeletalMeshComponent>(Character,TEXT("FieldAgentMirrorBody"));
 MirrorBody->SetupAttachment(WorldMesh);
 MirrorBody->SetSkeletalMesh(Mesh);
 MirrorBody->SetLeaderPoseComponent(WorldMesh);
 MirrorBody->bVisibleInSceneCaptureOnly=true;
 MirrorBody->SetCastShadow(false);
 MirrorBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 MirrorBody->SetLightingChannels(true,true,false);
 MirrorBody->RegisterComponent();
 ShadowBody=NewObject<USkeletalMeshComponent>(Character,TEXT("FieldAgentShadowBody"));
 ShadowBody->SetupAttachment(WorldMesh);
 ShadowBody->SetSkeletalMesh(Mesh);
 ShadowBody->SetLeaderPoseComponent(WorldMesh);
 // never drawn in the picture, only into shadow maps
 ShadowBody->SetRenderInMainPass(false);
 ShadowBody->SetRenderInDepthPass(false);
 ShadowBody->bVisibleInReflectionCaptures=false;

 ShadowBody->SetCastShadow(false);
 ShadowBody->bHiddenInSceneCapture=true;
 ShadowBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 ShadowBody->RegisterComponent();
 // the mirror camera draws the mirror body in every view mode, so the world body stays out of its picture
 WorldMesh->bHiddenInSceneCapture=true; WorldMesh->MarkRenderStateDirty();
 MirrorFill=NewObject<UPointLightComponent>(Character,TEXT("FieldAgentMirrorFill"));
 // goes where the mirror body goes
 MirrorFill->SetupAttachment(MirrorBody);
 // under the feet, where the water is: it lights the body from below on every side, the side the water shows
 MirrorFill->SetRelativeLocation(FVector(0.f,0.f,-45.f));
 MirrorFill->SetIntensityUnits(ELightUnits::Candelas);
 MirrorFill->SetIntensity(4.0f);
 MirrorFill->SetLightColor(FLinearColor(0.82f,0.92f,0.9f));
 MirrorFill->SetAttenuationRadius(320.f);
 MirrorFill->SetSourceRadius(60.f);
 MirrorFill->SetCastShadows(false);
 MirrorFill->SetIndirectLightingIntensity(0.f);
 MirrorFill->SetLightingChannels(false,true,false);
 MirrorFill->RegisterComponent();
 ReviewArm=NewObject<USpringArmComponent>(Character,TEXT("FieldAgentReviewArm"));
 ReviewArm->SetupAttachment(Capsule);
 // far enough back that the walker and what the water shows of them are both in the picture
 ReviewArm->SetRelativeLocation(FVector(0,0,40));
 ReviewArm->TargetArmLength=430.f;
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
 BuildBeltEquipment();
 UpdateBeltEquipment();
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
 // seen from outside it is an ordinary body; in first person it goes back to being the one only reflections and shadows show
 Character->GetMesh()->SetFirstPersonPrimitiveType(bExternal?EFirstPersonPrimitiveType::None:EFirstPersonPrimitiveType::WorldSpaceRepresentation);
 Character->GetMesh()->SetOwnerNoSee(!bExternal);
 RefreshShadowBody();
 if(GEngine)GEngine->AddOnScreenDebugMessage(7901,4.f,FColor::Cyan,
  ViewMode==0?TEXT("V: First person"):ViewMode==1?TEXT("V: Third person - rear"):TEXT("V: Third person - front"));
 UE_LOG(LogTemp,Display,TEXT("FieldAgent view mode: %d"),ViewMode);
}

void UFieldAgentAppearanceComponent::SetWorldShadowHidden(bool bHidden)
{
 ACharacter* Character=Cast<ACharacter>(GetOwner());
 if(!Character)return;
 bWorldShadowHidden=bHidden;
 RefreshShadowBody();
 Character->GetMesh()->SetCastShadow(!bHidden);
 // the belt on the world body: the same parts that throw a shadow when it is shown (BuildBeltEquipment)
 for(int32 N=0;N<BeltEquipment.Num()&&N<8;++N)
 {
  if(UStaticMeshComponent* Part=BeltEquipment[N].Get())
  {
   Part->SetCastShadow(!bHidden&&N!=1);
   for(auto Child:Part->GetAttachChildren())if(auto* Keeper=Cast<UStaticMeshComponent>(Child))Keeper->SetCastShadow(!bHidden);
  }
 }
}

void UFieldAgentAppearanceComponent::SetFirstPersonShadow(bool bOn)
{
 bFirstPersonShadow=bOn;
 RefreshShadowBody();
}

void UFieldAgentAppearanceComponent::RefreshShadowBody()
{
 if(!ShadowBody)return;
 const bool bCast=bFirstPersonShadow&&ViewMode==0&&!bWorldShadowHidden;
 if(ShadowBody->CastShadow!=bCast)ShadowBody->SetCastShadow(bCast);
}

void UFieldAgentAppearanceComponent::SetMirrorAhead(float Cm)
{
 if(MirrorBody&&GetWorld())
 {
  if(Cm<=0.f&&MirrorAheadWanted>0.f)
  {
   // the water shows nobody for a moment, then the walker again, under their own feet
   MirrorBody->SetVisibility(false,true);
   MirrorAhead=0.f;
   MirrorBody->SetRelativeLocation(FVector::ZeroVector);
   MirrorBackAt=GetWorld()->GetTimeSeconds()+0.7;
  }
  else if(Cm>0.f&&MirrorBackAt>=0.0)
  {
   MirrorBody->SetVisibility(true,true);
   MirrorBackAt=-1.0;
  }
 }
 MirrorAheadWanted=Cm;
}

void UFieldAgentAppearanceComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
 Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
 UpdateBeltEquipment();
 UpdateFlowerPreview(DeltaTime);
 if(MirrorBody&&MirrorBackAt>=0.0&&GetWorld()->GetTimeSeconds()>=MirrorBackAt)
 {
  MirrorBody->SetVisibility(true,true);
  MirrorBackAt=-1.0;
 }
 if(MirrorBody&&!FMath::IsNearlyEqual(MirrorAhead,MirrorAheadWanted,0.05f))
 {
  MirrorAhead=FMath::FInterpTo(MirrorAhead,MirrorAheadWanted,DeltaTime,2.2f);
  MirrorBody->SetRelativeLocation(FVector(MirrorAhead,0.f,0.f));
 }
 auto* Character=Cast<AProjectUnchangedCharacter>(GetOwner());
 if(!Character||!ReviewArm)return;
 FRotator View=Character->GetControlRotation();
 if(ViewMode==2){View.Yaw+=180.f;View.Pitch=-View.Pitch;}
 ReviewArm->SetWorldRotation(View);
}





// The same physical equipment follows the hip on the world, first-person and reflection bodies.
// Ref-pose compensation keeps artist-authored centimetres upright despite the imported hip bone axes.
void UFieldAgentAppearanceComponent::BuildBeltEquipment()
{
 auto* C=Cast<AProjectUnchangedCharacter>(GetOwner());
 if(!C || !AgentMesh)return;
 const FString Base=TEXT("/Game/Unchanged/Characters/FieldAgent/Equipment/Meshes/");
 for(int32 I=1;I<=5;++I)
 {
  FlowerAlive.Add(LoadObject<UStaticMesh>(nullptr,*(Base+FString::Printf(TEXT("SM_LifeFlower%02d_Tripo"),I))));
  FlowerWilt.Add(LoadObject<UStaticMesh>(nullptr,*(Base+FString::Printf(TEXT("SM_LifeFlower%02d_Wilt_Tripo"),I))));
 }
 const FReferenceSkeleton& Ref=AgentMesh->GetRefSkeleton();
 const int32 Hip=Ref.FindBoneIndex(TEXT("hips"));
 if(Hip==INDEX_NONE)return;
 FTransform HipRef=Ref.GetRefBonePose()[Hip];
 for(int32 P=Ref.GetParentIndex(Hip);P!=INDEX_NONE;P=Ref.GetParentIndex(P))HipRef=HipRef*Ref.GetRefBonePose()[P];
 USkeletalMeshComponent* Bodies[]={C->GetMesh(),C->GetFirstPersonMesh(),MirrorBody.Get()};
 for(int32 B=0;B<3;++B)
 {
  if(!Bodies[B])continue;
  for(int32 I=0;I<8;++I)
  {
   const FString Name=I==0?TEXT("SM_LifeFlowerCase_Tripo"):I==1?TEXT("SM_LifeFlowerGlass_Tripo"):I==2?TEXT("SM_FieldLantern_Tripo"):FString::Printf(TEXT("SM_LifeFlower%02d_Tripo"),I-2);
   auto* Part=NewObject<UStaticMeshComponent>(C,*FString::Printf(TEXT("BeltEquipment_%d_%d"),B,I));
   Part->SetupAttachment(Bodies[B],TEXT("hips"));
   Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*(Base+Name)));
   const bool Lantern=I==2;
   const FTransform Mount(FRotator(10.f,Lantern?-12.f:12.f,0.f),FVector(18.f,Lantern?-10.f:10.f,102.f));
   Part->SetRelativeTransform(Mount.GetRelativeTransform(HipRef));
   Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   Part->SetGenerateOverlapEvents(false);
   Part->SetOnlyOwnerSee(B==1);
   Part->bVisibleInSceneCaptureOnly=B==2;
   Part->bHiddenInSceneCapture=B!=2;
   Part->SetCastShadow(B==0 && I!=1);
   if(B==2)Part->SetLightingChannels(true,true,true);
   Part->RegisterComponent();
   BeltEquipment.Add(Part);
   if(I==0 || I==2)
   {
    auto* Keeper=NewObject<UStaticMeshComponent>(C,*FString::Printf(TEXT("BeltKeeper_%d_%d"),B,I));
    Keeper->SetupAttachment(Part);
    Keeper->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*(Base+TEXT("SM_BeltGearKeeper"))));
    Keeper->SetCollisionEnabled(ECollisionEnabled::NoCollision);Keeper->SetGenerateOverlapEvents(false);
    Keeper->SetOnlyOwnerSee(B==1);Keeper->bVisibleInSceneCaptureOnly=B==2;Keeper->bHiddenInSceneCapture=B!=2;
    Keeper->SetCastShadow(B==0);Keeper->RegisterComponent();
   }
  }
 }
 // The light the agent carries comes out of the lantern on the belt, not a spotlight beside the camera (a torch nobody
 // holds, that turns with the eyes). The lantern is a cage round a lit glass, so it shines every
 // way, from the hip, and does not follow the look. It sits on the world body's lantern (the one in every view and in
 // every shadow) and is as bright straight ahead as a camera spotlight on its axis (0.5 lm in a 45 degree cone: 0.27 cd)
 if(BeltEquipment.IsValidIndex(2) && BeltEquipment[2] && BeltEquipment[2]->GetStaticMesh())
 {
  auto* Lantern=BeltEquipment[2].Get();
  if(auto* Torch=C->FindComponentByClass<USpotLightComponent>())Torch->SetVisibility(false);
  // the cage and its keeper are round the light itself: their shadows would be bars across every wall
  Lantern->SetCastShadow(false);
  for(auto Child:Lantern->GetAttachChildren())if(auto* Keeper=Cast<UPrimitiveComponent>(Child))Keeper->SetCastShadow(false);
  auto* Glow=NewObject<UPointLightComponent>(C,TEXT("FieldLanternGlow"));
  Glow->SetupAttachment(Lantern);
  Glow->SetRelativeLocation(Lantern->GetStaticMesh()->GetBounds().Origin);
  Glow->SetIntensityUnits(ELightUnits::Candelas);Glow->SetIntensity(.27f);
  Glow->SetAttenuationRadius(1050.f);Glow->SetSourceRadius(3.f);
  Glow->SetCastShadows(true);
  Glow->RegisterComponent();
 }
 FlowerPreview=NewObject<UTextureRenderTarget2D>(this);
 FlowerPreview->RenderTargetFormat=RTF_RGBA8;
 FlowerPreview->ClearColor=FLinearColor(.008f,.009f,.008f,1.f);
 FlowerPreview->InitAutoFormat(384,448);FlowerPreview->UpdateResourceImmediate(true);
 FlowerCamera=NewObject<USceneCaptureComponent2D>(C,TEXT("WaistFlowerCamera"));
 FlowerCamera->SetupAttachment(C->GetRootComponent());
 FlowerCamera->TextureTarget=FlowerPreview;
 FlowerCamera->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
 FlowerCamera->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
 FlowerCamera->bCaptureEveryFrame=false;FlowerCamera->bCaptureOnMovement=false;
 FlowerCamera->FOVAngle=36.f;FlowerCamera->ShowFlags.SetMotionBlur(false);
 FlowerCamera->ShowFlags.SetAtmosphere(false);FlowerCamera->ShowFlags.SetFog(false);
 FlowerCamera->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
 FlowerCamera->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
 FlowerCamera->PostProcessSettings.AutoExposureMinBrightness=1.f;
 FlowerCamera->PostProcessSettings.AutoExposureMaxBrightness=1.f;
 FlowerCamera->ShowOnlyComponent(MirrorBody);
 for(int32 I=16;I<BeltEquipment.Num();++I)
 {
  FlowerCamera->ShowOnlyComponent(BeltEquipment[I]);
  for(auto Child:BeltEquipment[I]->GetAttachChildren())if(auto* Keeper=Cast<UPrimitiveComponent>(Child))FlowerCamera->ShowOnlyComponent(Keeper);
 }
 FlowerCamera->RegisterComponent();
 FlowerPreviewLight=NewObject<UPointLightComponent>(C,TEXT("FlowerCameraFill"));
 FlowerPreviewLight->SetupAttachment(C->GetRootComponent());
 FlowerPreviewLight->SetIntensityUnits(ELightUnits::Candelas);FlowerPreviewLight->SetIntensity(.8f);
 FlowerPreviewLight->SetAttenuationRadius(100.f);FlowerPreviewLight->SetSourceRadius(3.f);
 FlowerPreviewLight->SetCastShadows(false);FlowerPreviewLight->SetLightingChannels(false,false,true);
 FlowerPreviewLight->SetIndirectLightingIntensity(0.f);FlowerPreviewLight->RegisterComponent();FlowerPreviewLight->SetVisibility(false);
}
void UFieldAgentAppearanceComponent::UpdateBeltEquipment()
{
 const auto* D=GetWorld()?GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>():nullptr;
 const int32 Count=D?D->GetFlowers():5;
 for(int32 N=0;N<BeltEquipment.Num();++N)
 {
  auto* Part=BeltEquipment[N].Get();if(!Part)continue;
  const int32 B=N/8,I=N%8;
  Part->SetOwnerNoSee(B==0 && ViewMode==0);
  Part->SetFirstPersonPrimitiveType(B==1?EFirstPersonPrimitiveType::FirstPerson:(B==0&&ViewMode==0?EFirstPersonPrimitiveType::WorldSpaceRepresentation:EFirstPersonPrimitiveType::None));
  // the first-person copy (B==1) is never drawn: the first-person body is hidden, and a belt with no body floats. The
  // world copy (B==0) still carries the lantern's light and the shadows; the tablet's flower picture uses the mirror copy
  const bool Visible=B==0 || (B==1?false:MirrorBody&&MirrorBody->IsVisible());
  if(Part->IsVisible()!=Visible)Part->SetVisibility(Visible);
  for(auto Child:Part->GetAttachChildren())if(auto* Keeper=Cast<UStaticMeshComponent>(Child))
  {
   Keeper->SetOwnerNoSee(B==0 && ViewMode==0);
   Keeper->SetFirstPersonPrimitiveType(B==1?EFirstPersonPrimitiveType::FirstPerson:(B==0&&ViewMode==0?EFirstPersonPrimitiveType::WorldSpaceRepresentation:EFirstPersonPrimitiveType::None));
   if(Keeper->IsVisible()!=Visible)Keeper->SetVisibility(Visible);
  }
  if(I>=3 && Count!=ShownFlowers)
  {
   const int32 Flower=I-3;
   Part->SetStaticMesh(Flower<Count?FlowerAlive[Flower].Get():FlowerWilt[Flower].Get());
  }
 }
 ShownFlowers=Count;
}

void UFieldAgentAppearanceComponent::UpdateFlowerPreview(float DeltaTime)
{
 const auto* Pawn=Cast<APawn>(GetOwner());
 const auto* PC=Pawn?Cast<AUnchangedPlayerController>(Pawn->GetController()):nullptr;
 const bool Active=PC&&PC->IsTabletScreenReady();
 if(FlowerPreviewLight && FlowerPreviewLight->IsVisible()!=Active)FlowerPreviewLight->SetVisibility(Active);
 if(!Active || !FlowerCamera || BeltEquipment.Num()<24)return;
 FlowerCaptureDelay-=DeltaTime;if(FlowerCaptureDelay>0.f)return;FlowerCaptureDelay=.1f;
 const FTransform Mount=BeltEquipment[16]->GetComponentTransform();
 const FVector Target=Mount.TransformPosition(FVector(0,0,-12));
 const FVector Eye=Mount.TransformPosition(FVector(44,2,-10));
 FlowerCamera->SetWorldLocationAndRotation(Eye,(Target-Eye).Rotation());
 FlowerPreviewLight->SetWorldLocation(Eye+FVector(0,0,8));
 FlowerCamera->CaptureScene();
}
