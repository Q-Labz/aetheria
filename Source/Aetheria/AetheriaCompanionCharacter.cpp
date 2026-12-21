// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCompanionCharacter.h"
#include "AetheriaCompanionAIController.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaSurfaceBolt.h"
#include "GameFramework/CharacterMovementComponent.h"

AAetheriaCompanionCharacter::AAetheriaCompanionCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	Health = CreateDefaultSubobject<UAetheriaHealthComponent>(TEXT("Health"));
	AIControllerClass = AAetheriaCompanionAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = true;
		Move->MaxWalkSpeed = 520.0f; // keeps up with a walking Captain, falls behind a sprint a little
	}
}

void AAetheriaCompanionCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (Health)
	{
		Health->OnDowned.AddUniqueDynamic(this, &AAetheriaCompanionCharacter::HandleDowned);
	}
}

bool AAetheriaCompanionCharacter::IsDowned() const
{
	return bDowned;
}

bool AAetheriaCompanionCharacter::CanFire() const
{
	return !bDowned && SinceFired >= FireInterval;
}

void AAetheriaCompanionCharacter::FireAt(const FVector& Target)
{
	if (!CanFire() || !GetWorld())
	{
		return;
	}
	SinceFired = 0.0f;
	const FVector Start = GetActorLocation() + GetActorForwardVector() * 60.0f + FVector(0.0f, 0.0f, 50.0f);
	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	Spawn.Instigator = this;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* Class = BoltClass ? BoltClass.Get() : AAetheriaSurfaceBolt::StaticClass();
	if (AAetheriaSurfaceBolt* Bolt = GetWorld()->SpawnActor<AAetheriaSurfaceBolt>(Class, Start, (Target - Start).Rotation(), Spawn))
	{
		Bolt->Launch(Target - Start, BoltSpeed, BoltDamage, this);
	}
}

void AAetheriaCompanionCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceFired += DeltaSeconds;
	if (bDowned && Health && !Health->IsDown())
	{
		// restored from outside (a checkpoint respawn with the Captain): up at once
		bDowned = false;
		DownedFor = 0.0f;
	}
	if (bDowned)
	{
		DownedFor += DeltaSeconds;
		if (DownedFor >= RecoverSeconds)
		{
			// back on their feet: a squadmate never has to be rescued to finish a mission
			bDowned = false;
			DownedFor = 0.0f;
			if (Health)
			{
				Health->Restore();
			}
		}
	}
}

void AAetheriaCompanionCharacter::HandleDowned()
{
	bDowned = true;
	DownedFor = 0.0f;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
}
