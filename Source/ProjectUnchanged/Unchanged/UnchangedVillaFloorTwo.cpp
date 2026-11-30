#include "UnchangedVilla.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"

void AUnchangedVilla::BuildFloorTwoLights(const FVector& Up)
{
 // These children use the existing floor visibility/flicker path also used by lobby tubes.
 // Fixture spacing is authored on the real H-shaped footprint, not the concept's straight corridor.
 // Not one even wash: each fixture lights a pool under itself and the stretch between two is a step darker. The tubes
 // were not all fitted at once either: new ones are a cool white, old ones have yellowed and give less. 202's own lamp
 // at the turn is one of the old ones, so the light under its door is the brightest thing at that end.
 const FLinearColor NewTube(.95f, .98f, 1.0f);
 const FLinearColor OldTube(1.0f, .87f, .68f);
 struct FFixture { float X,Y,Yaw,Share; bool bOld; };
 const FFixture Fixtures[] = {
  {100,-1200,0,1.0f,false},{100,-650,0,.85f,true},{100,0,0,1.05f,false},{100,650,0,.95f,false},{100,1200,0,.8f,true},
  {3100,-1200,0,.95f,false},{3100,-650,0,1.0f,false},{3100,0,0,.85f,true},{3100,650,0,1.0f,false},{3100,1200,0,.95f,false},
  {450,1500,90,.6f,true},{450,-1500,90,.8f,false},{2750,1500,90,.8f,true},{2750,-1500,90,.65f,true},
  {550,0,90,1.0f,false},{1100,0,90,.9f,false},{1700,0,90,1.05f,false},{2300,0,90,.85f,true},{2750,0,90,1.0f,false},
  {1400,-300,0,1.0f,false},{1800,-300,0,.9f,true},{1600,250,0,1.05f,false}
 };
 for (const FFixture& F : Fixtures)
 {
  const float Strength = 6.4f * F.Share;
  const FLinearColor Colour = F.bOld ? OldTube : NewTube;
  const FVector At(F.X,F.Y,220);
  AddLight(At + Up, Strength * .07f, Colour, 170, false);
  auto* Glow = Lights.Last().Get();
  Glow->SetSourceRadius(2); Glow->SetSourceLength(110);
  Glow->SetRelativeRotation(FRotator(90,F.Yaw,0));
  auto* Tube = MakeComponent<URectLightComponent>();
  Tube->SetupAttachment(Glow);
  Tube->SetRelativeTransform(FTransform(FRotator(-90,F.Yaw,0), FVector(F.X,F.Y,227)+Up).GetRelativeTransform(Glow->GetRelativeTransform()));
  Tube->SetIntensityUnits(ELightUnits::Candelas); Tube->SetIntensity(Strength*1.7f);
  // a short reach: the pool ends before the next fixture's begins
  Tube->SetLightColor(Colour); Tube->SetAttenuationRadius(420);
  Tube->SetSourceWidth(14); Tube->SetSourceHeight(116);
  Tube->SetCastShadows(true); Tube->SetMobility(EComponentMobility::Movable); Tube->RegisterComponent();
  if (auto* Mesh = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyFluorescent_E"),FVector(F.X,F.Y,234.5f)+Up,F.Yaw,false)) Mesh->SetCastShadow(false);
 }
 // The green of the exit signs colours the wall and ceiling only: on the painted stair doors its highlight was a round blot.
 ExitLights.Add(Lights.Num()); AddLight(FVector(1700,340,200)+Up,.8f,FLinearColor(.15f,1,.35f),220,false); Lights.Last()->SetSpecularScale(0);
 ExitLights.Add(Lights.Num()); AddLight(FVector(3150,0,200)+Up,.8f,FLinearColor(.15f,1,.35f),220,false); Lights.Last()->SetSpecularScale(0);
}

void AUnchangedVilla::BuildFloorTwoFinish(const FVector& Up, int32 FloorNumber)
{
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Skirting"),Up,0,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_CeilingTrim"),Up,0,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_ServicePanel"),FVector(199,-450,50)+Up,180,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_ServicePanel"),FVector(3001,450,50)+Up,0,false);
 // Match the approved service-wall details without filling the walking lane.
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_UtilityCabinet"),FVector(199,-450,148)+Up,180,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_UtilityCabinet"),FVector(3001,450,148)+Up,0,false);
 if (auto* Plate = AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"),FVector(1201,-300,160)+Up,0,false)) Plate->SetRelativeScale3D(FVector(1.8f));
 AddLabel(FTransform(FRotator::ZeroRotator,FVector(1203,-300,160)+Up),*FString::Printf(TEXT("%dF"), FloorNumber),10);
 if (IsPreview() && FloorNumber == 2)
 {
  AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NoticeBoard"),FVector(1000,98,160)+Up,-90,false);
  AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_MapApproved"),FVector(1300,98,160)+Up,-90,false);
 }
 auto* Bounds = MakeComponent<UBoxComponent>(); Bounds->SetupAttachment(RootComponent);
 Bounds->SetRelativeLocation(FVector(1600,0,117.5f)+Up); Bounds->SetBoxExtent(FVector(1610,1610,117.5f));
 Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision); Bounds->RegisterComponent();
 auto* Look = MakeComponent<UPostProcessComponent>(); Look->SetupAttachment(Bounds);
 Look->bUnbound=false; Look->Priority=10; Look->BlendRadius=30;
 auto& S=Look->Settings;
 S.bOverride_FilmGrainIntensity=true;S.FilmGrainIntensity=.025f;
 S.bOverride_SceneFringeIntensity=true;S.SceneFringeIntensity=0;
 S.bOverride_BloomIntensity=true;S.BloomIntensity=.10f;
 S.bOverride_BloomThreshold=true;S.BloomThreshold=1.5f;
 S.bOverride_VignetteIntensity=true;S.VignetteIntensity=.16f;
 S.bOverride_ColorSaturation=true;S.ColorSaturation=FVector4(.93f,.93f,.93f,1);
 S.bOverride_ColorContrast=true;S.ColorContrast=FVector4(1.035f,1.035f,1.035f,1);
 S.bOverride_ColorGainShadows=true;S.ColorGainShadows=FVector4(.97f,.99f,1.015f,1);
 S.bOverride_ColorGainHighlights=true;S.ColorGainHighlights=FVector4(1.015f,1,.98f,1);
 // less light bounced round off the pale walls, so the gaps between the pools and the corners stay darker
 S.bOverride_IndirectLightingIntensity=true;S.IndirectLightingIntensity=.6f;
 Look->RegisterComponent();
}
