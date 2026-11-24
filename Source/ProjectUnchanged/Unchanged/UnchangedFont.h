// ProjectUnchanged - the game's typeface

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

namespace UnchangedFont
{
	/**
	 *  The font every piece of game text is drawn with. Typeface is "Regular", "Bold" or "Italic", the names the
	 *  engine's default font uses, so a call reads the same as FCoreStyle::GetDefaultFontStyle and falls back to it
	 *  when the font files are missing.
	 */
	FSlateFontInfo Get(const FName Typeface, float Size);
}
