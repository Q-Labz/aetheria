// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCompanionCharacter.h"
#include "AetheriaHealthComponent.h"

AAetheriaCompanionCharacter::AAetheriaCompanionCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	Health = CreateDefaultSubobject<UAetheriaHealthComponent>(TEXT("Health"));
}

void AAetheriaCompanionCharacter::BeginPlay() { Super::BeginPlay(); }
bool AAetheriaCompanionCharacter::IsDowned() const { return false; }
bool AAetheriaCompanionCharacter::CanFire() const { return false; }
void AAetheriaCompanionCharacter::FireAt(const FVector& Target) {}
void AAetheriaCompanionCharacter::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
void AAetheriaCompanionCharacter::HandleDowned() {}
