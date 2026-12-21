// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AetheriaTypes.h"
#include "AetheriaSurfaceHUD.generated.h"

class UTextBlock;
class UProgressBar;
class UBorder;
class UImage;

/** Ground HUD: health, objective, scan prompt, crosshair, comm subtitles, mission log (Tab). Never takes focus. */
UCLASS(Blueprintable)
class AETHERIA_API UAetheriaSurfaceHUD : public UUserWidget
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category="Surface HUD") void SetObjective(const FText& Text);
	UFUNCTION(BlueprintCallable, Category="Surface HUD") void SetHealth(float Fraction);
	UFUNCTION(BlueprintCallable, Category="Surface HUD") void ShowScanPrompt(const FText& Text);
	UFUNCTION(BlueprintCallable, Category="Surface HUD") void HideScanPrompt();
	UFUNCTION(BlueprintCallable, Category="Surface HUD") void ShowComm(E_Speaker Speaker, const FText& Line);
	UFUNCTION(BlueprintCallable, Category="Surface HUD") void ToggleLog(const TArray<FName>& Entries);
	UFUNCTION(BlueprintCallable, Category="Surface HUD") void SetAiming(bool bAim);

	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> ObjectiveText;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> ScanPrompt;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> CommText;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Crosshair;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UBorder> LogPanel;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> LogText;

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	void BuildDefaultLayout();

	float CommLeft = 0.0f;

	/** Lines waiting for the current one to finish */
	TArray<TPair<E_Speaker, FText>> CommQueue;

	void DisplayComm(E_Speaker Speaker, const FText& Line);

public:
	/** Lines still waiting to be shown (for tests) */
	int32 GetQueuedCommCount() const { return CommQueue.Num(); }
};
