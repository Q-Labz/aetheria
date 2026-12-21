// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AetheriaTypes.h"
#include "AetheriaCompanionCharacter.generated.h"

class UAetheriaHealthComponent;
class AAetheriaSurfaceBolt;

/** A companion brought down as a squadmate: follows, takes cover, fires. Never blocks a mission: downed, it recovers. */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaCompanionCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	AAetheriaCompanionCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UAetheriaHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	E_Speaker Who = E_Speaker::Narrator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	float FollowDistance = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	float EngageRange = 2200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	float FireInterval = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	float BoltSpeed = 2600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	float BoltDamage = 18.0f;

	/** Seconds down before the companion is back on their feet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	float RecoverSeconds = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Companion")
	TSubclassOf<AAetheriaSurfaceBolt> BoltClass;

	UFUNCTION(BlueprintPure, Category="Companion")
	bool IsDowned() const;

	/** True when the fire interval has passed and the companion is up */
	UFUNCTION(BlueprintPure, Category="Companion")
	bool CanFire() const;

	UFUNCTION(BlueprintCallable, Category="Companion")
	void FireAt(const FVector& Target);

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

private:

	UFUNCTION() void HandleDowned();

	bool bDowned = false;
	float DownedFor = 0.0f;
	float SinceFired = 100.0f;
};
