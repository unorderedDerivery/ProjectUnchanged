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
 struct FFixture { float X, Y, Yaw, Strength; };
 const FFixture Fixtures[] = {
  {100,-1370,0,1.0f},{100,-650,0,0},{100,0,0,.85f},{100,650,0,0},{100,1370,0,1.15f},
  {3100,-1370,0,1.0f},{3100,-650,0,0},{3100,0,0,0},{3100,650,0,0},{3100,1370,0,1.0f},
  {600,1500,90,.72f},{600,-1500,90,.82f},{2600,1500,90,.75f},{2600,-1500,90,.72f},
  {550,0,90,0},{1050,0,90,.85f},{1700,0,90,0},{2250,0,90,.72f},{2750,0,90,0},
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
 auto* Bounds=MakeComponent<UBoxComponent>(); Bounds->SetupAttachment(RootComponent);
 Bounds->SetRelativeLocation(FVector(1600,0,117.5f)+Up);Bounds->SetBoxExtent(FVector(1610,1610,117.5f));
 Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);Bounds->RegisterComponent();
 auto* Look=MakeComponent<UPostProcessComponent>();Look->SetupAttachment(Bounds);
 Look->bUnbound=false;Look->Priority=11;Look->BlendRadius=30;Look->ComponentTags.Add(TEXT("Floor3Look"));
 auto& S=Look->Settings;
 S.bOverride_AutoExposureMethod=true;S.AutoExposureMethod=AEM_Manual;
 S.bOverride_AutoExposureApplyPhysicalCameraExposure=true;S.AutoExposureApplyPhysicalCameraExposure=false;
 S.bOverride_AutoExposureBias=true;S.AutoExposureBias=.25f;
 S.bOverride_FilmGrainIntensity=true;S.FilmGrainIntensity=.2f;
 S.bOverride_FilmGrainIntensityShadows=true;S.FilmGrainIntensityShadows=1.2f;
 S.bOverride_SceneFringeIntensity=true;S.SceneFringeIntensity=0;
 S.bOverride_BloomIntensity=true;S.BloomIntensity=.35f;
 S.bOverride_BloomThreshold=true;S.BloomThreshold=.9f;
 S.bOverride_VignetteIntensity=true;S.VignetteIntensity=.28f;
 S.bOverride_ColorSaturation=true;S.ColorSaturation=FVector4(.74f,.74f,.74f,1);
 S.bOverride_ColorContrast=true;S.ColorContrast=FVector4(.97f,.97f,.97f,1);
 S.bOverride_ColorGainShadows=true;S.ColorGainShadows=FVector4(.965f,1,.975f,1);
 S.bOverride_ColorGainHighlights=true;S.ColorGainHighlights=FVector4(1,.97,.86f,1);
 // stale air: midtones sallow, a faint milky lift in the shadows rather than clean black
 S.bOverride_ColorGainMidtones=true;S.ColorGainMidtones=FVector4(1,.97f,.88f,1);
 S.bOverride_ColorOffsetShadows=true;S.ColorOffsetShadows=FVector4(.004f,.0035f,.002f,0);
 S.bOverride_IndirectLightingIntensity=true;S.IndirectLightingIntensity=.35f;
 Look->RegisterComponent();

 // dust hanging in the air: volumetric haze that only the working tubes light, shown only while the worker is on
 // this floor (a height fog is world-wide; RefreshFloorLights switches it)
 FloorThreeDust=MakeComponent<UExponentialHeightFogComponent>();FloorThreeDust->SetupAttachment(RootComponent);
 FloorThreeDust->SetRelativeLocation(Up);
 FloorThreeDust->SetFogDensity(.8f);FloorThreeDust->SetFogHeightFalloff(.6f);
 FloorThreeDust->SetFogInscatteringColor(FLinearColor(.006f,.0055f,.0045f));
 FloorThreeDust->SetVolumetricFog(true);
 FloorThreeDust->SetVolumetricFogScatteringDistribution(.55f);
 FloorThreeDust->SetVolumetricFogAlbedo(FColor(205,192,165));
 FloorThreeDust->SetVolumetricFogExtinctionScale(1.4f);
 FloorThreeDust->SetVolumetricFogDistance(3500);
 FloorThreeDust->SetVisibility(false);
 FloorThreeDust->RegisterComponent();
}
