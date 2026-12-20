// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaHealthComponent.h"

UAetheriaHealthComponent::UAetheriaHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UAetheriaHealthComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UAetheriaHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

float UAetheriaHealthComponent::ApplyDamage(float Amount) { return 0.0f; }
void UAetheriaHealthComponent::Restore() {}
float UAetheriaHealthComponent::GetHealth() const { return 0.0f; }
bool UAetheriaHealthComponent::IsDown() const { return false; }
