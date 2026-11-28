// ProjectUnchanged - local LLM that turns a notebook sentence into hypothesis slots.
// The model only fills slots; UnchangedReview decides. Runs on the player's PC, never on the server.
// Backend: llama.cpp's llama-server with a GGUF, shipped beside the game (LlmServer) and started by it on localhost.

#pragma once

#include "CoreMinimal.h"
#include "UnchangedHypothesisReview.h"

namespace UnchangedLlm
{
	/** Called on the game thread. On failure Slots is untouched and Error says why. */
	using FOnSlotsFilled = TFunction<void(bool bSuccess, const FUnchangedHypothesis& Slots, const FString& Error)>;

	/** Unchanged.Llm.Enabled; when off the player picks every slot by hand */
	bool IsEnabled();

	/** Asks the model to fill slots for one sentence about the given floor */
	void FillSlots(const FString& Sentence, int32 FloorNumber, FOnSlotsFilled OnDone);

	/** Starts the server and loads the model in the background so the first notebook entry doesn't wait for it */
	void WarmUp();

	/** The model the next sentence is read by (Unchanged.Llm.Model) */
	FString GetModel();

	/** Reads with another model from the next sentence on, and stops the server holding the one before. Does not load the new one: WarmUp does */
	void SetModel(const FString& Name);

	/** Called on the game thread. bReachable is false when the server did not answer; Names are the models this PC has */
	using FOnModelsListed = TFunction<void(bool bReachable, const TArray<FString>& Names)>;

	/** Which models are on this PC: the GGUF files beside the server. bReachable is false when the server itself is missing */
	void ListInstalledModels(FOnModelsListed OnDone);

	/** Maps the model's JSON answer onto slots; false if it isn't the expected shape */
	bool ParseSlotsJson(const FString& Json, FUnchangedHypothesis& OutSlots);

	/**
	 * A result read as safe is kept only if the sentence says so ("괜찮다", "무사하다", "~해도 된다", "~해야 한다"); otherwise it becomes unknown.
	 * The model reads "손이 안 떨어진다" or "다시 복도다" as safe, and the review then tells the player their own harm contradicts them.
	 * Unknown only makes the notebook ask what happens.
	 */
	void DoubtUnsaidSafe(const FString& Sentence, FUnchangedHypothesis& Slots);

	/**
	 * A sentence that speaks of knocking and gives no count means knocked, however often (UnchangedReview::KnockedAny).
	 * The model is told to leave the count out of such a sentence, and a sentence with nothing else in it then had no
	 * condition at all: "문을 두드리면 다친다", written the day a knock had cost a flower, came back as unclear.
	 * Not when it speaks of not knocking, nor when the knocking is the door's own (the reply slot is filled).
	 */
	void KnockedHoweverOften(const FString& Sentence, FUnchangedHypothesis& Slots);

	/** A sentence that ends by forbidding ("~하지 마", "~하면 안 된다") says harm, when the model left the result open */
	void ForbiddenMeansHarm(const FString& Sentence, FUnchangedHypothesis& Slots);

	/**
	 * A sentence that says to wait until something ends ("등이 깜빡일 때는 멎을 때까지 들고 있어야 한다"), read as safe, speaks
	 * of the time after it ended: the condition is not so. Every reading of the model's takes such a sentence as the
	 * thing still going on, and the vote between them with it
	 */
	void WaitedUntilMeansAfter(const FString& Sentence, FUnchangedHypothesis& Slots);
}
