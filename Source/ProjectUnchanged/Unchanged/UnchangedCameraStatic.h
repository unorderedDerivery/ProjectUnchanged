// ProjectUnchanged - the explorer camera's picture noise: scan lines while it is raised, a burst of static on the shutter

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class AUnchangedPlayerController;

class SUnchangedCameraStatic : public SLeafWidget
{
public:

	SLATE_BEGIN_ARGS(SUnchangedCameraStatic) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AUnchangedPlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** 1 right after the shutter or as the camera comes up, falling to 0 */
	static float GetBurst(const AUnchangedPlayerController* PC);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

private:

	TWeakObjectPtr<AUnchangedPlayerController> Controller;
};
