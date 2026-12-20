// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaArchiveSentry.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaSentryAIController.h"
#include "AetheriaSurfaceBolt.h"

AAetheriaArchiveSentry::AAetheriaArchiveSentry()
{
	PrimaryActorTick.bCanEverTick = true;
	Health = CreateDefaultSubobject<UAetheriaHealthComponent>(TEXT("Health"));
	Health->bRegenerates = false;
	Health->MaxHealth = 60.0f;
	AIControllerClass = AAetheriaSentryAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AAetheriaArchiveSentry::BeginPlay() { Super::BeginPlay(); }
void AAetheriaArchiveSentry::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
void AAetheriaArchiveSentry::BeginTelegraph() {}
bool AAetheriaArchiveSentry::IsTelegraphing() const { return false; }
bool AAetheriaArchiveSentry::CanTelegraph() const { return false; }
void AAetheriaArchiveSentry::SetAimTarget(const FVector& Target) {}
void AAetheriaArchiveSentry::FireAt(const FVector& Target) {}
void AAetheriaArchiveSentry::ResetToSpawn() {}
bool AAetheriaArchiveSentry::IsDead() const { return false; }
void AAetheriaArchiveSentry::HandleDowned() {}
