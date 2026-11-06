#include "FieldAgentAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNode_SequencePlayer.h"
#include "Animation/AnimSequence.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"
struct FFieldAgentAnimProxy : FAnimInstanceProxy
{
 FAnimNode_SequencePlayer_Standalone Idle;
 FAnimNode_SequencePlayer_Standalone Walk;
 FAnimNode_TwoWayBlend Blend;
 explicit FFieldAgentAnimProxy(UAnimInstance* Instance):FAnimInstanceProxy(Instance)
 { Blend.A.SetLinkNode(&Idle); Blend.B.SetLinkNode(&Walk); }
 virtual void Initialize(UAnimInstance* Instance) override
 {
  auto* Agent=CastChecked<UFieldAgentAnimInstance>(Instance);
  Idle.SetSequence(Agent->IdleSequence); Walk.SetSequence(Agent->WalkSequence);
  Idle.SetLoopAnimation(true); Walk.SetLoopAnimation(true);
  FAnimInstanceProxy::Initialize(Instance);
 }
 virtual FAnimNode_Base* GetCustomRootNode() override { return &Blend; }
 virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Nodes) override { Nodes.Append({&Idle,&Walk,&Blend}); }
 virtual void PreUpdate(UAnimInstance* Instance,float DeltaSeconds) override
 {
  FAnimInstanceProxy::PreUpdate(Instance,DeltaSeconds);
  const APawn* Pawn=Instance->TryGetPawnOwner();
  const float Speed=Pawn?Pawn->GetVelocity().Size2D():150.f;
  Blend.Alpha=FMath::FInterpTo(Blend.Alpha,Speed>3.f?1.f:0.f,DeltaSeconds,8.f);
  Walk.SetPlayRate(FMath::Clamp(Speed/150.f,.55f,2.f));
 }
};
UFieldAgentAnimInstance::UFieldAgentAnimInstance()
{
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_Idle"));
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(TEXT("/Game/Unchanged/Characters/FieldAgent/A_FieldAgent_Walk"));
 IdleSequence=Idle.Object; WalkSequence=Walk.Object;
}
FAnimInstanceProxy* UFieldAgentAnimInstance::CreateAnimInstanceProxy(){return new FFieldAgentAnimProxy(this);}
void UFieldAgentAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy){delete static_cast<FFieldAgentAnimProxy*>(Proxy);}
