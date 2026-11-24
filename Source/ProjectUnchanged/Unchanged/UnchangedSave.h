// ProjectUnchanged - what a save keeps, and the one file it is kept in (Docs/기획/세이브와_타이틀_설계.html)
//
// Two layers in one bundle. The morning of the current day: which day it is, which cargo is done, where the book is.
// And everything learned up to the moment of saving: photographs, the log of what happened, the notebook, the rulebook,
// the hints opened. Nothing that only lasts a day is in it, so whatever is loaded begins at that day's morning in the
// lobby with what was learned still there: the same state the last flower leaves behind.
//
// The delivery subsystem makes and takes the bundle and knows nothing of files; the file is written and read out here,
// by the player's side, and never on a bot run.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "UnchangedTypes.h"
#include "UnchangedHypothesisReview.h"
#include "UnchangedSave.generated.h"

/** A line kept in the rulebook (FUnchangedKeptRule) */
USTRUCT()
struct FUnchangedSavedRule
{
	GENERATED_BODY()

	UPROPERTY()
	FString PlayerId;

	UPROPERTY()
	FName FloorId;

	UPROPERTY()
	FString Text;

	UPROPERTY()
	FString Source;
};

/** A rule that has cost a flower: it lists a place in the hint window */
USTRUCT()
struct FUnchangedSavedHarm
{
	GENERATED_BODY()

	UPROPERTY()
	FString PlayerId;

	UPROPERTY()
	FName RuleId;

	UPROPERTY()
	FName FloorId;

	UPROPERTY()
	int32 Day = 0;
};

/** How far one hint has been opened. What was opened stays opened across a save too */
USTRUCT()
struct FUnchangedSavedHint
{
	GENERATED_BODY()

	UPROPERTY()
	FString PlayerId;

	UPROPERTY()
	FName HintId;

	UPROPERTY()
	int32 Step = 0;
};

/** The order one floor's records were dragged into on the tablet */
USTRUCT()
struct FUnchangedSavedOrder
{
	GENERATED_BODY()

	/** "player|floor" */
	UPROPERTY()
	FString Key;

	UPROPERTY()
	TArray<FString> Keys;
};

USTRUCT()
struct FUnchangedSaveData
{
	GENERATED_BODY()

	/** The layout of this bundle. A higher number than the game knows is left alone, neither read nor deleted */
	UPROPERTY()
	int32 Version = 0;

	// --- the morning ---

	UPROPERTY()
	int32 Day = 1;

	/** The book was carried out: there is no day left to go on from */
	UPROPERTY()
	bool bFinished = false;

	/** The last day of the build that wrote it; a build with fewer days does not go on from a day it does not have */
	UPROPERTY()
	int32 LastDay = 0;

	/** Cargo that was done as the day began, by its id. The cargo itself is made from the game's content each time */
	UPROPERTY()
	TArray<FName> DeliveredIds;

	UPROPERTY()
	EUnchangedBookState BookState = EUnchangedBookState::Absent;

	UPROPERTY()
	FString BookHolder;

	// --- what was learned ---

	/** Whole, with the text as it was photographed: a photograph of a door has no original anywhere else */
	UPROPERTY()
	TArray<FUnchangedEvidence> Captured;

	/** "board|day" */
	UPROPERTY()
	TArray<FString> BoardPhotos;

	/** All of it from the first day: what the notebook is judged by, and on floors 7 and 8 what yesterday is written from */
	UPROPERTY()
	TArray<FUnchangedObservation> Observations;

	UPROPERTY()
	int32 NextEventId = 1;

	/** With the verdict each line got when it was written; nothing is read again on loading */
	UPROPERTY()
	TArray<FUnchangedNotebookEntry> Notebook;

	UPROPERTY()
	TArray<FName> FoundHidden;

	UPROPERTY()
	TArray<FUnchangedSavedRule> KeptRules;

	UPROPERTY()
	TArray<FUnchangedSavedOrder> EvidenceOrders;

	UPROPERTY()
	TArray<FUnchangedSavedHint> HintsSeen;

	UPROPERTY()
	TArray<FUnchangedSavedHarm> RuleHarms;

	/** "player|floor|sign" to the last day it was met */
	UPROPERTY()
	TMap<FString, int32> SignsMet;

	/** "player|record" */
	UPROPERTY()
	TArray<FString> ReadKeys;

	UPROPERTY()
	int32 PhotoCount = 0;

	UPROPERTY()
	int32 DoubleChimeDay = 0;

	/** Seconds played when it was written. Photographs and the log carry a time; the clock goes on from here, so a
	 *  record taken after loading is never earlier than one taken before */
	UPROPERTY()
	double Clock = 0.0;

	/** The name the records were written under. A level gives its player a number of its own choosing: whoever loads
	 *  this is that player, whatever they are called now */
	UPROPERTY()
	FString PlayerId;
};

UCLASS()
class PROJECTUNCHANGED_API UUnchangedSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	UPROPERTY()
	FUnchangedSaveData Data;
};

namespace UnchangedSave
{
	constexpr int32 Version = 1;

	enum class EFound : uint8
	{
		/** No file */
		None,
		/** A day to go on from */
		Ready,
		/** The run in it is over: the book was carried out */
		Finished,
		/** Written by a newer game, or on a day this build does not have. Left as it is */
		NotForThisBuild,
		/** Neither the file nor the copy of the one before could be read; the file was put aside, not deleted */
		Unreadable
	};

	struct FPeek
	{
		EFound Found = EFound::None;
		int32 Day = 0;
	};

	/** False on a bot run and with -UnchangedSkipTitle: nothing is read or written, and the player's file is not touched.
	 *  The bot mode that checks saving itself (qasave) keeps one, in a file of its own */
	bool IsKept();

	/** A title screen is shown first: not on a bot run (but for qasave), not with -UnchangedSkipTitle */
	bool HasTitle();

	/** What the title screen needs to know of the file. LastDay is the build's */
	FPeek Peek(int32 LastDay);

	/** The file, or the copy of the one before when the file is broken. False when there is nothing to go on from */
	bool Read(FUnchangedSaveData& Out);

	/** Written under another name first and then put in place, with the file before kept as a copy */
	bool Write(const FUnchangedSaveData& Data);

	/** "새로 하기": the file and the copy of the one before. One that was put aside as unreadable stays */
	void Delete();

	/** Deletes the file and writes none again for as long as the game runs: how the bot that checks saving leaves nothing behind */
	void Discard();

	/** Whether a file is there at all, readable or not */
	bool Exists();

	FString GetPath(const TCHAR* Suffix = TEXT(""));

	// the same two steps without a file: what the tests go through
	bool ToBytes(const FUnchangedSaveData& Data, TArray<uint8>& OutBytes);
	bool FromBytes(const TArray<uint8>& Bytes, FUnchangedSaveData& Out);
}
