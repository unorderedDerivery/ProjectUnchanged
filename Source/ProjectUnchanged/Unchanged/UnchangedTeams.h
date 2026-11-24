// ProjectUnchanged - the teams the company sent, as its own records have them

#pragma once

#include "CoreMinimal.h"

/** The teams the company sent before, as its own records have them */
namespace UnchangedTeams
{
	/** The player's own team. The papers left in the building are signed 01 to 13 */
	constexpr int32 PlayerTeam = 14;

	/** The company's own list of every floor's rules, put together before the player's team was sent */
	inline const FName SummaryId = TEXT("EV-C-14");

	/** The number in a signature like "탐사 05조"; 0 when the author is not a team */
	int32 NumberOf(const FString& ClaimedAuthor);

	/** Who led it. Empty for a number the company has no record of */
	FString LeaderOf(int32 Team);

	/** What the company's tablet puts beside a team's paper: every team it ever sent is filed the same way.
	 *  Empty when the author is not a team */
	FString CompanyRecord(const FString& ClaimedAuthor);
}
