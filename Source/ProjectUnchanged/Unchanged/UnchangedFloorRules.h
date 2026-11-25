// ProjectUnchanged - real rule evaluation. Pure logic with no world access so it can move to the C++ server later.

#pragma once

#include "CoreMinimal.h"
#include "UnchangedTypes.h"

/** Facts the judge knows about one delivery attempt */
struct FUnchangedDoorContext
{
	int32 KnockCount = 0;

	/** Light was leaking under the door at the moment of placing */
	bool bDoorLit = false;

	/** The knock was still being answered from inside */
	bool bReplyActive = false;

	/** Pages were turning behind the door */
	bool bReading = false;

	/** The door is not on the floor's evacuation plan */
	bool bOffPlan = false;

	/** The shoes in front of the door pointed at the corridor */
	bool bShoesOut = false;

	/** Ripples were spreading from under the door */
	bool bRippling = false;

	/** The sill the cargo goes on was under water */
	bool bSillUnder = false;

	/** Only one shoe of the pair stood in front of the door */
	bool bOneShoe = false;

	/** The corridor lamps were blinking, as they do each time one of them goes out */
	bool bLampsBlinking = false;

	/** The cargo's label has no room number left on it */
	bool bLabelErased = false;
	/** Floor 5: the cargo set down is for a door whose stand has a box only in the water */
	bool bMirroredBox = false;

	/** A box nobody delivered was already on the sill */
	bool bSillTaken = false;


	/** The cargo is for the number on the wall plate, which is not the number the water shows */
	bool bWrongPlate = false;

	/** Floor 3: the worker's steps sound of grass as the cargo is set down */
	bool bOnGrass = false;

	/** The sill it went on has no painted line */
	bool bUnmarkedSill = false;

	/** The player's reflection in the water was not under their feet */
	bool bReflectionAway = false;

	/** Floor 7: the player had not looked back along the way they came in the last few seconds */
	bool bNoLookBack = false;

	/** Floor 7: prints had come up to the door before the player */
	bool bPrintsAtDoor = false;

	/** Floor 9: the tablet's list (the waybills) was not opened since the cargo was picked up */
	bool bWaybillUnread = false;
	/** Floor 9: the waybill asks for the office, not the door */
	bool bToCounter = false;
	/** Floor 9: heavy on top of something lighter, or anything on top of a fragile box */
	bool bStackWrong = false;
	/** Floor 9: the player set a box down here, walked off, and came back with another */
	bool bSecondVisit = false;

	/** Floor 8: the door's bell rang today unpressed, and cargo for a door whose bell did not is still to go */
	bool bBellNotLast = false;

	/** Floor 8: the last cargo set down today had the same sender as this */
	bool bSameSenderAsLast = false;

};

struct FUnchangedRuleVerdict
{
	bool bViolated = false;
	FName ViolatedRuleId;
};

namespace UnchangedRules
{
	/** Rules broken by walking out of the open car, whose chime rang Chimes times as the doors opened. RuleIds are the building's, not a floor's. */
	FUnchangedRuleVerdict EvaluateElevatorExit(const TArray<FName>& RuleIds, int32 Chimes);

	/** Evaluates every real rule of the floor against a delivery attempt */
	FUnchangedRuleVerdict EvaluateDelivery(const FUnchangedFloorDefinition& Floor, const FUnchangedDoorContext& Context);

	/** Rules broken by the knock itself, before any cargo is placed */
	FUnchangedRuleVerdict EvaluateKnock(const FUnchangedFloorDefinition& Floor, int32 KnockCount, bool bDoorProbing);

	/** Stepping onto a doormat; only a wet one on a floor with that rule harms */
	FUnchangedRuleVerdict EvaluateStepOnMat(const FUnchangedFloorDefinition& Floor, bool bWet);

	/** Moving while the floor's corridor lights are out */
	FUnchangedRuleVerdict EvaluateMoveInDark(const FUnchangedFloorDefinition& Floor);

	/** Taking a photo while the floor's corridor lights are out */
	FUnchangedRuleVerdict EvaluatePhotoInDark(const FUnchangedFloorDefinition& Floor);

	/** Still on the floor after its last corridor lamp went out; only floors with the lamp rule count lamps at all */
	FUnchangedRuleVerdict EvaluateStayAfterLamps(const FUnchangedFloorDefinition& Floor);

	/** Pulling a drifting box out of the water on a floor whose rules forbid it */
	FUnchangedRuleVerdict EvaluateTakeFloatingBox(const FUnchangedFloorDefinition& Floor);

	/** Picking a drifting sheet of paper out of the water */
	FUnchangedRuleVerdict EvaluateTakeFloatingPaper(const FUnchangedFloorDefinition& Floor);

	/** Setting cargo down into the water */
	FUnchangedRuleVerdict EvaluatePlaceInWater(const FUnchangedFloorDefinition& Floor);

	/** Picking up the flower that lies on a door's shelf */
	FUnchangedRuleVerdict EvaluateTakeShelfFlower(const FUnchangedFloorDefinition& Floor);

	/** Coming within reach of, or knocking on, a door the plan doesn't have */
	FUnchangedRuleVerdict EvaluateOffPlanDoor(const FUnchangedFloorDefinition& Floor, bool bOffPlan);

	/** On the stairs: floors climbed in one stairwell without changing to the other, and whether the player looked back at the follower */
	FUnchangedRuleVerdict EvaluateStairs(const TArray<FName>& RuleIds, int32 FloorsClimbed, bool bLookedBack);
}
