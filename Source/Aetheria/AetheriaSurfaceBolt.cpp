// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceBolt.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaCaptainCharacter.h"
#include "AetheriaCompanionCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

AAetheriaSurfaceBolt::AAetheriaSurfaceBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(8.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision); // hits come from the per-tick trace
	RootComponent = Collision;

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->CastShadow = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Visual->SetStaticMesh(Sphere.Object);
		Visual->SetRelativeScale3D(FVector(0.35f, 0.08f, 0.08f)); // a short streak along the flight
	}
}

void AAetheriaSurfaceBolt::Launch(const FVector& Direction, float Speed, float Damage, AActor* Shooter)
{
	Velocity = Direction.GetSafeNormal() * Speed;
	BoltDamage = Damage;
	Owner_ = Shooter;
	if (!Velocity.IsNearlyZero())
	{
		SetActorRotation(Velocity.Rotation());
	}
}

bool AAetheriaSurfaceBolt::TryHit(AActor* Other)
{
	if (bSpent || !Other || Other == Owner_.Get() || Other == this)
	{
		return false;
	}
	// the landing party does not shoot itself: the Captain's and the squadmate's bolts pass through each other
	auto Friendly = [](const AActor* Actor) { return Actor && (Actor->IsA<AAetheriaCaptainCharacter>() || Actor->IsA<AAetheriaCompanionCharacter>()); };
	if (Friendly(Owner_.Get()) && Friendly(Other))
	{
		return false;
	}
	UAetheriaHealthComponent* Health = Other->FindComponentByClass<UAetheriaHealthComponent>();
	if (!Health)
	{
		return false;
	}
	Health->ApplyDamage(BoltDamage);
	bSpent = true;
	Destroy();
	return true;
}

void AAetheriaSurfaceBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (bSpent || Age > LifeSeconds)
	{
		Destroy();
		return;
	}
	const FVector From = GetActorLocation();
	const FVector To = From + Velocity * DeltaSeconds;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AetheriaBolt), false, this);
	if (AActor* Shooter = Owner_.Get())
	{
		Params.AddIgnoredActor(Shooter);
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FHitResult Hit;
	if (GetWorld() && GetWorld()->LineTraceSingleByObjectType(Hit, From, To, Objects, Params))
	{
		if (!TryHit(Hit.GetActor()))
		{
			Destroy(); // walls and props stop it
		}
		return;
	}
	SetActorLocation(To);
}

void AAetheriaSurfaceBolt::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	TryHit(OtherActor);
}
