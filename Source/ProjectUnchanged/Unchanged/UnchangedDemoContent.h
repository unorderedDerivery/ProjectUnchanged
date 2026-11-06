// ProjectUnchanged - demo content for the vertical slice (lobby + floor 2, two days)

#pragma once

#include "CoreMinimal.h"
#include "UnchangedTypes.h"

struct FUnchangedContent
{
	TArray<FUnchangedFloorDefinition> Floors;
	TArray<FUnchangedDoorDefinition> Doors;
	TArray<FUnchangedDelivery> Deliveries;

	/** Every record that exists in the world. The player only owns the ones they captured. */
	TArray<FUnchangedEvidence> Evidence;

	/** Evidence handed over by the company at the start of the shift */
	TArray<FName> StartingEvidenceIds;

	/** Which record each notice board shows per day */
	TArray<FUnchangedBoardPosting> BoardPostings;

	/** Records that must be brought back to finish a day */
	TArray<FUnchangedRecoveryTask> RecoveryTasks;

	/** Highest day; finishing it places the book */
	int32 LastDay = 1;
};

namespace UnchangedDemoContent
{
	/** Document records, one row per EvidenceId. Kept cooked via DirectoriesToAlwaysCook in DefaultGame.ini. */
	inline const TCHAR* EvidenceTablePath = TEXT("/Game/Unchanged/Data/DT_UnchangedEvidence.DT_UnchangedEvidence");

	FUnchangedContent Make();
}
