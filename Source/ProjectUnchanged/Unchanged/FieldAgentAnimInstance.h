#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "FieldAgentAnimInstance.generated.h"
class UAnimSequence;
UCLASS(Transient, Blueprintable)
class PROJECTUNCHANGED_API UFieldAgentAnimInstance : public UAnimInstance
{
 GENERATED_BODY()
public:
 UFieldAgentAnimInstance();
 UPROPERTY(EditDefaultsOnly, Category="Field Agent") TObjectPtr<UAnimSequence> IdleSequence;
 UPROPERTY(EditDefaultsOnly, Category="Field Agent") TObjectPtr<UAnimSequence> WalkSequence;
protected:
 virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
 virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
