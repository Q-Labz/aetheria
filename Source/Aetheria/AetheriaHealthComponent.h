// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AetheriaHealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHealthDowned);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHealthDamaged, float, Health);

/** Health for the Captain and the sentries: damage, downed once, optional regeneration out of combat */
UCLASS(ClassGroup=(Aetheria), meta=(BlueprintSpawnableComponent))
class AETHERIA_API UAetheriaHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAetheriaHealthComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	float MaxHealth = 100.0f;

	/** Seconds without damage before regeneration starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	float RegenDelay = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	float RegenPerSecond = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	bool bRegenerates = true;

	/** Applies damage; returns the health left. Fires OnDowned once when it reaches zero. */
	UFUNCTION(BlueprintCallable, Category="Health")
	float ApplyDamage(float Amount);

	/** Full health, not down */
	UFUNCTION(BlueprintCallable, Category="Health")
	void Restore();

	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealth() const;

	UFUNCTION(BlueprintPure, Category="Health")
	bool IsDown() const;

	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnHealthDowned OnDowned;

	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnHealthDamaged OnDamaged;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	float Health = 100.0f;
	float SinceDamage = 0.0f;
	bool bDown = false;
};
