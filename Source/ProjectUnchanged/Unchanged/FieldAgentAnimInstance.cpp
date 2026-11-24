#include "FieldAgentAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNode_SequencePlayer.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeSpaceConversions.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "AnimNodes/AnimNode_SequenceEvaluator.h"
#include "BoneControllers/AnimNode_ModifyBone.h"
#include "Components/SkeletalMeshComponent.h"
#include "FieldAgentViewFollowMath.h"
#include "FieldAgentTurnSamples.h"
#include "FieldAgentTabletComponent.h"
#include "AnimNodes/AnimNode_LayeredBoneBlend.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
TAutoConsoleVariable<int32> CVarFieldAgentViewFollow(TEXT("fa.ViewFollow"), 1,
 TEXT("Enable additive neck/head view pitch. 0 smoothly returns to the authored pose."));
TAutoConsoleVariable<float> CVarFieldAgentPitchScale(TEXT("fa.ViewPitchScale"), FieldAgentViewFollow::PitchScale,
 TEXT("Fraction of view pitch used by the head and neck, 0..1."));
TAutoConsoleVariable<float> CVarFieldAgentLookUp(TEXT("fa.LookUpLimit"), FieldAgentViewFollow::MaxUp,
 TEXT("Maximum added upward head/neck pitch in degrees."));
TAutoConsoleVariable<float> CVarFieldAgentLookDown(TEXT("fa.LookDownLimit"), FieldAgentViewFollow::MaxDown,
 TEXT("Maximum added downward head/neck pitch in degrees."));
TAutoConsoleVariable<float> CVarFieldAgentLookSpeed(TEXT("fa.LookFollowSpeed"), FieldAgentViewFollow::FollowSpeed,
 TEXT("Head pitch follow rate. Does not smooth camera input or body yaw."));
TAutoConsoleVariable<float> CVarFieldAgentHairCounterPitch(TEXT("fa.HairViewPitchCompensation"), FieldAgentViewFollow::HairCounterPitch,
 TEXT("Cancel 0..1 of added view pitch at the long front-hair roots. Preserves authored hair animation; not collision simulation."));
}

struct FFieldAgentAnimProxy : FAnimInstanceProxy
{
 FAnimNode_SequencePlayer_Standalone Idle;
 FAnimNode_SequencePlayer_Standalone Walk;
 FAnimNode_TwoWayBlend Blend;
 FAnimNode_SequenceEvaluator_Standalone Turn;
 FAnimNode_TwoWayBlend TurnBlend;
 FAnimNode_SequencePlayer_Standalone Tablet;
 FAnimNode_LayeredBoneBlend TabletBlend;
 FAnimNode_ConvertLocalToComponentSpace ToComponent;
 FAnimNode_ModifyBone BodyTurn;
 FAnimNode_ModifyBone SpineYaw;
 FAnimNode_ModifyBone NeckPitch;
 FAnimNode_ModifyBone HeadPitch;
 FAnimNode_ModifyBone HairLeftPitch;
 FAnimNode_ModifyBone HairRightPitch;
 FAnimNode_ConvertComponentToLocalSpace ToLocal;
 float SmoothedPitch=0.f;
 float BodyYaw=0.f,TurnStartYaw=0.f,TurnTime=0.f,LookYaw=0.f;
 bool bHaveBodyYaw=false,bTurning=false,bTurnLeft=false;
 explicit FFieldAgentAnimProxy(UAnimInstance* Instance):FAnimInstanceProxy(Instance)
 {
  Blend.A.SetLinkNode(&Idle); Blend.B.SetLinkNode(&Walk);
  TurnBlend.A.SetLinkNode(&Blend);TurnBlend.B.SetLinkNode(&Turn);
  TabletBlend.BasePose.SetLinkNode(&TurnBlend);TabletBlend.AddPose();
  TabletBlend.BlendPoses[0].SetLinkNode(&Tablet);TabletBlend.BlendWeights[0]=0.f;
  for(FName Bone : {FName(TEXT("shoulder_L")),FName(TEXT("shoulder_R"))})
  {FBranchFilter Filter;Filter.BoneName=Bone;Filter.BlendDepth=0;TabletBlend.LayerSetup[0].BranchFilters.Add(Filter);}
  TabletBlend.CurveBlendOption=ECurveBlendOption::UseBasePose;
  ToComponent.LocalPose.SetLinkNode(&TabletBlend);
  BodyTurn.ComponentPose.SetLinkNode(&ToComponent);
  SpineYaw.ComponentPose.SetLinkNode(&BodyTurn);
  NeckPitch.ComponentPose.SetLinkNode(&SpineYaw);
  HeadPitch.ComponentPose.SetLinkNode(&NeckPitch);
  HairLeftPitch.ComponentPose.SetLinkNode(&HeadPitch);
  HairRightPitch.ComponentPose.SetLinkNode(&HairLeftPitch);
  ToLocal.ComponentPose.SetLinkNode(&HairRightPitch);
  NeckPitch.BoneToModify.BoneName=TEXT("neck");
  BodyTurn.BoneToModify.BoneName=TEXT("root");
  SpineYaw.BoneToModify.BoneName=TEXT("spine");
  HeadPitch.BoneToModify.BoneName=TEXT("head");
  HairLeftPitch.BoneToModify.BoneName=TEXT("hair_front_L_0");
  HairRightPitch.BoneToModify.BoneName=TEXT("hair_front_R_0");
  for (FAnimNode_ModifyBone* Node : {&BodyTurn,&SpineYaw,&NeckPitch,&HeadPitch,&HairLeftPitch,&HairRightPitch})
  {
   Node->RotationMode=BMM_Additive;
   Node->RotationSpace=BCS_ComponentSpace;
   Node->Alpha=1.f;
  }
 }
 virtual void Initialize(UAnimInstance* Instance) override
 {
  auto* Agent=CastChecked<UFieldAgentAnimInstance>(Instance);
  if(!Agent->TurnLeftSequence)Agent->TurnLeftSequence=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_TurnLeft.A_FieldAgent_TurnLeft"));
  if(!Agent->TurnRightSequence)Agent->TurnRightSequence=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_TurnRight.A_FieldAgent_TurnRight"));
  Idle.SetSequence(Agent->IdleSequence); Walk.SetSequence(Agent->WalkSequence);
  Tablet.SetSequence(Agent->TabletHoldSequence);Tablet.SetLoopAnimation(true);
  Idle.SetLoopAnimation(true); Walk.SetLoopAnimation(true);
  Turn.SetSequence(Agent->TurnLeftSequence);Turn.SetShouldLoop(false);Turn.SetTeleportToExplicitTime(true);
  TurnBlend.Alpha=0.f;bTurning=false;bHaveBodyYaw=false;TurnTime=0.f;LookYaw=0.f;
  SmoothedPitch=0.f;
  FAnimInstanceProxy::Initialize(Instance);
 }
 virtual FAnimNode_Base* GetCustomRootNode() override { return &ToLocal; }
 virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Nodes) override
 { Nodes.Append({&Idle,&Walk,&Blend,&Turn,&TurnBlend,&Tablet,&TabletBlend,&ToComponent,&BodyTurn,&SpineYaw,&NeckPitch,&HeadPitch,&HairLeftPitch,&HairRightPitch,&ToLocal}); }
 virtual void PreUpdate(UAnimInstance* Instance,float DeltaSeconds) override
 {
  FAnimInstanceProxy::PreUpdate(Instance,DeltaSeconds);
  const APawn* Pawn=Instance->TryGetPawnOwner();
  const auto* Device=Pawn?Pawn->FindComponentByClass<UFieldAgentTabletComponent>():nullptr;
  const float TabletWeight=Device?Device->GetPoseWeight():0.f;
  TabletBlend.BlendWeights[0]=TabletWeight;
  const bool bTabletHands=Instance->GetSkelMeshComponent()->ComponentHasTag(TEXT("TabletFirstPerson"));
  const float Speed=Pawn?Pawn->GetVelocity().Size2D():150.f;
  Blend.Alpha=FMath::FInterpTo(Blend.Alpha,Speed>3.f?1.f:0.f,DeltaSeconds,8.f);
  Walk.SetPlayRate(FMath::Clamp(Speed/150.f,.55f,2.f));
  auto* Agent=CastChecked<UFieldAgentAnimInstance>(Instance);
  const float ActorYaw=Pawn?Pawn->GetActorRotation().Yaw:0.f;
  if(!bHaveBodyYaw){BodyYaw=ActorYaw;bHaveBodyYaw=true;}
  const auto* Character=Cast<ACharacter>(Pawn);
  const bool bMoving=Speed>5.f||(Character&&Character->GetCharacterMovement()->IsFalling());
  const float YawError=FMath::FindDeltaAngleDegrees(BodyYaw,ActorYaw);
  if(bMoving||FMath::Abs(YawError)>100.f)
  {
   bTurning=false;
   BodyYaw=FMath::FixedTurn(BodyYaw,ActorYaw,DeltaSeconds*360.f);
  }
  else if(!bTurning&&FMath::Abs(YawError)>42.f&&TurnBlend.Alpha<.05f)
  {
   bTurnLeft=YawError<0.f;
   UAnimSequence* Sequence=bTurnLeft?Agent->TurnLeftSequence.Get():Agent->TurnRightSequence.Get();
   if(Sequence){Turn.SetSequence(Sequence);TurnTime=0.f;TurnStartYaw=BodyYaw;bTurning=true;}
  }
  if(bTurning)
  {
   const float* Samples=bTurnLeft?FieldAgentTurnSamples::Left:FieldAgentTurnSamples::Right;
   const int32 Count=bTurnLeft?UE_ARRAY_COUNT(FieldAgentTurnSamples::Left):UE_ARRAY_COUNT(FieldAgentTurnSamples::Right);
   TurnTime=FMath::Min(TurnTime+DeltaSeconds*1.25f,(Count-1)/30.f);
   const float SampleIndex=TurnTime*30.f;
   const int32 Index=FMath::Min(FMath::FloorToInt(SampleIndex),Count-2);
   BodyYaw=FRotator::NormalizeAxis(TurnStartYaw+FMath::Lerp(Samples[Index],Samples[Index+1],SampleIndex-Index));
   Turn.SetExplicitTime(TurnTime);
   if(TurnTime>=(Count-1)/30.f)bTurning=false;
  }
  TurnBlend.Alpha=FMath::FInterpTo(TurnBlend.Alpha,bTurning?1.f:0.f,DeltaSeconds,bMoving?12.f:10.f);
  const float AimYaw=Pawn?(Pawn->GetController()?Pawn->GetControlRotation().Yaw:Pawn->GetBaseAimRotation().Yaw):ActorYaw;
  LookYaw=FMath::FInterpTo(LookYaw,FMath::Clamp(FMath::FindDeltaAngleDegrees(BodyYaw,AimYaw),-28.f,28.f),DeltaSeconds,12.f);

  // Read the controller on the game thread, never the review camera's reversed
  // front view. Simulated proxies use UE's replicated remote view pitch.
  float Target=0.f;
  if (Pawn && CVarFieldAgentViewFollow.GetValueOnGameThread()!=0)
  {
   const FRotator Aim=Pawn->GetController()?Pawn->GetControlRotation():Pawn->GetBaseAimRotation();
   Target=FieldAgentViewFollow::TargetPitch(Aim.Pitch,
    CVarFieldAgentPitchScale.GetValueOnGameThread(), CVarFieldAgentLookUp.GetValueOnGameThread(),
    CVarFieldAgentLookDown.GetValueOnGameThread());
  }
  SmoothedPitch=FieldAgentViewFollow::Follow(SmoothedPitch,Target,DeltaSeconds,
   CVarFieldAgentLookSpeed.GetValueOnGameThread());

  // UE positive pitch raises the face. Express this rotation in mesh component
  // space so a future mesh yaw offset does not reverse the look direction.
  const USkeletalMeshComponent* MeshComponent=Instance->GetSkelMeshComponent();
  const FQuat MeshBasis=MeshComponent?MeshComponent->GetComponentQuat():FQuat::Identity;
  const FQuat BodyBasis=Pawn?FRotator(0.f,BodyYaw,0.f).Quaternion():MeshBasis;
  const FQuat BodyToMesh=MeshBasis.Inverse()*BodyBasis;
  auto InMeshSpace=[&BodyToMesh](float Degrees)
  {
   return (BodyToMesh*FRotator(Degrees,0.f,0.f).Quaternion()*BodyToMesh.Inverse()).Rotator();
  };
  NeckPitch.Rotation=InMeshSpace(SmoothedPitch*FieldAgentViewFollow::NeckShare);
  HeadPitch.Rotation=InMeshSpace(SmoothedPitch*(1.f-FieldAgentViewFollow::NeckShare));
  BodyTurn.Rotation=FRotator(0.f,FMath::FindDeltaAngleDegrees(ActorYaw,BodyYaw),0.f);
  if(bTabletHands){BodyTurn.Rotation=FRotator::ZeroRotator;LookYaw=0.f;}
  SpineYaw.Rotation=FRotator(0.f,LookYaw*.20f*(1.f-TabletWeight),0.f);
  NeckPitch.Rotation.Yaw+=LookYaw*.24f;HeadPitch.Rotation.Yaw+=LookYaw*.56f;
  const float HairCompensation=FMath::Clamp(CVarFieldAgentHairCounterPitch.GetValueOnGameThread(),0.f,1.f);
  HairLeftPitch.Rotation=InMeshSpace(-SmoothedPitch*HairCompensation);
  HairLeftPitch.Rotation.Yaw=-LookYaw*.68f;
  HairRightPitch.Rotation=HairLeftPitch.Rotation;
 }
};
UFieldAgentAnimInstance::UFieldAgentAnimInstance()
{
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_Idle"));
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_Walk"));
 IdleSequence=Idle.Object; WalkSequence=Walk.Object;
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Left(TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_TurnLeft"));
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Right(TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_TurnRight"));
 TurnLeftSequence=Left.Object;TurnRightSequence=Right.Object;
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Hold(TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_TabletHold"));TabletHoldSequence=Hold.Object;
}
FAnimInstanceProxy* UFieldAgentAnimInstance::CreateAnimInstanceProxy(){return new FFieldAgentAnimProxy(this);}
void UFieldAgentAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy){delete static_cast<FFieldAgentAnimProxy*>(Proxy);}
