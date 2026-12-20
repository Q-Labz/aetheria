// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCaptainCharacter.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaMissionDirector.h"
#include "AetheriaScanTargetComponent.h"
#include "AetheriaSurfaceBolt.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectIterator.h"

AAetheriaCaptainCharacter::AAetheriaCaptainCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.0f, 90.0f);

	// the body turns to face where it moves; aiming turns it to the camera instead
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	Move->MaxWalkSpeed = WalkSpeed;
	Move->JumpZVelocity = 500.0f;
	Move->AirControl = 0.35f;

	// over the right shoulder
	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(RootComponent);
	Boom->TargetArmLength = BoomLength;
	Boom->SocketOffset = FVector(0.0f, 55.0f, 65.0f);
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 14.0f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
	Camera->FieldOfView = 80.0f;

	Health = CreateDefaultSubobject<UAetheriaHealthComponent>(TEXT("Health"));
}

void AAetheriaCaptainCharacter::BeginPlay()
{
	Super::BeginPlay();
	Health->Restore();
	Health->OnDowned.AddUniqueDynamic(this, &AAetheriaCaptainCharacter::HandleDowned);
	if (Boom)
	{
		Boom->TargetArmLength = BoomLength;
	}
}

void AAetheriaCaptainCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceFire += DeltaSeconds;
	if (Boom)
	{
		Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, bAiming ? AimBoomLength : BoomLength, DeltaSeconds, 10.0f);
	}
}

void AAetheriaCaptainCharacter::SetAiming(bool bAim)
{
	bAiming = bAim;
	bUseControllerRotationYaw = bAim;
	GetCharacterMovement()->bOrientRotationToMovement = !bAim;
	SetSprinting(bSprinting && !bAim);
}

void AAetheriaCaptainCharacter::SetSprinting(bool bSprint)
{
	bSprinting = bSprint && !bAiming;
	GetCharacterMovement()->MaxWalkSpeed = bAiming ? AimWalkSpeed : (bSprinting ? SprintSpeed : WalkSpeed);
}

bool AAetheriaCaptainCharacter::IsAiming() const
{
	return bAiming;
}

void AAetheriaCaptainCharacter::Fire()
{
	if (SinceFire < FireInterval || Health->IsDown() || !GetWorld())
	{
		return;
	}
	SinceFire = 0.0f;

	// from the hand (or chest height when the mesh has no such socket) toward what the camera looks at
	const USkeletalMeshComponent* Body = GetMesh();
	const FVector Start = (Body && Body->DoesSocketExist(MuzzleSocket))
		? Body->GetSocketLocation(MuzzleSocket) + GetActorForwardVector() * 30.0f
		: GetActorLocation() + GetActorForwardVector() * 60.0f + FVector(0.0f, 0.0f, 40.0f);
	FVector Aim = Start + GetActorForwardVector() * 10000.0f;
	if (Camera)
	{
		const FVector CamStart = Camera->GetComponentLocation();
		const FVector CamEnd = CamStart + Camera->GetForwardVector() * 10000.0f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CaptainAim), false, this);
		Aim = GetWorld()->LineTraceSingleByChannel(Hit, CamStart, CamEnd, ECC_Visibility, Params) ? Hit.ImpactPoint : CamEnd;
	}

	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	Spawn.Instigator = this;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* Class = BoltClass ? BoltClass.Get() : AAetheriaSurfaceBolt::StaticClass();
	if (AAetheriaSurfaceBolt* Bolt = GetWorld()->SpawnActor<AAetheriaSurfaceBolt>(Class, Start, (Aim - Start).Rotation(), Spawn))
	{
		Bolt->Launch(Aim - Start, BoltSpeed, BoltDamage, this);
	}
	if (USoundBase* Sound = FireSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Start);
	}
}

UAetheriaScanTargetComponent* AAetheriaCaptainCharacter::FindScanTarget() const
{
	UAetheriaScanTargetComponent* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	const UWorld* World = GetWorld();
	for (TObjectIterator<UAetheriaScanTargetComponent> It; It; ++It)
	{
		UAetheriaScanTargetComponent* Target = *It;
		if (!IsValid(Target) || Target->GetWorld() != World || Target->IsScanned() || !Target->IsRegistered())
		{
			continue;
		}
		const float Dist = FVector::Dist(Target->GetComponentLocation(), GetActorLocation());
		if (Dist <= Target->ScanRange && Dist < BestDist)
		{
			Best = Target;
			BestDist = Dist;
		}
	}
	return Best;
}

AActor* AAetheriaCaptainCharacter::FindInteractable() const
{
	AActor* Best = nullptr;
	float BestDist = 250.0f;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("Interactable")))
		{
			const float Dist = FVector::Dist(It->GetActorLocation(), GetActorLocation());
			if (Dist <= BestDist)
			{
				Best = *It;
				BestDist = Dist;
			}
		}
	}
	return Best;
}

bool AAetheriaCaptainCharacter::TryScanOrInteract()
{
	if (Health->IsDown())
	{
		return false;
	}
	UAetheriaScanTargetComponent* Target = FindScanTarget();
	AActor* Thing = FindInteractable();
	const float TargetDist = Target ? FVector::Dist(Target->GetComponentLocation(), GetActorLocation()) : TNumericLimits<float>::Max();
	const float ThingDist = Thing ? FVector::Dist(Thing->GetActorLocation(), GetActorLocation()) : TNumericLimits<float>::Max();

	if (Target && TargetDist <= ThingDist)
	{
		Target->MarkScanned();
		if (AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this))
		{
			Director->RecordScan(Target);
		}
		if (USoundBase* Sound = ScanSound.LoadSynchronous())
		{
			UGameplayStatics::PlaySound2D(this, Sound);
		}
		return true;
	}
	if (Thing)
	{
		// interactables are Blueprints with an "OnInteract" event (doors, the core, the shuttle)
		Thing->Tags.Remove(TEXT("Interactable"));
		if (UFunction* Event = Thing->FindFunction(TEXT("OnInteract")))
		{
			Thing->ProcessEvent(Event, nullptr);
		}
		return true;
	}
	return false;
}

void AAetheriaCaptainCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// a fall into the shaft (not a jump or a step down between pads) is fatal: restart at the checkpoint
	if (Health && !Health->IsDown() && -GetCharacterMovement()->Velocity.Z > FatalFallSpeed)
	{
		Health->ApplyDamage(Health->GetHealth() + 1.0f);
	}
}

void AAetheriaCaptainCharacter::HandleDowned()
{
	SetAiming(false);
	if (AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this))
	{
		Director->OnCaptainDowned();
	}
}
