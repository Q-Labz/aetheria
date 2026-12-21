// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaMissile.h"
#include "AetheriaShipBase.h"
#include "Components/StaticMeshComponent.h"

AAetheriaMissile::AAetheriaMissile()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
}

void AAetheriaMissile::Launch(AAetheriaShipBase* Shooter, AAetheriaShipBase* Target, float Damage) {}
void AAetheriaMissile::Intercept() {}
bool AAetheriaMissile::IsHostileTo(const AAetheriaShipBase* Ship) const { return false; }
void AAetheriaMissile::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
