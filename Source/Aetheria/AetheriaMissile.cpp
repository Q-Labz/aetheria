// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaMissile.h"
#include "AetheriaShipBase.h"
#include "AetheriaWeaponVFX.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

namespace AetheriaMissileFX
{
	/** Which side fired: kept on the missile so it still knows its enemies after its ship is gone */
	const FName PlayerSide(TEXT("MissilePlayerSide"));
	const FLinearColor EnemyGlow(1.0f, 0.35f, 0.1f);
	const FLinearColor PlayerGlow(0.45f, 0.9f, 1.0f);
}

AAetheriaMissile::AAetheriaMissile()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(false);
}

bool AAetheriaMissile::IsHostileTo(const AAetheriaShipBase* Ship) const
{
	// the fleet against everyone else, as for ships
	return Ship && (Ship->Faction == E_Faction::Player) != Tags.Contains(AetheriaMissileFX::PlayerSide);
}

void AAetheriaMissile::Launch(AAetheriaShipBase* Shooter, AAetheriaShipBase* Target, float Damage)
{
	ShooterShip = Shooter;
	TargetShip = Target;
	MissileDamage = Damage;
	Age = 0.0f;
	bSpent = false;
	if (Shooter && Shooter->Faction == E_Faction::Player)
	{
		Tags.AddUnique(AetheriaMissileFX::PlayerSide);
	}
	if (!Body->GetStaticMesh())
	{
		Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Body->SetWorldScale3D(FVector(0.35f, 0.18f, 0.18f));
	}
	if (Target)
	{
		SetActorRotation(FRotator(0.0f, (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.0f));
	}
	if (TrailFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(TrailFX, Body, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::SnapToTarget, true);
	}
}

void AAetheriaMissile::Intercept()
{
	if (bSpent)
	{
		return;
	}
	bSpent = true;
	const bool bPlayer = Tags.Contains(AetheriaMissileFX::PlayerSide);
	AAetheriaImpactFlash::Spawn(GetWorld(), GetActorLocation(), bPlayer ? AetheriaMissileFX::PlayerGlow : AetheriaMissileFX::EnemyGlow, 160.0f, 0.35f, 600.0f);
	if (PopFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, PopFX, GetActorLocation());
	}
	Destroy();
}

void AAetheriaMissile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bSpent)
	{
		return;
	}
	Age += DeltaSeconds;
	if (Age >= Lifetime)
	{
		Intercept(); // burns out
		return;
	}

	// a dead target: chase the nearest other ship of the same side, or fly on until burnt out
	AAetheriaShipBase* Target = TargetShip.Get();
	if (!Target || !Target->IsAlive())
	{
		Target = nullptr;
		float Best = TNumericLimits<float>::Max();
		for (TActorIterator<AAetheriaShipBase> It(GetWorld()); It; ++It)
		{
			if (It->IsAlive() && IsHostileTo(*It))
			{
				const float D = FVector::DistSquared2D(GetActorLocation(), It->GetActorLocation());
				if (D < Best)
				{
					Best = D;
					Target = *It;
				}
			}
		}
		TargetShip = Target;
	}

	FRotator Facing = GetActorRotation();
	if (Target)
	{
		const float Desired = (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
		Facing.Yaw = FMath::FixedTurn(Facing.Yaw, Desired, TurnRate * DeltaSeconds);
		SetActorRotation(Facing);
	}
	SetActorLocation(GetActorLocation() + Facing.Vector() * Speed * DeltaSeconds);

	if (Target)
	{
		const float Reach = HitRadius + (Target->GetCollision() ? Target->GetCollision()->GetScaledSphereRadius() : 0.0f);
		if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= Reach)
		{
			UGameplayStatics::ApplyDamage(Target, MissileDamage, nullptr, ShooterShip.Get(), UDamageType::StaticClass());
			bSpent = true;
			AAetheriaImpactFlash::Spawn(GetWorld(), GetActorLocation(), FLinearColor(1.0f, 0.6f, 0.25f), 260.0f, 0.5f, 1200.0f);
			Destroy();
		}
	}
}
