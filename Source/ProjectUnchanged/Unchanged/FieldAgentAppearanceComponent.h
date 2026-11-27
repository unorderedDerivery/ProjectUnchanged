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
 class UTextureRenderTarget2D* GetFlowerPreview() const { return FlowerPreview; }
 /** How far ahead of the walker their reflection stands, cm: 0 under their feet. It walks out there; it does not walk
  *  back: it is gone from where it stood, and a moment later it is under the feet again */
 void SetMirrorAhead(float Cm);
 /** Floor 10: the world body and what hangs on its belt throw no shadow while true (a work lamp whose light misses the worker) */
 void SetWorldShadowHidden(bool bHidden);
 /** Floor 10: the world body, hidden from the worker's own first-person view, still throws its shadow there (a work
  *  lamp behind them puts it on the door they face) */
 void SetFirstPersonShadow(bool bOn);
 virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
 UPROPERTY() TObjectPtr<class USkeletalMesh> AgentMesh;
 UPROPERTY() TObjectPtr<class USpringArmComponent> ReviewArm;
 UPROPERTY() TObjectPtr<class UCameraComponent> ReviewCamera;
 /** The body as the water's mirror camera sees it (UnchangedWaterMirror). In first person neither the world body nor
  *  the first-person one is drawn for any camera but the player's own, so the water would show the corridor with nobody in it */
 UPROPERTY() TObjectPtr<class USkeletalMeshComponent> MirrorBody;
 /** Lights the mirror body and nothing else (lighting channel 1): seen from under the water a walker is all underside,
  *  and in these corridors that is a black shape against a dark ceiling */
 UPROPERTY() TObjectPtr<class UPointLightComponent> MirrorFill;
 /** Floor 10 in first person: the world body hidden from its own view throws no shadow, so this copy of it, never drawn,
  *  throws it instead (SetFirstPersonShadow). Off everywhere else and in the views from outside */
 UPROPERTY() TObjectPtr<class USkeletalMeshComponent> ShadowBody;
 bool bFirstPersonShadow = false;
 bool bWorldShadowHidden = false;
 void RefreshShadowBody();
 int32 ViewMode = 0;
 float MirrorAheadWanted = 0.f;
 float MirrorAhead = 0.f;
 /** World seconds at which the reflection that vanished is shown again; negative while it is there */
 double MirrorBackAt = -1.0;
 UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> BeltEquipment;
 UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> FlowerAlive;
 UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> FlowerWilt;
 UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> FlowerPreview;
 UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> FlowerCamera;
 UPROPERTY() TObjectPtr<class UPointLightComponent> FlowerPreviewLight;
 float FlowerCaptureDelay = 0.f;
 void UpdateFlowerPreview(float DeltaTime);
 int32 ShownFlowers = -1;
 void BuildBeltEquipment();
 void UpdateBeltEquipment();
 virtual void BeginPlay() override;
};

