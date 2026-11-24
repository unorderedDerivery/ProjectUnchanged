// Whether a point is in the picture the camera takes, for floor 9's delivery photo (the box and the house's number together).
#pragma once

#include "CoreMinimal.h"

namespace UnchangedPhotoFraming
{
	/** How far past the picture's edge the box's middle may sit and still count, as a share of half the picture */
	constexpr double ParcelSlack = 0.15;

	/**
	 * A point in the camera's own space (X ahead, Y right, Z up) against the picture's half-angles (their tangents).
	 * Slack widens the picture by that share on every side: the photo is of a box and a number roughly in it, not of a
	 * box and a number squared up. The first judging wanted every corner of the number and half the box inside the drawn
	 * viewfinder, and from where the box is set down almost no aim passed (2026-11-22)
	 */
	inline bool Roughly(const FVector& InView, double TanHalfWide, double TanHalfHigh, double Slack = 0.0)
	{
		return InView.X > 1.0 && TanHalfWide > 0.0 && TanHalfHigh > 0.0
			&& FMath::Abs(InView.Y) <= InView.X * TanHalfWide * (1.0 + Slack)
			&& FMath::Abs(InView.Z) <= InView.X * TanHalfHigh * (1.0 + Slack);
	}
}
