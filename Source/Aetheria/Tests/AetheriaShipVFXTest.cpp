// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AetheriaShipBase.h"
#include "AetheriaBeamVFX.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "UObject/UObjectIterator.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Ships with no HitFX / DeathFX set must still take damage and die cleanly (visual hooks are optional). */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaShipVFXNullSafeTest, "Aetheria.Ships.VFX.NullFXSafe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaShipVFXNullSafeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AetheriaShipVFXTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	AAetheriaShipBase* Ship = World->SpawnActor<AAetheriaShipBase>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Ship spawned"), Ship))
	{
		TestNull(TEXT("HitFX defaults to none"), Ship->HitFX.Get());
		TestNull(TEXT("DeathFX defaults to none"), Ship->DeathFX.Get());

		Ship->Shield = 0.0f;
		Ship->Hull = 50.0f;
		Ship->TakeDamage(10.0f, FDamageEvent(), nullptr, nullptr);
		TestTrue(TEXT("Survives a non-lethal hit with no HitFX"), Ship->IsAlive());
		TestEqual(TEXT("Hull reduced by the hit"), Ship->Hull, 40.0f);

		Ship->TakeDamage(10000.0f, FDamageEvent(), nullptr, nullptr);
		TestFalse(TEXT("Dies from a lethal hit with no DeathFX"), Ship->IsAlive());
		TestEqual(TEXT("Hull is zero after death"), Ship->Hull, 0.0f);

		// a second lethal hit on a dead ship changes nothing
		TestEqual(TEXT("Dead ship takes no further damage"), Ship->TakeDamage(10000.0f, FDamageEvent(), nullptr, nullptr), 0.0f);
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

/** Beams with no ImpactFX / MuzzleFX set must still set up a fired beam and an aiming preview cleanly. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaBeamVFXNullSafeTest, "Aetheria.Beams.VFX.NullFXSafe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaBeamVFXNullSafeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AetheriaBeamVFXTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	AAetheriaBeamVFX* Beam = World->SpawnActor<AAetheriaBeamVFX>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Beam spawned"), Beam))
	{
		TestNull(TEXT("ImpactFX defaults to none"), Beam->ImpactFX.Get());
		TestNull(TEXT("MuzzleFX defaults to none"), Beam->MuzzleFX.Get());

		// a wide fired beam (the end-point effects' case) and a lifeless aiming preview
		Beam->Setup(FVector::ZeroVector, FVector(5000.0f, 0.0f, 0.0f), 300.0f, FLinearColor::White, 1.0f);
		TestEqual(TEXT("Fired beam centred on its span"), Beam->GetActorLocation(), FVector(2500.0f, 0.0f, 0.0f));
		Beam->Setup(FVector::ZeroVector, FVector(0.0f, 2000.0f, 0.0f), 40.0f, FLinearColor::White, 0.0f);
		TestEqual(TEXT("Preview beam centred on its span"), Beam->GetActorLocation(), FVector(0.0f, 1000.0f, 0.0f));
	}

	// with effects set, only fired beams wide enough to carry a light show them: never a thin strand beside
	// the main beam, a warning line, or the aiming preview
	UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FreeStylizedLaserBeamVFX/VFX/Hit/NS_Hit_02.NS_Hit_02"));
	if (!TestNotNull(TEXT("Beam impact effect loads"), System))
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		return false;
	}
	auto CountFX = [World]()
	{
		int32 Count = 0;
		for (TObjectIterator<UNiagaraComponent> It; It; ++It)
		{
			if (It->GetWorld() == World)
			{
				++Count;
			}
		}
		return Count;
	};
	auto FireOnce = [World, System](float Width, float Life)
	{
		AAetheriaBeamVFX* Shot = World->SpawnActor<AAetheriaBeamVFX>(FVector::ZeroVector, FRotator::ZeroRotator);
		Shot->ImpactFX = System;
		Shot->MuzzleFX = System;
		Shot->FXColorParameter = TEXT("Color");
		Shot->Setup(FVector::ZeroVector, FVector(5000.0f, 0.0f, 0.0f), Width, FLinearColor::White, Life);
	};
	const int32 Before = CountFX();
	FireOnce(70.0f, 0.5f);   // a strand
	FireOnce(24.0f, 1.8f);   // a warning line
	FireOnce(300.0f, 0.0f);  // a wide aiming preview
	TestEqual(TEXT("Thin fired beams and previews spawn no effects"), CountFX(), Before);
	FireOnce(300.0f, 0.6f);  // the main beam
	TestEqual(TEXT("A wide fired beam spawns its muzzle flash and impact"), CountFX(), Before + 2);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
