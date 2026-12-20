// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceBolt.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"

AAetheriaSurfaceBolt::AAetheriaSurfaceBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	RootComponent = Collision;
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);
}

void AAetheriaSurfaceBolt::Launch(const FVector& Direction, float Speed, float Damage, AActor* Shooter) {}
bool AAetheriaSurfaceBolt::TryHit(AActor* Other) { return false; }
void AAetheriaSurfaceBolt::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
void AAetheriaSurfaceBolt::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult) {}
