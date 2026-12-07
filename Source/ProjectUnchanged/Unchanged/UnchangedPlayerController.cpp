// ProjectUnchanged - player controller

#include "UnchangedPlayerController.h"
#include "UnchangedDemoContent.h"
#include "FieldAgentAppearanceComponent.h"
#include "FieldAgentTabletComponent.h"
#include "UnchangedAutoPlay.h"
#include "UnchangedReactions.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedHud.h"
#include "UnchangedCameraStatic.h"
#include "Camera/CameraComponent.h"
#include "UnchangedSettings.h"
#include "UnchangedSave.h"
#include "UnchangedVilla.h"
#include "UnchangedWaterProps.h"
#include "ProjectUnchanged.h"
#include "HAL/IConsoleManager.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "ProjectUnchangedCameraManager.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Misc/ScopeExit.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SWeakWidget.h"
#include "Widgets/SWindow.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericApplication.h"
#include "Framework/Application/SlateApplication.h"
#include "Containers/Ticker.h"
#include "UnrealEngine.h"

namespace
{
	// A window kept from an older build, or from a monitor with less Windows scaling, can open larger than the monitor it
	// is on (the engine multiplies a window's size by that scaling). Such a window becomes borderless on its monitor, and
	// that is kept. Bot and test runs choose their own window and are left alone
	void FitWindowToMonitor()
	{
		if (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport || UUnchangedAutoPlay::IsRequested()
			|| FParse::Param(FCommandLine::Get(), TEXT("windowed")))
		{
			return;
		}
		if (GEngine->GameViewport->Viewport->GetWindowMode() != EWindowMode::Windowed)
		{
			return;
		}
		// the game's window, which the viewport client does not hold yet when the first level begins
		TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
		if (!Window && FSlateApplication::IsInitialized())
		{
			for (const TSharedRef<SWindow>& Top : FSlateApplication::Get().GetTopLevelWindows())
			{
				if (Top->IsRegularWindow() && Top->IsVisible())
				{
					Window = Top;
					break;
				}
			}
		}
		if (!Window)
		{
			return;
		}
		const FVector2D Size = Window->GetSizeInScreen();
		const FVector2D Middle = Window->GetPositionInScreen() + Size * 0.5f;
		if (!FSlateApplication::IsInitialized())
		{
			return;
		}
		FDisplayMetrics Metrics;
		FSlateApplication::Get().GetCachedDisplayMetrics(Metrics);
		for (const FMonitorInfo& Monitor : Metrics.MonitorInfo)
		{
			const FPlatformRect& Work = Monitor.WorkArea;
			if (Middle.X < Work.Left || Middle.X >= Work.Right || Middle.Y < Work.Top || Middle.Y >= Work.Bottom)
			{
				continue;
			}
			if (Size.X <= Work.Right - Work.Left && Size.Y <= Work.Bottom - Work.Top)
			{
				return;
			}
			FSystemResolution::RequestResolutionChange(Monitor.NativeWidth, Monitor.NativeHeight, EWindowMode::WindowedFullscreen);
			if (UGameUserSettings* Saved = UnchangedSettings::IsKept() ? GEngine->GetGameUserSettings() : nullptr)
			{
				Saved->SetFullscreenMode(EWindowMode::WindowedFullscreen);
				Saved->SetScreenResolution(FIntPoint(Monitor.NativeWidth, Monitor.NativeHeight));
				Saved->ConfirmVideoMode();
				Saved->SaveSettings();
			}
			UE_LOG(LogProjectUnchanged, Display, TEXT("Window %.0fx%.0f was larger than its monitor: borderless %dx%d"),
				Size.X, Size.Y, Monitor.NativeWidth, Monitor.NativeHeight);
			return;
		}
	}
}

AUnchangedPlayerController::AUnchangedPlayerController()
{
	PlayerCameraManagerClass = AProjectUnchangedCameraManager::StaticClass();
	Reactions = CreateDefaultSubobject<UUnchangedReactions>(TEXT("Reactions"));

	// move and look, mouse look, sprint
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> DefaultIMC(TEXT("/Game/Unchanged/Characters/FieldAgent/Input/IMC_Default.IMC_Default"));
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MouseLookIMC(TEXT("/Game/Unchanged/Characters/FieldAgent/Input/IMC_MouseLook.IMC_MouseLook"));
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> AgentIMC(TEXT("/Game/Unchanged/Characters/FieldAgent/Input/IMC_FieldAgent.IMC_FieldAgent"));

	for (UInputMappingContext* Context : { DefaultIMC.Object, MouseLookIMC.Object, AgentIMC.Object })
	{
		if (Context)
		{
			DefaultMappingContexts.Add(Context);
		}
	}
}

void AUnchangedPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		MessageHandle = Delivery->OnMessage.AddUObject(this, &AUnchangedPlayerController::HandleMessage);
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedPlayerController::HandleStateChanged);
		DayHandle = Delivery->OnDayStarted.AddUObject(this, &AUnchangedPlayerController::HandleDayStarted);
	}

	if (GEngine && GEngine->GameViewport)
	{
		Hud = SNew(SUnchangedHud).Controller(this);
		HudContainer = SNew(SWeakWidget).PossiblyNullContent(Hud);
		GEngine->GameViewport->AddViewportWidgetContent(HudContainer.ToSharedRef(), 10);
	}

	// what the settings screen keeps: sound, brightness, captions, and the notebook's model, which is loaded now rather
	// than on the first notebook entry
	UnchangedSettings::ApplyAtStart();
	// a moment after, on the engine's own clock: the title stops the world's, and the window settles after the level
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) { FitWindowToMonitor(); return false; }), 0.5f);

	if (UUnchangedAutoPlay::IsRequested())
	{
		NewObject<UUnchangedAutoPlay>(this)->RegisterComponent();
	}

	// Every few seconds the file is written if something it keeps has changed. The world's own timer, so it stands
	// still with the menu and the title
	if (UnchangedSave::IsKept() && IsLocalController())
	{
		GetWorldTimerManager().SetTimer(AutosaveTimer, this, &AUnchangedPlayerController::TickAutosave, 3.0f, true);
	}

	// The game opens on its title: the building is there behind it, stopped. A bot run has none and begins at once,
	// and so does a run started with -UnchangedSkipTitle; neither reads or writes a save
	if (UnchangedSave::HasTitle() && IsLocalController())
	{
		const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
		TitleSave = UnchangedSave::Peek(Delivery ? Delivery->GetLastDay() : 0);
		SetTitleOpen(true);
	}
	else if (!UUnchangedAutoPlay::IsRequested() && IsLocalController())
	{
		BeginFirstDay();
	}
	else
	{
		bRunBegun = true;
		ShowIntro();
	}
}

void AUnchangedPlayerController::BeginFirstDay()
{
	bRunBegun = true;
	// a new run is a file from its first morning
	SaveNow();

	// The first day opens on the company's message, not on the tablet: the message sends the worker to read
	// the ledger and to look up the rules and the day's work on the tablet themselves. Nothing is held: a second in,
	// once the screen has settled, the message comes, and they can already walk
	FTimerHandle Intro;
	GetWorldTimerManager().SetTimer(Intro, FTimerDelegate::CreateWeakLambda(this, [this]() { ShowIntro(); }), 1.0f, false);
}

void AUnchangedPlayerController::SetTitleOpen(bool bOpen)
{
	if (bOpen == bTitleOpen)
	{
		return;
	}
	bTitleOpen = bOpen;
	bTitleSettled = false;

	// stacks, so once each way
	SetIgnoreMoveInput(bOpen);

	if (bOpen)
	{
		bTabletOpen = false;
		bMenuOpen = false;
		OpenDocumentId = NAME_None;
	OpenWaybillId = NAME_None;

		// The title's own sound, over and over while the title is up. It plays with the world stopped, which the
		// building's sounds do not
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Unchanged/Audio/SW_Title.SW_Title")))
		{
			if (USoundWave* Wave = Cast<USoundWave>(Sound))
			{
				Wave->bLooping = true;
			}
			if (!TitleSound)
			{
				TitleSound = UGameplayStatics::CreateSound2D(this, Sound, 0.8f, 1.0f, 0.0f, nullptr, false, false);
			}
			if (TitleSound)
			{
				TitleSound->bIsUISound = true;
				TitleSound->Play();
			}
		}

		// a breath of the world first, so there is a lobby to see behind the title; then it stops
		FTimerHandle Settle;
		GetWorldTimerManager().SetTimer(Settle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (bTitleOpen)
			{
				bTitleSettled = true;
				RefreshInputMode();
			}
		}), 0.3f, false);
	}
	else if (TitleSound)
	{
		TitleSound->FadeOut(1.5f, 0.0f);
	}
	RefreshInputMode();
}

void AUnchangedPlayerController::ContinueFromTitle()
{
	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	FUnchangedSaveData Data;
	if (!bTitleOpen || !Delivery || !UnchangedSave::Read(Data))
	{
		// the file went, or went bad, since the title looked at it: the title says what is there now
		TitleSave = UnchangedSave::Peek(Delivery ? Delivery->GetLastDay() : 0);
		return;
	}

	// the title goes first: the morning is begun on the world's timers, and those stand still while it is up
	SetTitleOpen(false);
	if (!Delivery->ApplySave(Data, UUnchangedDeliverySubsystem::GetPlayerId(this)))
	{
		TitleSave.Found = UnchangedSave::EFound::NotForThisBuild;
		SetTitleOpen(true);
		return;
	}
	bRunBegun = true;
	SavedStamp = Delivery->GetSaveStamp();
}

void AUnchangedPlayerController::NewRunFromTitle()
{
	if (!bTitleOpen)
	{
		return;
	}
	UnchangedSave::Delete();
	TitleSave = UnchangedSave::FPeek();
	SetTitleOpen(false);
	BeginFirstDay();
}

void AUnchangedPlayerController::ReturnToTitle()
{
	SaveNow();
	// the level is opened again, and it opens on its title
	bRunBegun = false;
	RestartLevel();
}

void AUnchangedPlayerController::SaveNow()
{
	UUnchangedDeliverySubsystem* Delivery = GetWorld() ? GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
	if (!bRunBegun || !Delivery || !IsLocalController() || !UnchangedSave::IsKept())
	{
		return;
	}
	UnchangedSave::Write(Delivery->MakeSave(UUnchangedDeliverySubsystem::GetPlayerId(this)));
	SavedStamp = Delivery->GetSaveStamp();
}

void AUnchangedPlayerController::LoadNow()
{
	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	FUnchangedSaveData Data;
	if (!Delivery || !UnchangedSave::Read(Data))
	{
		UE_LOG(LogProjectUnchanged, Warning, TEXT("Save: nothing to load"));
		return;
	}
	SetTitleOpen(false);
	if (Delivery->ApplySave(Data, UUnchangedDeliverySubsystem::GetPlayerId(this)))
	{
		bRunBegun = true;
		SavedStamp = Delivery->GetSaveStamp();
	}
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GUnchangedSaveCommand(
	TEXT("Unchanged.Save"), TEXT("Unchanged.Save: writes the save file now"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (AUnchangedPlayerController* PC = World ? Cast<AUnchangedPlayerController>(World->GetFirstPlayerController()) : nullptr)
		{
			PC->SaveNow();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GUnchangedLoadCommand(
	TEXT("Unchanged.Load"), TEXT("Unchanged.Load: reads the save file and begins its day at the lobby"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (AUnchangedPlayerController* PC = World ? Cast<AUnchangedPlayerController>(World->GetFirstPlayerController()) : nullptr)
		{
			PC->LoadNow();
		}
	}));
#endif

void AUnchangedPlayerController::TickAutosave()
{
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (bRunBegun && Delivery && Delivery->GetSaveStamp() != SavedStamp)
	{
		SaveNow();
	}
}

void AUnchangedPlayerController::ShowIntro()
{
	HandleMessage(UUnchangedDeliverySubsystem::GetPlayerId(this), EUnchangedSpeaker::Company,
		FText::Format(NSLOCTEXT("Unchanged", "IntroTeam", "탐사 {0}조 배정.\n1일차. 먼저 1층 관리실에서 세대 대장을 읽고 촬영하십시오.\n근무 수칙과 오늘 할 일은 태블릿(Tab)에서 확인하십시오."), FText::AsNumber(UnchangedTeams::PlayerTeam)));
}

void AUnchangedPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// whatever was learned in the last few seconds, before the level goes
	SaveNow();
	bRunBegun = false;

	if (UWorld* World = GetWorld())
	{
		if (UUnchangedDeliverySubsystem* Delivery = World->GetSubsystem<UUnchangedDeliverySubsystem>())
		{
			Delivery->OnMessage.Remove(MessageHandle);
			Delivery->OnStateChanged.Remove(StateHandle);
			Delivery->OnDayStarted.Remove(DayHandle);
		}
	}

	if (HudContainer.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(HudContainer.ToSharedRef());
	}
	HudContainer.Reset();
	Hud.Reset();

	if (IsLocalPlayerController())
	{
		UnchangedSettings::LeavePlay();
	}

	Super::EndPlay(EndPlayReason);
}

void AUnchangedPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		for (UInputMappingContext* Context : DefaultMappingContexts)
		{
			Subsystem->AddMappingContext(Context, 0);
		}
	}

	// One Input Action per thing the player does, made here instead of as assets: nothing about them needs an editor,
	// and a key-settings screen can remap them through InteractionContext later.
	struct FBinding
	{
		const TCHAR* Name;
		TArray<FKey> Keys;
		void (AUnchangedPlayerController::*Handler)();
	};
	const FBinding Bindings[] =
	{
		{ TEXT("IA_Primary"), { EKeys::E }, &AUnchangedPlayerController::OnPrimary },
		{ TEXT("IA_Waybill"), { EKeys::G }, &AUnchangedPlayerController::OnWaybill },
		{ TEXT("IA_Knock"), { EKeys::R }, &AUnchangedPlayerController::OnKnock },
		{ TEXT("IA_Place"), { EKeys::F }, &AUnchangedPlayerController::OnPlace },
		{ TEXT("IA_Camera"), { EKeys::C }, &AUnchangedPlayerController::OnToggleCamera },
		{ TEXT("IA_Shutter"), { EKeys::LeftMouseButton }, &AUnchangedPlayerController::OnShutter },
		{ TEXT("IA_Tablet"), { EKeys::Tab }, &AUnchangedPlayerController::OnToggleTablet },
		{ TEXT("IA_EvidenceFullscreen"), { EKeys::V }, &AUnchangedPlayerController::OnToggleEvidenceFullscreen },
		{ TEXT("IA_Page1"), { EKeys::One }, &AUnchangedPlayerController::OnPage1 },
		{ TEXT("IA_Page2"), { EKeys::Two }, &AUnchangedPlayerController::OnPage2 },
		{ TEXT("IA_Page3"), { EKeys::Three }, &AUnchangedPlayerController::OnPage3 },
		{ TEXT("IA_Page4"), { EKeys::Four }, &AUnchangedPlayerController::OnPage4 },
		{ TEXT("IA_Page5"), { EKeys::Five }, &AUnchangedPlayerController::OnPage5 },
		{ TEXT("IA_Page6"), { EKeys::Six }, &AUnchangedPlayerController::OnPage6 },
		// Escape is taken by the editor to stop PIE, so M opens the menu there too
		{ TEXT("IA_Menu"), { EKeys::Escape, EKeys::M }, &AUnchangedPlayerController::OnToggleMenu },
		// the hint warning's default button; a text box that has the keyboard takes Enter before this does
		{ TEXT("IA_Confirm"), { EKeys::Enter }, &AUnchangedPlayerController::OnConfirm },
	};
	// the menu stops the game, so its own keys have to go on working while it stands still
	const auto WorksWhilePaused = [](void (AUnchangedPlayerController::*Handler)())
	{
		// the tablet and the reader stop it too: what opens and closes them, and the tablet's pages, go on working
		return Handler == &AUnchangedPlayerController::OnToggleMenu || Handler == &AUnchangedPlayerController::OnConfirm
			|| Handler == &AUnchangedPlayerController::OnToggleTablet || Handler == &AUnchangedPlayerController::OnWaybill
			|| Handler == &AUnchangedPlayerController::OnToggleEvidenceFullscreen
			|| Handler == &AUnchangedPlayerController::OnPrimary
			|| Handler == &AUnchangedPlayerController::OnPage1 || Handler == &AUnchangedPlayerController::OnPage2
			|| Handler == &AUnchangedPlayerController::OnPage3 || Handler == &AUnchangedPlayerController::OnPage4
			|| Handler == &AUnchangedPlayerController::OnPage5 || Handler == &AUnchangedPlayerController::OnPage6;
	};

	UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(InputComponent);
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!Enhanced || !Subsystem)
	{
		// the project's input classes were changed away from Enhanced Input: plain keys still work
		for (const FBinding& Binding : Bindings)
		{
			for (const FKey& Key : Binding.Keys)
			{
				InputComponent->BindKey(Key, IE_Pressed, this, Binding.Handler).bExecuteWhenPaused = WorksWhilePaused(Binding.Handler);
			}
		}
		return;
	}

	InteractionContext = NewObject<UInputMappingContext>(this, TEXT("IMC_UnchangedInteraction"));
	for (const FBinding& Binding : Bindings)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Binding.Name);
		// the template's contexts sit at the same priority; none of them may swallow these keys, nor these theirs
		Action->bConsumeInput = false;
		// the menu key has to close the menu again while the game stands still
		Action->bTriggerWhenPaused = WorksWhilePaused(Binding.Handler);
		for (const FKey& Key : Binding.Keys)
		{
			InteractionContext->MapKey(Action, Key);
		}
		// Started is the press itself; Triggered would repeat every frame the key is held
		Enhanced->BindAction(Action, ETriggerEvent::Started, this, Binding.Handler);
	}
	Subsystem->AddMappingContext(InteractionContext, 0);
}

bool AUnchangedPlayerController::IsTabletScreenReady() const
{
	const auto* Tablet = GetPawn() ? GetPawn()->FindComponentByClass<UFieldAgentTabletComponent>() : nullptr;
	return bTabletOpen && (!Tablet || Tablet->IsReady());
}

void AUnchangedPlayerController::SetTabletOpen(bool bOpen)
{
	if (bOpen && (IsDayFading() || bTitleOpen))
	{
		return;
	}

	bTabletOpen = bOpen;
	if (auto* Tablet = GetPawn() ? GetPawn()->FindComponentByClass<UFieldAgentTabletComponent>() : nullptr) Tablet->SetRaised(bOpen);
	if (bOpen)
	{
		OpenDocumentId = NAME_None;
	OpenWaybillId = NAME_None;
		bMenuOpen = false;
		if (TabletPage == ETabletPage::Messages) UnreadCount = 0;
		if (Hud.IsValid())
		{
			Hud->FollowCurrentFloor();
		}
	}
	RefreshInputMode();
}

void AUnchangedPlayerController::SetMenuOpen(bool bOpen)
{
	if (bOpen && (IsDayFading() || bTitleOpen))
	{
		return;
	}

	// Escape closes the reader first
	if (bOpen && IsDocumentOpen())
	{
		CloseDocument();
		return;
	}

	if (bOpen && bTabletOpen && Hud.IsValid() && Hud->CloseEvidenceMap()) return;

	// Escape closes an open tablet before it opens the menu
	if (bOpen && bTabletOpen)
	{
		SetTabletOpen(false);
		return;
	}

	bMenuOpen = bOpen;
	RefreshInputMode();
}

void AUnchangedPlayerController::OnToggleMenu()
{
	// on the title Esc only steps back out of what stands on it; the title itself is left by its own buttons
	if (bTitleOpen)
	{
		if (Hud.IsValid() && !Hud->StepBackFromAsk())
		{
			Hud->StepBackFromSettings();
		}
		return;
	}
	if (bMenuOpen && Hud.IsValid() && (Hud->StepBackFromAsk() || Hud->StepBackFromHints() || Hud->StepBackFromSettings()))
	{
		return;
	}
	SetMenuOpen(!bMenuOpen);
}

void AUnchangedPlayerController::AddYawInput(float Val)
{
	if (bLookFromBotOnly) return;
	Super::AddYawInput(Val * UnchangedSettings::GetLookScale());
}

void AUnchangedPlayerController::AddPitchInput(float Val)
{
	if (bLookFromBotOnly) return;
	Super::AddPitchInput(Val * UnchangedSettings::GetLookScale());
}

void AUnchangedPlayerController::OnToggleEvidenceFullscreen()
{
	if (IsTabletScreenReady() && !bMenuOpen && TabletPage == ETabletPage::Records && Hud.IsValid() && !Hud->GetFocusedTextEntry().IsValid())
	{
		Hud->ToggleEvidenceFullscreen();
	}
}

void AUnchangedPlayerController::OnConfirm()
{
	if (bMenuOpen && Hud.IsValid())
	{
		Hud->ConfirmHintDefault();
	}
}

void AUnchangedPlayerController::RevealHint(FName HintId)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->RevealHint(UUnchangedDeliverySubsystem::GetPlayerId(this), HintId);
	}
}

void AUnchangedPlayerController::DeleteNotebookEntry(int32 Number)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->DeleteNotebookEntry(UUnchangedDeliverySubsystem::GetPlayerId(this), Number);
	}
}

void AUnchangedPlayerController::SetRuleKept(FName FloorId, const FString& Text, const FString& Source, bool bKeep)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->SetRuleKept(UUnchangedDeliverySubsystem::GetPlayerId(this), FloorId, Text, Source, bKeep);
	}
}

void AUnchangedPlayerController::SetEvidenceOrder(FName FloorId, const TArray<FString>& Keys)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->SetEvidenceOrder(UUnchangedDeliverySubsystem::GetPlayerId(this), FloorId, Keys);
	}
}

void AUnchangedPlayerController::SetNotebookStruck(int32 Number, bool bStruck)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->SetNotebookStruck(UUnchangedDeliverySubsystem::GetPlayerId(this), Number, bStruck);
	}
}

void AUnchangedPlayerController::WriteHypothesis(const FUnchangedHypothesis& Hypothesis)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->WriteHypothesis(UUnchangedDeliverySubsystem::GetPlayerId(this), Hypothesis);
	}
}

void AUnchangedPlayerController::OpenDocument(FName EvidenceId)
{
	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery || !Delivery->FindEvidence(EvidenceId))
	{
		return;
	}

	Delivery->ReadNotice(UUnchangedDeliverySubsystem::GetPlayerId(this), EvidenceId);
	OpenWaybillId = NAME_None;
	bWaybillFromTablet = false;
	OpenDocumentId = EvidenceId;
	bTabletOpen = false;
	bMenuOpen = false;
	RefreshInputMode();
}

void AUnchangedPlayerController::CloseDocument()
{
	const bool BackToTablet = IsWaybillOpen() && bWaybillFromTablet;
	bWaybillFromTablet = false;
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>(); Delivery && !OpenDocumentId.IsNone())
	{
		Delivery->NoteDocumentClosed(UUnchangedDeliverySubsystem::GetPlayerId(this), OpenDocumentId);
	}
	OpenDocumentId = NAME_None;
	OpenWaybillId = NAME_None;
	if(BackToTablet){SetTabletOpen(true);return;}
	RefreshInputMode();
}

void AUnchangedPlayerController::OnPrimary()
{
	if (IsDocumentOpen())
	{
		CloseDocument();
		return;
	}
	// E closes a paper while the game stands still; it does nothing else then
	if (IsPaused())
	{
		return;
	}
	Interact(EUnchangedInput::Primary);
}

float AUnchangedPlayerController::GetRaisedCameraFOV() const
{
	if (GetCurrentFloorNumber() != 9 || !bDeliveryCameraWide) return CameraFOV;
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	const float Aspect = Height > 0 ? float(Width) / float(Height) : 16.0f / 9.0f;
	// 48 degrees up and down from the middle: from a metre off, a camera held level or anywhere down to the
	// door's foot has the number and the box in it. At 42 only an aim at the door's middle does
	return FMath::Clamp(FMath::RadiansToDegrees(2.0f * FMath::Atan(Aspect * FMath::Tan(FMath::DegreesToRadians(48.0f)))), 110.0f, 130.0f);
}

void AUnchangedPlayerController::SetCameraRaised(bool bRaised)
{
	if (bRaised && (bTabletOpen || bMenuOpen || bTitleOpen || IsDocumentOpen() || IsDayFading()))
	{
		return;
	}

	if (bRaised && !bCameraRaised)
	{
		CameraRaisedTime = GetWorld()->GetTimeSeconds();
	}
	bCameraRaised = bRaised;
	if (PlayerCameraManager)
	{
		if (bRaised)
		{
			// The narrow corridor must allow both a low parcel and a high number in the same photo.
			const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
			bDeliveryCameraWide = Delivery && GetCurrentFloorNumber() == 9
				&& !Delivery->GetFloor9PhotoOwed(UUnchangedDeliverySubsystem::GetPlayerId(this)).IsNone();
			AppliedCameraFOV = GetRaisedCameraFOV();
			PlayerCameraManager->SetFOV(AppliedCameraFOV);
		}
		else
		{
			PlayerCameraManager->UnlockFOV();
			AppliedCameraFOV = 0.0f;
			bDeliveryCameraWide = false;
		}
	}
	PhotoSubject.Reset();
}

void AUnchangedPlayerController::OnShutter()
{
	if (!bCameraRaised || GetWorld()->GetTimeSeconds() - LastShutterTime < ShutterCooldown)
	{
		return;
	}
	LastShutterTime = GetWorld()->GetTimeSeconds();
	Reactions->PlayShutter();
	// The camera may have moved since the previous tick; judge the actual shutter frame.
	UpdatePhotoSubject();

	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery)
	{
		return;
	}

	// the shutter is heard whatever it was pointed at
	Delivery->NotePhotoTaken(UUnchangedDeliverySubsystem::GetPlayerId(this));

	if (AUnchangedInteractable* Subject = PhotoSubject.Get())
	{
		Subject->OnPhotographed(this);
	}
	else
	{
		Delivery->RecordPhoto(UUnchangedDeliverySubsystem::GetPlayerId(this), FName(*FString::Printf(TEXT("F%d"), GetCurrentFloorNumber())), TEXT("nothing"));
	}
}

void AUnchangedPlayerController::UpdateCameraLook()
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}

	const float Burst = SUnchangedCameraStatic::GetBurst(this);
	TInlineComponentArray<UCameraComponent*> Cameras(MyPawn);
	for (UCameraComponent* Camera : Cameras)
	{
		FPostProcessSettings& Look = Camera->PostProcessSettings;
		Look.bOverride_FilmGrainIntensity = bCameraRaised;
		Look.bOverride_SceneFringeIntensity = bCameraRaised;
		Look.bOverride_ChromaticAberrationStartOffset = bCameraRaised;
		Look.FilmGrainIntensity = 0.45f + 0.55f * Burst;
		// the colours part at the edges all the time, and across the whole picture while the static lasts
		Look.SceneFringeIntensity = 1.2f + 6.0f * Burst;
		Look.ChromaticAberrationStartOffset = FMath::Lerp(0.35f, 0.0f, Burst);
	}
}

void AUnchangedPlayerController::UpdatePhotoSubject()
{
	PhotoSubject.Reset();
	if (!bCameraRaised || !GetPawn())
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector Forward = ViewRotation.Vector();
	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	const FName OwedDoor = Delivery ? Delivery->GetFloor9PhotoOwed(UUnchangedDeliverySubsystem::GetPlayerId(this)) : NAME_None;
	AUnchangedDeliveryDoor* FramedDelivery = nullptr;

	// generous framing: anything near the centre of the frame and not hidden behind a wall counts
	float BestAngle = PhotoMaxAngle;
	for (TActorIterator<AUnchangedInteractable> It(GetWorld()); It; ++It)
	{
		AUnchangedInteractable* Candidate = *It;
		if (!Candidate->CanBePhotographed())
		{
			continue;
		}
		if (AUnchangedDeliveryDoor* Door = Cast<AUnchangedDeliveryDoor>(Candidate); Door && Door->DoorId == OwedDoor)
		{
			if (Door->IsDeliveryPhotoFramed(this)) FramedDelivery = Door;
			// Do not accept the door centre alone when the parcel or number is off screen.
			continue;
		}

		const FVector Point = Candidate->GetPhotoPoint();
		const FVector ToPoint = Point - ViewLocation;
		const float Distance = ToPoint.Size();
		if (Distance > PhotoMaxDistance || Distance < KINDA_SMALL_NUMBER)
		{
			continue;
		}

		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Forward, ToPoint / Distance)));
		if (Angle >= BestAngle)
		{
			continue;
		}

		FCollisionQueryParams Params(SCENE_QUERY_STAT(UnchangedPhoto), false, GetPawn());
		FHitResult Hit;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, Point, ECC_Visibility, Params) && Hit.GetActor() != Candidate;
		if (!bBlocked)
		{
			BestAngle = Angle;
			PhotoSubject = Candidate;
		}
	}
	if (FramedDelivery) PhotoSubject = FramedDelivery;
}

void AUnchangedPlayerController::ShowPage(ETabletPage Page)
{
	// page keys only act while the tablet is open
	if (bTabletOpen)
	{
		TabletPage = Page;
		if (Page == ETabletPage::Messages) UnreadCount = 0;
	}
}

void AUnchangedPlayerController::OpenControlsFromMenu()
{
	TabletPage = ETabletPage::Controls;
	SetTabletOpen(true);
}

void AUnchangedPlayerController::RetryDayAfterFailure()
{
	// a fired handle still reads as valid; clear it so the next last flower sets a new one
	RestartTimer.Invalidate();
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->RetryDay(UUnchangedDeliverySubsystem::GetPlayerId(this));
	}
}

void AUnchangedPlayerController::QuitFromMenu()
{
	SaveNow();
	ConsoleCommand(TEXT("quit"));
}

void AUnchangedPlayerController::RefreshInputMode()
{
	const bool bWindowOpen = bTabletOpen || bMenuOpen || bTitleOpen || IsDocumentOpen();

	// the menu stops the building's clocks, and so do the title, the settings, the tablet and a paper being read: what is
	// read and worked out is read and worked out with the floor standing still. The bot's runs keep the clocks going, as
	// they wait on them with the tablet or a paper up
	const bool bSettings = Hud.IsValid() && Hud->IsSettingsOpen();
	const bool bReadingStill = (bTabletOpen || IsDocumentOpen()) && !UUnchangedAutoPlay::IsRequested();
	const bool bStill = bMenuOpen || bSettings || (bTitleOpen && bTitleSettled) || bReadingStill;
	if (IsPaused() != bStill)
	{
		SetPause(bStill);
	}

	// windows and the camera never share the screen
	if (bWindowOpen && bCameraRaised)
	{
		SetCameraRaised(false);
	}

	// SetIgnoreLookInput stacks, so only touch it when the state really changes
	if (bWindowOpen != bLookBlockedByWindow)
	{
		bLookBlockedByWindow = bWindowOpen;
		SetIgnoreLookInput(bWindowOpen);
	}

	SetShowMouseCursor(bWindowOpen);

	const TSharedPtr<SWidget> TextEntry = Hud.IsValid() ? Hud->GetFocusedTextEntry() : nullptr;
	if (bWindowOpen && TextEntry.IsValid())
	{
		// the game must not see keys while the player writes; Enter or Esc in the box gives them back
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TextEntry);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(Mode);
	}
	else if (bWindowOpen)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

int32 AUnchangedPlayerController::GetCurrentFloorNumber() const
{
	// the capsule centre stands about 90 above the floor it is on
	const APawn* MyPawn = GetPawn();
	return MyPawn ? 1 + FMath::RoundToInt32((MyPawn->GetActorLocation().Z - 90.0f) / AUnchangedVilla::StoreyHeight) : 1;
}

void AUnchangedPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	// Also handles document, title and day transitions which clear the UI directly.
	// Only the owning controller drives input state; remote server controllers
	// must not overwrite the component state received through ServerSetRaised.
	if (IsLocalController())
		if (auto* Tablet = GetPawn() ? GetPawn()->FindComponentByClass<UFieldAgentTabletComponent>() : nullptr) Tablet->SetRaised(bTabletOpen);
	// the tasks page lists the waybills: open, they have been read (floor 9's rule 7). Come onto it with a box in hand
	// (by G or by Tab), the page goes to today's waybills, once; scrolled away after that, it stays where it was put
	const bool bOnTasks = bTabletOpen && GetTabletPage() == ETabletPage::Tasks;
	const bool bCameOntoTasks = bOnTasks && !bWasOnTasks;
	bWasOnTasks = bOnTasks;
	if (bOnTasks)
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
		{
			if (bCameOntoTasks && Hud.IsValid() && Delivery->CountCarried(UUnchangedDeliverySubsystem::GetPlayerId(this)) > 0)
			{
				Hud->RequestWaybillFocus();
			}
			Delivery->NoteWaybillsRead(UUnchangedDeliverySubsystem::GetPlayerId(this));
		}
	}
	if (bCameraRaised && PlayerCameraManager)
	{
		const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
		if (GetCurrentFloorNumber() != 9) bDeliveryCameraWide = false;
		else if (Delivery && !Delivery->GetFloor9PhotoOwed(UUnchangedDeliverySubsystem::GetPlayerId(this)).IsNone()) bDeliveryCameraWide = true;
		const float DesiredFOV = GetRaisedCameraFOV();
		if (!FMath::IsNearlyEqual(DesiredFOV, AppliedCameraFOV, 0.1f))
		{
			AppliedCameraFOV = DesiredFOV;
			PlayerCameraManager->SetFOV(DesiredFOV);
		}
	}

	UpdateFocus();
	UpdatePhotoSubject();
	UpdateCameraLook();

	// text boxes take focus by click, so follow them here
	const bool bNowTyping = Hud.IsValid() && Hud->GetFocusedTextEntry().IsValid();
	if (bNowTyping != bTyping)
	{
		bTyping = bNowTyping;
		RefreshInputMode();
	}
}

void AUnchangedPlayerController::UpdateFocus()
{
	Focused.Reset();

	APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewLocation, ViewRotation);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(UnchangedInteract), false, MyPawn);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * (InteractDistance + 65.0f), ECC_Visibility, Params))
	{
		AUnchangedInteractable* Target = Cast<AUnchangedInteractable>(Hit.GetActor());
		// The shelf's aim (AUnchangedDeliveryDoor::ShelfAim) is a box round the shelf and what lies on it. A flower lying
		// there is aimed at for itself: looked through the shelf's box, the flower behind it takes the aim
		if (const auto* Door = Cast<AUnchangedDeliveryDoor>(Target); Door && Door->IsShelfAim(Hit.GetComponent()))
		{
			FCollisionQueryParams Through(Params);
			Through.AddIgnoredActor(Door);
			FHitResult Behind;
			if (GetWorld()->LineTraceSingleByChannel(Behind, ViewLocation, ViewLocation + ViewRotation.Vector() * (InteractDistance + 65.0f), ECC_Visibility, Through))
			{
				AUnchangedInteractable* Flower = Cast<AUnchangedShelfFlower>(Behind.GetActor());
				if (Flower && Flower->IsInteractable() && Behind.Distance <= InteractDistance)
				{
					Target = Flower;
				}
			}
		}
		const auto* Button = Cast<AUnchangedElevatorButton>(Target);
		if (Target && Target->IsInteractable() && (Hit.Distance <= InteractDistance || (Button && Button->IsLobbyCall())))
		{
			Focused = Target;
		}
	}
}

void AUnchangedPlayerController::Interact(EUnchangedInput Input)
{
	if (bTabletOpen || bMenuOpen || bTitleOpen || IsDocumentOpen() || IsDayFading())
	{
		return;
	}

	if (AUnchangedInteractable* Target = Focused.Get())
	{
		Target->Interact(Input, this);
	}
}

namespace
{
	// A footstep, a knock from inside, the lights going out: the sound and the picture say these, and a line of text
	// saying them again is the game explaining itself. Captions put the line back for whoever plays without sound.
	// The settings screen turns this on and off, and keeps it (UnchangedSettings)
	TAutoConsoleVariable<int32> CVarCaptions(TEXT("Unchanged.Captions"), 0, TEXT("1 = also write out what is only heard or seen (a knock from inside, footsteps, the lights)"));

	bool IsOnScreen(EUnchangedSpeaker Speaker)
	{
		// what the worker sent is not news to them
		if (Speaker == EUnchangedSpeaker::Reply || Speaker == EUnchangedSpeaker::ReplyUnsent)
		{
			return false;
		}
		return Speaker != EUnchangedSpeaker::Heard || CVarCaptions.GetValueOnGameThread() != 0;
	}
}

bool AUnchangedPlayerController::GetLatestMessage(bool bFelt, EUnchangedSpeaker& OutSpeaker, FText& OutText) const
{
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;

	// Skip hidden captions so they do not replace a visible notification.
	for (int32 i = Messages.Num() - 1; i >= 0 && Now - Messages[i].ShownAt < MessageLifetime; --i)
	{
		const bool bThisFelt = Messages[i].Speaker == EUnchangedSpeaker::Field || Messages[i].Speaker == EUnchangedSpeaker::Heard;
		if (bThisFelt == bFelt && IsOnScreen(Messages[i].Speaker))
		{
			OutSpeaker = Messages[i].Speaker;
			OutText = Messages[i].Text;
			return true;
		}
	}
	return false;
}

FText AUnchangedPlayerController::GetMessageLog(int32 MaxCount) const
{
	TArray<FString> Lines;
	for (int32 i = Messages.Num() - 1; i >= 0 && Lines.Num() < MaxCount; --i)
	{
		const int32 Seconds = FMath::FloorToInt32(Messages[i].Time);
		Lines.Add(FString::Printf(TEXT("%02d:%02d  %s\n%s"), Seconds / 60, Seconds % 60, GetSpeakerLabel(Messages[i].Speaker), *Messages[i].Text.ToString()));
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n\n")));
}

void AUnchangedPlayerController::HandleMessage(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message)
{
	if (PlayerId != UUnchangedDeliverySubsystem::GetPlayerId(this))
	{
		return;
	}

	const FTimedMessage Entry{ Speaker, Message, GetWorld()->GetTimeSeconds(), GetWorld()->GetRealTimeSeconds() };
	Messages.Add(Entry);
	const bool bIncoming = Speaker == EUnchangedSpeaker::Company || Speaker == EUnchangedSpeaker::HeadOffice;
	const bool bReply = Speaker == EUnchangedSpeaker::Reply || Speaker == EUnchangedSpeaker::ReplyUnsent;
	if (bIncoming || bReply)
	{
		Conversation.Add(Entry);
		if (Conversation.Num() > 40)
		{
			Conversation.RemoveAt(0);
		}
		++ConversationRevision;
		if (bIncoming && (!bTabletOpen || TabletPage != ETabletPage::Messages))
		{
			++UnreadCount;
		}
	}
	if (Messages.Num() > 60)
	{
		Messages.RemoveAt(0);
	}
}

void AUnchangedPlayerController::HandleStateChanged()
{
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery)
	{
		return;
	}

	switch (Delivery->GetStage())
	{
	case EUnchangedStage::Exited:
		if (APawn* MyPawn = GetPawn())
		{
			MyPawn->DisableInput(this);
		}
		SetIgnoreLookInput(true);
		// the ending's record is shown for a while, and then the title again. A bot run ends on its own
		if (!EndingTimer.IsValid() && !UUnchangedAutoPlay::IsRequested())
		{
			GetWorldTimerManager().SetTimer(EndingTimer, this, &AUnchangedPlayerController::ReturnToTitle, EndingSeconds, false);
		}
		break;

	case EUnchangedStage::Failed:
		// the same day again from the lobby, not the whole game (기획 §5 꽃과 괴이)
		if (!RestartTimer.IsValid())
		{
			GetWorldTimerManager().SetTimer(RestartTimer, this, &AUnchangedPlayerController::RetryDayAfterFailure, 4.0f, false);
		}
		break;

	default:
		break;
	}
}

void AUnchangedPlayerController::HandleDayStarted(const FString& PlayerId, int32 NewDay)
{
	if (PlayerId != UUnchangedDeliverySubsystem::GetPlayerId(this))
	{
		return;
	}

	// nothing stays open across the night
	bTabletOpen = false;
	bMenuOpen = false;
	OpenDocumentId = NAME_None;
	OpenWaybillId = NAME_None;
	SetCameraRaised(false);
	RefreshInputMode();

	// look and move both stack, so they are released exactly once in FinishDayFade
	if (DayFadeStart < 0.0)
	{
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
	}

	DayFadeStart = GetWorld()->GetTimeSeconds();
	FadeNewDay = NewDay;

	// on no floor until the black screen has put them in the lobby
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->SetInTransit(PlayerId, true);
	}

	// a new morning is what a save begins from
	SaveNow();

	GetWorldTimerManager().SetTimer(DayMoveTimer, this, &AUnchangedPlayerController::MoveToDayStart, DayFadeOutSeconds, false);
	GetWorldTimerManager().SetTimer(DayEndTimer, this, &AUnchangedPlayerController::FinishDayFade, DayFadeOutSeconds + DayTitleSeconds + DayFadeInSeconds, false);
}

void AUnchangedPlayerController::MoveToDayStart()
{
	// whatever happens below, the transit ends here: a player never stays off every floor
	ON_SCOPE_EXIT
	{
		if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
		{
			Delivery->SetInTransit(UUnchangedDeliverySubsystem::GetPlayerId(this), false);
		}
	};

	APawn* MyPawn = GetPawn();
	AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	AActor* Start = GameMode ? GameMode->FindPlayerStart(this) : nullptr;
	if (!MyPawn || !Start)
	{
		return;
	}

	const FRotator StartRotation(0.0f, Start->GetActorRotation().Yaw, 0.0f);
	MyPawn->TeleportTo(Start->GetActorLocation(), StartRotation);
	SetControlRotation(StartRotation);
}

void AUnchangedPlayerController::FinishDayFade()
{
	if (DayFadeStart < 0.0)
	{
		return;
	}

	DayFadeStart = -1.0;
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
}

float AUnchangedPlayerController::GetDayFadeAlpha() const
{
	if (DayFadeStart < 0.0 || !GetWorld())
	{
		return 0.0f;
	}

	const float T = GetWorld()->GetTimeSeconds() - DayFadeStart;
	if (T < DayFadeOutSeconds)
	{
		return FMath::Max(0.01f, T / DayFadeOutSeconds);
	}
	if (T < DayFadeOutSeconds + DayTitleSeconds)
	{
		return 1.0f;
	}

	// stays above zero until FinishDayFade so input is never released early
	return FMath::Max(0.01f, 1.0f - (T - DayFadeOutSeconds - DayTitleSeconds) / DayFadeInSeconds);
}

FText AUnchangedPlayerController::GetDayFadeText() const
{
	return FText::Format(NSLOCTEXT("Unchanged", "DayFade", "{0}일차 업무 종료\n\n\n{1}일차"), FadeNewDay - 1, FadeNewDay);
}

// No key for this: the game is played in first person. Autoplay uses it for its shots of the worker
void AUnchangedPlayerController::OnCycleCharacterView()
{
 // not over the title or while the screen is black between two days either
 if(bTabletOpen || bMenuOpen || bTitleOpen || IsDayFading() || IsDocumentOpen()) return;
 if(APawn* ControlledPawn=GetPawn())
  if(auto* Appearance=ControlledPawn->FindComponentByClass<UFieldAgentAppearanceComponent>()) Appearance->CycleView();
}

void AUnchangedPlayerController::OnWaybill()
{
	if (bMenuOpen || bTitleOpen || IsDayFading() || IsDocumentOpen())
	{
		return;
	}
	// G again puts the tablet down
	if (bTabletOpen && TabletPage == ETabletPage::Tasks)
	{
		SetTabletOpen(false);
		return;
	}
	TabletPage = ETabletPage::Tasks;
	SetTabletOpen(true);
	if (Hud.IsValid())
	{
		Hud->RequestWaybillFocus();
	}
}
