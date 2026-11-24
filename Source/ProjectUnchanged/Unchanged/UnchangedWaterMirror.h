// ProjectUnchanged - what a flooded floor's water shows: the corridor as seen from under the surface

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneCaptureComponent2D.h"
#include "UnchangedWaterMirror.generated.h"

/**
 * A camera kept at the player's own viewpoint mirrored through the water's surface. What it sees is what the water
 * reflects: the walls, the doors, the lamps, whatever stands in the corridor and whoever walks in it. The water's
 * material lays the picture over the surface, turned upside down, and its ripples bend it.
 * The engine's own reflections on water are physically right, which close to the feet means a few percent: nobody
 * sees themselves in them. This is as strong as the material is told to make it.
 */
UCLASS()
class PROJECTUNCHANGED_API UUnchangedWaterMirrorComponent : public USceneCaptureComponent2D
{
	GENERATED_BODY()

public:
	UUnchangedWaterMirrorComponent();

	/** World height of the surface the view is mirrored through; the villa keeps it at the water's own */
	float WaterZ = 0.0f;

	/** Off while nobody stands on a flooded floor: nothing is drawn then */
	void SetMirroring(bool bOn);
	bool IsMirroring() const { return bCaptureEveryFrame; }

	/** The picture, half the size of the game's window; null until the first frame of mirroring */
	UTextureRenderTarget2D* GetPicture() const { return TextureTarget; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Makes the picture, or remakes it when the window has changed size */
	void FitPicture();
};
