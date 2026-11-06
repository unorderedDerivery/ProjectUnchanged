// ProjectUnchanged - session state and authoritative delivery judgement

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UnchangedTypes.h"
#include "UnchangedDemoContent.h"
#include "UnchangedHypothesisReview.h"
#include "UnchangedDeliverySubsystem.generated.h"

class AController;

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

	/** Record the board currently shows; NAME_None if nothing is posted */
	FName ResolveBoard(FName BoardId) const;

	/** Reading only logs that the player saw the record. It does not save it. */
	void ReadNotice(const FString& PlayerId, FName EvidenceId);

	/** The player photographed this record; the photo keeps its text in the tablet */
	void CaptureRecord(const FString& PlayerId, FName EvidenceId);

	/** A photo of a door keeps what could be seen at that moment */
	void PhotographDoor(const FString& PlayerId, FName DoorId);

	/** A photo with nothing of note in it */
	void RecordPhoto(const FString& PlayerId, FName FloorId, const FString& Subject);

	int32 GetPhotoCount() const { return PhotoCount; }

	void InvestigateDoor(const FString& PlayerId, FName DoorId);
	void KnockDoor(const FString& PlayerId, FName DoorId);
	void DeliverToDoor(const FString& PlayerId, FName DoorId);

	/** Leaving a floor ends every knock sequence started on its doors */
	void LeaveFloor(const FString& PlayerId, FName FloorId);
	void CollectBook(const FString& PlayerId);

	/** Front door: ends the day once today's work is done, or ends the shift on the last day with the book */
	void TryExit(const FString& PlayerId);

	// Door state. Driven by timers in play, called directly by tests.

	void SetDoorLit(FName DoorId, bool bLit);
	void EndReply(FName DoorId);

	// Queries

	const TArray<FUnchangedDelivery>& GetDeliveries() const { return Deliveries; }
	const TArray<FUnchangedEvidence>& GetCapturedEvidence() const { return CapturedEvidence; }
	const TArray<FUnchangedObservation>& GetObservations() const { return Observations; }
	const TArray<FUnchangedDoorDefinition>& GetDoors() const { return Content.Doors; }
	const FUnchangedDoorDefinition* FindDoor(FName DoorId) const;
	const FUnchangedFloorDefinition* FindFloor(FName FloorId) const;
	const FUnchangedEvidence* FindEvidence(FName EvidenceId) const;
	int32 GetFlowers() const { return Flowers; }
	EUnchangedBookState GetBookState() const { return BookState; }
	EUnchangedStage GetStage() const { return Stage; }
	int32 GetCurrentDay() const { return CurrentDay; }
	int32 GetLastDay() const { return Content.LastDay; }

	/** Cargo left at a door is only there on the day it was delivered */
	bool IsCargoAtDoor(FName DoorId) const;
	bool IsCarryingFor(const FString& PlayerId, FName DoorId) const;
	int32 CountCarried(const FString& PlayerId) const;
	bool HasPendingCargo() const;
	bool IsRecordCaptured(FName EvidenceId) const;
	bool IsDoorLit(FName DoorId) const { return LitDoors.Contains(DoorId); }
	bool IsReplyActive(FName DoorId) const { return ReplyingDoors.Contains(DoorId); }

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

	/** This player's notebook, oldest first */
	TArray<FUnchangedNotebookEntry> GetNotebook(const FString& PlayerId) const;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	FUnchangedObservation& AddObservation(const FString& PlayerId, EUnchangedAction Action, FName FloorId, FName DoorId);
	void Say(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message) const;
	void RefreshStage(const FString& PlayerId);
	bool CanAct() const { return Stage == EUnchangedStage::Working || Stage == EUnchangedStage::DayDone || Stage == EUnchangedStage::AllDelivered; }

	/** Moves to the next day: knocks, replies and yesterday's cargo at the doors are gone; flowers, photos and the notebook stay */
	void StartNextDay(const FString& PlayerId);

	/** Turns door lights on and off on a fixed rhythm */
	void TickDoorLights();

	FUnchangedContent Content;

	TArray<FUnchangedDelivery> Deliveries;
	TArray<FUnchangedEvidence> CapturedEvidence;
	TArray<FUnchangedObservation> Observations;
	TArray<FUnchangedNotebookEntry> Notebook;

	/** Knocks since the last delivery attempt, per door */
	TMap<FName, int32> KnockCounts;

	/** Records each player has read at least once, so re-reading isn't logged again */
	TSet<FString> ReadKeys;

	TSet<FName> LitDoors;
	TSet<FName> ReplyingDoors;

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
	EUnchangedBookState BookState = EUnchangedBookState::Absent;
	EUnchangedStage Stage = EUnchangedStage::Working;
	FString BookHolder;
};
