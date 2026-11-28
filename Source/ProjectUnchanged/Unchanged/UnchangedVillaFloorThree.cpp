#include "UnchangedVilla.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/ExponentialHeightFogComponent.h"

void AUnchangedVilla::BuildFloorThreeLights(const FVector& Up)
{
 // The approved dark variant: familiar fittings, separated pools, no corridor fill.
 // Broken fittings are visual only; working fittings still follow the actual blackout rule.
 // The fittings by the two stair doors (3100,0 and 1600,250) are dead: there only the exit sign's green lights the way.
 // The one over 303 (100,0) is weak, so the light under 303's door can be told on and off from the corridor.
 struct FFixture { float X, Y, Yaw, Strength; };
 const FFixture Fixtures[] = {
  {100,-1370,0,1.0f},{100,-650,0,0},{100,0,0,.3f},{100,650,0,0},{100,1370,0,1.15f},
  {3100,-1370,0,1.0f},{3100,-650,0,0},{3100,0,0,0},{3100,650,0,0},{3100,1370,0,1.0f},
  {600,1500,90,.72f},{600,-1500,90,.82f},{2600,1500,90,.75f},{2600,-1500,90,.72f},
  // 1050 and 2250 turned down (.85, .72 before): the emergency light boxes above them on the bar's north wall carry
  // part of the light there now (the lamps added after the fixtures)
  {550,0,90,0},{1050,0,90,.45f},{1700,0,90,0},{2250,0,90,.38f},{2750,0,90,0},
  {1400,-300,0,.8f},{1800,-300,0,0},{1600,250,0,0}
 };
 auto* OnMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_Tube"));
 auto* OffMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Unchanged/Art/Floor03/Materials/M_F3_TubeOff"));
 for (const auto& F : Fixtures)
 {
  int32 LightIndex = INDEX_NONE;
  if (F.Strength > 0)
  {
   LightIndex = Lights.Num();
   // The diffuser is the source: a soft rect facing down without barn doors spreads like a real tube (no cone on
   // the walls), and a small point at the fitting catches the ceiling around it so the fixture does not float in black.
   AddLight(FVector(F.X,F.Y,226)+Up,F.Strength*FloorThreeGlowShare,FLinearColor(.89f,.96f,.90f),170,false);
   auto* Glow = Lights.Last().Get();
   Glow->SetSourceRadius(2.5f); Glow->SetSourceLength(110);
   Glow->SetRelativeRotation(FRotator(90,F.Yaw,0));
   Glow->SetVolumetricScatteringIntensity(1.5f);
   auto* Tube = MakeComponent<URectLightComponent>(); Tube->SetupAttachment(Glow);
   Tube->ComponentTags.Add(TEXT("Floor3CeilingLight"));
   Tube->SetRelativeTransform(FTransform(FRotator(-90,F.Yaw,0),FVector(F.X,F.Y,227)+Up).GetRelativeTransform(Glow->GetRelativeTransform()));
   Tube->SetIntensityUnits(ELightUnits::Candelas); Tube->SetIntensity(F.Strength*FloorThreeTubeShare);
   Tube->SetLightColor(FLinearColor(.89f,.96f,.90f)); Tube->SetAttenuationRadius(420);
   Tube->SetSourceWidth(14); Tube->SetSourceHeight(118);
   Tube->SetBarnDoorAngle(88); Tube->SetBarnDoorLength(0);
   Tube->SetVolumetricScatteringIntensity(3.0f);
   Tube->SetCastShadows(true); Tube->SetMobility(EComponentMobility::Movable); Tube->RegisterComponent();
  }
  if (auto* Fixture = AddArt(TEXT("/Game/Unchanged/Art/LobbyC/Meshes/SM_LobbyFluorescent_E"),FVector(F.X,F.Y,234.5f)+Up,F.Yaw,false))
  {
   Fixture->SetCastShadow(false); Fixture->ComponentTags.Add(TEXT("Floor3Fluorescent"));
   for (int32 Slot=0;Slot<Fixture->GetNumMaterials();++Slot)
   {
    auto* Material=Fixture->GetMaterial(Slot);
    if (Material && Material->GetName().Contains(TEXT("Tube")))
    {
     if (auto* Replacement=F.Strength>0?OnMaterial:OffMaterial)
     {
      Fixture->SetMaterial(Slot,Replacement);
      if (LightIndex!=INDEX_NONE)
       FloorThreeTubeMaterials.Add(LightIndex,Fixture->CreateDynamicMaterialInstance(Slot));
     }
    }
   }
  }
 }
 // The two emergency light boxes on the bar's north wall (level actors F3_Guide_emergency_*, 220 cm up at x 1050 and
 // 2250) give a little cold light of their own, a short way into the bar. They are floor lamps like the tubes: the
 // blackout and lost lamps take them too, so the rules' darkness stays as it was
 for (const float X : { 1050.0f, 2250.0f })
 {
  // 45 cm off the wall and soft: 15 cm off it burned a white patch round the box
  AddLight(FVector(X,50,205)+Up,.3f,FLinearColor(.93f,.97f,1.0f),360,false);
  Lights.Last()->SetSourceRadius(8.0f);Lights.Last()->SetVolumetricScatteringIntensity(1.0f);
 }
 // the exit signs' green carries the stair doors on its own, wide enough to find the door and the floor in front of it
 for (const FVector& Exit : { FVector(1700,340,205), FVector(3150,0,205) })
 {
  ExitLights.Add(Lights.Num());AddLight(Exit+Up,.4f,FLinearColor(.15f,1,.35f),330,false);
  Lights.Last()->SetSpecularScale(0);Lights.Last()->SetVolumetricScatteringIntensity(2.0f);
 }
}

void AUnchangedVilla::BuildFloorThreeFinish(const FVector& Up)
{
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_Skirting"),Up,0,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_CeilingTrim"),Up,0,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_ServicePanel"),FVector(199,-450,50)+Up,180,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_ServicePanel"),FVector(3001,450,50)+Up,0,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_UtilityCabinet"),FVector(199,-450,148)+Up,180,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_UtilityCabinet"),FVector(3001,450,148)+Up,0,false);
 if(auto* Plate=AddArt(TEXT("/Game/Unchanged/Art/Floor02/Meshes/SM_F2_NumberPlate"),FVector(1201,-300,160)+Up,0,false)) Plate->SetRelativeScale3D(FVector(1.8f));
 AddLabel(FTransform(FRotator::ZeroRotator,FVector(1203,-300,160)+Up),TEXT("3F"),10);

 // Local damage beside records, not uniform ruined walls or flooded floors.
 AddArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_WallScuffs"),FVector(915,98,130)+Up,-90,false);
 AddArt(TEXT("/Game/Unchanged/Art/Floor03/Meshes/SM_F3_WallScuffs"),FVector(198,1120,126)+Up,180,false);
 // One box over the whole floor here; BuildFloor splits it into a box to each piece of the plan, the stairwells left
 // out (SplitLookByPlan in UnchangedVilla.cpp)
 auto* Bounds=MakeComponent<UBoxComponent>(); Bounds->SetupAttachment(RootComponent);
 Bounds->SetRelativeLocation(FVector(1600,0,117.5f)+Up);Bounds->SetBoxExtent(FVector(1610,1610,117.5f));
 Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);Bounds->RegisterComponent();
 auto* Look=MakeComponent<UPostProcessComponent>();Look->SetupAttachment(Bounds);
 Look->bUnbound=false;Look->Priority=11;Look->BlendRadius=0;Look->ComponentTags.Add(TEXT("Floor3Look"));
 {
  auto& S=Look->Settings;
  S.bOverride_AutoExposureMethod=true;S.AutoExposureMethod=AEM_Manual;
  S.bOverride_AutoExposureApplyPhysicalCameraExposure=true;S.AutoExposureApplyPhysicalCameraExposure=false;
  S.bOverride_AutoExposureBias=true;S.AutoExposureBias=.25f;
  S.bOverride_FilmGrainIntensity=true;S.FilmGrainIntensity=.08f;
  S.bOverride_FilmGrainIntensityShadows=true;S.FilmGrainIntensityShadows=.5f;
  S.bOverride_SceneFringeIntensity=true;S.SceneFringeIntensity=0;
  S.bOverride_BloomIntensity=true;S.BloomIntensity=.13f;
  S.bOverride_BloomThreshold=true;S.BloomThreshold=1.4f;
  S.bOverride_BloomSizeScale=true;S.BloomSizeScale=1.2f;
  S.bOverride_LensFlareIntensity=true;S.LensFlareIntensity=0.f;
  // no colour fringe (it was .35, set again after the 0 above): it split the thin light between the elevator leaves
  // into a rainbow line
  S.bOverride_VignetteIntensity=true;S.VignetteIntensity=.45f;
  S.bOverride_ColorSaturation=true;S.ColorSaturation=FVector4(.84f,.84f,.84f,1);
  S.bOverride_ColorContrast=true;S.ColorContrast=FVector4(1.1f,1.1f,1.1f,1);
  S.bOverride_ColorGainShadows=true;S.ColorGainShadows=FVector4(.965f,1,.975f,1);
  S.bOverride_ColorGainHighlights=true;S.ColorGainHighlights=FVector4(1,.97,.86f,1);
  // stale air: midtones sallow; the shadows stay dark (a milky lift there made the whole floor look hazy)
  S.bOverride_ColorGainMidtones=true;S.ColorGainMidtones=FVector4(1,.97f,.88f,1);
  S.bOverride_IndirectLightingIntensity=true;S.IndirectLightingIntensity=.35f;
 }
 Look->RegisterComponent();

 // the dust hanging in the air is the floor's air (RefreshFloorAir)
}
