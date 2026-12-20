// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AetheriaCaptainCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UAetheriaHealthComponent;
class UAetheriaScanTargetComponent;
class AAetheriaSurfaceBolt;

/** The Captain on foot: third-person movement, aim, sidearm, scan/interact. Input is bound by the surface controller. */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaCaptainCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	AAetheriaCaptainCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USpringArmComponent> Boom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UAetheriaHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement")
	float WalkSpeed = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement")
	float SprintSpeed = 620.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement")
	float AimWalkSpeed = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	float BoomLength = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	float AimBoomLength = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sidearm")
	TSubclassOf<AAetheriaSurfaceBolt> BoltClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sidearm")
	float BoltDamage = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sidearm")
	float BoltSpeed = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sidearm")
	float FireInterval = 0.35f;

	/** Muzzle socket on the mesh; the camera's forward is used when the mesh has none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sidearm")
	FName MuzzleSocket = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sidearm")
	TSoftObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scan")
	TSoftObjectPtr<USoundBase> ScanSound;

	/** Scans the nearest unscanned target in range, or uses the nearest interactable. True if something happened. */
	UFUNCTION(BlueprintCallable, Category="Captain")
	bool TryScanOrInteract();

	UFUNCTION(BlueprintCallable, Category="Captain")
	void Fire();

	UFUNCTION(BlueprintCallable, Category="Captain")
	void SetAiming(bool bAim);

	UFUNCTION(BlueprintCallable, Category="Captain")
	void SetSprinting(bool bSprint);

	UFUNCTION(BlueprintPure, Category="Captain")
	bool IsAiming() const;

	/** Nearest unscanned scan target within its range, or null */
	UFUNCTION(BlueprintPure, Category="Captain")
	UAetheriaScanTargetComponent* FindScanTarget() const;

	/** Nearest actor tagged "Interactable" within 250 uu, or null */
	UFUNCTION(BlueprintPure, Category="Captain")
	AActor* FindInteractable() const;

	/** Landing faster than this (uu/s, downward) is fatal: the Captain is downed and restarts at the checkpoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Captain")
	float FatalFallSpeed = 1300.0f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

private:

	UFUNCTION()
	void HandleDowned();

	bool bAiming = false;
	bool bSprinting = false;
	float SinceFire = 100.0f;
};
