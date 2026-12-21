// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaShipBase.h"
#include "AetheriaAudio.h"
#include "Components/AudioComponent.h"
#include "AetheriaBeamVFX.h"
#include "AetheriaGameInstance.h"
#include "AetheriaCombatManager.h"
#include "AetheriaMissile.h"
#include "AetheriaPace.h"
#include "AetheriaShipBar.h"
#include "AetheriaTacticalController.h"
#include "AetheriaWeaponVFX.h"
#include "Aetheria.h"
#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace AetheriaShip
{
	const FName FlagshipTag(TEXT("Flagship"));
	const FLinearColor PlayerTracer(1.0f, 0.08f, 0.04f);  // classic red
	const FLinearColor EnemyTracer(0.15f, 1.0f, 0.12f);   // classic green (Tithe)
	const FLinearColor SelectionColor(0.0f, 1.0f, 1.0f);
}

AAetheriaShipBase::AAetheriaShipBase()
{
	// Tick stops while paused, like the combat timers; tactical pause relies on that
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->SetupAttachment(Root);
	Collision->InitSphereRadius(350.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
	HullMesh->SetupAttachment(Collision);
	HullMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SelectionRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SelectionRing"));
	SelectionRing->SetupAttachment(Collision);
	SelectionRing->SetRelativeScale3D(FVector(8.0f, 8.0f, 0.02f));
	SelectionRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SelectionRing->SetCastShadow(false);
	SelectionRing->SetHiddenInGame(true);
	SelectionRing->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		SelectionRing->SetStaticMesh(Cylinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Emissive(TEXT("/Game/Aetheria/Materials/M_Emissive.M_Emissive"));
	if (Emissive.Succeeded())
	{
		SelectionRing->SetMaterial(0, Emissive.Object);
	}

	Muzzle = CreateDefaultSubobject<UArrowComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(Collision);
	Muzzle->SetRelativeLocation(FVector(400.0f, 0.0f, 0.0f));

	HealthBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBar"));
	HealthBar->SetupAttachment(Root);
	HealthBar->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBar->SetDrawSize(FVector2D(140.0f, 22.0f));
	HealthBar->SetRelativeLocation(FVector(0.0f, 0.0f, 500.0f));
	HealthBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BeamVFXClass = TSoftClassPtr<AAetheriaBeamVFX>(FSoftObjectPath(TEXT("/Game/Aetheria/Ships/BP_BeamVFX.BP_BeamVFX_C")));
	ShipBarClass = TSoftClassPtr<UAetheriaShipBar>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_ShipBar.WBP_ShipBar_C")));
}

void AAetheriaShipBase::BeginPlay()
{
	MoveSpeed *= AetheriaPace::Move;
	TurnSpeed *= AetheriaPace::Turn;
	FireInterval *= AetheriaPace::Fire;
	BoltSpeed *= AetheriaPace::Bolt;
	MaxHull *= AetheriaPace::Durability;
	MaxShield *= AetheriaPace::Durability;

	Super::BeginPlay();

	Hull = MaxHull;
	Shield = MaxShield;

	if (Faction == E_Faction::VanceRemnant && TracerColor.Equals(AetheriaShip::PlayerTracer))
	{
		TracerColor = AetheriaShip::EnemyTracer;
	}

	// these timers halt while the game is paused
	FTimerManager& Timers = GetWorldTimerManager();
	if (FireInterval > 0.0f)
	{
		Timers.SetTimer(FireTimer, this, &AAetheriaShipBase::FireTick, FireInterval, true);
	}
	Timers.SetTimer(RegenTimer, this, &AAetheriaShipBase::RegenTick, 0.25f, true);
	if (Faction != E_Faction::Player)
	{
		Timers.SetTimer(AITimer, this, &AAetheriaShipBase::AIThink, 1.0f, true);
	}

	if (UMaterialInstanceDynamic* RingMaterial = SelectionRing->CreateDynamicMaterialInstance(0))
	{
		RingMaterial->SetVectorParameterValue(TEXT("Color"), AetheriaShip::SelectionColor);
	}

	if (!HealthBar->GetWidgetClass())
	{
		if (UClass* BarClass = ShipBarClass.LoadSynchronous())
		{
			HealthBar->SetWidgetClass(BarClass);
		}
	}
	HealthBar->InitWidget();
	if (UAetheriaShipBar* Bar = Cast<UAetheriaShipBar>(HealthBar->GetUserWidgetObject()))
	{
		Bar->SetOwnerShip(this);
	}

	// the drive: bigger hulls rumble lower; static emplacements have none
	if (MoveSpeed > 0.0f)
	{
		const float Pitch = FMath::Clamp(1.45f - MaxHull / 6000.0f, 0.55f, 1.4f);
		EngineAudio = AetheriaAudio::Loop(this, TEXT("S_Engine_Loop"), RootComponent, AetheriaAudio::ERange::Engine,
			0.25f, Pitch * FMath::FRandRange(0.97f, 1.03f));

		// the drive's wake, streaming from the stern
		if (EngineTrailFX)
		{
			const float Radius = Collision ? Collision->GetScaledSphereRadius() : 100.0f;
			if (UNiagaraComponent* Trail = UNiagaraFunctionLibrary::SpawnSystemAttached(EngineTrailFX, RootComponent, NAME_None,
				FVector(-Radius * 0.9f, 0.0f, 0.0f), FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, true,
				ENCPoolMethod::None))
			{
				Trail->SetRelativeScale3D(FVector(VFXScale * FMath::Max(0.1f, Radius / 100.0f)));
			}
		}
	}
}

void AAetheriaShipBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);
	Super::EndPlay(EndPlayReason);
}

void AAetheriaShipBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bIsDead)
	{
		return;
	}
	MissileTick(DeltaSeconds);
	PointDefenseTick(DeltaSeconds);
	if (!CanManeuver())
	{
		return;
	}
	if (bHelmControlled)
	{
		HelmMove(DeltaSeconds);
		return;
	}

	if (AttackTarget && !AttackTarget->IsAlive())
	{
		AttackTarget = nullptr;
	}

	if (bHasMoveOrder)
	{
		if (SteerTowards(MoveTarget, DeltaSeconds, 60.0f))
		{
			bHasMoveOrder = false;
		}
	}
	else if (AttackTarget)
	{
		const FVector TargetLocation = AttackTarget->GetActorLocation();
		if (FVector::Dist2D(GetActorLocation(), TargetLocation) > WeaponRange * 0.85f)
		{
			SteerTowards(TargetLocation, DeltaSeconds, 0.0f);
		}
		else
		{
			FaceTowards(TargetLocation, DeltaSeconds);
		}
	}
}

bool AAetheriaShipBase::SteerTowards(const FVector& Destination, float DeltaSeconds, float Tolerance)
{
	const FVector Location = GetActorLocation();
	const FVector Flat(Destination.X, Destination.Y, Location.Z);
	if (FVector::Dist2D(Location, Flat) <= Tolerance)
	{
		return true;
	}

	FaceTowards(Flat, DeltaSeconds);
	const FVector NewLocation = FMath::VInterpConstantTo(Location, Flat, DeltaSeconds, MoveSpeed);
	SetActorLocation(NewLocation);
	return FVector::Dist2D(NewLocation, Flat) <= Tolerance;
}

void AAetheriaShipBase::FaceTowards(const FVector& Point, float DeltaSeconds)
{
	const FVector Direction = (Point - GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FRotator Desired(0.0f, Direction.Rotation().Yaw, 0.0f);
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Desired, DeltaSeconds, TurnSpeed));
}

void AAetheriaShipBase::IssueMove(FVector Location)
{
	MoveTarget = FVector(Location.X, Location.Y, 0.0f);
	bHasMoveOrder = true;
	AttackTarget = nullptr;
}

void AAetheriaShipBase::IssueAttack(AAetheriaShipBase* Target)
{
	AttackTarget = Target;
	bHasMoveOrder = false;
}

void AAetheriaShipBase::SetSelected(bool bSelected)
{
	SelectionRing->SetHiddenInGame(!bSelected);
	SelectionRing->SetVisibility(bSelected);
}

bool AAetheriaShipBase::IsHostileTo(const AAetheriaShipBase* Other) const
{
	// the Iron Tithe and the Severant hardliners fight on the same side against the fleet
	return Other && (Other->Faction == E_Faction::Player) != (Faction == E_Faction::Player);
}

AAetheriaShipBase* AAetheriaShipBase::FindNearestHostile(float Range) const
{
	AAetheriaShipBase* Nearest = nullptr;
	float NearestDistSq = FMath::Square(Range);

	for (TActorIterator<AAetheriaShipBase> It(GetWorld()); It; ++It)
	{
		AAetheriaShipBase* Ship = *It;
		if (Ship == this || !Ship->IsAlive() || !IsHostileTo(Ship))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared2D(GetActorLocation(), Ship->GetActorLocation());
		if (DistSq <= NearestDistSq)
		{
			Nearest = Ship;
			NearestDistSq = DistSq;
		}
	}
	return Nearest;
}

AAetheriaShipBase* AAetheriaShipBase::FindFlagship(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AAetheriaShipBase> It(World); It; ++It)
	{
		if (It->IsAlive() && It->Tags.Contains(AetheriaShip::FlagshipTag))
		{
			return *It;
		}
	}
	return nullptr;
}

FText AAetheriaShipBase::GetBarLabel() const
{
	return DisplayName;
}

void AAetheriaShipBase::FireTick()
{
	if (bIsDead)
	{
		return;
	}

	// at the helm the guns answer the trigger, not the targeting computer
	if (bHelmControlled)
	{
		if (bHelmFiring)
		{
			FireAtPoint(HelmAim);
		}
		return;
	}

	AAetheriaShipBase* Target = nullptr;
	if (AttackTarget && AttackTarget->IsAlive()
		&& FVector::Dist2D(GetActorLocation(), AttackTarget->GetActorLocation()) <= WeaponRange)
	{
		Target = AttackTarget;
	}
	else
	{
		Target = FindNearestHostile(WeaponRange);
	}

	if (!Target)
	{
		return;
	}

	UGameplayStatics::ApplyDamage(Target, WeaponDamage * DamageMultiplier, nullptr, this, UDamageType::StaticClass());
	FireBolt(Target, BoltWidth);
	++ShotsFired;
}

namespace AetheriaHitFX
{
	constexpr float MinGap = 0.12f;
	TMap<TWeakObjectPtr<const AActor>, float> LastShown;

	/** True at most once per MinGap per ship; forgets ships that are gone. */
	bool Due(const AActor* Ship, float Now)
	{
		if (LastShown.Num() > 256)
		{
			for (auto It = LastShown.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid())
				{
					It.RemoveCurrent();
				}
			}
		}
		float& Last = LastShown.FindOrAdd(Ship, -1.0e6f);
		if (Now >= Last && Now - Last < MinGap)
		{
			return false;
		}
		Last = Now;
		return true;
	}
}

float AAetheriaShipBase::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Amount = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (bIsDead || Amount <= 0.0f)
	{
		return 0.0f;
	}

	LastHitTime = GetGameTime();

	// shields absorb first, then hull
	const float Absorbed = FMath::Min(Shield, Amount);
	Shield -= Absorbed;
	Hull = FMath::Max(0.0f, Hull - (Amount - Absorbed));

	OnDamaged(Amount);
	OnShipDamaged.Broadcast(this);
	const FVector ImpactPoint = DamageCauser
		? GetActorLocation() + (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal() * Collision->GetScaledSphereRadius() * 0.8f
		: GetActorLocation();
	// one flare or burst per ship at a time, however fast the bolts land
	if (AetheriaHitFX::Due(this, GetGameTime()))
	{
		if (Absorbed > 0.0f && ShieldHitFX)
		{
			// the barrier flares where it took the shot, in the ship's own colour: crystal cyan for the fleet
			const FLinearColor Barrier = Faction == E_Faction::Player ? FLinearColor(0.3f, 0.85f, 1.0f) : TracerColor;
			const float Scale = 0.35f * VFXScale * FMath::Max(0.1f, Collision->GetScaledSphereRadius() / 100.0f);
			if (UNiagaraComponent* Flare = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ShieldHitFX, ImpactPoint,
				(ImpactPoint - GetActorLocation()).Rotation(), FVector(FMath::Min(Scale, 2.5f)), true, false, ENCPoolMethod::AutoRelease))
			{
				Flare->SetVariableLinearColor(TEXT("Color"), Barrier);
				Flare->Activate(true);
			}
		}
		if (Amount > Absorbed)
		{
			SpawnShipFX(HitFX, ImpactPoint);         // sparks off the hull
		}
	}

	// once the hull is badly holed she trails smoke and fire until the end
	if (!SmokeComponent && DamageSmokeFX && Hull > 0.0f && Hull < MaxHull * 0.4f)
	{
		SmokeComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(DamageSmokeFX, RootComponent, NAME_None,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, true, ENCPoolMethod::None);
		if (SmokeComponent)
		{
			SmokeComponent->SetRelativeScale3D(FVector(VFXScale * FMath::Max(0.1f, Collision->GetScaledSphereRadius() / 100.0f)));
		}
	}

	if (Hull <= 0.0f)
	{
		Die();
	}
	return Amount;
}

void AAetheriaShipBase::SpawnShipFX(UNiagaraSystem* System, const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!System || !World)
	{
		return;
	}
	const float Scale = VFXScale * FMath::Max(0.1f, Collision ? Collision->GetScaledSphereRadius() / 100.0f : 1.0f);
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Location, GetActorRotation(), FVector(Scale),
		true, true, ENCPoolMethod::AutoRelease);
}

void AAetheriaShipBase::RegenTick()
{
	if (!bIsDead && GetGameTime() - LastHitTime >= ShieldRegenDelay)
	{
		Shield = FMath::Min(MaxShield, Shield + ShieldRegenPerSec * 0.25f);
	}
}

namespace AetheriaShipFX
{
	constexpr float ShakeRadius = 6000.0f;
	constexpr float CommandViewShake = 0.4f;

	/** Shakes each local player's camera by how close its view focus is to the blast: full at the helm, softer
	 *  from the overhead command view. */
	void ShakeNearbyCameras(const AAetheriaShipBase* Ship)
	{
		UWorld* World = Ship->GetWorld();
		if (!World || !Ship->ImpactShake)
		{
			return;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (!PC || !PC->IsLocalController())
			{
				continue;
			}
			const APawn* Focus = PC->GetPawn();
			const AAetheriaTacticalController* Tactical = Cast<AAetheriaTacticalController>(PC);
			const AActor* Centre = (Tactical && Tactical->IsAtHelm()) ? static_cast<const AActor*>(AAetheriaShipBase::FindFlagship(Ship)) : static_cast<const AActor*>(Focus);
			if (!Centre)
			{
				continue;
			}
			const float Distance = FVector::Dist2D(Centre->GetActorLocation(), Ship->GetActorLocation());
			if (Distance >= ShakeRadius)
			{
				continue;
			}
			const float Scale = (1.0f - Distance / ShakeRadius) * ((Tactical && Tactical->IsAtHelm()) ? 1.0f : CommandViewShake)
				* FMath::Clamp(Ship->VFXScale, 0.25f, 2.0f);
			PC->ClientStartCameraShake(Ship->ImpactShake, Scale);
		}
	}
}

void AAetheriaShipBase::Die()
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	Hull = 0.0f;
	GetWorldTimerManager().ClearAllTimersForObject(this);
	SpawnShipFX(DeathFX, GetActorLocation());
	TArray<UNiagaraComponent*> Attached;
	GetComponents(Attached);
	for (UNiagaraComponent* Effect : Attached)
	{
		Effect->DeactivateImmediate();   // the wake and the smoke die with her (the hull is hidden at once)
	}
	if (bCapitalShip)
	{
		SpawnShipFX(ShockwaveFX, GetActorLocation());
	}
	AetheriaShipFX::ShakeNearbyCameras(this);
	OnShipDestroyed.Broadcast(this);
	if (bCapitalShip)
	{
		OnCapitalDestroyed.Broadcast(this);
		if (AAetheriaCombatManager* Battle = Cast<AAetheriaCombatManager>(Manager))
		{
			Battle->OnCinematicEvent.Broadcast(this);
		}
	}

	if (EngineAudio)
	{
		EngineAudio->FadeOut(0.3f, 0.0f);
	}
	AetheriaAudio::PlayAt(this, TEXT("S_Explosion_Ship"), GetActorLocation(), AetheriaAudio::ERange::Battle,
		FMath::Clamp(0.55f + MaxHull / 8000.0f, 0.6f, 1.0f), FMath::FRandRange(0.9f, 1.08f), TEXT("Explosion"));

	// fireball with a white-hot core and a few secondary bursts around the hull
	const FVector Location = GetActorLocation();
	const float Radius = Collision->GetScaledSphereRadius();
	UWorld* World = GetWorld();
	// the fleet's hulls burn out in cold crystal light; everyone else's in fire
	const bool bFleet = Faction == E_Faction::Player;
	const FLinearColor Fireball = bFleet ? FLinearColor(0.25f, 0.85f, 1.0f) : FLinearColor(1.0f, 0.45f, 0.12f);
	const FLinearColor Core = bFleet ? FLinearColor(0.85f, 0.97f, 1.0f) : FLinearColor(1.0f, 0.9f, 0.75f);
	const FLinearColor Secondary = bFleet ? FLinearColor(0.4f, 0.75f, 1.0f) : FLinearColor(1.0f, 0.55f, 0.2f);
	const float Size = FMath::Clamp(VFXScale, 0.5f, 3.0f);
	AAetheriaImpactFlash::Spawn(World, Location, Fireball, Radius * 3.0f * Size, 1.1f, 1500.0f);
	AAetheriaImpactFlash::Spawn(World, Location, Core, Radius * 1.4f * Size, 0.45f, 800.0f);
	for (int32 Burst = 0; Burst < (bCapitalShip ? 6 : 3); ++Burst)
	{
		const FVector Offset = FMath::VRand() * Radius * FMath::FRandRange(0.4f, 0.9f);
		AAetheriaImpactFlash::Spawn(World, Location + FVector(Offset.X, Offset.Y, Offset.Z * 0.3f),
			Secondary, Radius * FMath::FRandRange(0.8f, 1.4f) * Size, FMath::FRandRange(0.5f, 0.9f), 300.0f);
	}

	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
	SetLifeSpan(2.0f);
}

void AAetheriaShipBase::AIThink()
{
	if (bIsDead)
	{
		return;
	}

	AAetheriaShipBase* Flagship = FindFlagship(this);

	if (bTargetsFlagship && Flagship)
	{
		if (AttackTarget != Flagship)
		{
			IssueAttack(Flagship);
		}
		return;
	}

	if (AAetheriaShipBase* Nearest = FindNearestHostile(AggroRange))
	{
		if (AttackTarget != Nearest)
		{
			IssueAttack(Nearest);
		}
	}
	else if (Flagship)
	{
		IssueMove(Flagship->GetActorLocation());
	}
}

void AAetheriaShipBase::FireBolt(const AActor* Target, float Width) const
{
	if (Target)
	{
		AAetheriaLaserBolt::Spawn(GetWorld(), Muzzle->GetComponentLocation(), Target->GetActorLocation(), TracerColor, Width, BoltSpeed);
		// the fleet's red bolts, the Tithe's green, the Severants' blue each have their own report
		const TCHAR* Kind = Faction == E_Faction::Player ? TEXT("S_Blaster_Fleet")
			: (Faction == E_Faction::VanceRemnant ? TEXT("S_Blaster_Tithe") : TEXT("S_Blaster_Severant"));
		AetheriaAudio::PlayAt(this, AetheriaAudio::Variant(Kind, 3), Muzzle->GetComponentLocation(),
			AetheriaAudio::ERange::Battle, 0.4f, FMath::FRandRange(0.94f, 1.06f), TEXT("Blaster"));
	}
}

AAetheriaBeamVFX* AAetheriaShipBase::SpawnBeam(const FVector& Start, const FVector& End, float Width, const FLinearColor& Color, float Life) const
{
	UClass* Class = BeamVFXClass.LoadSynchronous();
	if (!Class)
	{
		Class = AAetheriaBeamVFX::StaticClass();
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAetheriaBeamVFX* Beam = GetWorld()->SpawnActor<AAetheriaBeamVFX>(Class, FTransform(Start), Params);
	if (Beam)
	{
		Beam->Setup(Start, End, Width, Color, Life);
	}
	return Beam;
}

void AAetheriaShipBase::PostComms(E_Speaker Speaker, const FString& Message)
{
	UE_LOG(LogAetheria, Log, TEXT("[%s] %s"), *UEnum::GetValueAsString(Speaker), *Message);
	OnShipMessage.Broadcast(this, Speaker, FText::FromString(Message));
}

UAetheriaGameInstance* AAetheriaShipBase::GetAetheriaGameInstance() const
{
	return Cast<UAetheriaGameInstance>(GetGameInstance());
}

float AAetheriaShipBase::GetGameTime() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0f;
}

// ---- Epic battles (stubs until Task 2/3) ----
void AAetheriaShipBase::FireAtPoint(const FVector& Point)
{
	if (bIsDead || !GetWorld())
	{
		return;
	}
	// the bolt flies to the crosshair, out to weapon range; a hostile near its path takes the hit
	const FVector From = GetActorLocation();
	FVector Aim(Point.X, Point.Y, From.Z);
	if (FVector::Dist2D(From, Aim) > WeaponRange)
	{
		Aim = From + (Aim - From).GetSafeNormal2D() * WeaponRange;
	}
	AAetheriaShipBase* Hit = nullptr;
	float Best = FMath::Square(450.0f);
	for (TActorIterator<AAetheriaShipBase> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->IsAlive() && IsHostileTo(*It))
		{
			const FVector Closest = FMath::ClosestPointOnSegment(It->GetActorLocation(), From, Aim);
			const float D = FVector::DistSquared2D(Closest, It->GetActorLocation());
			if (D < Best)
			{
				Best = D;
				Hit = *It;
			}
		}
	}
	AAetheriaLaserBolt::Spawn(GetWorld(), Muzzle->GetComponentLocation(), Hit ? Hit->GetActorLocation() : Aim, TracerColor, BoltWidth, BoltSpeed);
	if (Hit)
	{
		UGameplayStatics::ApplyDamage(Hit, WeaponDamage * DamageMultiplier, nullptr, this, UDamageType::StaticClass());
	}
	++ShotsFired;
}

void AAetheriaShipBase::HelmMove(float DeltaSeconds)
{
	FRotator Facing = GetActorRotation();
	Facing.Yaw += FMath::Clamp(HelmTurn, -1.0f, 1.0f) * TurnSpeed * DeltaSeconds;
	SetActorRotation(Facing);
	const FVector Step = Facing.Vector().GetSafeNormal2D() * MoveSpeed * FMath::Clamp(HelmThrottle, 0.0f, 1.0f) * DeltaSeconds;
	SetActorLocation(GetActorLocation() + Step);
}

void AAetheriaShipBase::MissileTick(float DeltaSeconds)
{
	SinceMissiles += DeltaSeconds;
	if (MissileSalvo <= 0 || SinceMissiles < MissileInterval || !GetWorld())
	{
		return;
	}
	AAetheriaShipBase* Target = AttackTarget && AttackTarget->IsAlive() ? AttackTarget.Get() : FindNearestHostile(WeaponRange * 1.6f);
	if (!Target)
	{
		return;
	}
	SinceMissiles = 0.0f;
	UClass* Class = MissileClass ? MissileClass.Get() : AAetheriaMissile::StaticClass();
	const FVector From = Muzzle->GetComponentLocation();
	const float BaseYaw = (Target->GetActorLocation() - From).Rotation().Yaw;
	for (int32 i = 0; i < MissileSalvo; ++i)
	{
		const float Spread = MissileSalvo > 1 ? FMath::Lerp(-15.0f, 15.0f, float(i) / float(MissileSalvo - 1)) : 0.0f;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AAetheriaMissile* Missile = GetWorld()->SpawnActor<AAetheriaMissile>(Class, From, FRotator(0.0f, BaseYaw + Spread, 0.0f), Params))
		{
			Missile->Launch(this, Target, MissileDamage * DamageMultiplier);
			Missile->SetActorRotation(FRotator(0.0f, BaseYaw + Spread, 0.0f)); // fan out, then home in
		}
	}
}

void AAetheriaShipBase::PointDefenseTick(float DeltaSeconds)
{
	SincePointDefense += DeltaSeconds;
	if (PointDefenseRange <= 0.0f || SincePointDefense < PointDefenseInterval || !GetWorld())
	{
		return;
	}
	AAetheriaMissile* Nearest = nullptr;
	float Best = FMath::Square(PointDefenseRange);
	for (TActorIterator<AAetheriaMissile> It(GetWorld()); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && It->IsHostileTo(this))
		{
			const float D = FVector::DistSquared2D(GetActorLocation(), It->GetActorLocation());
			if (D <= Best)
			{
				Best = D;
				Nearest = *It;
			}
		}
	}
	if (Nearest)
	{
		SincePointDefense = 0.0f;
		const FLinearColor Tracer = Faction == E_Faction::Player ? FLinearColor(0.55f, 0.95f, 1.0f) : FLinearColor(1.0f, 0.5f, 0.2f);
		AAetheriaLaserBolt::Spawn(GetWorld(), Muzzle->GetComponentLocation(), Nearest->GetActorLocation(), Tracer, 5.0f, 30000.0f);
		Nearest->Intercept();
	}
}
