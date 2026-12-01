// ProjectUnchanged - the air of each floor, and floor 10's light

#include "UnchangedVilla.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace
{
	// What hangs in the air on each floor. The dry floors that have stood shut longest have dust in it, the flooded ones
	// a low mist off the water that thins out by knee height, and the lobby, floor 2 and floor 9 have clean air: they are
	// the floors that look kept. Volumetric, so it is the lamps that show it: a pool of light under a tube, a beam out of
	// a work lamp, the green round an exit sign
	struct FAir
	{
		float Density;
		float Falloff;
		FLinearColor Inscatter;
		FColor Albedo;
		float Extinction;
		float Scattering;
	};

	const FAir* AirOf(int32 Floor)
	{
		// floor 3: the stale, sallow dust of the dark floor
		static const FAir Three = { 1.2f, 0.6f, FLinearColor(0.009f, 0.0083f, 0.0068f), FColor(205, 192, 165), 1.4f, 0.55f };
		// floor 4: less of it, greyer, the lamps there still mostly on
		static const FAir Four = { 0.8f, 0.6f, FLinearColor(0.011f, 0.0105f, 0.0093f), FColor(200, 196, 185), 1.2f, 0.5f };
		// floors 5 and 6: mist lying on the water, thinning out above the knee. Pale even where no lamp reaches it,
		// since those floors are dark and a mist that only shows in a beam would not show at all
		static const FAir Water = { 4.0f, 6.0f, FLinearColor(0.03f, 0.036f, 0.042f), FColor(210, 222, 230), 1.0f, 0.35f };
		// floors 7 and 8: the alleys' grime, warm and thick between the walls
		static const FAir Alleys = { 1.0f, 0.5f, FLinearColor(0.013f, 0.011f, 0.0085f), FColor(195, 180, 155), 1.3f, 0.6f };
		// floor 10: pale concrete dust off the unfinished end, thrown forward into the work lamp's beam. Next to no glow of
		// its own, or the bright front end turns milky: it shows only where a lamp shines through it
		static const FAir Ten = { 0.7f, 0.5f, FLinearColor(0.0012f, 0.0012f, 0.0013f), FColor(215, 212, 205), 1.6f, 0.72f };
		switch (Floor)
		{
		case 3: return &Three;
		case 4: return &Four;
		case 5:
		case 6: return &Water;
		case 7:
		case 8: return &Alleys;
		case 10: return &Ten;
		default: return nullptr;
		}
	}

	// How the lens takes the floor: light bleeding wide round every lamp, grain in the dark, the edges falling away.
	// Floors 3 and 10 have their own volumes that say the same more strongly (BuildFloorThreeLights, BuildFloorTenLook)
	struct FLensLook { float Bloom; float Threshold; float Grain; float Vignette; float Fringe; float Flare; float Beams; };
	const FLensLook* LensOf(int32 Floor)
	{
		// the beams kept low (0.7): at 2.0 every tube lit a cloud round itself and the light read as haze, not as light
		static const FLensLook Dust = { 0.35f, 0.9f, 0.07f, 0.42f, 0.25f, 0.08f, 0.45f };
		static const FLensLook Water = { 0.3f, 0.9f, 0.1f, 0.4f, 0.2f, 0.06f, 1.5f };
		// floor 10: its work lamps are turned on doors close by, so the lens keeps quiet round them and the air takes
		// hardly any beam
		static const FLensLook Line = { 0.12f, 1.4f, 0.14f, 0.42f, 0.1f, 0.0f, 0.5f };
		switch (Floor)
		{
		case 3: case 4: case 7: case 8: return &Dust;
		case 10: return &Line;
		case 5: case 6: return &Water;
		default: return nullptr;
		}
	}

	// floor 10's ceiling panels, one over each of the nine doors: not quite even, as panels from one batch never are
	const float LineLampShare[] = { 1.15f, 1.0f, 1.1f, 0.92f, 1.05f, 1.0f, 1.1f, 0.9f, 1.0f };
}

void AUnchangedVilla::RefreshFloorAir(int32 Floor)
{
	if (Floor == FloorAirFloor || IsPreview())
	{
		return;
	}
	FloorAirFloor = Floor;

	// the belt lantern gives more on floors 3 and 4, the dark ones with the fewest lamps (11-29: "3~4층에서 좀 모자란 거
	// 같은데"). Near things show better; the corridor's far end stays dark. Elsewhere as made
	if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		if (const APawn* Pawn = PC->GetPawn())
		{
			TInlineComponentArray<UPointLightComponent*> PawnLights(Pawn);
			for (UPointLightComponent* Glow : PawnLights)
			{
				if (Glow && Glow->GetFName() == TEXT("FieldLanternGlow"))
				{
					// floor 4 is the darker of the two (its lamps go out one by one); the water floors 5 and 6 need more than the
					// plain floors (the water swallows the light). Floor 0 is inside a stairwell: since the well stopped taking
					// the nearest floor's air (11-29) it fell to the plain floors' glow and the upper flights went dark
					Glow->SetIntensity(Floor == 3 ? 0.5f : Floor == 4 ? 0.4f : Floor == 0 ? 0.7f : Floor == 5 || Floor == 6 ? 0.45f : 0.27f);
				}
			}
		}
	}

	// the lens: one unbound volume under the floors' own, set for the floor the worker is on
	if (!FloorLens)
	{
		FloorLens = MakeComponent<UPostProcessComponent>();
		FloorLens->SetupAttachment(RootComponent);
		FloorLens->bUnbound = true;
		FloorLens->Priority = 5;
		FloorLens->RegisterComponent();
	}
	const FLensLook* Lens = LensOf(Floor);
	FPostProcessSettings& S = FloorLens->Settings;
	S = FPostProcessSettings();
	if (Lens)
	{
		S.bOverride_BloomIntensity = true; S.BloomIntensity = Lens->Bloom;
		S.bOverride_BloomThreshold = true; S.BloomThreshold = Lens->Threshold;
		S.bOverride_BloomSizeScale = true; S.BloomSizeScale = Floor == 10 ? 1.2f : 3.0f;
		S.bOverride_LensFlareIntensity = true; S.LensFlareIntensity = Lens->Flare;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = Lens->Grain;
		// grain heavy in the shadows read as haze over the dark: kept light there
		S.bOverride_FilmGrainIntensityShadows = true; S.FilmGrainIntensityShadows = 0.5f;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = Lens->Vignette;
		S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = Lens->Fringe;
		if (DustLook() == 9)
		{
			// the haze alone, the lens worn down: heavy grain in the dark and the edges closing in
			FloorLens->Priority = 20;
			S.FilmGrainIntensity = 0.3f;
			S.VignetteIntensity = 0.62f;
		}
		if (DustLook() == 6)
		{
			// only the tubes themselves bloom, in a tight halo; over the floors' own volumes too
			FloorLens->Priority = 20;
			S.BloomIntensity = 0.7f;
			S.BloomThreshold = 1.4f;
			S.BloomSizeScale = 1.4f;
			S.LensFlareIntensity = 0.0f;
			S.FilmGrainIntensity = 0.12f;
			S.SceneFringeIntensity = 0.35f;
		}
	}
	// Keep floor 3 highlights tight even when a high-priority dust look is selected.
	if (Floor == 3 && Lens)
	{
		S.BloomIntensity = 0.13f;
		S.BloomThreshold = 1.4f;
		S.BloomSizeScale = 1.2f;
		S.LensFlareIntensity = 0.0f;
	}
	// every lamp on the floor throws its light into the air as a beam, not only onto the walls
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		if (Lights[i] && LightFloors.IsValidIndex(i) && LightFloors[i] == Floor)
		{
			Lights[i]->SetVolumetricScatteringIntensity(Lens ? (DustLook() == 8 && Lens->Beams > 1.9f ? 6.0f : Lens->Beams) : 1.0f);
		}
	}
	if (LineWorkLamp)
	{
		LineWorkLamp->SetVolumetricScatteringIntensity(5.0f);
	}

	// motes in the air where the worker walks, on the floors that have had them made for (Tools/fx/make_floor_dust.py)
	// not over floor 5's standing water: lit by the lantern its specks read as lights floating over the water
	const bool bMotes = (Floor == 3 || Floor == 4 || Floor == 10) && DustLook() != 9;
	// three of the template's clouds round the worker, since one is too thin to read as dust
	if (bMotes && FloorMotes.Num() == 0)
	{
		// -UnchangedDustLook (samples to choose from): 1 small specks round the worker, 2 small specks under the nearest
		// lamps, 3 brighter specks under the nearest lamps, 4 brighter specks round the worker
		const int32 Look = DustLook();
		// 5: fine grey grit settling round the worker, twice as many clouds
		// 6: soft specks everywhere round the worker, with a tight halo round each lamp and nothing else blooming
		// 7 small specks in thick air, 8 small specks in strong beams under each lamp, 9 no specks, only thick air
		// and a worn lens, 10 very fine grey grit, many clouds, in thick air
		// 11 dull grey-brown dust between the grit and the small specks, sinking slowly, in thick air
		const TCHAR* Path = Look == 11 ? TEXT("/Game/Unchanged/FX/NS_FloorDust_Dull.NS_FloorDust_Dull")
			: Look == 10 ? TEXT("/Game/Unchanged/FX/NS_FloorDust_Fine.NS_FloorDust_Fine")
			: Look >= 7 ? TEXT("/Game/Unchanged/FX/NS_FloorDust.NS_FloorDust")
			: Look == 6 ? TEXT("/Game/Unchanged/FX/NS_FloorDust_Soft.NS_FloorDust_Soft")
			: Look == 5 ? TEXT("/Game/Unchanged/FX/NS_FloorDust_Grit.NS_FloorDust_Grit")
			: Look >= 3 ? TEXT("/Game/Unchanged/FX/NS_FloorDust_Bright.NS_FloorDust_Bright") : TEXT("/Game/Unchanged/FX/NS_FloorDust.NS_FloorDust");
		if (UNiagaraSystem* Motes = LoadObject<UNiagaraSystem>(nullptr, Path))
		{
			for (int32 i = 0; i < (Look == 5 || Look == 6 || Look == 10 ? 6 : 3); ++i)
			{
				UNiagaraComponent* Cloud = MakeComponent<UNiagaraComponent>();
				Cloud->SetAsset(Motes);
				Cloud->SetupAttachment(RootComponent);
				Cloud->SetUsingAbsoluteLocation(true);
				Cloud->SetUsingAbsoluteRotation(true);
				Cloud->RegisterComponent();
				FloorMotes.Add(Cloud);
			}
		}
	}
	for (UNiagaraComponent* Cloud : FloorMotes)
	{
		if (!Cloud)
		{
			continue;
		}
		Cloud->SetVisibility(bMotes);
		if (bMotes)
		{
			Cloud->Activate(true);
		}
		else
		{
			Cloud->Deactivate();
		}
	}

	const FAir* Air = AirOf(Floor);
	if (!Air)
	{
		if (FloorAir)
		{
			FloorAir->SetVisibility(false);
		}
		return;
	}
	if (!FloorAir)
	{
		FloorAir = MakeComponent<UExponentialHeightFogComponent>();
		FloorAir->SetupAttachment(RootComponent);
		FloorAir->SetVolumetricFog(true);
		FloorAir->SetVolumetricFogDistance(3500.0f);
		FloorAir->RegisterComponent();
	}
	// the fog starts at the floor it belongs to: a mist's steep falloff is measured from the water's floor
	FloorAir->SetRelativeLocation(FloorDeck(Floor));
	// samples 7, 9 and 10 thicken the dry air so the corridor's far end goes dark rather than pale; 8 throws the light
	// forward into beams
	const int32 Look = DustLook();
	const bool bDry = Air->Density < 3.0f;
	// floor 10 keeps its air thin whatever the sample: what is dark there is the lamps' doing, and the corridor has to be
	// seen down to its end
	// sample K (11) is 1.3, not 2.5: at 2.5 the dry floors turned milky and the lamps lost their edge
	const float Thick = Floor == 10 ? 0.7f : !bDry ? 1.0f : Look == 11 ? 0.9f : Look == 7 || Look == 9 ? 2.5f : Look == 10 ? 2.0f : Look == 8 ? 1.3f : 1.0f;
	// Floor 5 retains a low damp mist, but its self-lit haze must not wash out the door and water clues.
	// floor 6's knee-deep mist at full density hid its water under a milky white sheet
	FloorAir->SetFogDensity(Air->Density * Thick * (Floor == 5 ? 0.5f : Floor == 6 ? 0.6f : 1.0f));
	FloorAir->SetFogHeightFalloff(Air->Falloff);
	// the fog's own glow (lit by nothing) is what turns a dark corridor milky: on the dry floors only a third of it is kept
	// floors 5 and 6 alike: at full strength the mist's own glow lay over the water and turned it milky white
	FloorAir->SetFogInscatteringColor(Floor == 5 || Floor == 6 ? Air->Inscatter * 0.45f : Thick > 1.5f ? Air->Inscatter * 0.45f : bDry ? Air->Inscatter * 0.35f : Air->Inscatter);
	FloorAir->SetVolumetricFogScatteringDistribution(bDry && Look == 8 ? 0.85f : Air->Scattering);
	FloorAir->SetVolumetricFogAlbedo(Air->Albedo);
	FloorAir->SetVolumetricFogExtinctionScale(Air->Extinction * (Thick > 1.5f ? 1.4f : 1.0f));
	FloorAir->SetVisibility(true);
}

void AUnchangedVilla::BuildFloorTenLook(const FVector& Up)
{
	// The front of floor 10 is too clean: cold, even, a little too bright, like a ward. Where the finish stops the panels
	// stop with it and the bounce goes out of the light, so the bare end is dark but for one work lamp standing on the
	// floor, throwing long shadows up the walls, and the green of the exit at the far end
	if (IsPreview())
	{
		return;
	}
	auto* Bounds = MakeComponent<UBoxComponent>();
	Bounds->SetupAttachment(RootComponent);
	Bounds->SetRelativeLocation(FVector(1400.0f, 500.0f, 145.0f) + Up);
	Bounds->SetBoxExtent(FVector(130.0f, 1230.0f, 150.0f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->RegisterComponent();
	auto* Look = MakeComponent<UPostProcessComponent>();
	Look->SetupAttachment(Bounds);
	Look->bUnbound = false;
	Look->Priority = 10;
	Look->BlendRadius = 40.0f;
	FPostProcessSettings& S = Look->Settings;
	S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.16f;
	S.bOverride_FilmGrainIntensityShadows = true; S.FilmGrainIntensityShadows = 1.3f;
	// the lens stays quiet: the lamps are turned on doors close by, and a wide bloom round them took the corridor away
	S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = 0.1f;
	S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.12f;
	S.bOverride_BloomThreshold = true; S.BloomThreshold = 1.4f;
	S.bOverride_BloomSizeScale = true; S.BloomSizeScale = 1.2f;
	S.bOverride_LensFlareIntensity = true; S.LensFlareIntensity = 0.0f;
	S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.48f;
	S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(0.8f, 0.8f, 0.8f, 1.0f);
	S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.06f, 1.06f, 1.06f, 1.0f);
	S.bOverride_ColorGainShadows = true; S.ColorGainShadows = FVector4(0.96f, 0.99f, 1.03f, 1.0f);
	S.bOverride_ColorGainHighlights = true; S.ColorGainHighlights = FVector4(0.99f, 1.0f, 1.03f, 1.0f);
	// hardly any light thrown back off the walls: what a lamp does not reach stays dark
	S.bOverride_IndirectLightingIntensity = true; S.IndirectLightingIntensity = 0.25f;
	Look->RegisterComponent();

	// the work lamp: a halogen head on a pole and three legs, aimed up the wall it stands by. It is a sign as far as the
	// stutter goes (TickNeon), so it cuts out for a moment now and then
	const float Candelas = 7.0f;
	LineWorkLamp = MakeComponent<UPointLightComponent>();
	LineWorkLamp->SetupAttachment(RootComponent);
	LineWorkLamp->SetIntensityUnits(ELightUnits::Candelas);
	LineWorkLamp->SetIntensity(Candelas);
	LineWorkLamp->SetLightColor(FLinearColor(1.0f, 0.8f, 0.55f));
	LineWorkLamp->SetAttenuationRadius(750.0f);
	LineWorkLamp->SetSourceRadius(4.0f);
	LineWorkLamp->SetCastShadows(true);
	LineWorkLamp->SetMobility(EComponentMobility::Movable);
	LineWorkLamp->RegisterComponent();
	NeonFlicker.Add(0.012f);
	NeonOutUntil.Add(0.0);
	NeonLights.Add(LineWorkLamp);
	NeonLightStrength.Add(Candelas);
	NeonLightFloors.Add(10);

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInstanceDynamic* Steel = MakeTint(FLinearColor(0.03f, 0.03f, 0.028f));
	UMaterialInstanceDynamic* Housing = MakeTint(FLinearColor(0.35f, 0.25f, 0.02f));
	UMaterialInstanceDynamic* Lens = MakeTint(FLinearColor(1.0f, 0.9f, 0.7f));
	for (int32 Part = 0; Part < 6; ++Part)
	{
		UStaticMeshComponent* Piece = MakeComponent<UStaticMeshComponent>();
		Piece->SetStaticMesh(Cube);
		Piece->SetupAttachment(RootComponent);
		Piece->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Piece->SetCastShadow(Part != 5);
		Piece->SetMaterial(0, Part == 4 ? Housing : Part == 5 ? Lens : Steel);
		Piece->RegisterComponent();
		LineWorkLampStand.Add(Piece);
	}
	PlaceLineWorkLamp(-1);
}

void AUnchangedVilla::PlaceLineWorkLamp(int32 Stretch)
{
	if (!LineWorkLamp)
	{
		return;
	}
	// a stretch is the two metres a door stands in the middle of; the lamp stands by the wall across from that door
	const bool bShown = Stretch >= 0 && Stretch < 9;
	LineWorkLamp->SetHiddenInGame(!bShown);
	for (UStaticMeshComponent* Piece : LineWorkLampStand)
	{
		if (Piece)
		{
			Piece->SetHiddenInGame(!bShown);
			Piece->SetCollisionEnabled(bShown ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
	}
	if (!bShown)
	{
		return;
	}
	const FVector Up = FloorUp(10);
	const bool bDoorWest = Stretch % 2 == 0;
	const float WallX = bDoorWest ? 1500.0f : 1300.0f;
	const float Out = bDoorWest ? -1.0f : 1.0f;
	const FVector Foot(WallX + Out * 42.0f, -200.0f + 200.0f * Stretch + 55.0f, 0.0f);
	const float HeadZ = 118.0f;
	// legs, pole, head and its glass, the head tipped back toward the wall and the ceiling
	const struct { FVector At; FVector Size; FRotator Turn; } Parts[] =
	{
		{ Foot + FVector(Out * 14.0f, 0.0f, 22.0f), FVector(2.5f, 2.5f, 50.0f), FRotator(0.0f, 0.0f, Out * -28.0f) },
		{ Foot + FVector(-Out * 7.0f, 12.0f, 22.0f), FVector(2.5f, 2.5f, 50.0f), FRotator(-28.0f, 0.0f, Out * 14.0f) },
		{ Foot + FVector(-Out * 7.0f, -12.0f, 22.0f), FVector(2.5f, 2.5f, 50.0f), FRotator(28.0f, 0.0f, Out * 14.0f) },
		{ Foot + FVector(0.0f, 0.0f, HeadZ * 0.5f), FVector(3.0f, 3.0f, HeadZ), FRotator::ZeroRotator },
		{ Foot + FVector(Out * -3.0f, 0.0f, HeadZ + 4.0f), FVector(14.0f, 24.0f, 18.0f), FRotator(0.0f, 0.0f, Out * 35.0f) },
		{ Foot + FVector(Out * -10.0f, 0.0f, HeadZ + 9.0f), FVector(1.0f, 20.0f, 14.0f), FRotator(0.0f, 0.0f, Out * 35.0f) },
	};
	for (int32 i = 0; i < LineWorkLampStand.Num() && i < UE_ARRAY_COUNT(Parts); ++i)
	{
		if (LineWorkLampStand[i])
		{
			LineWorkLampStand[i]->SetRelativeLocation(Parts[i].At + Up);
			LineWorkLampStand[i]->SetRelativeRotation(Parts[i].Turn);
			LineWorkLampStand[i]->SetRelativeScale3D(Parts[i].Size / 100.0f);
		}
	}
	// the light itself just in front of the glass, toward the middle of the corridor and a little up
	LineWorkLamp->SetRelativeLocation(Foot + FVector(Out * -22.0f, 0.0f, HeadZ + 14.0f) + Up);
}

float AUnchangedVilla::LineLampShareOf(int32 Lamp)
{
	return LineLampShare[FMath::Clamp(Lamp, 0, static_cast<int32>(UE_ARRAY_COUNT(LineLampShare)) - 1)];
}

int32 AUnchangedVilla::DustLook()
{
	static const int32 Look = []()
	{
		// 11 (sample K) is the one chosen
		int32 Asked = 11;
		FParse::Value(FCommandLine::Get(), TEXT("UnchangedDustLook="), Asked);
		return FMath::Clamp(Asked, 1, 11);
	}();
	return Look;
}

void AUnchangedVilla::PlaceFloorMotes(const APawn* Pawn, int32 Floor)
{
	if (FloorMotes.Num() == 0 || !FloorMotes[0] || !FloorMotes[0]->IsVisible())
	{
		return;
	}
	const FVector At = Pawn->GetActorLocation();
	const int32 Look = DustLook();
	TArray<FVector> Spots;
	if (Look == 2 || Look == 3)
	{
		// under the lamps that are lit nearest the worker: dust shows where light falls through it
		TArray<TPair<float, FVector>> Lit;
		for (int32 i = 0; i < Lights.Num(); ++i)
		{
			if (Lights[i] && LightFloors.IsValidIndex(i) && LightFloors[i] == Floor && Lights[i]->Intensity > 0.05f && Lights[i]->GetVisibleFlag())
			{
				const FVector Lamp = Lights[i]->GetComponentLocation() - FVector(0.0f, 0.0f, 70.0f);
				Lit.Add({ FVector::DistSquared(Lamp, At), Lamp });
			}
		}
		if (Floor == 10 && LineWorkLamp && !LineWorkLamp->bHiddenInGame)
		{
			const FVector Lamp = LineWorkLamp->GetComponentLocation();
			Lit.Add({ FVector::DistSquared(Lamp, At) * 0.25f, Lamp });
		}
		Lit.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key < B.Key; });
		for (int32 i = 0; i < Lit.Num() && Spots.Num() < FloorMotes.Num(); ++i)
		{
			Spots.Add(Lit[i].Value);
		}
	}
	if (Spots.Num() == 0)
	{
		// round the worker, a little ahead and to either side; the ones already in the air stay where they drift
		static const FVector Round[] = { FVector(120.0f, 0.0f, 0.0f), FVector(-20.0f, 130.0f, 20.0f), FVector(-20.0f, -130.0f, -20.0f),
			FVector(260.0f, 60.0f, 40.0f), FVector(260.0f, -60.0f, -10.0f), FVector(-150.0f, 0.0f, 30.0f) };
		for (const FVector& Offset : Round)
		{
			Spots.Add(At + Pawn->GetActorRotation().RotateVector(Offset));
		}
	}
	for (int32 i = 0; i < FloorMotes.Num(); ++i)
	{
		if (FloorMotes[i])
		{
			FloorMotes[i]->SetWorldLocation(Spots[i % Spots.Num()]);
		}
	}
}
