// ProjectUnchanged - real rule evaluation

#include "UnchangedFloorRules.h"

namespace UnchangedRules
{
	// TEMP: placeholder rules for the vertical slice. Real per-floor rules are still undecided (기획 §12-1).
	// All of them exist from the start; later rounds only create the situations that make them matter.
	static const FName Rule_KnockTwice(TEXT("R2_KNOCK_TWICE"));
	static const FName Rule_NotWhileLit(TEXT("R2_NOT_WHILE_LIT"));
	static const FName Rule_WaitForReply(TEXT("R2_WAIT_FOR_REPLY"));

	static bool IsViolated(FName RuleId, const FUnchangedDoorContext& Context)
	{
		if (RuleId == Rule_KnockTwice)
		{
			return Context.KnockCount != 2;
		}
		if (RuleId == Rule_NotWhileLit)
		{
			return Context.bDoorLit;
		}
		if (RuleId == Rule_WaitForReply)
		{
			return Context.bReplyActive;
		}

		// unknown rule ids never harm the player
		return false;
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
}
