// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "AetheriaCompanionAIController.generated.h"

class AAetheriaArchiveSentry;

/** Squadmate brain: follow the Captain; when a sentry is awake in range, take the nearest cover and fire at it */
UCLASS()
class AETHERIA_API AAetheriaCompanionAIController : public AAIController
{
	GENERATED_BODY()

public:

	AAetheriaCompanionAIController();

	virtual void Tick(float DeltaSeconds) override;

	/** The awake, living sentry nearest the companion within its engage range and in sight, if any */
	UFUNCTION(BlueprintPure, Category="Companion AI")
	AAetheriaArchiveSentry* FindTarget() const;

private:

	bool bInCover = false;
	float RepathIn = 0.0f;
};
