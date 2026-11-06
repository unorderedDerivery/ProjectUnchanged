// ProjectUnchanged - player hypothesis review. Pure logic with no world access so it can move to the C++ server later.
// The hypothesis arrives as filled slots (from the local LLM or the player picking them); this code alone decides the verdict.
// See Docs/측정/로컬LLM_평가_진행상태.md (v3) for why the model only fills slots.

#pragma once

#include "CoreMinimal.h"
#include "UnchangedTypes.h"
#include "UnchangedHypothesisReview.generated.h"

/** What shape of claim the player made */
UENUM(BlueprintType)
enum class EUnchangedClaim : uint8
{
	/** Could not tell what is being claimed */
	Unclear,
	/** "Under these conditions, this happens" */
	ConditionLeadsTo,
	/** "Only safe under these conditions" - skipping them should harm */
	OnlySafeIf
};

/** A yes/no condition the hypothesis may or may not mention */
UENUM(BlueprintType)
enum class EUnchangedSlot : uint8
{
	Unspecified,
	Yes,
	No
};

UENUM(BlueprintType)
enum class EUnchangedReplySlot : uint8
{
	Unspecified,
	/** No answer from inside */
	None,
	/** The answer was still going on while placing */
	Ongoing,
	/** Placed after the answer had stopped */
	Ended
};

/** Wording follows 기획 §6 */
UENUM(BlueprintType)
enum class EUnchangedReviewVerdict : uint8
{
	/** 반례 있음 */
	Contradicted,
	/** 현재 기록과 모순 없음 - not a confirmation of the real rule */
	Consistent,
	/** 자료 부족 */
	InsufficientData,
	/** 해석 확인 필요 */
	NeedsClarification
};

/** A player hypothesis broken into the conditions the game records */
USTRUCT(BlueprintType)
struct FUnchangedHypothesis
{
	GENERATED_BODY()

	/** The sentence as the player wrote it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Text;

	/** Floor the player picked; only observations on this floor are compared */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName FloorId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUnchangedClaim Claim = EUnchangedClaim::Unclear;

	/** Room labels such as "201"; empty means every room on the floor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> RoomLabels;

	/** Negative when the hypothesis says nothing about knocking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 KnockCount = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUnchangedSlot DoorLit = EUnchangedSlot::Unspecified;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUnchangedReplySlot Reply = EUnchangedReplySlot::Unspecified;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUnchangedSlot WatchedByPartner = EUnchangedSlot::Unspecified;

	/** Delivered = safe, Harmed = harmed; anything else means the result is unclear */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUnchangedOutcome Predicted = EUnchangedOutcome::Unknown;
};

USTRUCT(BlueprintType)
struct FUnchangedReviewResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUnchangedReviewVerdict Verdict = EUnchangedReviewVerdict::NeedsClarification;

	/** Observation EventIds that break the hypothesis */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<int32> CounterEventIds;

	/** Observation EventIds that fit the hypothesis */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<int32> SupportEventIds;

	/** Notebook text: the verdict, then counter examples recalled as the player's own memories */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Explanation;
};

/** One reviewed hypothesis kept in the player's notebook */
USTRUCT(BlueprintType)
struct FUnchangedNotebookEntry
{
	GENERATED_BODY()

	/** 1, 2, 3... per player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Number = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString PlayerId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FUnchangedHypothesis Hypothesis;

	/** Result at the time of writing; later records don't change it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FUnchangedReviewResult Result;

	/** The player drew a line through it. It stays on the page; nothing is ever erased. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bStruckOut = false;

	/** Times the line was drawn or taken back; the page gets messier each time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 StrikeEdits = 0;
};

namespace UnchangedReview
{
	/**
	 *  Compares the hypothesis with delivery observations on its floor.
	 *  Pass only the observations this player owns or was shared; rule ids are never involved.
	 */
	FUnchangedReviewResult Review(const FUnchangedHypothesis& Hypothesis, TConstArrayView<FUnchangedObservation> Observations,
		TConstArrayView<FUnchangedDoorDefinition> Doors);

	/** Log line such as "사건 #3: 203호, 노크 0회, 불빛 없음, 대답 없음 → 피해". For logs and debugging, not the notebook. */
	FText DescribeObservation(const FUnchangedObservation& Observation, TConstArrayView<FUnchangedDoorDefinition> Doors);

	/** The same event as the player remembers it: "202호. 두 번 두드렸다. 문 아래가 밝았다. 손목이 차가워졌다." Only what stood out. */
	FText DescribeAsMemory(const FUnchangedObservation& Observation, TConstArrayView<FUnchangedDoorDefinition> Doors);

	/** Short summary of the filled slots, e.g. "204호 · 대답이 그친 뒤 → 배송됨" */
	FText DescribeHypothesis(const FUnchangedHypothesis& Hypothesis);

	/** Notebook wording of the verdict, in the player's own voice */
	FText GetVerdictLabel(EUnchangedReviewVerdict Verdict);
}
