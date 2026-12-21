// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AetheriaArchiveSentry.generated.h"

class UAetheriaHealthComponent;
class AAetheriaSurfaceBolt;
class UMaterialInstanceDynamic;

/** Archive sentry: Severant automated defence. Holds or patrols, takes cover, telegraphs, fires slow bolts. */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaArchiveSentry : public ACharacter
{
	GENERATED_BODY()

public:

	AAetheriaArchiveSentry();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UAetheriaHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	float TelegraphTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	float FireInterval = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	float BoltSpeed = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	float BoltDamage = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	float SightRange = 2200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	bool bPatrol = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	TArray<TObjectPtr<AActor>> PatrolPoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	TArray<TObjectPtr<AActor>> CoverPoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	TSubclassOf<AAetheriaSurfaceBolt> BoltClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	TSoftObjectPtr<USoundBase> TelegraphSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	TSoftObjectPtr<USoundBase> FireSound;

	/** Starts the visible warning; a bolt follows after TelegraphTime at the current target */
	UFUNCTION(BlueprintCallable, Category="Sentry")
	void BeginTelegraph();

	UFUNCTION(BlueprintPure, Category="Sentry")
	bool IsTelegraphing() const;

	/** True when the fire interval has passed since the last bolt and no telegraph is running */
	UFUNCTION(BlueprintPure, Category="Sentry")
	bool CanTelegraph() const;

	/** Where the bolt goes when the telegraph ends */
	UFUNCTION(BlueprintCallable, Category="Sentry")
	void SetAimTarget(const FVector& Target);

	UFUNCTION(BlueprintCallable, Category="Sentry")
	void FireAt(const FVector& Target);

	/** A dormant sentry is hidden, ignores the Captain and takes no part until Wake (the extraction ambush) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sentry")
	bool bDormant = false;

	UFUNCTION(BlueprintCallable, Category="Sentry")
	void Wake();

	/** Set the first time this sentry sees the Captain: a patrol the Captain slipped past never sets it */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Sentry")
	bool bHasSeenCaptain = false;

	/** Live sentries return to their spawn with full health; dead ones stay dead */
	UFUNCTION(BlueprintCallable, Category="Sentry")
	void ResetToSpawn();

	UFUNCTION(BlueprintPure, Category="Sentry")
	bool IsDead() const;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:

	UFUNCTION()
	void HandleDowned();

	FTransform SpawnTransform;
	FVector AimTarget = FVector::ZeroVector;
	float TelegraphLeft = -1.0f;
	float SinceFire = 100.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMID;
};
