// ProjectUnchanged - floors 7 and 8: alleys a metre wide where the flats were

#include "UnchangedMaze.h"

namespace
{
	// . alley   o yard   # wall   s stairs between the two floors   S the central stairwell   E an elevator shaft
	// C floor 7's car: the one shaft the elevator stops at on these floors   ~ no floor
	// Written out by Tools/map/floor78_render.py: change them there
	const TCHAR* const Floor7[UnchangedMaze::Size] =
	{
		TEXT("........################........"),
		TEXT(".######.################.######."),
		TEXT(".######..................######."),
		TEXT(".###########.#SSSSSS###########."),
		TEXT("...#########.#SSSSSS#########..."),
		TEXT("##.#########.#SSSSSS#########.##"),
		TEXT("##.ss#######.#SSSSSS#######ss.##"),
		TEXT("##.ss#######.#SSSSSS#######ss.##"),
		TEXT("##.ss#######.#SSSSSS#######ss.##"),
		TEXT("##.ss#######.#SSSSSS#######ss.##"),
		TEXT("##.ss#######.#SSSSSS#######ss.##"),
		TEXT(".....#######.#SSSSSS#######....."),
		TEXT(".###########.#oooo#############."),
		TEXT(".###########.#oooo#############."),
		TEXT(".###########.#oooo#############."),
		TEXT(".###########oooooooo###########."),
		TEXT("............oooooooo............"),
		TEXT(".###########ooo##ooo###########."),
		TEXT("...#########ooo##ooo#########..."),
		TEXT("##.#########oooooooo#########.##"),
		TEXT("##...#######oooooooo#######...##"),
		TEXT("##.ss########CC#.EE########ss.##"),
		TEXT("##.ss########CC#.EE########ss.##"),
		TEXT("##.ss###########.##########ss.##"),
		TEXT("##.ss###########.##########ss.##"),
		TEXT("...ss###########.##########ss..."),
		TEXT(".###############.##############."),
		TEXT(".###############.##############."),
		TEXT(".###############.##############."),
		TEXT(".######..................######."),
		TEXT(".######.################.######."),
		TEXT("........################........"),
	};

	const TCHAR* const Floor8[UnchangedMaze::Size] =
	{
		TEXT("........################........"),
		TEXT(".######.################.######."),
		TEXT(".######..................######."),
		TEXT(".#############SSSSSS#.#########."),
		TEXT(".#############SSSSSS#.#########."),
		TEXT(".....#########SSSSSS#.#####....."),
		TEXT("##.ss#########SSSSSS#.#####ss.##"),
		TEXT("##.ss#########SSSSSS#.#####ss.##"),
		TEXT("##.ss#########SSSSSS#.#####ss.##"),
		TEXT("##.ss#########SSSSSS#.#####ss.##"),
		TEXT("##.ss#########SSSSSS#.#####ss.##"),
		TEXT("##.###########SSSSSS#.#######.##"),
		TEXT("...###########oooo###.#######..."),
		TEXT(".#############oooo###.#########."),
		TEXT(".#############oooo###.#########."),
		TEXT(".###########...................."),
		TEXT(".###########.~~~.~~~.##########."),
		TEXT(".###########.~~~.~~~.##########."),
		TEXT(".###########.~~~.~~~.##########."),
		TEXT(".............~~~.~~~.########..."),
		TEXT("##.#########.~~~.~~~.########.##"),
		TEXT("##.ss#######.EE#.EE#.######ss.##"),
		TEXT("##.ss#######.EE#.EE#.######ss.##"),
		TEXT("##.ss#######.........######ss.##"),
		TEXT("##.ss###########.##########ss.##"),
		TEXT("##.ss###########.##########ss.##"),
		TEXT(".....###########.##########....."),
		TEXT(".###############.##############."),
		TEXT(".###############.##############."),
		TEXT(".######..................######."),
		TEXT(".######.################.######."),
		TEXT("........################........"),
	};

	// two by the west wall, two by the east; entered at one end on floor 7 and left at the other on floor 8
	const UnchangedMaze::FInnerStair Stairs[] =
	{
		{ 3, 6, 4, 10, 11, 5 },
		{ 3, 21, 4, 25, 20, 26 },
		{ 27, 6, 28, 10, 11, 5 },
		{ 27, 21, 28, 25, 20, 26 },
	};
}

namespace UnchangedMaze
{
	ECell At(int32 Floor, int32 X, int32 Row)
	{
		if (!IsFloor(Floor) || X < 0 || X >= Size || Row < 0 || Row >= Size)
		{
			return ECell::Solid;
		}
		// the heap of building material in floor 7's yard is a thing standing on the ground, not a wall: the yard is
		// open to floor 8 above it, and walls round the heap would be seen from up there as an empty box
		if (Floor == FirstFloor && X >= 15 && X <= 16 && Row >= 17 && Row <= 18)
		{
			return ECell::Yard;
		}
		if (IsShortcut(Floor, X, Row))
		{
			return ECell::Alley;
		}
		switch ((Floor == FirstFloor ? Floor7 : Floor8)[Row][X])
		{
		case TEXT('.'): return ECell::Alley;
		case TEXT('o'): return ECell::Yard;
		case TEXT('s'): return ECell::Stair;
		case TEXT('~'): return ECell::Void;
		case TEXT('C'): return ECell::Car;
		default: return ECell::Solid;
		}
	}

	bool IsShortcut(int32 Floor, int32 X, int32 Row)
	{
		return Floor == FirstFloor && X == 22 && Row >= 17 && Row <= 28;
	}

	bool IsUnderOpening(int32 X, int32 Row)
	{
		// the opening and the bridge across it
		return X >= 13 && X <= 19 && Row >= 16 && Row <= 20;
	}

	TConstArrayView<FInnerStair> InnerStairs()
	{
		return Stairs;
	}

	bool IsWalkableAt(int32 Floor, const FVector2D& Point)
	{
		// cells are a metre
		return IsWalkable(At(Floor, FMath::FloorToInt32(Point.X / 100.0f), RowOf(FMath::FloorToInt32(Point.Y / 100.0f))));
	}

	FVector2D PlaceDoor(int32 Floor, const FVector2D& Spot, float Yaw)
	{
		const float Radians = FMath::DegreesToRadians(Yaw);
		const FVector2D Out(FMath::Cos(Radians), FMath::Sin(Radians));
		const FVector2D Along(-Out.Y, Out.X);
		FVector2D Place = Spot;
		int32 Best = 0;
		for (const float Side : { -50.0f, 50.0f })
		{
			const FVector2D Middle = Spot + Along * Side;
			const int32 Score = !IsWalkableAt(Floor, Middle + Out * 50.0f) ? 0 : IsWalkableAt(Floor, Middle + Out * 150.0f) ? 2 : 1;
			if (Score > Best)
			{
				Best = Score;
				Place = Middle;
			}
		}
		return Place;
	}
}
