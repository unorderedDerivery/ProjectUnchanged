// ProjectUnchanged - session state and authoritative delivery judgement

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UnchangedTypes.h"
#include "UnchangedDemoContent.h"
#include "UnchangedFloorRules.h"
#include "UnchangedHypothesisReview.h"
#include "UnchangedHints.h"
#include "UnchangedSave.h"
#include "UnchangedDeliverySubsystem.generated.h"

class AController;

/** A line the player chose to keep in their rulebook */
struct FUnchangedKeptRule
{
	FString PlayerId;
	FName FloorId;
	FString Text;
	/** Where the player took it from */
	FString Source;
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnUnchangedMessage, const FString& /*PlayerId*/, EUnchangedSpeaker /*Speaker*/, const FText& /*Message*/);
DECLARE_MULTICAST_DELEGATE(FOnUnchangedStateChanged);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnUnchangedDayStarted, const FString& /*PlayerId who left*/, int32 /*NewDay*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnUnchangedReaction, const FString& /*PlayerId*/, EUnchangedReaction /*Reaction*/, FName /*DoorId*/);

/**
 *  Owns the session: days, deliveries, flowers, book state, captured evidence, door states and the observation log.
 *  Actors only forward player requests here; all judgement happens in this class.
 *  Kept free of presentation so the judgement can later move to the separate C++ server.
 */
UCLASS()
class PROJECTUNCHANGED_API UUnchangedDeliverySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static constexpr int32 MaxFlowers = 5;

	/** Broadcast for text the given player should see */
	FOnUnchangedMessage OnMessage;

	/** Broadcast whenever days, deliveries, records, flowers, book or stage change */
	FOnUnchangedStateChanged OnStateChanged;

	/** Broadcast when leaving through the front door starts the next day. Presentation (fade, back to the lobby) is up to the listener. */
	FOnUnchangedDayStarted OnDayStarted;

	/** Broadcast at moments worth a sound or a screen effect */
	FOnUnchangedReaction OnReaction;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	static FString GetPlayerId(const AController* Controller);

	// Player requests

	void PickupCargo(const FString& PlayerId);

	/** After the last flower: the same day again from the lobby with every flower back. What was learned stays; the day's cargo goes back to the counter */
	void RetryDay(const FString& PlayerId);

	/** Test helpers behind the Unchanged.Flowers and Unchanged.Day console commands */
	void DebugSetFlowers(int32 Count);
	void DebugSkipToDay(const FString& PlayerId, int32 Day);

	/** Debug: today's cargo counts as delivered, as if the day's round had been walked */
	void DebugFinishDay(const FString& PlayerId);
	void DebugSetLampSeconds(float Seconds);

	/** The office ledger every worker checks before the first pickup */
	static const FName LedgerId;

	/** Company procedure: the ledger before the first pickup, the floor's board and plan before placing. Tests switch it off. */
	void SetProcedureChecks(bool bOn) { bProcedureChecks = bOn; }

	/** Seconds a door that has just hurt a player leaves that player alone. Zero until the world begins play, so tests that never tick are not held up */
	void SetDoorHarmCooldown(float Seconds) { DoorHarmCooldown = Seconds; }

	/** The company insists on photos while the player is still learning: floor 2, and floor 3, where a board first turns out
	 *  different from yesterday's photo. From floor 4 on it is the player's own call */
	bool RequiresBoardPhotos(int32 FloorNumber) const { return bProcedureChecks && (FloorNumber == 2 || FloorNumber == 3); }

	/** Today's posting on the board is not the one that hung there before; never true for a board nothing has touched */
	bool HasBoardChanged(FName BoardId) const;

	/** Today's board and the plan of a floor were photographed */
	bool HasCheckedBoards(int32 FloorNumber, TArray<FString>* OutMissing = nullptr) const;



	/** Record the board currently shows; NAME_None if nothing is posted */
	FName ResolveBoard(FName BoardId) const;

	/**
	 *  The spot a notice hangs at, shared by everything that has ever hung there and by what stands right beside it:
	 *  a board on two different days, a floor's second board, the board as the water under it shows it.
	 *  None for a record that was never on a board.
	 */
	FName GetBoardPlace(FName EvidenceId) const;

	/** Reading only logs that the player saw the record. It does not save it. */
	void ReadNotice(const FString& PlayerId, FName EvidenceId);

	/** The player photographed this record; the photo keeps its text in the tablet */
	void CaptureRecord(const FString& PlayerId, FName EvidenceId);

	/** A photo of a board or a floor plan: counts as today's check of that board, then captures what it shows */
	void PhotographBoard(const FString& PlayerId, FName BoardId);

	/** A photo of a door keeps what could be seen at that moment */
	void PhotographDoor(const FString& PlayerId, FName DoorId);

	/** A photo with nothing of note in it */
	void RecordPhoto(const FString& PlayerId, FName FloorId, const FString& Subject);

	/** The shutter went off, whatever was in the frame */
	void NotePhotoTaken(const FString& PlayerId);

	/** The player put a record down after reading it */
	void NoteDocumentClosed(const FString& PlayerId, FName EvidenceId);

	/** Hands in, at the counter, every carried box whose label has no room number */
	void ReturnCargo(const FString& PlayerId);
	bool HasErasedCargo(const FString& PlayerId) const;

	/** Cargo that goes to no door and back to the counter, once its floor has been stepped onto today */
	bool IsReturnableAtCounter(const FUnchangedDelivery& D) const;

	/** Floors where every door has a lamp over it */
	bool HasDoorLamp(FName DoorId) const;
	bool IsDoorLampOut(FName DoorId) const;

	/** Only one shoe of the pair is in front of the door today, and the other has not been brought back */
	bool IsOneShoe(FName DoorId) const;

	/** The missing shoe of DoorId's pair still lies where the floor left it */
	bool IsStrayShoeOut(FName DoorId) const;

	/** Door whose stray shoe the player carries; None when they carry none */
	FName GetCarriedShoe(const FString& PlayerId) const { return CarriedShoes.FindRef(PlayerId); }
	void TakeStrayShoe(const FString& PlayerId, FName DoorId);

	/** Sets the carried shoe down beside the one left at the door; false when the player carries none for this door */
	bool ReturnShoe(const FString& PlayerId, FName DoorId);

	/** The lamps still on are blinking, as they do each time one goes out */
	bool AreLampsBlinking(FName FloorId) const;

	/** The number on this door's plate is scratched away today */
	bool IsPlateBlank(FName DoorId) const;

	int32 GetPhotoCount() const { return PhotoCount; }

	void InvestigateDoor(const FString& PlayerId, FName DoorId);
	void KnockDoor(const FString& PlayerId, FName DoorId);
	void DeliverToDoor(const FString& PlayerId, FName DoorId);

	/** The player came within reach of a door, or stepped back out of it */
	void NoteDoorProximity(const FString& PlayerId, FName DoorId, bool bNear);

	/** Where the player is in a stairwell (0 = in none), the floor level they stand at, whether on a flight, and whether facing the way they came */
	void NoteStairs(const FString& PlayerId, int32 Well, int32 Level, bool bOnFlight, bool bLookingBack);

	/** Presentation tells the judge whether anyone is looking at a door's shoes; they only turn unseen */
	void SetShoesWatched(FName DoorId, bool bWatched);
	void SetShoesOut(FName DoorId, bool bOut);

	/** The player walked onto the mat in front of a door */
	void StepOnMat(const FString& PlayerId, FName DoorId);

	/** Where the player is and how fast they move, reported a few times a second */
	void NoteMovement(const FString& PlayerId, int32 FloorNumber, float Speed);

	/**
	 *  The player is being carried to where a day starts, behind a black screen: until they stand there they are on no floor.
	 *  A day that restarts resets its floors at once but moves the player a few seconds later; without this the floor
	 *  they failed on counted them as a first visit, and their real arrival as coming back.
	 */
	void SetInTransit(const FString& PlayerId, bool bInTransit);

	/** Leaving a floor ends every knock sequence started on its doors */
	void LeaveFloor(const FString& PlayerId, FName FloorId);

	// --- floor 9 (UnchangedDeliveryFloor9.cpp) ---
	/** Every tick from each of floor 9's doors: how far the player is (cm, flat) */
	void NoteFloor9DoorDistance(const FString& PlayerId, FName DoorId, float Distance);
	/** The tablet's tasks page is open: the waybills of what is carried have been read */
	void NoteWaybillsRead(const FString& PlayerId);
	/** Every tick: whether the camera is up, and where the player stands. Floor 9's corridor is not walked with it up */
	void NoteFloor9Camera(const FString& PlayerId, bool bRaised, const FVector& Location);

	/** The worker's own footsteps (UnchangedDeliverySteps.cpp), told ten times a second with where they stand and how they
	 *  move. FloorNumber is 0 off the corridors; bInStairwell while they stand in either well */
	void NoteSteps(const FString& PlayerId, int32 FloorNumber, const FVector& Location, const FVector& Velocity, bool bInStairwell);
	/** Floor 3: their steps sound of grass until they have been in a stairwell */
	bool IsOnGrass(const FString& PlayerId) const { return F3Grass.Contains(PlayerId); }
	/** What the worker's steps land on just now, for their sound: Stair, Grass, Concrete (floors 7 and 8, and floor 10
	 *  past its finish), Sheet (floor 10's finished stretch) or Terrazzo (everywhere else) */
	FName GetStepSurface(const FString& PlayerId) const;
	/** Floor 4: their steps make no sound */
	bool AreStepsSilent(const FString& PlayerId) const { return F4Silent.Contains(PlayerId); }
	/** Floor 9's offline messages (under the company's heading), each once a day; by key */
	void HeadOfficeSay(const FString& PlayerId, const TCHAR* Key, const FText& Message);
	/** An offline message that waits for one of two answers on the tablet. The answer only changes the next message: no
	 *  rule and no judgement hangs on it (기획서 "답 고르기"). Reply is what comes back for the answer at ReplyIndex */
	TArray<FName> F9GuideDoors(bool bLeftOnly) const;
	FText F9GuideArrival() const;
	void F9GuideNext(const FString& PlayerId, FName DoneDoor);
	void HeadOfficeAsk(const FString& PlayerId, const TCHAR* Key, const FText& Message, const FText& AnswerA, const FText& AnswerB, int32 ReplyIndex, const FText& Reply);
	/** The same, with something coming back for either answer */
	void HeadOfficeAskBoth(const FString& PlayerId, const TCHAR* Key, const FText& Message, const FText& AnswerA, const FText& AnswerB, const FText& ReplyA, const FText& ReplyB);

	// Day 14's last ride down (Docs/기획/확정_정리.md): the offline tablet asks for the door-open button
	/** Someone has stood a moment in the car at this floor */
	void NoteInElevator(const FString& PlayerId, int32 CarFloor);
	/** The door-open button, pressed in the car on floor 9: true when it was the answer to what was asked */
	bool AcceptRide(const FString& PlayerId);
	/** While a specific passenger has been asked to press Open, give them time to decide. */
	bool HasPendingRideOffer(const FString& PlayerId) const { return F9RideOffered.Contains(PlayerId) && RodeDownWith.IsEmpty(); }
	/** The car left this floor with the player in it */
	void RideDeparted(const FString& PlayerId, int32 FromFloor);
	/** The button was pressed: whatever was let in has come down too, and the game ends at the front door */
	bool HasLeftTogether() const { return !RodeDownWith.IsEmpty(); }

	/** From this day the office ledger has the player's team twice: the second line is it, imitating them (11-21, 11-29) */
	static constexpr int32 LedgerTwinsFromDay = 15;
	bool AreLedgerTwinsShown() const { return CurrentDay >= LedgerTwinsFromDay && Content.LastDay >= LedgerTwinsFromDay; }
	/**
	 * Only on the last day, until the front door: what is struck stays struck until the run ends (a day started over
	 * brings both back). The book is collected and the round done before the office is passed on the way out
	 */
	bool CanStrikeLedger() const { return AreLedgerTwinsShown() && CurrentDay >= Content.LastDay && Stage != EUnchangedStage::Exited && Stage != EUnchangedStage::Failed; }
	/** Line 0 is the player's own, line 1 is its */
	bool IsLedgerLineStruck(int32 Line) const { return Line == 0 && bLedgerStruck; }
	void StrikeLedgerLine(const FString& PlayerId, int32 Line);
	/** The line as it reads on the page: the team and the parcels its holder has taken, or the marks over it */
	FString GetLedgerLineText(int32 Line) const;
	/**
	 * Parcels taken from the counter so far, the days before included. Its line counts the way it counted on floor 9:
	 * what was on the list, not the box that was not ("금일 수령 화물은 N건입니다")
	 */
	int32 GetReceivedTotal(bool bListedOnly) const;
	/** Floor 9 and up: the tablet shows no service. Messages still come */
	bool IsOffline(const FString& PlayerId) const;
	/** The question still waiting for this player's answer, if any (only while offline: it is floor 9's) */
	bool GetHeadOfficeQuestion(const FString& PlayerId, FText& OutMessage, FText& OutAnswerA, FText& OutAnswerB) const;
	/** 0 or 1: the answer picked on the tablet */
	void AnswerHeadOffice(const FString& PlayerId, int32 Answer);
	bool IsFloor9Door(FName DoorId) const;

	// --- floor 10 (UnchangedDeliveryFloor10.cpp) ---
	bool IsFloor10Door(FName DoorId) const;
	/** Bumped every morning (and when a day starts over): the work lamps take up the day's places from it */
	int32 GetF10Serial() const { return F10Serial; }
	/** E on a work lamp. False when it does not turn (the one with no cable); turning one off a box set down in its light hurts */
	bool F10TurnLamp(const FString& PlayerId, class AUnchangedWorkLamp* Lamp);
	/** The worker walked away from a lamp they had turned onto the tenth door */
	void F10LeftOnTenth(const FString& PlayerId, class AUnchangedWorkLamp* Lamp);
	/** Once a day the car shuts its doors on floor 10 and is gone a while (board line 4) */
	bool F10CarAway() const;
	/** Floor 10's car called from the hall or come up in: it stays open a while (UnchangedFloor10::CarHeldAfterCall) */
	void F10HoldCar();
	/** Whether floor 10's car stands with its doors open now */
	bool IsF10CarOpen() const;
	/** E on a notice board: the record to show. Floor 10's board is read once a day; the second time it has a line more */
	FName OpenBoard(const FString& PlayerId, FName BoardId);

	/** Door awaiting its delivery photograph, if any. */
	FName GetFloor9PhotoOwed(const FString& PlayerId) const { return F9PhotoOwed.FindRef(PlayerId); }
	void CollectBook(const FString& PlayerId);

	// Elevator

	/** A floor button pressed inside the car standing at CarFloor. No button breaks a rule; false only when the car no longer runs. */
	bool PressElevatorButton(const FString& PlayerId, int32 CarFloor, int32 ButtonFloor);

	/** The shut, taped doors of a car looked at from the hall: says it is out of service */
	void InspectSealedElevator(const FString& PlayerId);

	/** The car is about to open at this floor: how many times the chime rings. Asking counts as the arrival. */
	int32 ArriveByElevator(int32 Floor);

	/** Tests make the double chime certain or impossible */
	void SetDoubleChimeChance(float Chance) { Content.DoubleChimeChance = Chance; }

	/** The player walked out of the open car; Chimes is what rang when its doors opened */
	void StepOutOfElevator(const FString& PlayerId, int32 Floor, int32 Chimes);

	/** Front door: ends the day once today's work is done, or ends the shift on the last day with the book */
	void TryExit(const FString& PlayerId);

	// Door state. Driven by timers in play, called directly by tests.

	void SetDoorLit(FName DoorId, bool bLit);

	/** Something inside starts or stops knocking first */
	void SetDoorProbing(FName DoorId, bool bProbing);
	void EndReply(FName DoorId);

	void SetDoorReading(FName DoorId, bool bReading);

	/** Corridor lights of a floor go out or come back */
	void SetFloorDark(FName FloorId, bool bDark, double OutForSeconds = 0.0);

	// Queries

	const TArray<FUnchangedDelivery>& GetDeliveries() const { return Deliveries; }
	const TArray<FUnchangedEvidence>& GetCapturedEvidence() const { return CapturedEvidence; }
	const TArray<FUnchangedObservation>& GetObservations() const { return Observations; }
	const TArray<FUnchangedDoorDefinition>& GetDoors() const { return Content.Doors; }
	const FUnchangedDoorDefinition* FindDoor(FName DoorId) const;
	const FUnchangedFloorDefinition* FindFloor(FName FloorId) const;
	const FUnchangedEvidence* FindEvidence(FName EvidenceId) const;

	/** Texture path of a record that is a picture; empty for ordinary records */
	FString GetEvidenceImage(FName EvidenceId) const { return Content.EvidenceImages.FindRef(EvidenceId); }
	int32 GetFlowers() const { return Flowers; }
	EUnchangedBookState GetBookState() const { return BookState; }
	EUnchangedStage GetStage() const { return Stage; }
	int32 GetCurrentDay() const { return CurrentDay; }
	int32 GetLastDay() const { return Content.LastDay; }
	/** For tests that walk a run of a set length (the ten days of floors 2 to 6) */
	void SetLastDay(int32 Day) { Content.LastDay = Day; }

	/** Floor today's cargo goes to; the lobby elevator takes the player there. On a day with two floors, the one the cargo list names first */
	int32 GetTodayFloorNumber() const;

	/** Every floor today's cargo goes to, lowest first: one, or two on the days floors 7 and 8 are worked together */
	TArray<int32> GetTodayFloorNumbers() const;
	bool IsFirstPairedFloorShift() const;

	/** Those floors as the company writes them: "4", or "7·8" */
	FString GetTodayFloorsLabel() const;

	/** Cargo left at a door is only there on the day it was delivered */
	bool IsCargoAtDoor(FName DoorId) const;
	bool IsCarryingFor(const FString& PlayerId, FName DoorId) const;
	int32 CountCarried(const FString& PlayerId) const;
	bool HasPendingCargo() const;
	bool IsRecordCaptured(FName EvidenceId) const;
	/** Floor 5: today the water shows a box on this door's stand */
	bool IsMirroredBoxDoor(FName DoorId) const;
	/** Whether this worker has opened the record and read it (a photo alone is not reading) */
	bool HasRead(const FString& PlayerId, FName EvidenceId) const { return ReadKeys.Contains(PlayerId + TEXT("|") + EvidenceId.ToString()); }

	/** Explorer records are not in the building before the day of their recovery task */
	bool IsRecordAvailable(FName EvidenceId) const;
	bool IsDoorLit(FName DoorId) const { return LitDoors.Contains(DoorId); }
	bool IsReplyActive(FName DoorId) const { return ReplyingDoors.Contains(DoorId); }
	bool IsDoorProbing(FName DoorId) const { return ProbingDoors.Contains(DoorId); }
	bool IsDoorReading(FName DoorId) const { return ReadingDoors.Contains(DoorId); }
	bool HasShoes(FName DoorId) const;
	bool IsShoesOut(FName DoorId) const { return ShoesOutDoors.Contains(DoorId); }
	bool IsDoorOffPlan(FName DoorId) const;

	/** The number a door shows today; a door that mimics another wears its number */
	FString GetDoorLabel(FName DoorId) const;

	/** The number the water shows under this door's plate: the flat that is really behind the door today */
	FString GetMirrorLabel(FName DoorId) const;

	/** The door whose cargo this door takes: itself, or the one it mimics today */
	FName ResolveCargoDoor(FName DoorId) const;

	/** From the stairs day on the elevator doesn't run, until the day it runs again (floor 9) */
	bool IsElevatorOutOfService() const
	{
		return Content.StairsFromDay > 0 && CurrentDay >= Content.StairsFromDay && !IsElevatorBack();
	}
	bool IsElevatorBack() const { return Content.ElevatorBackFromDay > 0 && CurrentDay >= Content.ElevatorBackFromDay; }
	bool AreStairsAwake() const { return IsElevatorOutOfService(); }
	bool IsFollowed(const FString& PlayerId) const;
	bool IsFloorDark(FName FloorId) const { return DarkFloors.Contains(FloorId); }
	FName GetPlayerFloor(const FString& PlayerId) const { return PlayerFloors.FindRef(PlayerId); }

	/** Corridor lamps still lit on a floor with the lamp rule; -1 where nobody is counting (no such rule, or nobody on the floor) */
	int32 GetLampsLit(FName FloorId) const;
	int32 GetLampCount() const { return Content.LampCount; }

	/** Runs the lamp clock up to Now; the game calls it from its own timer */
	void TickLamps(double Now);

	// Flooded floors. Driven by the game's timer in play, called directly by tests.

	bool IsFloorFlooded(FName FloorId) const;

	/** Water over the floor in cm right now, somewhere between its low and high marks; 0 on a dry floor */
	float GetWaterHeight(FName FloorId) const;
	bool IsWaterHigh(FName FloorId) const { return HighWaterFloors.Contains(FloorId); }

	/** The water starts toward its high or low mark; bAtOnce puts it there, for tests */
	void SetWaterHigh(FName FloorId, bool bHigh, bool bAtOnce = false);

	bool IsDoorRippling(FName DoorId) const { return RipplingDoors.Contains(DoorId); }
	void SetDoorRippling(FName DoorId, bool bRippling);

	/** Height in cm of the stand beside the door that the cargo goes on (still called a sill here); 0 on a dry floor, where doors have none */
	float GetSillHeight(FName DoorId) const;

	/** Cargo for this door goes on the stand beside it, and the door itself takes none: a flooded floor without shelves */
	bool HasStand(FName DoorId) const;

	/** What looking at this door's stand shows: under or out of the water, a box already on it, a second stand */
	FString DescribeStand(FName DoorId) const;

	/** The sill the cargo goes on is under water right now */
	bool IsSillUnder(FName DoorId) const;

	/** A box nobody delivered is on this door's sill right now */
	bool IsSillTaken(FName DoorId) const;

	/** Tests: the boxes found on this floor's sills are gone */
	void ClearSillBoxes(FName FloorId) { SillBoxGoneAt.Add(FloorId, -1.0e18); }

	/** A swell is running down this floor's corridors */
	bool IsSurging(FName FloorId) const { return SurgingFloors.Contains(FloorId); }
	void SetSurging(FName FloorId, bool bSurging);

	/** How far the swell has come, 0 to 1 */
	float GetSurgeProgress(FName FloorId) const;

	/** The crest has reached this player in the corridor it runs down: one flower, once a swell */
	void HitBySurge(const FString& PlayerId, FName FloorId);

	/** Floors 7 and 8: footsteps come up behind in the alleys. Looking back stops them; not looking costs a flower */
	bool CanBeFollowed() const { return CanAct(); }
	void MazeFollowerHeard(const FString& PlayerId);
	void MazeFollowerSeen(const FString& PlayerId, int32 StepsBehind);
	void MazeFollowerCaught(const FString& PlayerId);

	/** Floors 7 and 8: a lamp ahead turned green; it was looked at until it went out; it was walked under and left lit (a flower) */
	void MazeGreenLit(const FString& PlayerId);
	void MazeGreenOut(const FString& PlayerId);
	void MazeGreenPassed(const FString& PlayerId);

	/** Floors 7 and 8: a rule kept by walking was broken there. Costs a flower like any other */
	void MazeHarm(const FString& PlayerId, FName RuleId, const FText& Message);

	/** Floor 8: the player broke into a run, and hears it ring down the alley */

	/** Floor 7: the player looked back along the way they came; setting cargo down is judged by how long ago */
	void NoteLookedBack(const FString& PlayerId);

	/** Floor 7: prints have come up to this door before the player today, and are still there */
	bool HasPrintsAtDoor(FName DoorId) const;
	/** The player has been far enough from it: they are gone when the player comes back */
	void ClearDoorPrints(FName DoorId) { ClearedDoorPrints.Add(DoorId); }
	TArray<FName> GetDoorsWithPrints() const;
	float GetDoorPrintsGoneCm() const { return Content.DoorPrintsGoneCm; }

	/** Floor 8: today's doors whose bell is to ring and has not yet, how near rings them, and the ringing */
	TArray<FName> GetUnrungBellDoors() const;
	float GetBellNearCm() const { return Content.BellNearCm; }
	void RingBell(const FString& PlayerId, FName DoorId);

	/** Floor 8, the morning of day 12: its note of what the player did yesterday, written from what they did */
	void WriteYesterdayNote();

	/** Floors 7 and 8: this record is nailed to the wall */
	bool IsNailed(FName EvidenceId) const { return Content.NailedRecords.Contains(EvidenceId); }

	/** Floor 8: which of the stairs inside the player last came up by, for the tablet's list (INDEX_NONE: none today).
	 *  The building tells it; the rule itself is judged there */
	void SetCameUpStair(int32 Which)
	{
		if (CameUpStair != Which)
		{
			CameUpStair = Which;
			OnStateChanged.Broadcast();
		}
	}
	int32 GetCameUpStair() const { return CameUpStair; }
private:
	int32 CameUpStair = INDEX_NONE;
public:

	/** The water gathering before a swell sets off, 0 to 1; 0 when none is about to */
	float GetSurgeGather(FName FloorId) const;

	/** The wall plate of this door shows another door's number today */
	bool HasSwappedPlate(FName DoorId) const;

	/** A second sill with no line stands in front of this door today */
	bool HasFakeSill(FName DoorId) const;
	void PlaceOnFakeSill(const FString& PlayerId, FName DoorId);

	/** Cargo for this door goes on the shelf beside it */
	bool HasShelf(FName DoorId) const;

	/** Sets the cargo for this door down into the water in front of it */
	void PlaceInWater(const FString& PlayerId, FName DoorId);

	/** A flower lies on this door's shelf right now: there from the day the content says, until someone takes it that day */
	bool HasShelfFlower(FName DoorId) const;

	/** Picks the flower up off the shelf. Only ever asked for by aiming at the flower itself; setting cargo down never does it */
	void TakeShelfFlower(const FString& PlayerId, FName DoorId);

	/** A second, higher line is on this floor's walls today */
	bool HasSecondLine(FName FloorId) const;

	/** The player's reflection is not under their feet right now */
	bool IsReflectionAway(FName FloorId) const { return ReflectionAwayFloors.Contains(FloorId); }
	void SetReflectionAway(FName FloorId, bool bAway);

	/** Hidden words and corrected syllables this player has written down */

	/** The corrected syllables in floor order with a mark for each one still missing, or empty before the first is found */
	FString GetFixedLetters() const;

	/** The low and high marks of a flooded floor's water, in cm */
	float GetWaterLow(FName FloorId) const;
	float GetWaterHigh(FName FloorId) const;


	const TArray<FUnchangedDriftingBox>& GetFloatingBoxes() const { return Content.FloatingBoxes; }

	/** Adrift today and not pulled out yet */
	bool IsFloatingBoxThere(FName BoxId) const;
	void TakeFloatingBox(const FString& PlayerId, FName BoxId);

	/** Runs the water and the ripples up to Now */
	void TickWater(double Now);

	/** The lights stutter for a moment before they go out */
	bool IsFloorDarkening(FName FloorId) const { return DarkeningFloors.Contains(FloorId); }
	bool HasMat(FName DoorId) const;
	bool IsMatWet(FName DoorId) const;

	/** An explorer note captured on an earlier day: the player took it along, so it is gone from the wall */
	bool IsRecordTakenAway(FName EvidenceId) const;
	FName GetFloorIdByNumber(int32 FloorNumber) const;

	/** Floors 7 to 9: something done that one of the notebook's conditions is about (UnchangedReview::GetConditions), and what
	 *  came of it. Logged like a delivery is, so a sentence about it has a memory to be held against. bSo: it was the way the
	 *  condition's first wording says */
	void NoteIncident(const FString& PlayerId, FName FloorId, FName DoorId, const TCHAR* ConditionKey, bool bSo, bool bHarmed);

	/** The same from the building's side, on the floor the player stands on and with nothing come of it: a bridge crossed
	 *  with cargo, a stair without prints climbed */
	void MazeNote(const FString& PlayerId, const TCHAR* ConditionKey, bool bSo);

	/** The floor an incident is filed under: where the player stands, or the condition's own floor when the judging happens
	 *  a stair's length away from it (the stair with prints is floor 7's rule and is judged on stepping onto floor 8) */
	FName IncidentFloor(const FString& PlayerId, const TCHAR* ConditionKey) const;

	/** Explorer records found / required for the current day */
	void GetRecoveryProgress(int32& OutFound, int32& OutTotal) const;

	/** Required records of the current day that are not captured yet */
	TArray<FName> GetMissingRecords() const;

	/** Reviews a hypothesis against what this player saw. TODO: include observations shared by a partner once sharing exists. */
	FUnchangedReviewResult ReviewHypothesis(const FString& PlayerId, const FUnchangedHypothesis& Hypothesis) const;

	/** Reviews the hypothesis and writes it into the player's notebook */
	const FUnchangedNotebookEntry& WriteHypothesis(const FString& PlayerId, const FUnchangedHypothesis& Hypothesis);

	/** The player crosses an entry out ("아니다") or takes the line back. Only the player decides; the game never strikes for them. */
	void SetNotebookStruck(const FString& PlayerId, int32 Number, bool bStruck);

	/** Removes a line the player wrote. Unlike a strike it leaves nothing behind */
	void DeleteNotebookEntry(const FString& PlayerId, int32 Number);

	/** This player's notebook, oldest first */
	TArray<FUnchangedNotebookEntry> GetNotebook(const FString& PlayerId) const;

	/** The rule a record's line states, or empty for titles, signatures and closing lines */
	static FString ReadRuleLine(const FUnchangedEvidence& Record, const TArray<FString>& Lines, int32 Index);

	/** What the player chose to keep, in the order they kept it */
	TArray<FUnchangedKeptRule> GetKeptRules(const FString& PlayerId) const;

	bool IsRuleKept(const FString& PlayerId, FName FloorId, const FString& Text) const;

	void SetRuleKept(const FString& PlayerId, FName FloorId, const FString& Text, const FString& Source, bool bKeep);

	/** Grows with every change, so the pages know when to redraw */
	int32 GetRulebookEdits() const { return RulebookEdits; }

	/**
	 *  The order the player dragged a floor's records into on the tablet, as the keys the tablet lists them under.
	 *  Records taken after that are not in it; the tablet puts them at the end.
	 */
	TArray<FString> GetEvidenceOrder(const FString& PlayerId, FName FloorId) const;

	void SetEvidenceOrder(const FString& PlayerId, FName FloorId, const TArray<FString>& Keys);

	// Hints (Docs/기획/확정_정리.md). The window only lists what the player has already met, and opens a step at a time

	/**
	 *  The stuck places the hint window lists on a floor: rules that have cost this player a flower there, signs they
	 *  have met there without being hurt, and puzzles in records they have read or photographed. The elevator's and the
	 *  stairs' are listed on every floor. Never the floor's whole list of rules, which would itself be a hint, unless the
	 *  player asked for exactly that with the last step of "어디서 막혔는지 모르겠다". That line is not in what this
	 *  returns: the window puts it under the list itself, always
	 */
	TArray<FName> GetListedHints(const FString& PlayerId, int32 FloorNumber) const;

	/**
	 *  One step (0 to 2) of a floor's "어디서 막혔는지 모르겠다", put together from how the floor stands right now:
	 *  how many records are still not photographed, where those hang, and the names of everything there is to be stuck at today
	 */
	FString GetLostHintText(int32 FloorNumber, int32 StepIndex) const;

	/** Records that hang on a floor today and are not photographed yet; OutInWorld counts every record hanging there, photographed or not */
	TArray<FName> GetUnphotographedRecords(int32 FloorNumber, int32* OutInWorld = nullptr) const;

	/** Steps of a hint this player has opened: 0 when never, up to UnchangedHints::StepCount */
	int32 GetHintStep(const FString& PlayerId, FName HintId) const;

	/** Opens the next step of a hint and returns how many are open now. It cannot be taken back */
	int32 RevealHint(const FString& PlayerId, FName HintId);

	/** Every hint this player has opened, in the order they were first opened */
	TArray<FUnchangedHintProgress> GetHintsSeen(const FString& PlayerId) const;

	/** Grows with every step opened, so the pages know when to redraw */
	int32 GetHintReveals() const { return HintReveals; }

	// Saving (Docs/기획/확정_정리.md). The subsystem hands a bundle out and takes one in; the file is somebody else's

	/** This morning's state of the current day, and everything learned up to now */
	FUnchangedSaveData MakeSave(const FString& PlayerId) const;

	/**
	 *  Puts a bundle on: the morning of its day in the lobby, with every flower, and what was learned as it was.
	 *  PlayerId is who it is loaded for; the records in it are theirs whatever name they were written under.
	 *  False, with nothing changed, for a bundle of another layout, one whose run is over, or a day this build does not have
	 */
	bool ApplySave(const FUnchangedSaveData& Data, const FString& PlayerId);

	/** Changes whenever something a save keeps has changed: the player's side writes the file when it does */
	uint32 GetSaveStamp() const;

	/** A line from the world itself, for things outside the delivery rules */
	void ShowFieldNote(const FString& PlayerId, const FText& Message) const { Say(PlayerId, EUnchangedSpeaker::Field, Message); }

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	FUnchangedObservation& AddObservation(const FString& PlayerId, EUnchangedAction Action, FName FloorId, FName DoorId);
	void Say(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message) const;

	/**
	 *  One flower gone, and the run with it if that was the last. RuleId is the rule that was broken and FloorId the floor
	 *  it was broken on (None: the door's, or the one the player is on); both only feed the hint window's list
	 */
	void ApplyHarm(const FString& PlayerId, FName RuleId, FName FloorId, FName DoorId, const FText& Message);
	void RefreshStage(const FString& PlayerId);
	bool CanAct() const { return Stage == EUnchangedStage::Working || Stage == EUnchangedStage::DayDone || Stage == EUnchangedStage::AllDelivered; }

	/** Moves to the next day: knocks, replies and yesterday's cargo at the doors are gone; flowers, photos and the notebook stay */
	void StartNextDay(const FString& PlayerId);

	/** Everything that only lasts a day: knocks, lights, blackouts, stairs. Shared by a new day and a retried one */
	/** Everyone standing on that floor now */
	TArray<FString> GetPlayersOn(FName FloorId) const;

	void ResetDayState();

	/** Begins the current day in the lobby: the company's message, the fade and the move to the start */
	void AnnounceDay(const FString& PlayerId, const FString& Text);

	/** What the company says on the morning of the current day: the cargo, the records still up there, the boards that changed */
	FString MakeDayBriefing() const;

	/** The time a photograph or a line of the log is stamped with: seconds played, going on across a save */
	double GetRecordClock() const;
	double ClockOffset = 0.0;

	/** Times a floor's records were put in another order; only so that a save notices */
	int32 OrderEdits = 0;

	/** The day's starting point a failed day goes back to */
	TArray<FUnchangedDelivery> DayStartDeliveries;
	EUnchangedBookState DayStartBookState = EUnchangedBookState::Absent;
	FString DayStartBookHolder;

	/** Turns door lights on and off on a fixed rhythm */
	void TickDoorLights();

	/** Blackouts on floors with the darkness rule, counted from when a player came onto the floor */
	void TickBlackouts(double Now);
	void TickReading(double Now);
	void TickShoes(double Now);

	/** One floor's lamp clock */
	struct FLampFloor
	{
		int32 Lit = 0;
		/** Lamps on when the floor was entered this time */
		int32 StartLit = 0;
		double NextOut = 0.0;
		double NextHarm = 0.0;
		bool bOccupied = false;
		/** Times the floor was left today; each one costs a lamp on the way back */
		int32 Visits = 0;
	};
	TMap<FName, FLampFloor> LampFloors;
	double LastLampTick = -1.0;


	/** Until when each floor's lamps blink */
	TMap<FName, double> LampBlinkUntil;

	TSet<FName> RipplingDoors;
	TSet<FName> HighWaterFloors;

	/** Where each flooded floor's surface is right now, in cm over the floor */
	TMap<FName, float> WaterCm;
	double LastWaterTick = -1.0;

	/** Drifting boxes pulled out today; they are back in the water the next morning */
	TSet<FName> TakenBoxes;

	/** Doors whose shelf flower was picked up today; it is not put back that day */
	TSet<FName> TakenShelfFlowers;

	/** When the boxes found on each floor's sills are gone */
	TMap<FName, double> SillBoxGoneAt;
	/** Floors whose sill boxes have already been heard going */
	TSet<FName> SillBoxHeard;

	TSet<FName> SurgingFloors;
	/** Floors whose water is gathering for the swell due at NextSurgeAt */
	TSet<FName> GatheringFloors;
	/** Players the swell now running has already caught */
	TSet<FString> SurgeHit;
	TMap<FName, double> NextSurgeAt;
	TMap<FName, double> SurgeUntil;

	/** Rising floors: since when someone has been there, and when the water over the line next takes a flower */
	TMap<FName, double> RiseSince;
	TMap<FName, double> OverLineHarmAt;

	TSet<FName> ReflectionAwayFloors;
	TMap<FName, double> NextReflectionAt;
	TMap<FName, double> ReflectionBackAt;

	TSet<FName> FoundHidden;

	/** Fills in the notebook entry when what was written is something an earlier team hid */
	bool RecogniseHidden(const FString& PlayerId, FUnchangedNotebookEntry& Entry);

	/** Points at lines the player wrote earlier that say the opposite under the same conditions */
	void CompareWithNotebook(const FString& PlayerId, FUnchangedNotebookEntry& Entry) const;

	/** Names the photographed records that mention what the entry is about */
	void FindRelatedRecords(FUnchangedNotebookEntry& Entry) const;

	/** While someone was away every pair of shoes on the floor turned to the corridor; they stay that way until then */
	TMap<FName, double> ShoesForcedUntil;


	FUnchangedContent Content;

	TArray<FUnchangedDelivery> Deliveries;
	TArray<FUnchangedEvidence> CapturedEvidence;
	TArray<FUnchangedObservation> Observations;
	TArray<FUnchangedNotebookEntry> Notebook;

	TArray<FUnchangedKeptRule> KeptRules;

	int32 RulebookEdits = 0;

	/** A rule that has cost a player a flower, with the floor and the day it happened on. Kept for the run, like the notebook */
	struct FRuleHarm
	{
		FString PlayerId;
		FName RuleId;
		FName FloorId;
		int32 Day = 0;
	};
	TArray<FRuleHarm> RuleHarms;

	/** Hints opened, in the order they were first opened. Nothing ever leaves it */
	TArray<FUnchangedHintProgress> HintsSeen;
	int32 HintReveals = 0;

	/**
	 *  Signs a player has met on a floor, hurt or not, under "player|floor|sign" with the last day it happened: a door with
	 *  that sign was looked at, knocked on or delivered to, or the thing went on while the player stood on the floor. An
	 *  empty player is everyone. Kept for the run; it only feeds the hint window's list (UnchangedHints.cpp says which
	 *  sign lists what)
	 */
	TMap<FString, int32> SignsMet;

	void NoteSign(const FString& PlayerId, FName FloorId, FName Sign);

	/** The same for everyone standing on the floor */
	void NoteSignOnFloor(FName FloorId, FName Sign);

	/** Notes every sign a door has right now for the player who has just done something at it */
	void NoteDoorSigns(const FString& PlayerId, FName DoorId);

	bool HasMetSign(const FString& PlayerId, FName FloorId, bool bAnyFloor, const FUnchangedHintSign& Sign, int32 FromDay) const;

	/** How each player ordered each floor's records on the tablet, under "player|floor". Kept with the records themselves, so it lasts as long as they do */
	TMap<FString, TArray<FString>> EvidenceOrders;

	/** Knocks since the last delivery attempt, per door */
	TMap<FName, int32> KnockCounts;

	/** Records each player has read at least once, so re-reading isn't logged again */
	TSet<FString> ReadKeys;

	TSet<FName> LitDoors;

	/** A door that answered two knocks with its light stays lit until then */
	TMap<FName, double> LitUntil;
	TSet<FName> ReplyingDoors;
	TSet<FName> ProbingDoors;
	TSet<FName> ReadingDoors;
	TSet<FName> DarkFloors;
	TSet<FName> DarkeningFloors;

	/** When each floor's lights went out */
	TMap<FName, double> DarkSince;

	/** "Player|Floor" already caught in the current blackout */
	TSet<FString> CaughtInDark;

	/** When a player was first on each floor today; blackouts count from it */
	TMap<FName, double> FloorEnteredAt;

	/** When the floor's lights next go out; drawn at random after each blackout */
	TMap<FName, double> NextBlackoutAt;

	/** Where each player last was */
	TMap<FString, FName> PlayerFloors;
	TSet<FString> PlayersInTransit;

	/** Doors whose second shoe was brought back today, and who carries which door's shoe */
	TSet<FName> ShoesReturned;
	TMap<FString, FName> CarriedShoes;

	/** When each player stepped onto the floor they are on; arriving in the dark still leaves a moment to stop */
	TMap<FString, double> PlayerArrivedAt;

	/** "BoardId|Day" for each board photographed that day */
	TSet<FString> BoardPhotos;

	TMap<FString, double> LookedBackAt;
	TSet<FName> RungBells;
	/** Floors 7 and 8, by day: the doors cargo was set down at in order, and whether a green lamp was put out or the
	 *  footsteps were looked back at. What the note about yesterday is made of. Not saved: a loaded game falls back on
	 *  the day's cargo list */
	TMap<int32, TArray<FString>> MazeDayRooms;
	TSet<int32> MazeDaysGreenOut;
	TSet<int32> MazeDaysLookedBack;
	/** The sender of the last cargo each player set down today */
	TMap<FString, FString> LastPlacedSender;
	TSet<FName> ClearedDoorPrints;

	/** Last harm from a mat per "Player|Door", so standing on it doesn't take every flower at once */
	TMap<FString, double> MatHarmedAt;
	/** "Player|Door" to when that door last cost that player a flower */
	TMap<FString, double> DoorHarmedAt;
	float DoorHarmCooldown = 0.0f;

	bool bProcedureChecks = true;

	TSet<FName> ShoesOutDoors;
	TSet<FName> WatchedShoes;

	/** "Player|Door" pairs within reach right now */
	TSet<FString> NearDoors;

	// floor 9, for the day: who has read the waybills; the door whose photo is still owed; doors photographed and doors
	// set down at, and left after it (Player|Door); the offline messages already sent
	TSet<FString> F9WaybillsRead;
	TMap<FString, FName> F9PhotoOwed;
	TSet<FString> F9ShotDoors;
	TSet<FString> F9PlacedDoors;
	TSet<FString> F9LeftDoors;
	TSet<FString> F9Said;
	// by player: where the camera came up on floor 9 (gone once it is lowered), who has been hurt for this raise, and
	// when the offline tablet said to lower it
	TMap<FString, FVector> F9CameraFrom;

	/** Footsteps as a sign. Walked: how far since the last time, At: how far until the next, Today: how many times today */
	struct FSilentSteps { FVector Origin = FVector::ZeroVector; FVector Ahead = FVector::ZeroVector; float BackSeconds = 0.0f; };
	TSet<FString> F3Grass;
	/** where each worker's steps last fell (villa space), on which floor (0 off the corridors), and whether in a stairwell */
	TMap<FString, FVector> StepSpots;
	TMap<FString, int32> StepFloors;
	TSet<FString> StepInStairwell;
	TMap<FString, float> F3GrassWalked;
	TMap<FString, float> F3GrassAt;
	TMap<FString, int32> F3GrassToday;
	TMap<FString, FSilentSteps> F4Silent;
	TMap<FString, float> F4SilentWalked;
	TMap<FString, float> F4SilentAt;
	TMap<FString, int32> F4SilentToday;
	/** How far they have just walked in one straight line: the silence waits for a stretch that leaves room to step back */
	struct FStraightRun { FVector Dir = FVector::ZeroVector; float Cm = 0.0f; };
	TMap<FString, FStraightRun> F4Straight;
	void ResetSteps();
	TSet<FString> F9CameraJudged;
	TMap<FString, double> F9CameraToldAt;
	/** day 14: how many doors each player has set a box down at; the company's three come at the second to fourth */
	TMap<FString, int32> F9DoorsStood;
	struct FHeadOfficeQuestion
	{
		FString Key;
		FText Message;
		FText Answers[2];
		FText Replies[2];
	};
	// day 14's last ride: who has been asked to press the button, and who did (nobody else is told who)
	TSet<FString> F9RideOffered;
	FString RodeDownWith;
	bool bRideFiled = false;
	// the last day's ledger: which of the two team lines has been struck, and the page as the data has it
	bool bLedgerStruck = false;
	FString LedgerOriginalText;
	/** Writes the ledger's page for the day: one team line before day 15, two after, with the counts and the strikes */
	void RefreshLedgerText();
	/** by player: the one offline question still unanswered. A newer one takes its place; the night ends it */
	TMap<FString, FHeadOfficeQuestion> F9Questions;
	bool F9Judge(const FString& PlayerId, FName RuleId, FName DoorId, const FText& Message);
	void F9AfterPlacing(const FString& PlayerId, FName DoorId);

	// floor 10, for the day: the lamps' serial, when the worker first stepped out on the floor, who has read its board,
	// who has been up there (the counter only turns back a box of one's own after that), and which lamp lights each box
	// set down in its light
	int32 F10Serial = 0;
	double F10SteppedOutAt = -1.0;
	/** When the car's day out starts: set on the first step onto the floor, put off by every call */
	double F10AwayAt = -1.0;
	TSet<FString> F10BoardRead;
	TSet<FString> F10Visited;
	TMap<FName, TWeakObjectPtr<class AUnchangedWorkLamp>> F10LitBoxes;
	bool F10Judge(const FString& PlayerId, FName RuleId, FName DoorId, const FText& Message);
	/** Before a box goes down at a floor-10 door; true when it was refused with a hurt and the box is still in hand */
	bool F10BeforePlacing(const FString& PlayerId, FName DoorId, const FUnchangedDelivery& Box);
	void F10AfterPlacing(FName DoorId);
	/** The notebook's memory of a box set down safely on floor 10: the floor's conditions there, each not so */
	void F10NoteSafePlacing(struct FUnchangedObservation& Obs, FName DoorId, const FUnchangedDelivery& Box) const;
	/** F at the door the pen wrote on a waybill: true when that hurt (nothing for this door was in hand) */
	bool F10AtPennedDoor(const FString& PlayerId, FName DoorId);
	/** Lamps standing today and lighting door N */
	TArray<class AUnchangedWorkLamp*> F10LampsOn(int32 Door) const;

	/** One player's way through the stairwells */
	struct FStairSession
	{
		int32 Well = 0;
		int32 Level = 0;
		/** Floor the current climb in this stairwell started from */
		int32 ChainStart = 0;
		int32 LastWell = 0;
		int32 LastExitLevel = -1;
		bool bClimbHarmed = false;
		bool bLookHarmed = false;
		bool bFollowed = false;
	};
	TMap<FString, FStairSession> StairSessions;

	void StopFollower(const FString& PlayerId, FStairSession& Session);

	/** Doors whose reply stopped during the current knock sequence; cleared with the knock count. Only feeds the log. */
	TSet<FName> EndedReplyDoors;

	/** Who started each reply, so its end is reported to them */
	TMap<FName, FString> ReplyListeners;
	TMap<FName, FTimerHandle> ReplyTimers;
	FTimerHandle LightTimer;

	int32 Flowers = MaxFlowers;
	int32 NextEventId = 1;
	int32 PhotoCount = 0;
	int32 CurrentDay = 1;

	/** Day the elevator already rang twice; it only does so once a day */
	int32 DoubleChimeDay = 0;
	/** arrivals at the day's floor so far today, for the double chime; not saved, and cleared with the day's state */
	int32 ChimeArrivalDay = 0;
	int32 ChimeArrivals = 0;

	EUnchangedBookState BookState = EUnchangedBookState::Absent;
	EUnchangedStage Stage = EUnchangedStage::Working;
	FString BookHolder;
};
