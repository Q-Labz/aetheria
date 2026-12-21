// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AetheriaSurfaceBolt.generated.h"

class USphereComponent;
class UStaticMeshComponent;

/** A visible, dodgeable bolt: damages the first health it meets, never its shooter */
UCLASS()
class AETHERIA_API AAetheriaSurfaceBolt : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaSurfaceBolt();

	UFUNCTION(BlueprintCallable, Category="Bolt")
	void Launch(const FVector& Direction, float Speed, float Damage, AActor* Shooter);

	/** Damages Other's health if it has one and is not the shooter; spends the bolt. Returns true if it hit. */
	UFUNCTION(BlueprintCallable, Category="Bolt")
	bool TryHit(AActor* Other);

	/** Seconds before the bolt expires */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bolt")
	float LifeSeconds = 3.0f;

	UPROPERTY(VisibleAnywhere, Category="Bolt")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category="Bolt")
	TObjectPtr<UStaticMeshComponent> Visual;

	virtual void Tick(float DeltaSeconds) override;

private:

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	FVector Velocity = FVector::ZeroVector;
	float BoltDamage = 0.0f;
	TWeakObjectPtr<AActor> Owner_;
	float Age = 0.0f;
	bool bSpent = false;
};
