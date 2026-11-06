#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FieldAgentAppearanceComponent.generated.h"
UCLASS(ClassGroup=(Unchanged),meta=(BlueprintSpawnableComponent))
class PROJECTUNCHANGED_API UFieldAgentAppearanceComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UFieldAgentAppearanceComponent();
 void CycleView();
 virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
 UPROPERTY() TObjectPtr<class USkeletalMesh> AgentMesh;
 UPROPERTY() TObjectPtr<class USpringArmComponent> ReviewArm;
 UPROPERTY() TObjectPtr<class UCameraComponent> ReviewCamera;
 int32 ViewMode = 0;
 virtual void BeginPlay() override;
};

