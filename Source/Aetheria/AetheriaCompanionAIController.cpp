// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCompanionAIController.h"
#include "AetheriaArchiveSentry.h"

AAetheriaCompanionAIController::AAetheriaCompanionAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AAetheriaCompanionAIController::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
AAetheriaArchiveSentry* AAetheriaCompanionAIController::FindTarget() const { return nullptr; }
