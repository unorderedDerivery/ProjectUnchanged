// ProjectUnchanged - floors 7 and 8: alleys a metre wide where the flats were

#pragma once

#include "CoreMinimal.h"

/**
 *  The plans of floors 7 and 8, on the building's own 32 x 32 m footprint. Tools/map/floor78_gen.py draws them
 *  (Docs/기획/확정_정리.md): every alley is a loop, and outside the middle no straight run is longer than 14 m. Eight loops a floor: simpler than the
 *  first plans, which had twenty and were too hard to find a way through.
 *  X runs east. Row runs south from the north wall, so the building's cell Y is 15 - Row.
 */
namespace UnchangedMaze
{
	constexpr int32 Size = 32;
	constexpr int32 FirstFloor = 7;
	constexpr int32 LastFloor = 8;

	enum class ECell : uint8
	{
		/** A wall, a flat nobody can enter, the stairwell, an elevator shaft */
		Solid,
		Alley,
		/** Open ground wider than an alley: floor 7's yard, the stair lobbies */
		Yard,
		/** One of the four stairs that join the two floors; the same cells on both */
		Stair,
		/** Floor 8 only: no floor here, floor 7's yard lies below */
		Void,
		/** Floor 7 only: the elevator car's cell, entered from the yard. Not alley: the walk round the floor never goes in */
		Car
	};

	ECell At(int32 Floor, int32 X, int32 Row);

	inline bool IsFloor(int32 Floor) { return Floor >= FirstFloor && Floor <= LastFloor; }
	inline bool IsWalkable(ECell Cell) { return Cell == ECell::Alley || Cell == ECell::Yard; }
	inline int32 RowOf(int32 CellY) { return 15 - CellY; }
	inline int32 CellYOf(int32 Row) { return 15 - Row; }

	/** Under floor 8's opening: floor 7 has no ceiling here */
	bool IsUnderOpening(int32 X, int32 Row);

	/** Floor 7's way that is on nobody's map: a straight cut from the yard's east way south to the bottom alley, where
	 *  a walker with the left hand on the wall never turns (the chalk's way). Walked into, it costs a flower (7층: 13조의 지도에 없는 길로 들어서지 않는다). The generated plan
	 *  does not have it; it is opened here, as the heap in the yard is */
	bool IsShortcut(int32 Floor, int32 X, int32 Row);

	struct FInnerStair
	{
		/** The cells it stands on, inclusive */
		int32 X0, Row0, X1, Row1;

		/** The row it is stepped onto from on floor 7, and the row it is left onto on floor 8 */
		int32 LowRow, HighRow;

		bool Contains(int32 X, int32 Row) const { return X >= X0 && X <= X1 && Row >= Row0 && Row <= Row1; }
	};

	TConstArrayView<FInnerStair> InnerStairs();

	/** Is there alley or yard under this point (cm, the building's own coordinates) */
	bool IsWalkableAt(int32 Floor, const FVector2D& Point);

	/** Where one of the lower floors' doors stands on a floor of alleys. Their spots are in the middle of corridors two
	 *  metres wide, which here is the line between two alley cells: the door moves half a metre along its wall, to the
	 *  middle of the cell in front of it; of the two cells, the one an alley runs straight up to. Yaw is the way the
	 *  door faces, in degrees. The building puts the doors here and the bot walks to them: one rule for both */
	FVector2D PlaceDoor(int32 Floor, const FVector2D& Spot, float Yaw);
}
