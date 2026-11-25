// ProjectUnchanged - real rule evaluation

#include "UnchangedFloorRules.h"
#include "UnchangedRuleIds.h"

namespace UnchangedRules
{
	// Each floor's rules and how they judge; the floors' rule lists are in UnchangedDemoContent.cpp
	// All of them exist from the start; later rounds only create the situations that make them matter.

	// a second chime means the doors opened before the car had really arrived
	FUnchangedRuleVerdict EvaluateElevatorExit(const TArray<FName>& RuleIds, int32 Chimes)
	{
		FUnchangedRuleVerdict Verdict;
		if (Chimes >= 2 && RuleIds.Contains(UnchangedRuleId::DoubleChime))
		{
			Verdict.bViolated = true;
			Verdict.ViolatedRuleId = UnchangedRuleId::DoubleChime;
		}
		return Verdict;
	}

	static bool IsViolated(FName RuleId, const FUnchangedDoorContext& Context)
	{
		if (RuleId == UnchangedRuleId::KnockTwice)
		{
			return Context.KnockCount != 2;
		}
		// the same light on both floors: something inside is watching the door
		if (RuleId == UnchangedRuleId::NotWhileLit || RuleId == UnchangedRuleId::NoCargoWhileLit)
		{
			return Context.bDoorLit;
		}
		if (RuleId == UnchangedRuleId::WaitForReply)
		{
			return Context.bReplyActive;
		}
		// floor 3's thing is learning to read; whatever is handed over while it reads, it takes with the hand
		if (RuleId == UnchangedRuleId::NotWhileReading)
		{
			return Context.bReading;
		}
		// a door the building doesn't have is not a door; what stands behind it takes what is held out
		if (RuleId == UnchangedRuleId::NotOnMap)
		{
			return Context.bOffPlan;
		}
		// shoes pointing out belong to something on its way out; whoever stands at the door is in its way
		if (RuleId == UnchangedRuleId::ShoesOut)
		{
			return Context.bShoesOut;
		}
		// the floor underfoot sounds of grass: wherever the worker stands, it is not in front of this door
		if (RuleId == UnchangedRuleId::NotOnGrass)
		{
			return Context.bOnGrass;
		}
		// floor 4's thing takes one of what belongs together: a line of a notice, a number of a plate, a shoe of a pair.
		// Whatever the other shoe is on has not come back to this door yet, and the cargo is set down where it will stand
		if (RuleId == UnchangedRuleId::OneShoe)
		{
			return Context.bOneShoe;
		}
		// while the lamps blink nothing in the corridor is where it was a moment ago; a hand that lets go then lets go into something else
		if (RuleId == UnchangedRuleId::NotWhileBlinking)
		{
			return Context.bLampsBlinking;
		}
		// a box with no number belongs to no door; whichever door it is left at, it was not sent there
		if (RuleId == UnchangedRuleId::ErasedLabel)
		{
			return Context.bLabelErased;
		}
		// floor 5: the water has the stand taken already, though the eye sees it empty
		if (RuleId == UnchangedRuleId::MirroredBox)
		{
			return Context.bMirroredBox;
		}
		// ripples from under a door on still water: something stands in the water just behind it
		if (RuleId == UnchangedRuleId::NotWhileRippling)
		{
			return Context.bRippling;
		}
		// floor 5's water is not only water; whatever touches it is held from below
		if (RuleId == UnchangedRuleId::DrySill)
		{
			return Context.bSillUnder;
		}
		// a box already on the sill was put there by what lives in the water; a second one beside it is offered to the same hands
		if (RuleId == UnchangedRuleId::SillTaken)
		{
			return Context.bSillTaken;
		}
		// the swell is not about cargo: it takes a flower from whoever stands in its corridor as it passes
		// (UUnchangedDeliverySubsystem::HitBySurge), and setting a box down while it runs elsewhere costs nothing
		if (RuleId == UnchangedRuleId::NotDuringSurge)
		{
			return false;
		}
		// floor 5's thing copies what hangs on the walls; it cannot copy what the water shows
		if (RuleId == UnchangedRuleId::MirrorPlate)
		{
			return Context.bWrongPlate;
		}
		// it copies shapes, and a sill is a shape; the line the office painted is not
		// floor 6 copies things without knowing where they go: a shelf at the wrong height is its
		if (RuleId == UnchangedRuleId::MarkedSill || RuleId == UnchangedRuleId::RealShelf)
		{
			return Context.bUnmarkedSill;
		}
		// the reflection that walked off is not the player's any more; what is set down while it is away is set down for it
		if (RuleId == UnchangedRuleId::ReflectionHome)
		{
			return Context.bReflectionAway;
		}
		// floor 7's follows from behind: what is set down without a look back is set down with it at the shoulder
		if (RuleId == UnchangedRuleId::LookBeforePlacing)
		{
			return Context.bNoLookBack;
		}
		// it has got to the door first, and waits there
		if (RuleId == UnchangedRuleId::PrintsAtDoor)
		{
			return Context.bPrintsAtDoor;
		}
		// Floor 9's are manners. What sees the worker here sees with the company's eyes: whoever does not do as the
		// company would have them do is not the company's. Nothing on the floor says so
		if (RuleId == UnchangedRuleId::ReadWaybill)
		{
			return Context.bWaybillUnread;
		}
		if (RuleId == UnchangedRuleId::RequestNote)
		{
			return Context.bToCounter;
		}
		if (RuleId == UnchangedRuleId::StackOrder)
		{
			return Context.bStackWrong;
		}
		if (RuleId == UnchangedRuleId::OneVisit)
		{
			return Context.bSecondVisit;
		}
		// floor 8's waits ahead: at the door that rang, until there is nothing else to bring
		if (RuleId == UnchangedRuleId::BellLast)
		{
			return Context.bBellNotLast;
		}
		// the senders are the teams that did not come back; two of one name in a row is a name called twice
		if (RuleId == UnchangedRuleId::SenderApart)
		{
			return Context.bSameSenderAsLast;
		}
		// unknown rule ids never harm the player
		return false;
	}

	FUnchangedRuleVerdict EvaluateKnock(const FUnchangedFloorDefinition& Floor, int32 KnockCount, bool bDoorProbing)
	{
		FUnchangedRuleVerdict Verdict;
		if (Floor.RuleIds.Contains(UnchangedRuleId::NoKnock))
		{
			Verdict.bViolated = true;
			Verdict.ViolatedRuleId = UnchangedRuleId::NoKnock;
		}
		else if (bDoorProbing && Floor.RuleIds.Contains(UnchangedRuleId::DontAnswerProbe))
		{
			Verdict.bViolated = true;
			Verdict.ViolatedRuleId = UnchangedRuleId::DontAnswerProbe;
		}
		else if (KnockCount >= 3 && Floor.RuleIds.Contains(UnchangedRuleId::NoThirdKnock))
		{
			Verdict.bViolated = true;
			Verdict.ViolatedRuleId = UnchangedRuleId::NoThirdKnock;
		}
		return Verdict;
	}

	FUnchangedRuleVerdict EvaluateDelivery(const FUnchangedFloorDefinition& Floor, const FUnchangedDoorContext& Context)
	{
		FUnchangedRuleVerdict Verdict;

		for (const FName RuleId : Floor.RuleIds)
		{
			if (IsViolated(RuleId, Context))
			{
				Verdict.bViolated = true;
				Verdict.ViolatedRuleId = RuleId;
				break;
			}
		}

		return Verdict;
	}

	static FUnchangedRuleVerdict Only(const FUnchangedFloorDefinition& Floor, FName RuleId, bool bBroken)
	{
		FUnchangedRuleVerdict Verdict;
		if (bBroken && Floor.RuleIds.Contains(RuleId))
		{
			Verdict.bViolated = true;
			Verdict.ViolatedRuleId = RuleId;
		}
		return Verdict;
	}

	// a wet mat on a dry day is where something stood, and may still stand
	FUnchangedRuleVerdict EvaluateStepOnMat(const FUnchangedFloorDefinition& Floor, bool bWet)
	{
		return Only(Floor, UnchangedRuleId::WetMat, bWet);
	}

	// in the dark it finds people by their footsteps
	FUnchangedRuleVerdict EvaluateMoveInDark(const FUnchangedFloorDefinition& Floor)
	{
		return Only(Floor, UnchangedRuleId::StillInDark, true);
	}

	// it finds people by sound, and a shutter is a sound
	FUnchangedRuleVerdict EvaluatePhotoInDark(const FUnchangedFloorDefinition& Floor)
	{
		return Only(Floor, UnchangedRuleId::StillInDark, true);
	}

	// floor 4's corridor is only the corridor while its lamps are on; what comes down it in the dark has no rule to keep it off
	FUnchangedRuleVerdict EvaluateStayAfterLamps(const FUnchangedFloorDefinition& Floor)
	{
		return Only(Floor, UnchangedRuleId::LeaveBeforeDark, true);
	}

	// nobody was sent to deliver the box adrift in the corridor; it is in the water, and the water holds what it has
	FUnchangedRuleVerdict EvaluateTakeFloatingBox(const FUnchangedFloorDefinition& Floor)
	{
		return Only(Floor, UnchangedRuleId::NoFloatingBox, true);
	}

	// every real record on this floor hangs on a wall; a sheet in the water was put there to be picked up
	FUnchangedRuleVerdict EvaluateTakeFloatingPaper(const FUnchangedFloorDefinition& Floor)
	{
		return Only(Floor, UnchangedRuleId::NoFloatingPaper, true);
	}

	// the water takes what is put in it, and the hand with it
	FUnchangedRuleVerdict EvaluatePlaceInWater(const FUnchangedFloorDefinition& Floor)
	{
		return Only(Floor, UnchangedRuleId::NoWetCargo, true);
	}

	// A flower belongs on the worker, not on a shelf: this one was copied from theirs and put where no flower goes.
	// Whoever closes a hand on the copy has changed it for one of their own
	FUnchangedRuleVerdict EvaluateTakeShelfFlower(const FUnchangedFloorDefinition& Floor)
	{
		return Only(Floor, UnchangedRuleId::ShelfFlower, true);
	}

	FUnchangedRuleVerdict EvaluateOffPlanDoor(const FUnchangedFloorDefinition& Floor, bool bOffPlan)
	{
		return Only(Floor, UnchangedRuleId::NotOnMap, bOffPlan);
	}

	FUnchangedRuleVerdict EvaluateStairs(const TArray<FName>& RuleIds, int32 FloorsClimbed, bool bLookedBack)
	{
		FUnchangedRuleVerdict Verdict;
		// a stairwell climbed too long goes on past the floor it should reach
		if (FloorsClimbed >= 3 && RuleIds.Contains(UnchangedRuleId::ThreeFloors))
		{
			Verdict.bViolated = true;
			Verdict.ViolatedRuleId = UnchangedRuleId::ThreeFloors;
		}
		// the footsteps behind are only footsteps until they are looked at
		else if (bLookedBack && RuleIds.Contains(UnchangedRuleId::NoLookBack))
		{
			Verdict.bViolated = true;
			Verdict.ViolatedRuleId = UnchangedRuleId::NoLookBack;
		}
		return Verdict;
	}
}
