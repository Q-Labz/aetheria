// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaTitle.h"
#include "AetheriaGameInstance.h"
#include "CineCameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/PanelWidget.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Sound/SoundBase.h"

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
}

void AAetheriaTitleController::ShowTitleMenu()
{
}

void AAetheriaTitleController::ShowSettings()
{
}

void AAetheriaTitleController::HandleSettingsClosed()
{
}

// ---- Camera drift ----

AAetheriaCameraDrift::AAetheriaCameraDrift()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Camera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
}

void AAetheriaCameraDrift::BeginPlay()
{
	Super::BeginPlay();
}

void AAetheriaCameraDrift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

void AAetheriaCameraDrift::Place()
{
}

// ---- Title menu ----

void UAetheriaTitleMenu::BuildDefaultLayout()
{
}

void UAetheriaTitleMenu::NativeConstruct()
{
	Super::NativeConstruct();
}

void UAetheriaTitleMenu::HandleNewGame() {}
void UAetheriaTitleMenu::HandleContinue() {}
void UAetheriaTitleMenu::HandleSettings() {}
void UAetheriaTitleMenu::HandleQuit() {}
void UAetheriaTitleMenu::HandleConfirmNew() {}
void UAetheriaTitleMenu::HandleCancelNew() {}
void UAetheriaTitleMenu::HandleHovered() {}
void UAetheriaTitleMenu::PlaySound(const TSoftObjectPtr<USoundBase>& Sound) const {}
void UAetheriaTitleMenu::StartNewGame() {}
void UAetheriaTitleMenu::OpenCommand() {}

// ---- Settings menu ----

void UAetheriaSettingsMenu::BuildDefaultLayout()
{
}

void UAetheriaSettingsMenu::NativeConstruct()
{
	Super::NativeConstruct();
}

void UAetheriaSettingsMenu::HandleQuality(FString Selected, ESelectInfo::Type How) {}
void UAetheriaSettingsMenu::HandleResolution(FString Selected, ESelectInfo::Type How) {}
void UAetheriaSettingsMenu::HandleWindowMode(FString Selected, ESelectInfo::Type How) {}
void UAetheriaSettingsMenu::HandleVSync(bool bChecked) {}
void UAetheriaSettingsMenu::HandleMaster(float Value) {}
void UAetheriaSettingsMenu::HandleMusic(float Value) {}
void UAetheriaSettingsMenu::HandleEffects(float Value) {}
void UAetheriaSettingsMenu::HandleBack() {}
