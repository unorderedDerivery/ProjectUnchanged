// ProjectUnchanged - what a flooded floor's water shows: the corridor as seen from under the surface

#include "UnchangedWaterMirror.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

UUnchangedWaterMirrorComponent::UUnchangedWaterMirrorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// after the player's camera has been placed for the frame, or the picture trails the view by one
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

	bCaptureEveryFrame = false;
	bCaptureOnMovement = false;
	// lit scene colour before tone mapping: the material adds it to the surface as light, in the scene's own units
	CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	// keeps the history the lighting and the anti-aliasing build up from frame to frame
	bAlwaysPersistRenderingState = true;

	// No fog in the picture. The mist over the water is a height fog that grows thick fast below the floor it starts
	// from, and this camera stands as far under the surface as the eye is over it: it looked up through the densest
	// part of a mist that is not there, and the water showed a milky sheet wherever a ripple or a swell let more of the
	// picture through. The air between the eye and the water is still fogged in the main view
	ShowFlags.SetFog(false);
	ShowFlags.SetVolumetricFog(false);
}

void UUnchangedWaterMirrorComponent::SetMirroring(bool bOn)
{
	bCaptureEveryFrame = bOn;
}

void UUnchangedWaterMirrorComponent::FitPicture()
{
	FVector2D Window(1280.0, 720.0);
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(Window);
	}
	// Half the window's size is enough on a large screen. In a small window half was 640 across, and a door's number in
	// the water came out a dozen pixels tall and could not be read: the picture is never narrower than 1280, or than the
	// window itself when that is smaller
	const double Scale = FMath::Clamp(1280.0 / FMath::Max(1.0, Window.X), 0.5, 1.0);
	const int32 Width = FMath::Max(320, FMath::RoundToInt32(Window.X * Scale));
	const int32 Height = FMath::Max(180, FMath::RoundToInt32(Window.Y * Scale));
	if (TextureTarget && TextureTarget->SizeX == Width && TextureTarget->SizeY == Height)
	{
		return;
	}

	if (!TextureTarget)
	{
		TextureTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
		TextureTarget->RenderTargetFormat = RTF_RGBA16f;
		TextureTarget->ClearColor = FLinearColor::Black;
		TextureTarget->bAutoGenerateMips = false;
		TextureTarget->InitAutoFormat(Width, Height);
		TextureTarget->UpdateResourceImmediate(true);
	}
	else
	{
		TextureTarget->ResizeTarget(Width, Height);
	}
}

void UUnchangedWaterMirrorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (bCaptureEveryFrame)
	{
		const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		if (const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager : nullptr)
		{
			FitPicture();

			// The view mirrored through a level surface: the eye as far under it as it is over it, looking up by as much
			// as it looks down. A mirror also turns the picture over, which a camera cannot do; the material reads the
			// picture upside down instead, and that is exact as long as the view is not rolled
			FVector Eye = Camera->GetCameraLocation();
			FRotator Gaze = Camera->GetCameraRotation();
			Eye.Z = 2.0f * WaterZ - Eye.Z;
			Gaze.Pitch = -Gaze.Pitch;
			Gaze.Roll = -Gaze.Roll;
			SetWorldLocationAndRotation(Eye, Gaze);
			FOVAngle = Camera->GetFOVAngle();
		}
	}

	// draws the picture when bCaptureEveryFrame is set
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
