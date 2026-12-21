// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaArchiveSentry.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaSentryAIController.h"
#include "AetheriaSurfaceBolt.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

AAetheriaArchiveSentry::AAetheriaArchiveSentry()
{
	PrimaryActorTick.bCanEverTick = true;
	Health = CreateDefaultSubobject<UAetheriaHealthComponent>(TEXT("Health"));
	Health->bRegenerates = false;
	Health->MaxHealth = 60.0f;
	AIControllerClass = AAetheriaSentryAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	GetCharacterMovement()->MaxWalkSpeed = 260.0f;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	bUseControllerRotationYaw = false;
}

void AAetheriaArchiveSentry::BeginPlay()
{
	Super::BeginPlay();
	SpawnTransform = GetActorTransform();
	Health->Restore();
	Health->OnDowned.AddUniqueDynamic(this, &AAetheriaArchiveSentry::HandleDowned);
	if (USkeletalMeshComponent* Body = GetMesh(); Body && Body->GetNumMaterials() > 0)
	{
		CoreMID = Body->CreateAndSetMaterialInstanceDynamic(0);
		// one material instance for every slot, so the whole body flares on the telegraph
		for (int32 Slot = 1; Slot < Body->GetNumMaterials(); ++Slot)
		{
			Body->SetMaterial(Slot, CoreMID);
		}
	}
	if (bDormant)
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		GetCharacterMovement()->DisableMovement(); // without collision a Character finds no floor and falls
	}
}

void AAetheriaArchiveSentry::Wake()
{
	if (!bDormant || IsDead())
	{
		return;
	}
	bDormant = false;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SinceFire = 0.0f; // a moment before the first shot
}

void AAetheriaArchiveSentry::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceFire += DeltaSeconds;
	if (TelegraphLeft < 0.0f)
	{
		return;
	}
	if (IsDead())
	{
		TelegraphLeft = -1.0f;
		return;
	}
	TelegraphLeft -= DeltaSeconds;
	if (CoreMID)
	{
		CoreMID->SetScalarParameterValue(TEXT("Telegraph"), 1.0f - FMath::Clamp(TelegraphLeft / FMath::Max(TelegraphTime, 0.01f), 0.0f, 1.0f));
	}
	if (TelegraphLeft <= KINDA_SMALL_NUMBER)
	{
		TelegraphLeft = -1.0f;
		if (CoreMID)
		{
			CoreMID->SetScalarParameterValue(TEXT("Telegraph"), 0.0f);
		}
		FireAt(AimTarget);
	}
}

void AAetheriaArchiveSentry::BeginTelegraph()
{
	if (!CanTelegraph())
	{
		return;
	}
	TelegraphLeft = TelegraphTime;
	if (USoundBase* Sound = TelegraphSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}

bool AAetheriaArchiveSentry::IsTelegraphing() const
{
	return TelegraphLeft >= 0.0f;
}

bool AAetheriaArchiveSentry::CanTelegraph() const
{
	return !IsDead() && !bDormant && !IsTelegraphing() && SinceFire >= FireInterval - KINDA_SMALL_NUMBER;
}

void AAetheriaArchiveSentry::SetAimTarget(const FVector& Target)
{
	// the aim is fixed when the telegraph starts: a moving Captain can step out of the bolt's path
	if (!IsTelegraphing())
	{
		AimTarget = Target;
	}
}

void AAetheriaArchiveSentry::FireAt(const FVector& Target)
{
	if (IsDead() || !GetWorld())
	{
		return;
	}
	SinceFire = 0.0f;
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
	if (USoundBase* Sound = FireSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Start);
	}
}

void AAetheriaArchiveSentry::ResetToSpawn()
{
	if (IsDead())
	{
		return;
	}
	SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::ResetPhysics);
	Health->Restore();
	bHasSeenCaptain = false; // a fresh attempt: the patrol has not seen this one
	TelegraphLeft = -1.0f;
	SinceFire = FireInterval;
	if (AAetheriaSentryAIController* Brain = Cast<AAetheriaSentryAIController>(GetController()))
	{
		Brain->ResetBrain();
	}
}

bool AAetheriaArchiveSentry::IsDead() const
{
	return Health && Health->IsDown();
}

void AAetheriaArchiveSentry::HandleDowned()
{
	TelegraphLeft = -1.0f;
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement(); // the body stays where it fell
	if (AAetheriaSentryAIController* Brain = Cast<AAetheriaSentryAIController>(GetController()))
	{
		Brain->StopMovement();
	}
	if (CoreMID)
	{
		CoreMID->SetScalarParameterValue(TEXT("CoreGlow"), 0.0f);
	}
	// the body drops out of sight a moment later; the actor stays (dead sentries stay dead across checkpoints)
	if (UWorld* World = GetWorld())
	{
		FTimerHandle Hide;
		World->GetTimerManager().SetTimer(Hide, FTimerDelegate::CreateWeakLambda(this, [this]() { SetActorHiddenInGame(true); }), 2.0f, false);
	}
}
