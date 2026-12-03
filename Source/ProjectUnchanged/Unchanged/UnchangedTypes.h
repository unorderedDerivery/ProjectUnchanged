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
	HandNote,
	FloorMap,
	/** Torn out of some record: no signature, no id, nothing says what it belongs to */
	TornPage,
	/** The management office's own books; kept where they are, never taken away */
	Ledger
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
	EndDay,
	/** Pressed a floor button inside the elevator */
	ElevatorButton,
	/** Walked out of the elevator after its doors opened */
	LeaveElevator,
	/** Stepped onto the mat in front of a door */
	StepOnMat,
	/** Kept moving while the corridor lights were out */
	MoveInDark,
	/** Was still on a floor when its last corridor lamp went out */
	StayAfterLamps,
	/** Pulled a drifting box out of the water */
	TakeFloatingBox,
	/** Came within arm's reach of a door */
	ApproachDoor,
	/** Something happened on the stairs */
	Stairs,
	/** Carried a box back down and handed it in at the counter */
	ReturnCargo,
	/** Picked up the flower that lay on a door's shelf */
	TakeShelfFlower,
	/** Kept walking after their own steps had stopped sounding */
	WalkOnSilent,
	/** Floors 7 to 9: something done that is no delivery and that one of the notebook's conditions is about: a way walked,
	 *  a lamp passed, a photo taken or not */
	Incident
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
	/** One ring of the elevator's arrival chime */
	Elevator,
	BookAppeared,
	BookCollected,
	DayStarted,
	Exited,
	/** Pages turning behind a door; DoorId says which */
	ReadingStarted,
	/** A floor's corridor lights went out or came back; presentation reads the floor from the subsystem */
	LightsOut,
	LightsBack,
	/** The shoes in front of a door turned while nobody looked; DoorId says which */
	ShoesTurned,
	/** Footsteps start or stop following the player on the stairs */
	FollowerStarted,
	FollowerStopped,
	/** The elevator panel refuses: out of service */
	ElevatorOut,
	/** One corridor lamp went out on the floor in DoorId */
	LampOut,
	/** The last lamp of the floor in DoorId went out */
	LampsAllOut,
	/** The floor in DoorId was left, so its lamps are on again for whoever comes next */
	LampsRelit,
	/** Someone came back onto the floor in DoorId after leaving it today */
	FloorReentered,
	/** Ripples began to spread from under a door; DoorId says which */
	RippleStarted,
	/** The ripples under the door in DoorId died away */
	RippleStopped,
	/** The water on the floor in DoorId began to rise or to fall */
	WaterTurned
	,
	/** A swell began to run down the corridors of the floor in DoorId, or has passed */
	SurgeStarted,
	SurgeEnded,
	/** A box that stood on a door's sill before anyone came is gone; DoorId says which door */
	SillBoxGone,
	/** The water on the floor in DoorId is running back to one end: a swell sets off in a few seconds */
	SurgeGathering,
	/** Floor 6: the player's reflection stepped off from under their feet on the floor in DoorId */
	ReflectionStepped,
	/** Floor 8: the bell of the door in DoorId rang inside, with nobody at the button */
	BellRang
};

/** Who a message comes from, shown as the subtitle label */
UENUM(BlueprintType)
enum class EUnchangedSpeaker : uint8
{
	/** What the player did and what it left on them. Nobody sends it: it is drawn as a plain line, not as a message */
	Field,
	Company,
	Tablet,
	Record,
	/** Something heard or seen that the sound and the picture already tell. Kept in the log; on screen only with
	 *  captions on (Unchanged.Captions 1) */
	Heard,
	/** Floor 9: messages that come under the company's own heading while the tablet has no service. Nothing says who
	 *  sends them; inside, they are kept apart for the log and the tests */
	HeadOffice,
	/** An answer the worker sent from the tablet */
	Reply,
	/** An answer that never left the tablet (no service) */
	ReplyUnsent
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

	/** Ankle-deep water stands in the corridor; it rises and falls a little on its own */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bFlooded = false;

	/** This floor's own water marks in cm; 0 = the building's usual ones */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WaterLowCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WaterHighCm = 0.0f;

	/** Above 0 the water doesn't come and go: it climbs from low to high in this many seconds while someone is on the floor,
	 *  and is low again once the floor has been left */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WaterRiseSeconds = 0.0f;

	/** Cargo goes on a shelf beside each door rather than on the floor or a sill */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bShelves = false;

	/** First day a second line is painted on the walls, higher than the office's; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SecondLineFromDay = 0;

	/** Now and then the player's own reflection in the water stands a few steps away from their feet */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bReflectionStrays = false;
};

/** A box adrift on a flooded floor that nobody was sent to deliver */
USTRUCT(BlueprintType)
struct FUnchangedDriftingBox
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName BoxId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName FloorId;

	/** First day it is there; it is back every day after, wherever it was left */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 FromDay = 0;

	/** A sheet of paper rather than a box */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bPaper = false;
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

	/** First day in which something inside knocks first from time to time; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ProbesFromDay = 0;

	/** First day in which pages are heard turning behind this door from time to time; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ReadsFromDay = 0;

	/** A doormat lies in front of this door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bHasMat = false;

	/** First day the mat is wet although it has not rained; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 WetFromDay = 0;

	/** A pair of shoes stands in front of this door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bHasShoes = false;

	/** First day the shoes turn toward the corridor from time to time, never while someone watches; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ShoesTurnFromDay = 0;

	/** The one day only one shoe of the pair stands here; the other lies somewhere on the floor until it is brought back. 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 OneShoeOnDay = 0;

	/** Not on the floor's evacuation plan: the building has no such door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bOffPlan = false;

	/** From MimicFromDay on, this door wears that door's number and takes its cargo */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName MimicsDoorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MimicFromDay = 0;

	/** First day ripples spread from under this door from time to time, on a flooded floor; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 RipplesFromDay = 0;

	/** The sill in front of this door is a low one: under water whenever the floor's water is high */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bLowSill = false;

	/** The lamp over this door goes out once this many corridor lamps went out since the floor was entered; 0 = it never does */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 LampOutAt = 0;

	/** First day the number on this door's plate is scratched away; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 BlankPlateFromDay = 0;

	/** First day this door has a number on its plate at all; before it the plate is blank. 0 = always has one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 PlateFromDay = 0;

	/** The one day a box nobody delivered already sits on this door's sill when the floor is entered; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SillBoxOnDay = 0;

	/** From TrueLabelFromDay on this flat is another one: two flats have changed places. The plate on the wall and the
	 *  floor's plan go on saying what they always said (RoomLabel), which is what habit goes by too; only the water under
	 *  the plate shows this number, and cargo with this number on it is the cargo that belongs here */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString TrueLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 TrueLabelFromDay = 0;

	/** First day a second sill stands in front of this door: higher, always dry, with no line on it; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 FakeSillFromDay = 0;

	/** First day a flower lies at one end of this door's shelf, a copy of the ones the worker carries; 0 = never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ShelfFlowerFromDay = 0;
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

	/** The room number on its label is gone: it belongs at no door and goes back to the counter */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bLabelErased = false;

	/** Floor 5: on the day, the water shows a box on this door's stand that is not on it; the cargo goes back to the counter */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bMirroredBox = false;

	/** What is wrong with such a label, as the words that go in front of "화물" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString LabelNote = TEXT("호수가 지워진");

	/** Who the waybill names as the sender. Empty on the floors below 7: nobody lives here, and nothing is written there */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Sender;

	/** Floor 9's waybill marks: set down before anything else at its door / set down last at its door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bHeavy = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bFragile = false;

	/** The waybill asks for it to be left at the office when nobody answers: it goes back to the counter, not to its door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bToCounter = false;

	/** Handed out at the counter but not on the tablet's list (floor 9, day 14: 「세지 않는 배달부」) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bUnlisted = false;

	/** Floor 10: the room on the waybill has been corrected in pen to this door. The printed one (DoorId) is right */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName CorrectedDoorId;

	/** Floor 10, day 16: a box that seems to be the worker's own. It goes down at no door and not at the counter: it is
	 *  carried out of the front door, and the day's work does not wait for it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bOwnBox = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString AssignedPlayer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUnchangedDeliveryStatus Status = EUnchangedDeliveryStatus::Pending;

	/** Done by being handed back in at the counter, not by being left at its door: nothing stands at the door for it.
	 *  The day's own, like Status; a save is a morning and never holds it */
	bool bReturnedToCounter = false;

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

	/** Working day it was captured on; explorer notes are taken along at the end of that day */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 CapturedDay = 0;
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

	/** Day this record appears in the building and must be recovered; 0 for documents that are not a recovery task */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	int32 RecoveryDay = 0;

	/** For the designer only (forged or not, intent, what it hints at). Never shown in game and never sent to the LLM. */
	UPROPERTY(EditAnywhere, meta = (MultiLine = true))
	FString DesignNote;
};

/** Words an earlier team hid in a record, or one syllable written wrong on purpose. Found by writing it in the notebook. */
USTRUCT(BlueprintType)
struct FUnchangedHiddenText
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 FloorNumber = 0;

	/** The record it is in; it only counts once that record has been photographed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName EvidenceId;

	/** The words without spaces, or the one corrected syllable */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Answer;

	/** For a syllable: how it is written in the record */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Wrong;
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

	/** False for damage done by the anomaly: the company never announces it, the player has to notice */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bAnnounced = true;
};

/** Something that actually happened. Unknown conditions are stored as "unknown", never guessed. */
USTRUCT(BlueprintType)
struct FUnchangedObservation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 EventId = 0;

	/** The working day it happened on, as the case book shows it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Day = 0;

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
	case EUnchangedSpeaker::Heard: return TEXT("현장");
	case EUnchangedSpeaker::Company: return TEXT("회사 · 업무 안내");
	case EUnchangedSpeaker::HeadOffice: return TEXT("회사 · 업무 안내");
	case EUnchangedSpeaker::Reply: return TEXT("나");
	case EUnchangedSpeaker::ReplyUnsent: return TEXT("나 · 전송되지 않음");
	case EUnchangedSpeaker::Tablet: return TEXT("태블릿");
	case EUnchangedSpeaker::Record: return TEXT("기록 · 원문");
	}
	return TEXT("");
}
