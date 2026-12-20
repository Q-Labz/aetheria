// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "AetheriaSurfaceController.generated.h"

class UInputAction;
class UInputMappingContext;
class UAetheriaSurfaceHUD;
struct FInputActionValue;

/** Ground missions: binds IMC_Surface to the Captain and shows the surface HUD */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaSurfaceController : public APlayerController
{
	GENERATED_BODY()

public:

	AAetheriaSurfaceController();

	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> LookAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> JumpAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> SprintAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> ScanAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> FireAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> AimAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> LogAction;
	UPROPERTY(EditAnywhere, Category="Input") TSoftObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditAnywhere, Category="UI")
	TSoftClassPtr<UAetheriaSurfaceHUD> HUDClass;

	UFUNCTION(BlueprintPure, Category="Surface")
	UAetheriaSurfaceHUD* GetSurfaceHUD() const;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

private:

	void HandleMove(const FInputActionValue& Value);
	void HandleLook(const FInputActionValue& Value);
	void HandleJump();
	void HandleStopJump();
	void HandleSprint(const FInputActionValue& Value);
	void HandleScan();
	void HandleFire();
	void HandleAim(const FInputActionValue& Value);
	void HandleLog();
	void HandlePause();

	UPROPERTY(Transient)
	TObjectPtr<UAetheriaSurfaceHUD> HUD;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> AddedContext;
};
