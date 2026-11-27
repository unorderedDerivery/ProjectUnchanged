// ProjectUnchanged - the names of the real rules. The content lists them per floor, the judge tells them apart, and the
// subsystem picks what a broken one costs: all three read the names from here, so a name is spelled once.

#pragma once

#include "CoreMinimal.h"

namespace UnchangedRuleId
{
	// floor 2
	inline const FName KnockTwice(TEXT("R2_KNOCK_TWICE"));
	inline const FName NotWhileLit(TEXT("R2_NOT_WHILE_LIT"));
	inline const FName WaitForReply(TEXT("R2_WAIT_FOR_REPLY"));
	inline const FName NoThirdKnock(TEXT("R2_NO_THIRD_KNOCK"));
	inline const FName DontAnswerProbe(TEXT("R2_DONT_ANSWER_PROBE"));

	// floor 3
	inline const FName NoKnock(TEXT("R3_NO_KNOCK"));
	inline const FName NoCargoWhileLit(TEXT("R3_NOT_WHILE_LIT"));
	inline const FName NotWhileReading(TEXT("R3_NOT_WHILE_READING"));
	inline const FName WetMat(TEXT("R3_NO_WET_MAT"));
	// while the corridor lights are out: no walking, and no photographs either. One sign, so one rule
	inline const FName StillInDark(TEXT("R3_STILL_IN_DARK"));
	// the worker's own steps sound of dry grass: what is underfoot is not this corridor, and nothing is set down on it.
	// Stepping into a stairwell and back puts the corridor under the feet again (Docs/기획/확정_정리.md)
	inline const FName NotOnGrass(TEXT("R3_NOT_ON_GRASS"));

	// floor 4; the first two hold on floor 6 as well
	inline const FName NotOnMap(TEXT("R4_NOT_ON_MAP"));
	inline const FName ErasedLabel(TEXT("R4_ERASED_LABEL"));
	// floor 5: a box only the water shows on a door's stand; that door's cargo goes back to the counter
	inline const FName MirroredBox(TEXT("R5_MIRRORED_BOX"));
	inline const FName ShoesOut(TEXT("R4_SHOES_OUT"));
	inline const FName OneShoe(TEXT("R4_ONE_SHOE"));
	inline const FName NotWhileBlinking(TEXT("R4_NOT_WHILE_BLINKING"));
	inline const FName LeaveBeforeDark(TEXT("R4_LEAVE_BEFORE_DARK"));
	// floor 4's takes one thing away, and now and then it is the sound of the worker's steps: no further until it is back
	inline const FName SilentSteps(TEXT("R4_SILENT_STEPS"));

	// floor 5
	inline const FName MirrorPlate(TEXT("R5_MIRROR_PLATE"));
	inline const FName MarkedSill(TEXT("R5_MARKED_SILL"));
	inline const FName NotDuringSurge(TEXT("R5_NOT_DURING_SURGE"));
	inline const FName SillTaken(TEXT("R5_SILL_TAKEN"));
	inline const FName NotWhileRippling(TEXT("R5_NOT_WHILE_RIPPLING"));
	inline const FName DrySill(TEXT("R5_DRY_SILL"));
	inline const FName NoFloatingBox(TEXT("R5_NO_FLOATING_BOX"));
	inline const FName NoFloatingPaper(TEXT("R5_NO_FLOATING_PAPER"));

	// floor 6
	inline const FName ReflectionHome(TEXT("R6_REFLECTION_HOME"));
	inline const FName RealShelf(TEXT("R6_REAL_SHELF"));
	inline const FName NoWetCargo(TEXT("R6_NO_WET_CARGO"));
	// a flower lying on a shelf is a copy of the ones the worker carries: it is left where it lies
	inline const FName ShelfFlower(TEXT("R6_SHELF_FLOWER"));
	inline const FName LeaveAtLine(TEXT("R6_LEAVE_AT_LINE"));

	// floors 7 and 8 (Docs/기획/확정_정리.md). Both floors: the way back over fresh prints. Floor 7: a look back before
	// setting cargo down; a door with prints at it first; the prints in two rows; the stair the prints went up; a dark cell
	inline const FName NotBackOverPrints(TEXT("R78_NOT_BACK_OVER_PRINTS"));
	// the papers nailed to the wall are its: they are read, not photographed
	inline const FName NotNailed(TEXT("R78_NOT_NAILED"));
	inline const FName LookBeforePlacing(TEXT("R7_LOOK_BEFORE_PLACING"));
	inline const FName PrintsAtDoor(TEXT("R7_PRINTS_AT_DOOR"));
	inline const FName TwoRows(TEXT("R7_TWO_ROWS"));
	inline const FName PrintedStair(TEXT("R7_PRINTED_STAIR"));
	inline const FName DarkCell(TEXT("R7_DARK_CELL"));
	inline const FName OffTheMap(TEXT("R7_OFF_THE_MAP"));
	// floor 8: the bridge with cargo in hand; the door whose bell rang last of the day; not two from one sender in a row;
	// not down the stair that was come up; the green lamp that blinks is not looked out
	inline const FName BridgeCarrying(TEXT("R8_BRIDGE_CARRYING"));
	// floor 8, board line 1: on the bridge, not a look down into the opening
	inline const FName NoLookDown(TEXT("R8_NO_LOOK_DOWN"));
	inline const FName BellLast(TEXT("R8_BELL_LAST"));
	inline const FName SenderApart(TEXT("R8_SENDER_APART"));
	inline const FName NotDownTheWayUp(TEXT("R8_NOT_DOWN_THE_WAY_UP"));
	inline const FName BlinkingGreen(TEXT("R8_BLINKING_GREEN"));
	// floor 8's waits ahead, and a running step carries to where it waits
	inline const FName NoRunning(TEXT("R8_NO_RUNNING"));

	// floor 9 (Docs/기획/확정_정리.md): an ordinary floor, so its rules are a courier's manners. Knocking is floor 3's
	// NoKnock. The rest: the photo after setting down, the room number in it, one shutter at a door, no photo of a door with
	// nothing for it, the waybill read first, the box the list does not have, the waybill's request, heavy under and fragile
	// on top, one visit to a door, no looking a door over, no walking the corridor with the camera up
	inline const FName PhotoAfterPlacing(TEXT("R9_PHOTO_AFTER_PLACING"));
	inline const FName PlateInPhoto(TEXT("R9_PLATE_IN_PHOTO"));
	inline const FName OneShutter(TEXT("R9_ONE_SHUTTER"));
	inline const FName NotOthersDoors(TEXT("R9_NOT_OTHERS_DOORS"));
	inline const FName ReadWaybill(TEXT("R9_READ_WAYBILL"));
	inline const FName UnlistedToo(TEXT("R9_UNLISTED_TOO"));
	inline const FName RequestNote(TEXT("R9_REQUEST_NOTE"));
	inline const FName StackOrder(TEXT("R9_STACK_ORDER"));
	inline const FName OneVisit(TEXT("R9_ONE_VISIT"));
	inline const FName NoPeeking(TEXT("R9_NO_PEEKING"));
	inline const FName NoCameraWalking(TEXT("R9_NO_CAMERA_WALKING"));

	// floor 10 (Docs/기획/확정_정리.md): the work lamps and what they light. Board 4 to 10, then the company sheet's own
	// four. Judged in UnchangedDeliveryFloor10.cpp
	inline const FName CarDoorsOpen(TEXT("R10_CAR_DOORS_OPEN"));
	inline const FName DarkDoorLit(TEXT("R10_DARK_DOOR_LIT"));
	inline const FName NoCableLamp(TEXT("R10_NO_CABLE_LAMP"));
	inline const FName KeepTheLight(TEXT("R10_KEEP_THE_LIGHT"));
	inline const FName NotTheTenth(TEXT("R10_NOT_THE_TENTH"));
	inline const FName OwnShadow(TEXT("R10_OWN_SHADOW"));
	inline const FName BoardOnce(TEXT("R10_BOARD_ONCE"));
	inline const FName TwoShadows(TEXT("R10_TWO_SHADOWS"));
	inline const FName OneLamp(TEXT("R10_ONE_LAMP"));
	inline const FName PrintedNumber(TEXT("R10_PRINTED_NUMBER"));
	inline const FName OwnBox(TEXT("R10_OWN_BOX"));

	// the building's: a second chime means the doors opened before the car had really arrived
	inline const FName DoubleChime(TEXT("REV_DOUBLE_CHIME"));
	inline const FName ThreeFloors(TEXT("RST_THREE_FLOORS"));
	inline const FName NoLookBack(TEXT("RST_NO_LOOK_BACK"));
}
