// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaTitle.h"
#include "AetheriaGameInstance.h"
#include "AetheriaUI.h"
#include "Aetheria.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "CineCameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/PanelWidget.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"

using namespace AetheriaUI;

namespace AetheriaTitleUI
{
	const FName CommandLevel = TEXT("L_Command");

	const TCHAR* QualityNames[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic") };
	const TCHAR* CustomQuality = TEXT("Custom");
	const TCHAR* WindowModeNames[] = { TEXT("Fullscreen"), TEXT("Windowed Fullscreen"), TEXT("Windowed") };

	/** A label on the left, the control on the right */
	UHorizontalBox* MakeRow(UWidgetTree* Tree, FName Name, const FString& Label, UWidget* Control)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), Name);
		UTextBlock* Text = MakeText(Tree, NAME_None, Label, 15, TextColor);
		Text->SetMinDesiredWidth(220.0f);
		AddToRow(Row, Text, FMargin(0.0f, 0.0f, 16.0f, 0.0f));
		AddToRow(Row, Control, FMargin(0.0f), true);
		return Row;
	}

	void SetLetterSpacing(UTextBlock* Text, int32 Spacing)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.LetterSpacing = Spacing;
		Text->SetFont(Font);
	}

	void Show(UWidget* Widget, bool bShown)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
	}
}

// ---- Game mode ----

AAetheriaTitleGameMode::AAetheriaTitleGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AAetheriaTitleController::StaticClass();
	TitleAmbience = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Aetheria/Audio/A_Bridge_Hum.A_Bridge_Hum")));
}

// ---- Controller ----

AAetheriaTitleController::AAetheriaTitleController()
{
	bShowMouseCursor = true;
	TitleMenuClass = TSoftClassPtr<UAetheriaTitleMenu>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_TitleMenu.WBP_TitleMenu_C")));
	SettingsMenuClass = TSoftClassPtr<UAetheriaSettingsMenu>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_SettingsMenu.WBP_SettingsMenu_C")));
}

void AAetheriaTitleController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	if (UAetheriaGameInstance* GI = Cast<UAetheriaGameInstance>(GetGameInstance()))
	{
		GI->ApplyAudioSettings();
	}
	if (const AAetheriaTitleGameMode* Mode = GetWorld()->GetAuthGameMode<AAetheriaTitleGameMode>())
	{
		if (USoundBase* Sound = Mode->TitleAmbience.LoadSynchronous())
		{
			Ambience = UGameplayStatics::SpawnSound2D(this, Sound, 0.5f);
		}
		if (USoundBase* Sound = Mode->TitleMusic.LoadSynchronous())
		{
			Music = UGameplayStatics::SpawnSound2D(this, Sound, 1.0f);
			if (Music)
			{
				Music->FadeIn(3.0f);
			}
		}
	}
	ShowTitleMenu();
}

void AAetheriaTitleController::ShowTitleMenu()
{
	UWidgetLayoutLibrary::RemoveAllWidgets(this);
	UClass* Class = TitleMenuClass.LoadSynchronous();
	UAetheriaTitleMenu* Menu = Class ? CreateWidget<UAetheriaTitleMenu>(this, Class) : nullptr;
	if (!Menu)
	{
		UE_LOG(LogAetheria, Error, TEXT("Title menu class %s could not be created."), *TitleMenuClass.ToString());
		return;
	}
	Menu->AddToViewport();
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetWidgetToFocus(Menu->TakeWidget());
	SetInputMode(Mode);
}

void AAetheriaTitleController::ShowSettings()
{
	UWidgetLayoutLibrary::RemoveAllWidgets(this);
	UClass* Class = SettingsMenuClass.LoadSynchronous();
	UAetheriaSettingsMenu* Settings = Class ? CreateWidget<UAetheriaSettingsMenu>(this, Class) : nullptr;
	if (!Settings)
	{
		ShowTitleMenu();
		return;
	}
	Settings->OnClosed.AddUniqueDynamic(this, &AAetheriaTitleController::HandleSettingsClosed);
	Settings->AddToViewport();
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetWidgetToFocus(Settings->TakeWidget());
	SetInputMode(Mode);
}

void AAetheriaTitleController::HandleSettingsClosed()
{
	ShowTitleMenu();
}

// ---- Camera drift ----

AAetheriaCameraDrift::AAetheriaCameraDrift()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Camera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->CurrentFocalLength = 35.0f;
	Camera->CurrentAperture = 2.8f;
	Camera->FocusSettings.FocusMethod = ECameraFocusMethod::DoNotOverride;
}

void AAetheriaCameraDrift::BeginPlay()
{
	Super::BeginPlay();
	Angle = StartAngle;
	Place();
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetViewTargetWithBlend(this, 0.0f);
	}
}

void AAetheriaCameraDrift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Angle = FMath::Fmod(Angle + DegreesPerSecond * DeltaSeconds, 360.0f);
	Place();
}

void AAetheriaCameraDrift::Place()
{
	const float Rad = FMath::DegreesToRadians(Angle);
	const FVector Location = OrbitCentre + FVector(FMath::Cos(Rad) * Radius, FMath::Sin(Rad) * Radius, Height);
	const FVector Look = (OrbitCentre + LookAtOffset) - Location;
	SetActorLocationAndRotation(Location, Look.IsNearlyZero() ? FRotator::ZeroRotator : Look.Rotation());
}

// ---- Title menu ----

void UAetheriaTitleMenu::BuildDefaultLayout()
{
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	// a dark band down the left, under the menu, so it reads over any frame of the drift
	UBorder* Band = MakePanel(WidgetTree, TEXT("Band"), FLinearColor(0.0f, 0.01f, 0.02f, 0.55f), FMargin(0.0f));
	AddToCanvas(Canvas, Band, FAnchors(0.0f, 0.0f, 0.0f, 1.0f), FVector2D(0.0f, 0.0f), FMargin(0.0f, 0.0f, 620.0f, 0.0f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	AddToCanvas(Canvas, Column, FAnchors(0.0f, 0.5f), FVector2D(0.0f, 0.5f), FMargin(120.0f, 0.0f, 480.0f, 560.0f), true);

	UTextBlock* Title = MakeText(WidgetTree, TEXT("TitleText"), TEXT("AETHERIA"), 64, TextColor);
	AetheriaTitleUI::SetLetterSpacing(Title, 180);
	AddToBox(Column, Title, FMargin(0.0f));
	UTextBlock* Subtitle = MakeText(WidgetTree, TEXT("SubtitleText"), TEXT("BEYOND THE ARCH"), 18, Cyan);
	AetheriaTitleUI::SetLetterSpacing(Subtitle, 600);
	AddToBox(Column, Subtitle, FMargin(4.0f, 0.0f, 0.0f, 56.0f));

	NewGameButton = MakeButton(WidgetTree, TEXT("NewGameButton"), TEXT("NEW GAME"), 18);
	AddToBox(Column, NewGameButton, FMargin(0.0f, 4.0f));
	ContinueButton = MakeButton(WidgetTree, TEXT("ContinueButton"), TEXT("CONTINUE"), 18);
	AddToBox(Column, ContinueButton, FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	SaveSummaryText = MakeText(WidgetTree, TEXT("SaveSummaryText"), FString(), 13, Dim);
	AddToBox(Column, SaveSummaryText, FMargin(2.0f, 2.0f, 0.0f, 4.0f));
	SettingsButton = MakeButton(WidgetTree, TEXT("SettingsButton"), TEXT("SETTINGS"), 18);
	AddToBox(Column, SettingsButton, FMargin(0.0f, 4.0f));
	QuitButton = MakeButton(WidgetTree, TEXT("QuitButton"), TEXT("QUIT"), 18);
	AddToBox(Column, QuitButton, FMargin(0.0f, 4.0f));

	MessageText = MakeText(WidgetTree, TEXT("MessageText"), FString(), 14, Cyan, true);
	AddToBox(Column, MessageText, FMargin(0.0f, 16.0f, 0.0f, 0.0f));

	// the overwrite question, under the menu
	UBorder* Confirm = MakePanel(WidgetTree, TEXT("ConfirmPanel"), PanelBackground, FMargin(20.0f));
	ConfirmPanel = Confirm;
	UVerticalBox* ConfirmBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ConfirmBox"));
	Confirm->SetContent(ConfirmBox);
	AddToBox(ConfirmBox, MakeText(WidgetTree, TEXT("ConfirmText"),
		TEXT("Begin a new command? Your current campaign will be replaced once you reach the star map."), 15, TextColor, true));
	UHorizontalBox* ConfirmRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ConfirmRow"));
	ConfirmButton = MakeButton(WidgetTree, TEXT("ConfirmButton"), TEXT("BEGIN"), 15);
	CancelButton = MakeButton(WidgetTree, TEXT("CancelButton"), TEXT("CANCEL"), 15);
	AddToRow(ConfirmRow, ConfirmButton, FMargin(0.0f, 0.0f, 16.0f, 0.0f));
	AddToRow(ConfirmRow, CancelButton, FMargin(0.0f));
	AddToBox(ConfirmBox, ConfirmRow, FMargin(0.0f, 14.0f, 0.0f, 0.0f));
	AddToBox(Column, Confirm, FMargin(0.0f, 16.0f, 0.0f, 0.0f));
}

void UAetheriaTitleMenu::NativeConstruct()
{
	Super::NativeConstruct();
	bLeaving = false;

	if (NewGameButton) { NewGameButton->OnClicked.AddUniqueDynamic(this, &UAetheriaTitleMenu::HandleNewGame); }
	if (ContinueButton) { ContinueButton->OnClicked.AddUniqueDynamic(this, &UAetheriaTitleMenu::HandleContinue); }
	if (SettingsButton) { SettingsButton->OnClicked.AddUniqueDynamic(this, &UAetheriaTitleMenu::HandleSettings); }
	if (QuitButton) { QuitButton->OnClicked.AddUniqueDynamic(this, &UAetheriaTitleMenu::HandleQuit); }
	if (ConfirmButton) { ConfirmButton->OnClicked.AddUniqueDynamic(this, &UAetheriaTitleMenu::HandleConfirmNew); }
	if (CancelButton) { CancelButton->OnClicked.AddUniqueDynamic(this, &UAetheriaTitleMenu::HandleCancelNew); }
	for (UButton* Button : { NewGameButton.Get(), ContinueButton.Get(), SettingsButton.Get(), QuitButton.Get(), ConfirmButton.Get(), CancelButton.Get() })
	{
		if (Button)
		{
			Button->OnHovered.AddUniqueDynamic(this, &UAetheriaTitleMenu::HandleHovered);
		}
	}
	AetheriaTitleUI::Show(ConfirmPanel, false);

	const UAetheriaGameInstance* GI = GetAetheriaGameInstance();
	const UAetheriaSaveGame* Save = GI ? GI->PeekSave() : nullptr;
	if (ContinueButton)
	{
		ContinueButton->SetIsEnabled(Save != nullptr);
	}
	if (SaveSummaryText)
	{
		SaveSummaryText->SetText(Save
			? FText::FromString(FString::Printf(TEXT("%s · Act %s · %s"), *Save->CaptainName,
				*UAetheriaGameInstance::ActNumeral(Save->CurrentAct), *FName::NameToDisplayString(Save->CurrentNode.ToString(), false)))
			: FText::GetEmpty());
	}
	if (MessageText)
	{
		MessageText->SetText(GI && GI->HasSave() && !Save ? FText::FromString(TEXT("This save could not be read.")) : FText::GetEmpty());
	}
	SetDesiredFocusWidget(Save && ContinueButton ? ContinueButton.Get() : NewGameButton.Get());
}

void UAetheriaTitleMenu::HandleNewGame()
{
	if (bLeaving)
	{
		return;
	}
	PlaySound(PressSound);
	const UAetheriaGameInstance* GI = GetAetheriaGameInstance();
	if (GI && GI->HasSave() && ConfirmPanel)
	{
		AetheriaTitleUI::Show(ConfirmPanel, true);
		if (CancelButton)
		{
			CancelButton->SetKeyboardFocus();
		}
		return;
	}
	StartNewGame();
}

void UAetheriaTitleMenu::HandleConfirmNew()
{
	if (!bLeaving)
	{
		PlaySound(PressSound);
		StartNewGame();
	}
}

void UAetheriaTitleMenu::HandleCancelNew()
{
	PlaySound(PressSound);
	AetheriaTitleUI::Show(ConfirmPanel, false);
	if (NewGameButton)
	{
		NewGameButton->SetKeyboardFocus();
	}
}

void UAetheriaTitleMenu::HandleContinue()
{
	if (bLeaving)
	{
		return;
	}
	PlaySound(PressSound);
	UAetheriaGameInstance* GI = GetAetheriaGameInstance();
	if (!GI || !GI->LoadCampaign())
	{
		if (MessageText)
		{
			MessageText->SetText(FText::FromString(TEXT("This save could not be read.")));
		}
		if (ContinueButton)
		{
			ContinueButton->SetIsEnabled(false);
		}
		return;
	}
	// LoadCampaign chose where to resume (the star map, or a ground mission's offer or debrief)
	OpenCommand();
}

void UAetheriaTitleMenu::HandleSettings()
{
	if (bLeaving)
	{
		return;
	}
	PlaySound(PressSound);
	if (AAetheriaTitleController* PC = Cast<AAetheriaTitleController>(GetOwningPlayer()))
	{
		PC->ShowSettings();
	}
}

void UAetheriaTitleMenu::HandleQuit()
{
	if (bLeaving)
	{
		return;
	}
	bLeaving = true;
	PlaySound(PressSound);
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UAetheriaTitleMenu::HandleHovered()
{
	PlaySound(HoverSound);
}

void UAetheriaTitleMenu::PlaySound(const TSoftObjectPtr<USoundBase>& Sound) const
{
	if (USoundBase* Loaded = Sound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, Loaded);
	}
}

void UAetheriaTitleMenu::StartNewGame()
{
	UAetheriaGameInstance* GI = GetAetheriaGameInstance();
	if (!GI)
	{
		return;
	}
	// the old save stays until the new campaign's first autosave on the star map
	GI->ResetCampaign();
	GI->NextScreen = TEXT("NewGame");
	OpenCommand();
}

void UAetheriaTitleMenu::OpenCommand()
{
	bLeaving = true;
	UGameplayStatics::OpenLevel(this, AetheriaTitleUI::CommandLevel);
}

// ---- Settings menu ----

void UAetheriaSettingsMenu::BuildDefaultLayout()
{
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	UBorder* Panel = MakePanel(WidgetTree, TEXT("Panel"), PanelBackground, FMargin(36.0f, 28.0f));
	AddToCanvas(Canvas, Panel, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.0f, 0.0f, 760.0f, 0.0f), true);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
	Panel->SetContent(Box);

	UTextBlock* Header = MakeText(WidgetTree, TEXT("HeaderText"), TEXT("SETTINGS"), 26, Cyan);
	AetheriaTitleUI::SetLetterSpacing(Header, 300);
	AddToBox(Box, Header, FMargin(0.0f, 0.0f, 0.0f, 20.0f));

	QualityBox = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("QualityBox"));
	ResolutionBox = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("ResolutionBox"));
	WindowModeBox = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("WindowModeBox"));
	VSyncBox = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("VSyncBox"));
	MasterSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("MasterSlider"));
	MusicSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("MusicSlider"));
	EffectsSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("EffectsSlider"));

	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("QualityRow"), TEXT("Graphics quality"), QualityBox), FMargin(0.0f, 5.0f));
	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("ResolutionRow"), TEXT("Resolution"), ResolutionBox), FMargin(0.0f, 5.0f));
	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("WindowModeRow"), TEXT("Window mode"), WindowModeBox), FMargin(0.0f, 5.0f));
	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("VSyncRow"), TEXT("VSync"), VSyncBox), FMargin(0.0f, 5.0f));
	// read and written by name (no member): set on open, saved on Back with the other settings
	UCheckBox* CinematicBox = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("CinematicBox"));
	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("CinematicRow"), TEXT("Cinematic cameras"), CinematicBox), FMargin(0.0f, 5.0f, 0.0f, 18.0f));
	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("MasterRow"), TEXT("Master volume"), MasterSlider), FMargin(0.0f, 5.0f));
	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("MusicRow"), TEXT("Music volume"), MusicSlider), FMargin(0.0f, 5.0f));
	AddToBox(Box, AetheriaTitleUI::MakeRow(WidgetTree, TEXT("EffectsRow"), TEXT("Effects volume"), EffectsSlider), FMargin(0.0f, 5.0f));

	for (USlider* Slider : { MasterSlider.Get(), MusicSlider.Get(), EffectsSlider.Get() })
	{
		Slider->SetSliderBarColor(Dim);
		Slider->SetSliderHandleColor(Cyan);
	}

	BackButton = MakeButton(WidgetTree, TEXT("BackButton"), TEXT("BACK"), 16);
	AddToBox(Box, BackButton, FMargin(0.0f, 24.0f, 0.0f, 0.0f));
}

void UAetheriaSettingsMenu::NativeConstruct()
{
	Super::NativeConstruct();
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	const UAetheriaGameInstance* GI = GetAetheriaGameInstance();

	// fill every control first, then listen, so filling them changes nothing
	if (QualityBox)
	{
		QualityBox->ClearOptions();
		for (const TCHAR* Name : AetheriaTitleUI::QualityNames)
		{
			QualityBox->AddOption(Name);
		}
		// -1 is a mix of levels: shown as Custom, which applies nothing
		const int32 Level = Settings ? Settings->GetOverallScalabilityLevel() : 3;
		if (Level < 0 || Level >= static_cast<int32>(UE_ARRAY_COUNT(AetheriaTitleUI::QualityNames)))
		{
			QualityBox->AddOption(AetheriaTitleUI::CustomQuality);
			QualityBox->SetSelectedOption(AetheriaTitleUI::CustomQuality);
		}
		else
		{
			QualityBox->SetSelectedIndex(Level);
		}
		QualityBox->OnSelectionChanged.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleQuality);
	}
	if (ResolutionBox)
	{
		ResolutionBox->ClearOptions();
		TArray<FIntPoint> Resolutions;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
		const FIntPoint Current = Settings ? Settings->GetScreenResolution() : FIntPoint::ZeroValue;
		Resolutions.AddUnique(Current);
		Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X * A.Y < B.X * B.Y; });
		for (const FIntPoint& R : Resolutions)
		{
			if (R.X > 0 && R.Y > 0)
			{
				ResolutionBox->AddOption(FString::Printf(TEXT("%dx%d"), R.X, R.Y));
			}
		}
		ResolutionBox->SetSelectedOption(FString::Printf(TEXT("%dx%d"), Current.X, Current.Y));
		ResolutionBox->OnSelectionChanged.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleResolution);
	}
	if (WindowModeBox)
	{
		WindowModeBox->ClearOptions();
		for (const TCHAR* Name : AetheriaTitleUI::WindowModeNames)
		{
			WindowModeBox->AddOption(Name);
		}
		const EWindowMode::Type Mode = Settings ? Settings->GetFullscreenMode() : EWindowMode::WindowedFullscreen;
		WindowModeBox->SetSelectedIndex(Mode == EWindowMode::Fullscreen ? 0 : Mode == EWindowMode::WindowedFullscreen ? 1 : 2);
		WindowModeBox->OnSelectionChanged.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleWindowMode);
	}
	if (UCheckBox* CinematicBox = WidgetTree ? Cast<UCheckBox>(WidgetTree->FindWidget(TEXT("CinematicBox"))) : nullptr)
	{
		const UAetheriaGameInstance* Campaign = GetAetheriaGameInstance();
		CinematicBox->SetIsChecked(!Campaign || Campaign->CinematicCamerasEnabled());
	}
	if (VSyncBox)
	{
		VSyncBox->SetIsChecked(Settings && Settings->IsVSyncEnabled());
		VSyncBox->OnCheckStateChanged.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleVSync);
	}
	if (MasterSlider)
	{
		MasterSlider->SetValue(GI ? GI->GetVolume(E_Volume::Master) : 1.0f);
		MasterSlider->OnValueChanged.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleMaster);
	}
	if (MusicSlider)
	{
		MusicSlider->SetValue(GI ? GI->GetVolume(E_Volume::Music) : 0.8f);
		MusicSlider->OnValueChanged.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleMusic);
	}
	if (EffectsSlider)
	{
		EffectsSlider->SetValue(GI ? GI->GetVolume(E_Volume::Effects) : 1.0f);
		EffectsSlider->OnValueChanged.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleEffects);
	}
	if (BackButton)
	{
		BackButton->OnClicked.AddUniqueDynamic(this, &UAetheriaSettingsMenu::HandleBack);
		SetDesiredFocusWidget(BackButton);
	}
}

void UAetheriaSettingsMenu::HandleQuality(FString Selected, ESelectInfo::Type How)
{
	// arrowing through an open list previews nothing: only a choice applies
	if (How == ESelectInfo::OnNavigation)
	{
		return;
	}
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	const int32 Level = QualityBox ? QualityBox->GetSelectedIndex() : INDEX_NONE;
	if (Settings && Level >= 0 && Level < static_cast<int32>(UE_ARRAY_COUNT(AetheriaTitleUI::QualityNames)))
	{
		Settings->SetOverallScalabilityLevel(Level);
		Settings->ApplySettings(false);
	}
}

void UAetheriaSettingsMenu::HandleResolution(FString Selected, ESelectInfo::Type How)
{
	// arrowing through an open list previews nothing: only a choice applies
	if (How == ESelectInfo::OnNavigation)
	{
		return;
	}
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	FString W, H;
	if (Settings && Selected.Split(TEXT("x"), &W, &H))
	{
		Settings->SetScreenResolution(FIntPoint(FCString::Atoi(*W), FCString::Atoi(*H)));
		Settings->ApplySettings(false);
	}
}

void UAetheriaSettingsMenu::HandleWindowMode(FString Selected, ESelectInfo::Type How)
{
	// arrowing through an open list previews nothing: only a choice applies
	if (How == ESelectInfo::OnNavigation)
	{
		return;
	}
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	const int32 Index = WindowModeBox ? WindowModeBox->GetSelectedIndex() : INDEX_NONE;
	if (Settings && Index != INDEX_NONE)
	{
		Settings->SetFullscreenMode(Index == 0 ? EWindowMode::Fullscreen : Index == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
		Settings->ApplySettings(false);
	}
}

void UAetheriaSettingsMenu::HandleVSync(bool bChecked)
{
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetVSyncEnabled(bChecked);
		Settings->ApplySettings(false);
	}
}

void UAetheriaSettingsMenu::HandleMaster(float Value)
{
	if (UAetheriaGameInstance* GI = GetAetheriaGameInstance())
	{
		GI->PreviewVolume(E_Volume::Master, Value);
	}
}

void UAetheriaSettingsMenu::HandleMusic(float Value)
{
	if (UAetheriaGameInstance* GI = GetAetheriaGameInstance())
	{
		GI->PreviewVolume(E_Volume::Music, Value);
	}
}

void UAetheriaSettingsMenu::HandleEffects(float Value)
{
	if (UAetheriaGameInstance* GI = GetAetheriaGameInstance())
	{
		GI->PreviewVolume(E_Volume::Effects, Value);
	}
}

void UAetheriaSettingsMenu::HandleBack()
{
	if (UAetheriaGameInstance* GI = GetAetheriaGameInstance())
	{
		if (const UCheckBox* CinematicBox = WidgetTree ? Cast<UCheckBox>(WidgetTree->FindWidget(TEXT("CinematicBox"))) : nullptr)
		{
			GI->SetCinematicCameras(CinematicBox->IsChecked());
		}
		GI->SaveSettings();
	}
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SaveSettings();
	}
	OnClosed.Broadcast();
	RemoveFromParent();
}
