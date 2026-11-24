#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FieldAgentTabletComponent.generated.h"

/** Visual tablet state is independent of the local reading UI. Remote players see the held device too. */
UCLASS(ClassGroup=(Unchanged))
class PROJECTUNCHANGED_API UFieldAgentTabletComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UFieldAgentTabletComponent();
 void SetRaised(bool bRaised);
 UFUNCTION(BlueprintPure,Category="Tablet") float GetPoseWeight() const { return Progress * Progress * (3.f - 2.f * Progress); }
 UFUNCTION(BlueprintPure,Category="Tablet") bool IsReady() const { return bTabletRaised && Progress >= .999f; }
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
 virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
protected:
 virtual void BeginPlay() override;
 UFUNCTION(Server,Reliable) void ServerSetRaised(bool bRaised);
 UPROPERTY(Replicated) bool bTabletRaised=false;
 UPROPERTY() TObjectPtr<class USkeletalMesh> ArmsAsset;
 UPROPERTY() TObjectPtr<class UStaticMesh> TabletAsset;
 UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Arms;
 UPROPERTY() TObjectPtr<class UStaticMeshComponent> FirstPersonTablet;
 UPROPERTY() TObjectPtr<class UStaticMeshComponent> WorldTablet;
 UPROPERTY() TObjectPtr<class UStaticMeshComponent> MirrorTablet;
 float Progress=0.f;
};
