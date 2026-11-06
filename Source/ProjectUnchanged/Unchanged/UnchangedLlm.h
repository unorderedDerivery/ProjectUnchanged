// ProjectUnchanged - local LLM that turns a notebook sentence into hypothesis slots.
// The model only fills slots; UnchangedReview decides. Runs on the player's PC, never on the server.
// Development backend: Ollama on localhost. Shipping plan: bundle llama.cpp's llama-server and only change this file's .cpp.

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

	/** Loads the model in the background so the first notebook entry doesn't wait for it */
	void WarmUp();

	/** Maps the model's JSON answer onto slots; false if it isn't the expected shape */
	bool ParseSlotsJson(const FString& Json, FUnchangedHypothesis& OutSlots);
}
