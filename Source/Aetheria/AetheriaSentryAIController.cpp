// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSentryAIController.h"

AAetheriaSentryAIController::AAetheriaSentryAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AAetheriaSentryAIController::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
bool AAetheriaSentryAIController::CanSeeCaptain() const { return false; }
void AAetheriaSentryAIController::ResetBrain() {}
