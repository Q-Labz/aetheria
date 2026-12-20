// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaHealthComponent.h"

UAetheriaHealthComponent::UAetheriaHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UAetheriaHealthComponent::BeginPlay()
{
	Super::BeginPlay();
	Restore();
}

void UAetheriaHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bRegenerates || bDown || Health >= MaxHealth)
	{
		return;
	}
	SinceDamage += DeltaTime;
	if (SinceDamage >= RegenDelay - KINDA_SMALL_NUMBER)
	{
		Health = FMath::Min(MaxHealth, Health + RegenPerSecond * DeltaTime);
	}
}

float UAetheriaHealthComponent::ApplyDamage(float Amount)
{
	if (bDown || Amount <= 0.0f)
	{
		return Health;
	}
	Health = FMath::Max(0.0f, Health - Amount);
	SinceDamage = 0.0f;
	OnDamaged.Broadcast(Health);
	if (Health <= 0.0f)
	{
		bDown = true;
		OnDowned.Broadcast();
	}
	return Health;
}

void UAetheriaHealthComponent::Restore()
{
	Health = MaxHealth;
	SinceDamage = 0.0f;
	bDown = false;
}

float UAetheriaHealthComponent::GetHealth() const
{
	return Health;
}

bool UAetheriaHealthComponent::IsDown() const
{
	return bDown;
}
