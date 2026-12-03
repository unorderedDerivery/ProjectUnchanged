// ProjectUnchanged - floor 10's work lamps, day by day (Docs/기획/확정_정리.md): where each stands, which is the one
// with no cable, which leaves the worker without a shadow and which flickers. The villa stands
// them and the delivery subsystem judges by them, so both read this one place
#pragma once

#include "CoreMinimal.h"

namespace UnchangedFloor10
{
	/** The corridor: the doors stand two metres apart from here along it, odd numbers on the west (left) wall */
	constexpr float FirstDoorY = -200.0f;
	constexpr float DoorPitch = 200.0f;
	constexpr float WestWall = 1300.0f;
	constexpr float EastWall = 1500.0f;
	constexpr int32 Doors = 10;
	/** The most lamps a day stands (the villa makes this many and each takes a role in the morning) */
	constexpr int32 MaxLamps = 6;

	/** Doors 1..N are finished (ceiling panels, lit); past them the walls are bare and the doors dark */
	inline int32 FinishedDoors(int32 Day) { return Day >= 16 ? 3 : 5; }
	inline bool IsDarkDoor(int32 Door, int32 Day) { return Door > FinishedDoors(Day); }

	/** A lamp stands against the wall across from its door, a little to one side (Side -1 toward the elevator, +1 away),
	 *  so that it lights the door from behind whoever stands in front of it and their shadow falls on the door. It can
	 *  face the floor by its foot (aim 0, how it was left), its door, and AltDoor if it has one */
	struct FLampSpec
	{
		int32 Door = 0;
		int32 Side = 1;
		/** Lit with its cable lying loose and no hum: its head comes round on the worker who takes hold of it */
		bool bFake = false;
		/** On its door, its light does not fall on the worker: everything there has a shadow but them */
		bool bNoShadow = false;
		/** One more door it can be turned onto (the tenth, from 1008's lamp) */
		int32 AltDoor = 0;
		/** Degrees the reel and its cable are turned round the foot, keeping the 45 cm and the socket to the aisle. The
		 *  first pair met has its far lamp's reel turned out toward the elevator side, so whoever comes up to them sees
		 *  where both cables go; whether each is plugged in is still read close up, looking down */
		float ReelTurn = 0.0f;
		/** On its door, its light keeps breaking off and coming back, as if something kept crossing in front of it */
		bool bFlicker = false;
	};

	inline TArray<FLampSpec> Lamps(int32 Day)
	{
		if (Day == 15)
		{
			// 1007: the lamp nearer the elevator has no cable, the other is the one to use. 1009: either does, not both
			return { { 7, -1, true }, { 7, 1, false, false, 0, 115.0f }, { 9, -1 }, { 9, 1 } };
		}
		if (Day >= 16)
		{
			// 1005: the nearer one leaves the worker without a shadow. 1006: the farther one has no cable.
			// 1008: the nearer one flickers on its door (company sheet 11, whole only on this day), the farther one is the
			// one to use, and it can be turned onto the tenth door
			return { { 5, -1, false, true }, { 5, 1 }, { 6, -1 }, { 6, 1, true }, { 8, -1, false, false, 0, 0.0f, true }, { 8, 1, false, false, 10 } };
		}
		return {};
	}

	/** The ways a lamp faces, in the order E turns it */
	inline TArray<int32> Aims(const FLampSpec& Spec)
	{
		TArray<int32> Out = { 0, Spec.Door };
		if (Spec.AltDoor > 0)
		{
			Out.Add(Spec.AltDoor);
		}
		return Out;
	}

	/** In the morning every lamp faces the floor; on the last day they all stand turned onto the tenth door */
	inline bool MorningOnTenth(int32 Day) { return Day >= 16; }

	/** Door N's spot in the villa's space, on its wall */
	inline bool IsWestDoor(int32 Door) { return Door % 2 == 1; }
	inline FVector2D DoorSpot(int32 Door) { return FVector2D(IsWestDoor(Door) ? WestWall + 2.0f : EastWall - 2.0f, FirstDoorY + DoorPitch * (Door - 1)); }
	/** Where a lamp's foot stands: across the corridor from its door, 25cm to its side */
	inline FVector2D LampFoot(const FLampSpec& Spec)
	{
		const float X = IsWestDoor(Spec.Door) ? EastWall - 42.0f : WestWall + 42.0f;
		return FVector2D(X, FirstDoorY + DoorPitch * (Spec.Door - 1) + Spec.Side * 25.0f);
	}

	/** The car leaves the floor once a day, this long after the worker first stepped out, for this long: early, so it is
	 *  met shut once. Called from the hall or come up in again, it stands open at least CarHeldAfterCall before it goes: a car called is not one that shuts
	 *  in the worker's face. Called while it is away, it comes back and its day out is over */
	constexpr double CarAwayAfter = 45.0;
	constexpr double CarAwayFor = 25.0;
	constexpr double CarHeldAfterCall = 180.0;
}
