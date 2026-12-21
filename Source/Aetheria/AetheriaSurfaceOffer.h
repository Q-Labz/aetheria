// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AetheriaCommandWidgets.h"
#include "AetheriaSurfaceOffer.generated.h"

/** "Go down / Pull back": the crew have advised; the Captain decides. WBP_SurfaceOffer is a Blueprint child. */
UCLASS(Blueprintable)
class UAetheriaSurfaceOffer : public UAetheriaCommandWidget
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category="Surface Offer")
	void Setup(FName MissionID);

	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UButton> GoDownButton;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UButton> PullBackButton;
	/** Cycles the squadmate: none, then each companion aboard */
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UButton> BringButton;

protected:

	virtual void BuildDefaultLayout() override;
	virtual void NativeConstruct() override;

private:

	UFUNCTION() void HandleGoDown();
	UFUNCTION() void HandlePullBack();
	UFUNCTION() void HandleBring();

	FName Mission = NAME_None;
	bool bChosen = false;
};
