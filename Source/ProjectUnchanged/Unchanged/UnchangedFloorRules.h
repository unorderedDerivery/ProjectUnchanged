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
};

struct FUnchangedRuleVerdict
{
	bool bViolated = false;
	FName ViolatedRuleId;
};

namespace UnchangedRules
{
	/** Evaluates every real rule of the floor against a delivery attempt */
	FUnchangedRuleVerdict EvaluateDelivery(const FUnchangedFloorDefinition& Floor, const FUnchangedDoorContext& Context);
}
