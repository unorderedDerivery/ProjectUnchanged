// ProjectUnchanged - what the game is made of: floors, doors, each day's cargo, the records and where they hang

#pragma once

#include "CoreMinimal.h"
#include "UnchangedTypes.h"
#include "UnchangedTeams.h"
#include "UnchangedRuleIds.h"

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

	/** Rules that hold in the elevator rather than on one floor. Like floor rules they exist from the start. */
	// buttons are not a rule any more: the panel only goes to the lobby and today's floor
	TArray<FName> BuildingRuleIds = { UnchangedRuleId::DoubleChime, UnchangedRuleId::ThreeFloors, UnchangedRuleId::NoLookBack };

	/** From this day on, the day's first elevator arrival at its delivery floor rings twice; 0 = never */
	int32 DoubleChimeFromDay = 3;

	/** Chance that the day's first arrival at its floor rings twice. If it didn't, the next arrival there does: every
	 *  day the elevator runs, it rings twice once, on one of the first two arrivals (2026-11-20: at 0.3 and at most once a
	 *  day, a player could ride both elevator days without ever hearing it) */
	float DoubleChimeChance = 0.5f;

	/** From this day on the elevator is out of service and the stairs wake up: footsteps follow, long climbs go wrong; 0 = never */
	int32 StairsFromDay = 0;

	/** From this day on the elevator runs again, to the lobby and floors 9 and up; the cars of floors 4 to 8 stay sealed; 0 = never */
	int32 ElevatorBackFromDay = 0;

	/** Corridor lamps on a floor with the lamp rule: they go out one by one while someone is on the floor */
	int32 LampCount = 8;

	/** Seconds between one lamp going out and the next */
	float LampSeconds = 30.0f;

	/** Each time the floor is left and entered again the same day one lamp fewer comes back, down to this many */
	int32 MinLamps = 4;

	/** Once the last lamp is out: seconds before the first flower goes, then between flowers */
	float DarkGraceSeconds = 8.0f;
	float DarkHarmSeconds = 10.0f;

	/** Each time a lamp goes out the ones still on blink once per lamp left: seconds before the first blink, and per blink.
	 *  The villa draws the blinks with the same two numbers */
	float LampBlinkDelay = 0.8f;
	float LampBlinkPeriod = 0.6f;

	/** What the world itself points out once a record has been read: the thing that should be on it and isn't */
	TMap<FName, FString> AfterReadNotes;

	/** Records that are not taken off the wall when they are photographed: many sheets that are one record */
	TSet<FName> StaysOnWall;

	/** Records that are pictures rather than writing: the texture shown above whatever text they have */
	TMap<FName, FString> EvidenceImages;

	/** Boxes adrift on flooded floors */
	TArray<FUnchangedDriftingBox> FloatingBoxes;

	/** A flooded floor's water in cm over the floor, at its low and its high; it goes from one to the other on its own */
	// (8 and 21 until 2026-11-16: at 8 cm a walker's boots stood on the water rather than in it)
	float WaterLowCm = 16.0f;
	float WaterHighCm = 30.0f;

	/** Seconds the water stays high and seconds it stays low */
	float WaterHighSeconds = 18.0f;
	float WaterLowSeconds = 26.0f;

	/** How fast the surface moves between the two marks, cm per second */
	float WaterCmPerSecond = 1.2f;

	/** Heights in cm of the stand beside each door that the cargo goes on (the code still calls it a sill):
	 *  an ordinary one is always dry, a low one only while the water is low. Low water, low stand, high water and
	 *  ordinary stand are 6 to 7 cm apart, so which is which can be told from down the corridor */
	float SillCm = 38.0f;
	float LowSillCm = 23.0f;

	/** The water has to be this far over a stand's top before the rules count it as under: never a matter of millimetres */
	float SillUnderMarginCm = 3.0f;

	/** A box found on a sill is gone this many seconds after someone first walks onto the floor that day */
	float SillBoxSeconds = 70.0f;

	/** A swell spreads from the middle of a flooded floor down every corridor and takes a flower from whoever it reaches
	 *  outside the dead ends at the wings' tips:
	 *  seconds before the first, between two, and how long one takes to pass */
	// Thirty seconds, then every fifty, left half a minute of still water between two swells, and the way to a dead end and
	// back took most of it: the board and the records in the bar could go unread for a whole day. A minute and a quarter
	// before the first is time to read what hangs by the board; a minute and a half of still water between two
	float SurgeFirstSeconds = 75.0f;
	float SurgeEverySeconds = 110.0f;
	// 31 m from the middle of the bar to the far end of a wing, along the corridors, in 15.5 s: about as fast as wading
	// (the same two metres a second it had when it was measured straight across the plan, 22 m in 11 s)
	float SurgeSeconds = 15.5f;
	/** Before a swell sets off the water runs back to the end it will come from; nothing is taken yet */
	float SurgeGatherSeconds = 5.0f;

	/** Once a rising floor's water is over its line: seconds before the first flower goes, then between flowers */
	float OverLineGraceSeconds = 10.0f;
	float OverLineHarmSeconds = 10.0f;

	/** The reflection walks off: seconds before the first time, between two, and how long it stays away */
	float ReflectionFirstSeconds = 35.0f;
	float ReflectionEverySeconds = 45.0f;
	float ReflectionAwaySeconds = 8.0f;

	/** Floor 7: a look back along the way come counts for setting cargo down this many seconds after it */
	float LookBackSeconds = 5.0f;

	/** Floor 7: doors that prints have come up to before the player, by day. Gone once the player has been far off */
	TArray<TPair<int32, FName>> DoorPrints;
	float DoorPrintsGoneCm = 1200.0f;

	/** Floors 7 and 8: records nailed to the wall with a silver nail. Photographing one costs a flower and takes nothing */
	TSet<FName> NailedRecords;

	/** Floor 8: doors whose bell rings unpressed when the player comes near, by day; and how near */
	TArray<TPair<int32, FName>> BellDoors;
	float BellNearCm = 250.0f;

	/** Hidden words and misspelt syllables, in floor order */
	TArray<FUnchangedHiddenText> HiddenTexts;

	/** Highest day; finishing it places the book */
	int32 LastDay = 1;
};

namespace UnchangedDemoContent
{
	/** Document records, one row per EvidenceId. Kept cooked via DirectoriesToAlwaysCook in DefaultGame.ini. */
	inline const TCHAR* EvidenceTablePath = TEXT("/Game/Unchanged/Data/DT_UnchangedEvidence.DT_UnchangedEvidence");

	FUnchangedContent Make();
}
