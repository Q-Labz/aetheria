// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "AetheriaSentryAIController.generated.h"

/** Sentry brain: sight by trace, hold/patrol, move to cover, telegraph-and-fire cycles */
UCLASS()
class AETHERIA_API AAetheriaSentryAIController : public AAIController
{
	GENERATED_BODY()

public:

	AAetheriaSentryAIController();

	virtual void Tick(float DeltaSeconds) override;

	/** True if the sentry can see the Captain now (range and a clear visibility trace to the head) */
	UFUNCTION(BlueprintPure, Category="Sentry AI")
	bool CanSeeCaptain() const;

	/** Forget the Captain (checkpoint respawn) */
	UFUNCTION(BlueprintCallable, Category="Sentry AI")
	void ResetBrain();

private:

	float SinceSeen = 100.0f;
	int32 PatrolIndex = 0;
	bool bInCover = false;
};
