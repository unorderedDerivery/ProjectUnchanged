// ProjectUnchanged - the teams the company sent, as its own records have them

#include "UnchangedTeams.h"

namespace UnchangedTeams
{
	int32 NumberOf(const FString& ClaimedAuthor)
	{
		if (!ClaimedAuthor.StartsWith(TEXT("탐사")))
		{
			return 0;
		}
		int32 Number = 0;
		for (const TCHAR Letter : ClaimedAuthor)
		{
			if (FChar::IsDigit(Letter))
			{
				Number = Number * 10 + (Letter - TEXT('0'));
			}
		}
		return Number;
	}

	FString LeaderOf(int32 Team)
	{
		// The same names come back as the senders of the cargo for floors 7 to 10: these are the only place they are told from
		static const TCHAR* const Leaders[] =
		{
			TEXT("권태식"), TEXT("민영서"), TEXT("서동혁"), TEXT("안지후"), TEXT("류상미"), TEXT("표정우"), TEXT("남기찬"),
			TEXT("석현아"), TEXT("엄재성"), TEXT("채윤석"), TEXT("곽도현"), TEXT("변해준"), TEXT("함소연"),
		};
		return Team >= 1 && Team <= int32(UE_ARRAY_COUNT(Leaders)) ? FString(Leaders[Team - 1]) : FString();
	}

	FString CompanyRecord(const FString& ClaimedAuthor)
	{
		const int32 Team = NumberOf(ClaimedAuthor);
		if (Team <= 0)
		{
			return FString();
		}
		// The one sentence the company files a team under, whatever its papers in the building say became of it.
		// It is never explained and no other word is ever used
		const FString Leader = LeaderOf(Team);
		return Leader.IsEmpty()
			? FString::Printf(TEXT("회사 기록: 탐사 %02d조  ·  귀환 처리함"), Team)
			: FString::Printf(TEXT("회사 기록: 탐사 %02d조  ·  조장 %s  ·  귀환 처리함"), Team, *Leader);
	}
}
