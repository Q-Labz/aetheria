// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AetheriaMissile.generated.h"

class AAetheriaShipBase;
class UStaticMeshComponent;
class UNiagaraSystem;

/**
 *  A homing missile from a capital ship's salvo. Turns toward its target, hits within a short radius, and can be shot
 *  down by point defence (Intercept). Retargets the nearest hostile ship if its target dies; burns out after Lifetime.
 */
UCLASS(Blueprintable)
class AAetheriaMissile : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaMissile();

	UFUNCTION(BlueprintCallable, Category="Missile")
	void Launch(AAetheriaShipBase* Shooter, AAetheriaShipBase* Target, float Damage);

	/** Shot down by point defence */
	UFUNCTION(BlueprintCallable, Category="Missile")
	void Intercept();

	/** True when this missile was fired by a ship hostile to Ship */
	UFUNCTION(BlueprintPure, Category="Missile")
	bool IsHostileTo(const AAetheriaShipBase* Ship) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile")
	float Speed = 2400.0f;

	/** Degrees per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile")
	float TurnRate = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile")
	float Lifetime = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile")
	float HitRadius = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile")
	TObjectPtr<UNiagaraSystem> TrailFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile")
	TObjectPtr<UNiagaraSystem> PopFX;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Missile")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(BlueprintReadOnly, Category="Missile")
	float Age = 0.0f;

	virtual void Tick(float DeltaSeconds) override;

protected:

	UPROPERTY(Transient)
	TWeakObjectPtr<AAetheriaShipBase> ShooterShip;

	UPROPERTY(Transient)
	TWeakObjectPtr<AAetheriaShipBase> TargetShip;

	float MissileDamage = 0.0f;
	bool bSpent = false;
};
