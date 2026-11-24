// ProjectUnchanged - what the settings screen keeps (Docs/기획/설정창_설계.html): sound, brightness, mouse, captions, the notebook's model.
// Kept in the user's GameUserSettings.ini under [Unchanged.Settings], so it outlives the game and "처음부터 다시".
// Window mode and resolution are the engine's own UGameUserSettings and are not here: the engine applies them when it
// makes the window, and lets -windowed / -ResX / -ResY on the command line win.

#pragma once

#include "CoreMinimal.h"

namespace UnchangedSettings
{
	constexpr int32 BrightnessSteps = 5;
	constexpr int32 SensitivitySteps = 10;

	struct FValues
	{
		/** 0 to 100, every sound of the game at once */
		int32 Volume = 100;

		/** 1 to BrightnessSteps; the middle is the picture as it was made */
		int32 Brightness = 3;

		/** 1 to SensitivitySteps; 5 is the speed the game had before there was a setting */
		int32 Sensitivity = 5;

		/** Also write out what is only heard or seen */
		bool bCaptions = false;

		/** The notebook's model, one of GetModels() */
		FString Model;
	};

	/** A model the notebook may be read by: only the ones measured on the same sentences (the prompt reads differently per model) */
	struct FModelChoice
	{
		const TCHAR* Name;
		FText Label;
	};
	const TArray<FModelChoice>& GetModels();
	const TCHAR* GetDefaultModel();

	const FValues& Get();

	/**
	 *  Game start, and every restart of the level: reads the file the first time, puts the values to work, and loads the
	 *  notebook's model. A model written down that this PC does not have goes back to the default one.
	 *  A bot run (-UnchangedAutoPlay) neither reads nor writes the file: it plays on the defaults and leaves the player's alone.
	 */
	void ApplyAtStart();

	/** The level is going away. Played inside the editor, the editor gets its own volume and gamma back; a game on its own keeps them */
	void LeavePlay();

	// each takes effect at once; Save writes what was changed
	void SetVolume(int32 Volume);
	void SetBrightness(int32 Step);
	void SetSensitivity(int32 Step);
	void SetCaptions(bool bOn);
	/** Also loads the model, so the next sentence does not wait for it */
	void SetModel(const FString& Name);
	void ResetToDefaults();
	void Save();

	/** What a turn of the mouse is multiplied by */
	float GetLookScale();

	/** False on a bot run: nothing of the player's file is touched */
	bool IsKept();
}
