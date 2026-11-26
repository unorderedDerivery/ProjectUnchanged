// ProjectUnchanged - the save file

#include "UnchangedSave.h"
#include "UnchangedAutoPlay.h"
#include "ProjectUnchanged.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	bool IsSaveBot()
	{
		FString Mode;
		FParse::Value(FCommandLine::Get(), TEXT("UnchangedAutoPlay="), Mode);
		return Mode == TEXT("qasave") || FParse::Param(FCommandLine::Get(), TEXT("UnchangedBotSave"));
	}

	bool SkipsTitle()
	{
		return FParse::Param(FCommandLine::Get(), TEXT("UnchangedSkipTitle"));
	}

	bool bDiscarded = false;

	enum class ERead : uint8 { Missing, Broken, Newer, Good };

	ERead ReadFile(const FString& Path, FUnchangedSaveData& Out)
	{
		TArray<uint8> Bytes;
		if (!IFileManager::Get().FileExists(*Path) || !FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			return ERead::Missing;
		}
		FUnchangedSaveData Data;
		if (!UnchangedSave::FromBytes(Bytes, Data) || Data.Version <= 0)
		{
			return ERead::Broken;
		}
		if (Data.Version > UnchangedSave::Version)
		{
			return ERead::Newer;
		}
		Out = MoveTemp(Data);
		return ERead::Good;
	}

	/** The file, or failing that the copy of the one before. A file nothing can be made of is put aside under another name */
	ERead ReadEither(FUnchangedSaveData& Out)
	{
		const FString Path = UnchangedSave::GetPath();
		const ERead Main = ReadFile(Path, Out);
		if (Main != ERead::Broken)
		{
			if (Main == ERead::Missing)
			{
				// the game went down between moving the old file away and putting the new one in its place
				return ReadFile(UnchangedSave::GetPath(TEXT("_prev")), Out) == ERead::Good ? ERead::Good : ERead::Missing;
			}
			return Main;
		}

		UE_LOG(LogProjectUnchanged, Warning, TEXT("Save: %s could not be read, trying the one before"), *Path);
		if (ReadFile(UnchangedSave::GetPath(TEXT("_prev")), Out) == ERead::Good)
		{
			return ERead::Good;
		}
		IFileManager::Get().Move(*UnchangedSave::GetPath(TEXT("_broken")), *Path, true, true);
		return ERead::Broken;
	}
}

namespace UnchangedSave
{
	bool IsKept()
	{
		if (IsSaveBot())
		{
			return true;
		}
		return !UUnchangedAutoPlay::IsRequested() && !SkipsTitle();
	}

	bool HasTitle()
	{
		// a bot that only keeps a file to show where its run left it starts in the building as the other bots do
		return IsKept() && !FParse::Param(FCommandLine::Get(), TEXT("UnchangedBotSave"));
	}

	FString GetPath(const TCHAR* Suffix)
	{
		// the bot's own file: its run never meets the player's
		return FPaths::ProjectSavedDir() / TEXT("SaveGames") / FString::Printf(TEXT("%s%s.sav"), IsSaveBot() ? TEXT("UnchangedBot") : TEXT("Unchanged"), Suffix);
	}

	bool ToBytes(const FUnchangedSaveData& Data, TArray<uint8>& OutBytes)
	{
		UUnchangedSaveGame* Object = NewObject<UUnchangedSaveGame>();
		Object->Data = Data;
		Object->Data.Version = Version;
		return UGameplayStatics::SaveGameToMemory(Object, OutBytes);
	}

	bool FromBytes(const TArray<uint8>& Bytes, FUnchangedSaveData& Out)
	{
		const UUnchangedSaveGame* Object = Bytes.Num() > 0 ? Cast<UUnchangedSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes)) : nullptr;
		if (!Object)
		{
			return false;
		}
		Out = Object->Data;
		return true;
	}

	bool Exists()
	{
		return IsKept() && (IFileManager::Get().FileExists(*GetPath()) || IFileManager::Get().FileExists(*GetPath(TEXT("_prev"))));
	}

	bool Read(FUnchangedSaveData& Out)
	{
		return IsKept() && ReadEither(Out) == ERead::Good;
	}

	FPeek Peek(int32 LastDay)
	{
		FPeek Result;
		if (!IsKept())
		{
			return Result;
		}

		FUnchangedSaveData Data;
		switch (ReadEither(Data))
		{
		case ERead::Missing:
			break;
		case ERead::Broken:
			Result.Found = EFound::Unreadable;
			break;
		case ERead::Newer:
			Result.Found = EFound::NotForThisBuild;
			break;
		case ERead::Good:
			Result.Day = Data.Day;
			Result.Found = Data.bFinished ? EFound::Finished
				: Data.Day < 1 || Data.Day > LastDay ? EFound::NotForThisBuild
				: EFound::Ready;
			break;
		}
		return Result;
	}

	void Discard()
	{
		Delete();
		bDiscarded = true;
	}

	bool Write(const FUnchangedSaveData& Data)
	{
		if (!IsKept() || bDiscarded)
		{
			return false;
		}

		TArray<uint8> Bytes;
		if (!ToBytes(Data, Bytes))
		{
			UE_LOG(LogProjectUnchanged, Warning, TEXT("Save: the bundle could not be written out"));
			return false;
		}

		// All of the new file under another name first; only then is the old one moved aside and the new one put in its
		// place. If the power goes at any point, one of the two is whole
		const FString Path = GetPath();
		const FString Fresh = GetPath(TEXT("_new"));
		if (!FFileHelper::SaveArrayToFile(Bytes, *Fresh))
		{
			UE_LOG(LogProjectUnchanged, Warning, TEXT("Save: %s could not be written"), *Fresh);
			return false;
		}
		IFileManager& Files = IFileManager::Get();
		if (Files.FileExists(*Path))
		{
			Files.Move(*GetPath(TEXT("_prev")), *Path, true, true);
		}
		if (!Files.Move(*Path, *Fresh, true, true))
		{
			UE_LOG(LogProjectUnchanged, Warning, TEXT("Save: %s could not be put in place"), *Path);
			return false;
		}
		UE_LOG(LogProjectUnchanged, Log, TEXT("Save: day %d%s, %d bytes"), Data.Day, Data.bFinished ? TEXT(" (finished)") : TEXT(""), Bytes.Num());
		return true;
	}

	void Delete()
	{
		if (!IsKept())
		{
			return;
		}
		IFileManager& Files = IFileManager::Get();
		for (const TCHAR* Suffix : { TEXT(""), TEXT("_prev"), TEXT("_new") })
		{
			Files.Delete(*GetPath(Suffix), false, true, true);
		}
	}
}
