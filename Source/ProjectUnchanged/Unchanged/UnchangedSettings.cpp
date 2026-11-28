// ProjectUnchanged - the settings screen's values: applying and keeping them

#include "UnchangedSettings.h"
#include "UnchangedAutoPlay.h"
#include "UnchangedLlm.h"
#include "ProjectUnchanged.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	const TCHAR* Section = TEXT("Unchanged.Settings");
	const TCHAR* DefaultModel = TEXT("gemma-4-E4B-it-tuned-run2-Q4_K_M.gguf");

	// The display gamma of the game's window, one per step; 2.2 is the picture as it was made. The whole screen moves
	// with it, the tablet included, and nothing in the scene does: lights, exposure and the water's mirror capture
	// (linear, never tone-mapped by itself) are as they were. The span is kept narrow on purpose: floor 3's blackout is
	// a sign of its rule and has to stay a blackout on the brightest step. Black stays black at any step; a dark grey
	// of 5% shows as 3.7% on the darkest and 7.2% on the brightest
	constexpr float Gammas[UnchangedSettings::BrightnessSteps] = { 2.0f, 2.1f, 2.2f, 2.35f, 2.5f };

	// what a turn of the mouse is multiplied by; step 5 is the speed the game always had
	constexpr float LookScales[UnchangedSettings::SensitivitySteps] = { 0.4f, 0.55f, 0.7f, 0.85f, 1.0f, 1.2f, 1.4f, 1.65f, 1.9f, 2.2f };

	UnchangedSettings::FValues Values;
	bool bLoaded = false;

	bool IsKnownModel(const FString& Name)
	{
		return UnchangedSettings::GetModels().ContainsByPredicate([&Name](const UnchangedSettings::FModelChoice& Choice) { return Name == Choice.Name; });
	}

	void ApplyVolume()
	{
		// the audio device multiplies everything it puts out by this: no sound is left out, and none can be turned down apart
		FApp::SetVolumeMultiplier(Values.Volume / 100.0f);
	}

	void ApplyBrightness()
	{
		if (GEngine)
		{
			GEngine->DisplayGamma = Gammas[Values.Brightness - 1];
		}
	}

	void ApplyCaptions()
	{
		if (IConsoleVariable* Captions = IConsoleManager::Get().FindConsoleVariable(TEXT("Unchanged.Captions")))
		{
			Captions->Set(Values.bCaptions ? 1 : 0, ECVF_SetByConsole);
		}
	}

	void Keep(const TCHAR* Key, int32 Value)
	{
		if (UnchangedSettings::IsKept() && GConfig)
		{
			GConfig->SetInt(Section, Key, Value, GGameUserSettingsIni);
		}
	}

	void KeepModel()
	{
		if (UnchangedSettings::IsKept() && GConfig)
		{
			GConfig->SetString(Section, TEXT("NotebookModel"), *Values.Model, GGameUserSettingsIni);
		}
	}

	void Load()
	{
		bLoaded = true;
		Values = UnchangedSettings::FValues();
		Values.Model = DefaultModel;
		if (!UnchangedSettings::IsKept() || !GConfig)
		{
			// a bot run reads with whatever its command line asked for
			Values.Model = UnchangedLlm::GetModel();
			return;
		}

		int32 Captions = 0;
		GConfig->GetInt(Section, TEXT("Volume"), Values.Volume, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("Brightness"), Values.Brightness, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("MouseSensitivity"), Values.Sensitivity, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("Captions"), Captions, GGameUserSettingsIni);
		GConfig->GetString(Section, TEXT("NotebookModel"), Values.Model, GGameUserSettingsIni);

		// a file edited by hand may hold anything
		Values.Volume = FMath::Clamp(Values.Volume, 0, 100);
		Values.Brightness = FMath::Clamp(Values.Brightness, 1, UnchangedSettings::BrightnessSteps);
		Values.Sensitivity = FMath::Clamp(Values.Sensitivity, 1, UnchangedSettings::SensitivitySteps);
		Values.bCaptions = Captions != 0;
		if (!IsKnownModel(Values.Model))
		{
			Values.Model = DefaultModel;
		}
	}
}

namespace UnchangedSettings
{
	const TArray<FModelChoice>& GetModels()
	{
		static const TArray<FModelChoice> Models =
		{
			// the 12B left with Ollama: graphics memory to spare on an 8GB card comes first (11-29)
			{ DefaultModel, LOCTEXT("ModelLight", "기본 · 가벼움") },
		};
		return Models;
	}

	const TCHAR* GetDefaultModel()
	{
		return DefaultModel;
	}

	const FValues& Get()
	{
		if (!bLoaded)
		{
			Load();
		}
		return Values;
	}

	bool IsKept()
	{
		return !UUnchangedAutoPlay::IsRequested();
	}

	void ApplyAtStart()
	{
		if (!bLoaded)
		{
			Load();
		}
		ApplyVolume();
		ApplyBrightness();

		if (!IsKept())
		{
			// the bot's captions and model are its command line's; only the loading is ours
			if (UnchangedLlm::IsEnabled())
			{
				UnchangedLlm::WarmUp();
			}
			return;
		}
		ApplyCaptions();
		UnchangedLlm::SetModel(Values.Model);

		if (Values.Model == DefaultModel)
		{
			// the model takes seconds to load; do it now rather than on the first notebook entry
			if (UnchangedLlm::IsEnabled())
			{
				UnchangedLlm::WarmUp();
			}
			return;
		}

		// the larger model was chosen on some day: is it still on this PC? A server that does not answer changes nothing,
		// the notebook then has its slots picked by hand whatever the model
		UnchangedLlm::ListInstalledModels([](bool bReachable, const TArray<FString>& Names)
		{
			if (bReachable && !Names.Contains(Values.Model))
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("The notebook's model %s is not on this PC; reading with %s"), *Values.Model, DefaultModel);
				Values.Model = DefaultModel;
				UnchangedLlm::SetModel(Values.Model);
				KeepModel();
				Save();
			}
			if (UnchangedLlm::IsEnabled())
			{
				UnchangedLlm::WarmUp();
			}
		});
	}

	void LeavePlay()
	{
		// volume and gamma belong to the whole process, and in the editor that is the editor's own windows too
		if (GIsEditor)
		{
			FApp::SetVolumeMultiplier(1.0f);
			if (GEngine)
			{
				GEngine->DisplayGamma = 2.2f;
			}
		}
	}

	void SetVolume(int32 Volume)
	{
		Get();
		Values.Volume = FMath::Clamp(Volume, 0, 100);
		ApplyVolume();
		Keep(TEXT("Volume"), Values.Volume);
	}

	void SetBrightness(int32 Step)
	{
		Get();
		Values.Brightness = FMath::Clamp(Step, 1, BrightnessSteps);
		ApplyBrightness();
		Keep(TEXT("Brightness"), Values.Brightness);
	}

	void SetSensitivity(int32 Step)
	{
		Get();
		Values.Sensitivity = FMath::Clamp(Step, 1, SensitivitySteps);
		Keep(TEXT("MouseSensitivity"), Values.Sensitivity);
	}

	void SetCaptions(bool bOn)
	{
		Get();
		Values.bCaptions = bOn;
		ApplyCaptions();
		Keep(TEXT("Captions"), bOn ? 1 : 0);
	}

	void SetModel(const FString& Name)
	{
		Get();
		if (!IsKnownModel(Name) || Name == Values.Model)
		{
			return;
		}
		Values.Model = Name;
		UnchangedLlm::SetModel(Name);
		if (UnchangedLlm::IsEnabled())
		{
			UnchangedLlm::WarmUp();
		}
		KeepModel();
	}

	void ResetToDefaults()
	{
		SetVolume(100);
		SetBrightness(3);
		SetSensitivity(5);
		SetCaptions(false);
		SetModel(DefaultModel);
	}

	void Save()
	{
		if (IsKept() && GConfig)
		{
			GConfig->Flush(false, GGameUserSettingsIni);
		}
	}

	float GetLookScale()
	{
		return LookScales[Get().Sensitivity - 1];
	}
}

#undef LOCTEXT_NAMESPACE
