// ProjectUnchanged - the game's typeface

#include "UnchangedFont.h"
#include "ProjectUnchanged.h"
#include "Fonts/CompositeFont.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

namespace
{
	/**
	 *  Gmarket Sans, read straight from the .ttf files in Content/Unchanged/Fonts (staged by DefaultGame.ini), so no font
	 *  asset has to be made in the editor. It has three weights and no italic: the one faint italic line uses Light.
	 *  Glyphs it lacks (arrows, box lines) come from the engine's fallback font, as with any Slate font.
	 */
	TSharedPtr<const FCompositeFont> LoadFont()
	{
		static const TPair<const TCHAR*, const TCHAR*> Faces[] =
		{
			{ TEXT("Regular"), TEXT("GmarketSansTTFMedium.ttf") },
			{ TEXT("Bold"), TEXT("GmarketSansTTFBold.ttf") },
			{ TEXT("Italic"), TEXT("GmarketSansTTFLight.ttf") },
		};

		const FString Folder = FPaths::ProjectContentDir() / TEXT("Unchanged/Fonts");
		const TSharedRef<FCompositeFont> Font = MakeShared<FCompositeFont>();
		for (const TPair<const TCHAR*, const TCHAR*>& Face : Faces)
		{
			const FString File = Folder / Face.Value;
			if (!FPlatformFileManager::Get().GetPlatformFile().FileExists(*File))
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("Font file is missing, text falls back to the engine font: %s"), *File);
				return nullptr;
			}
			Font->DefaultTypeface.AppendFont(Face.Key, File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		return Font;
	}
}

namespace UnchangedFont
{
	FSlateFontInfo Get(const FName Typeface, float Size)
	{
		static const TSharedPtr<const FCompositeFont> Font = LoadFont();
		return Font.IsValid() ? FSlateFontInfo(Font, Size, Typeface) : FCoreStyle::GetDefaultFontStyle(Typeface, Size);
	}
}
