// ProjectUnchanged - the hint window's sentences (Docs/기획/힌트_설계.html). Written beforehand, every one: no model has a hand in a hint.

#pragma once

#include "CoreMinimal.h"

/** One way a stuck place is met without being hurt at it: a sign the game noted, or a condition an observation logged */
struct FUnchangedHintSign
{
	FName Key;

	/** Empty: the sign was noted, or the condition was "true". "*": the condition was logged at all. Otherwise the condition's value */
	FString Value;
};

/** One place a player can be stuck at, and what the hint window says about it in three steps */
struct FUnchangedHint
{
	FName Id;

	/** The floor it is listed on; 1 holds the elevator's and the stairs', which are listed on every floor */
	int32 FloorNumber = 1;

	/** What the list calls it. It names only what somebody who has been there has already seen */
	FString Name;

	/** Where to look, what to look at there, the answer */
	FString Steps[3];

	/** Listed once one of these rules has cost the player a flower on this floor */
	TArray<FName> RuleIds;

	/** Listed once one of these records has been read or photographed: the puzzle is in the record */
	TArray<FName> EvidenceIds;

	/** Listed once the player has met one of these on this floor, hurt or not */
	TArray<FUnchangedHintSign> Signs;

	/** The thing it is about is only there from this day on, and it is not listed before; 0 = from the start */
	int32 FromDay = 0;
};

/** How far a player has opened one hint */
struct FUnchangedHintProgress
{
	FString PlayerId;
	FName HintId;

	/** 1 to 3: the steps shown so far */
	int32 Step = 0;
};

namespace UnchangedHints
{
	constexpr int32 StepCount = 3;

	const TArray<FUnchangedHint>& GetAll();
	const FUnchangedHint* Find(FName Id);

	/** The name as the player sees it: the design table's "(10일차)" after a name says when the place appears, and is not shown */
	FString ShownName(const FUnchangedHint& Hint);

	/**
	 *  The line at the foot of every floor's list, for whoever does not know what to look at. It is not one of the forty:
	 *  its three steps are put together from the state of the floor (UUnchangedDeliverySubsystem::GetLostHintText), and it
	 *  is opened and remembered floor by floor under an id of its own
	 */
	inline const TCHAR* LostName = TEXT("어디서 막혔는지 모르겠다");
	FName LostId(int32 FloorNumber);

	/** The floor a LostId belongs to; 0 for any other id */
	int32 LostFloor(FName Id);
	inline bool IsLost(FName Id) { return LostFloor(Id) > 0; }

	/** Any hint's name as the window lists it, the forty and the line above alike; empty for an id that is neither */
	FString ShownName(FName Id);

	/** The name as the notebook and the ending write it */
	FString TraceName(FName Id);
}
