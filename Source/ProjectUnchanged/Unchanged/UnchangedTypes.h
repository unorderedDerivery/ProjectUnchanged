// ProjectUnchanged - shared data contract (see Docs/기획_v3.1/02_AI_작업인계서.md §4)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "UnchangedTypes.generated.h"

UENUM(BlueprintType)
enum class EUnchangedDeliveryStatus : uint8
{
	Pending,
	Carrying,
	Delivered
};

UENUM(BlueprintType)
enum class EUnchangedBookState : uint8
{
	Absent,
	Placed,
	Collected
};

UENUM(BlueprintType)
enum class EUnchangedStage : uint8
{
	Working,
	/** Today's work is done; leaving through the front door starts the next day */
	DayDone,
	/** Last day's work is done and the book is out */
	AllDelivered,
	Exited,
	Failed
};

/** Physical form of a record. Says nothing about whether the content is true. */
UENUM(BlueprintType)
enum class EUnchangedEvidenceMedium : uint8
{
	CompanyManual,
	PostedNotice,
	HandNote
};

UENUM(BlueprintType)
enum class EUnchangedAction : uint8
{
	PickupCargo,
	ReadNotice,
	CaptureRecord,
	Photograph,
	Investigate,
	Knock,
	Deliver,
	CollectBook,
	Exit,
	/** Left through the front door at the end of a day that wasn't the last */
	EndDay
};

/** Moments that presentation reacts to; carries no game state */
enum class EUnchangedReaction : uint8
{
	CargoPicked,
	Knock,
	ReplyStarted,
	ReplyEnded,
	Delivered,
	Harmed,
	Failed,
	Elevator,
	BookAppeared,
	BookCollected,
	DayStarted,
	Exited
};

/** Who a message comes from, shown as the subtitle label */
UENUM(BlueprintType)
enum class EUnchangedSpeaker : uint8
{
	Field,
	Company,
	Tablet,
	Record
};

UENUM(BlueprintType)
enum class EUnchangedOutcome : uint8
{
	Unknown,
	Nothing,
	Delivered,
	Harmed
};

/** Real floor definition. RuleIds are ground truth and must never be fed to the review LLM. */
USTRUCT(BlueprintType)
struct FUnchangedFloorDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName FloorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 FloorNumber = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SceneId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> RuleIds;
};

USTRUCT(BlueprintType)
struct FUnchangedDoorDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DoorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName FloorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString RoomLabel;

	/** What the player sees when investigating the door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString InvestigateText;

	/** First day in which light leaks under this door from time to time; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 LitFromDay = 0;

	/** First day in which knocking twice is answered from inside; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 RepliesFromDay = 0;
};

USTRUCT(BlueprintType)
struct FUnchangedDelivery
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DeliveryId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName FloorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DoorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName CargoId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString CargoDescription;

	/** Day this delivery is handed out on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Day = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString AssignedPlayer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUnchangedDeliveryStatus Status = EUnchangedDeliveryStatus::Pending;

	/** Bumped on every accepted state change; used later to reject duplicate requests */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Revision = 0;
};

/** A record as found in the world. RawText keeps line breaks, typos and emphasis markers verbatim. */
USTRUCT(BlueprintType)
struct FUnchangedEvidence
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName EvidenceId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString FoundAt;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName AppliesToFloor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUnchangedEvidenceMedium Medium = EUnchangedEvidenceMedium::PostedNotice;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ClaimedAuthor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ClaimedTime;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString RawText;

	/** World time when the player captured it; negative while not captured */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double CapturedAt = -1.0;
};

/**
 *  One document record, edited in DT_UnchangedEvidence. The row name is the EvidenceId (e.g. EV-2-01).
 *  Observations are not rows: the game logs them while the player acts.
 */
USTRUCT(BlueprintType)
struct FUnchangedEvidenceRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Where the player finds it, e.g. "2층 엘리베이터 앞 게시판" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString FoundAt;

	/** Floor the text talks about; None for general company documents */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName AppliesToFloor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUnchangedEvidenceMedium Medium = EUnchangedEvidenceMedium::PostedNotice;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ClaimedAuthor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ClaimedTime;

	/** Shown and saved verbatim: line breaks, typos and emphasis markers stay as written */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (MultiLine = true))
	FString RawText;

	/** For the designer only (forged or not, intent, what it hints at). Never shown in game and never sent to the LLM. */
	UPROPERTY(EditAnywhere, meta = (MultiLine = true))
	FString DesignNote;
};

/** Explorer records the company asks to bring back as part of a day */
USTRUCT(BlueprintType)
struct FUnchangedRecoveryTask
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Day = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> EvidenceIds;
};

/** What a notice board shows from a given day on. The newest matching posting wins. */
USTRUCT(BlueprintType)
struct FUnchangedBoardPosting
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName BoardId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 FromDay = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName EvidenceId;
};

/** Something that actually happened. Unknown conditions are stored as "unknown", never guessed. */
USTRUCT(BlueprintType)
struct FUnchangedObservation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 EventId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName FloorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DoorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString PlayerId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUnchangedAction Action = EUnchangedAction::Investigate;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<FName, FString> Conditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUnchangedOutcome Outcome = EUnchangedOutcome::Unknown;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double Timestamp = 0.0;
};

inline const TCHAR* GetSpeakerLabel(EUnchangedSpeaker Speaker)
{
	switch (Speaker)
	{
	case EUnchangedSpeaker::Field: return TEXT("현장");
	case EUnchangedSpeaker::Company: return TEXT("회사 · 업무 안내");
	case EUnchangedSpeaker::Tablet: return TEXT("태블릿");
	case EUnchangedSpeaker::Record: return TEXT("기록 · 원문");
	}
	return TEXT("");
}
