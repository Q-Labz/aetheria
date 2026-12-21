// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Actor.h"
#include "AetheriaCommandWidgets.h"
#include "AetheriaTitle.generated.h"

class UCineCameraComponent;
class USceneComponent;
class UAudioComponent;
class USoundBase;
class UButton;
class UTextBlock;
class UComboBoxString;
class UCheckBox;
class USlider;
class UPanelWidget;
class UAetheriaTitleMenu;
class UAetheriaSettingsMenu;

/** The title screen's game mode (L_Title). BP_TitleGameMode is a Blueprint child that picks the music. */
UCLASS(Blueprintable)
class AAetheriaTitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AAetheriaTitleGameMode();

	/** Played under the menu, looping */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<USoundBase> TitleMusic;

	/** Played under the music, looping (the bridge hum by default) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<USoundBase> TitleAmbience;
};

/** Shows the title menu, UI-only input, cursor visible; starts the music */
UCLASS()
class AAetheriaTitleController : public APlayerController
{
	GENERATED_BODY()

public:

	AAetheriaTitleController();

	UPROPERTY(EditDefaultsOnly, Category="Title")
	TSoftClassPtr<UAetheriaTitleMenu> TitleMenuClass;

	UPROPERTY(EditDefaultsOnly, Category="Title")
	TSoftClassPtr<UAetheriaSettingsMenu> SettingsMenuClass;

	/** Opens the settings screen over the title; the title returns when it closes */
	UFUNCTION(BlueprintCallable, Category="Title")
	void ShowSettings();

	UFUNCTION(BlueprintCallable, Category="Title")
	void ShowTitleMenu();

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleSettingsClosed();

private:

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Ambience;
};

/** A cinema camera on a slow orbit around a point; becomes the view on BeginPlay */
UCLASS()
class AAetheriaCameraDrift : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaCameraDrift();

	virtual void Tick(float DeltaSeconds) override;

	/** World point the camera circles and looks at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drift")
	FVector OrbitCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drift")
	float Radius = 6000.0f;

	/** Camera height above the centre */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drift")
	float Height = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drift")
	float DegreesPerSecond = 1.5f;

	/** Where on the orbit it starts, in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drift")
	float StartAngle = 200.0f;

	/** Added to the look-at point, so the subject can sit off-centre (the menu is on the left) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drift")
	FVector LookAtOffset = FVector::ZeroVector;

protected:

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category="Drift")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Drift")
	TObjectPtr<UCineCameraComponent> Camera;

private:

	float Angle = 0.0f;

	void Place();
};

/** The title menu: New Game, Continue, Settings, Quit. WBP_TitleMenu is a Blueprint child. */
UCLASS(Abstract, Blueprintable)
class UAetheriaTitleMenu : public UAetheriaCommandWidget
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<USoundBase> HoverSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<USoundBase> PressSound;

protected:

	virtual void BuildDefaultLayout() override;
	virtual void NativeConstruct() override;

	UFUNCTION()
	void HandleNewGame();

	UFUNCTION()
	void HandleContinue();

	UFUNCTION()
	void HandleSettings();

	UFUNCTION()
	void HandleQuit();

	UFUNCTION()
	void HandleConfirmNew();

	UFUNCTION()
	void HandleCancelNew();

	UFUNCTION()
	void HandleHovered();

	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UButton> NewGameButton;

	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UButton> ContinueButton;

	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UButton> SettingsButton;

	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UButton> QuitButton;

	/** Holds the overwrite question and its two buttons; hidden until needed */
	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UPanelWidget> ConfirmPanel;

	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UButton> CancelButton;

	/** "Captain · Act · Star" of the save Continue would load */
	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> SaveSummaryText;

	/** Problems, such as an unreadable save */
	UPROPERTY(BlueprintReadOnly, Category="Title", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> MessageText;

private:

	/** Set once a level load starts, so repeated clicks do nothing */
	bool bLeaving = false;

	void PlaySound(const TSoftObjectPtr<USoundBase>& Sound) const;
	void StartNewGame();
	void OpenCommand();
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSettingsClosed);

/** Graphics and audio settings. WBP_SettingsMenu is a Blueprint child. */
UCLASS(Abstract, Blueprintable)
class UAetheriaSettingsMenu : public UAetheriaCommandWidget
{
	GENERATED_BODY()

public:

	UPROPERTY(BlueprintAssignable, Category="Settings")
	FOnSettingsClosed OnClosed;

protected:

	virtual void BuildDefaultLayout() override;
	virtual void NativeConstruct() override;

	UFUNCTION()
	void HandleQuality(FString Selected, ESelectInfo::Type How);

	UFUNCTION()
	void HandleResolution(FString Selected, ESelectInfo::Type How);

	UFUNCTION()
	void HandleWindowMode(FString Selected, ESelectInfo::Type How);

	UFUNCTION()
	void HandleVSync(bool bChecked);

	UFUNCTION()
	void HandleMaster(float Value);

	UFUNCTION()
	void HandleMusic(float Value);

	UFUNCTION()
	void HandleEffects(float Value);

	UFUNCTION()
	void HandleBack();

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<UComboBoxString> QualityBox;

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<UComboBoxString> ResolutionBox;

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<UComboBoxString> WindowModeBox;

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<UCheckBox> VSyncBox;

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<USlider> MasterSlider;

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<USlider> MusicSlider;

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<USlider> EffectsSlider;

	UPROPERTY(BlueprintReadOnly, Category="Settings", meta=(BindWidgetOptional))
	TObjectPtr<UButton> BackButton;
};
