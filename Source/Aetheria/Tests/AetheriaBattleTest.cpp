// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AetheriaCombatManager.h"
#include "AetheriaGameInstance.h"
#include "AetheriaMissile.h"
#include "AetheriaShipBase.h"
#include "AetheriaTacticalController.h"
#include "Engine/DamageEvents.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "AetheriaTacticalRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace AetheriaBattleTest
{
	struct FBattleWorld
	{
		UWorld* World = nullptr;
		FBattleWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AetheriaBattleTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
		}
		~FBattleWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		void Run(float Seconds, float Step = 1.0f / 60.0f)
		{
			// test worlds do not tick their actors: advance timers and every live actor by hand
			for (float T = 0.0f; T < Seconds; T += Step)
			{
				++GFrameCounter; // the timer manager ticks once per engine frame
				World->GetTimerManager().Tick(Step);
				TArray<AActor*> Live;
				for (TActorIterator<AActor> It(World); It; ++It)
				{
					if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->IsActorTickEnabled()
						&& (It->IsA<AAetheriaShipBase>() || It->IsA<AAetheriaMissile>()))
					{
						Live.Add(*It);
					}
				}
				for (AActor* A : Live)
				{
					if (IsValid(A) && !A->IsActorBeingDestroyed())
					{
						A->Tick(Step);
					}
				}
			}
		}
	};

	AAetheriaShipBase* Ship(UWorld* World, const FVector& At, E_Faction Faction, float Yaw = 0.0f)
	{
		AAetheriaShipBase* S = World->SpawnActor<AAetheriaShipBase>(At, FRotator(0.0f, Yaw, 0.0f));
		if (S && !S->HasActorBegunPlay())
		{
			S->DispatchBeginPlay();
		}
		if (S)
		{
			S->Faction = Faction;
			S->AggroRange = 0.0f; // no AI wandering unless a test asks for it
			S->WeaponDamage = 0.0f; // guns fire (shots counted) but only missiles do damage in these tests
		}
		return S;
	}

	AAetheriaMissile* Missile(UWorld* World, AAetheriaShipBase* From, AAetheriaShipBase* At, float Damage)
	{
		AAetheriaMissile* M = World->SpawnActor<AAetheriaMissile>(From->GetActorLocation(), FRotator::ZeroRotator);
		if (M && !M->HasActorBegunPlay())
		{
			M->DispatchBeginPlay();
		}
		if (M)
		{
			M->Launch(From, At, Damage);
		}
		return M;
	}

	FS_Battle TwoGroupBattle(float WaveAt, float WithdrawPct = 0.0f)
	{
		FS_Battle B;
		FS_BattleGroup First;
		First.ShipClass = AAetheriaShipBase::StaticClass();
		First.Count = 1;
		FS_BattleGroup Wave;
		Wave.ShipClass = AAetheriaShipBase::StaticClass();
		Wave.Count = 2;
		Wave.ArriveAfterSeconds = WaveAt;
		B.Groups = { First, Wave };
		B.WithdrawAtHullPct = WithdrawPct;
		return B;
	}

	int32 LiveEnemies(const AAetheriaCombatManager* M)
	{
		int32 N = 0;
		for (const AAetheriaShipBase* S : M->EnemyShips)
		{
			N += S && S->IsAlive() ? 1 : 0;
		}
		return N;
	}

	void Kill(AAetheriaShipBase* S)
	{
		S->TakeDamage(1.0e7f, FDamageEvent(), nullptr, nullptr);
	}
}

using namespace AetheriaBattleTest;

// ---- Task 2: missiles and point defence ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattlePDTest, "Aetheria.Battle.PointDefenceStopsMissile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattlePDTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaShipBase* Flag = Ship(W.World, FVector::ZeroVector, E_Faction::Player);
	AAetheriaShipBase* Foe = Ship(W.World, FVector(3000.0f, 0.0f, 0.0f), E_Faction::VanceRemnant, 180.0f);
	Flag->PointDefenseRange = 900.0f;
	Flag->PointDefenseInterval = 0.25f;
	AAetheriaMissile* M = Missile(W.World, Foe, Flag, 60.0f);
	TestNotNull(TEXT("Missile"), M);
	W.Run(3.0f);
	TestTrue(TEXT("Shot down"), !IsValid(M) || M->IsActorBeingDestroyed());
	TestEqual(TEXT("Hull untouched"), Flag->Hull, Flag->MaxHull);
	TestEqual(TEXT("Shield untouched"), Flag->Shield, Flag->MaxShield);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleMissileHitsTest, "Aetheria.Battle.MissileHitsWithoutPD",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleMissileHitsTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaShipBase* Flag = Ship(W.World, FVector::ZeroVector, E_Faction::Player);
	AAetheriaShipBase* Foe = Ship(W.World, FVector(3000.0f, 0.0f, 0.0f), E_Faction::VanceRemnant, 180.0f);
	Missile(W.World, Foe, Flag, 60.0f);
	W.Run(3.0f);
	const float Lost = (Flag->MaxHull - Flag->Hull) + (Flag->MaxShield - Flag->Shield);
	TestTrue(TEXT("The missile's damage landed"), FMath::IsNearlyEqual(Lost, 60.0f, 1.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleMissileOrphanTest, "Aetheria.Battle.MissileOutlivesTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleMissileOrphanTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaShipBase* First = Ship(W.World, FVector::ZeroVector, E_Faction::Player);
	AAetheriaShipBase* Second = Ship(W.World, FVector(0.0f, 2500.0f, 0.0f), E_Faction::Player);
	AAetheriaShipBase* Foe = Ship(W.World, FVector(4000.0f, 0.0f, 0.0f), E_Faction::VanceRemnant, 180.0f);
	AAetheriaMissile* M = Missile(W.World, Foe, First, 60.0f);
	W.Run(0.2f);
	Kill(First);
	W.Run(4.0f);
	TestTrue(TEXT("Retargeted onto the other ship"), Second->Hull + Second->Shield < Second->MaxHull + Second->MaxShield);

	// with no ship left to chase it burns out within its lifetime
	AAetheriaMissile* Lone = Missile(W.World, Foe, Second, 10.0f);
	Kill(Second);
	W.Run(Lone ? Lone->Lifetime + 0.2f : 0.1f);
	TestTrue(TEXT("Burnt out"), !IsValid(Lone) || Lone->IsActorBeingDestroyed());
	return true;
}

// ---- Task 3: the helm ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleHelmMoveTest, "Aetheria.Battle.HelmDrivesFlagship",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleHelmMoveTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaShipBase* Flag = Ship(W.World, FVector::ZeroVector, E_Faction::Player);
	Flag->IssueMove(FVector(-5000.0f, 0.0f, 0.0f)); // an order behind it is ignored at the helm
	Flag->bHelmControlled = true;
	Flag->HelmThrottle = 1.0f;
	W.Run(1.0f);
	TestTrue(TEXT("Forward at full throttle"), Flag->GetActorLocation().X >= 0.8f * Flag->MoveSpeed);

	Flag->HelmThrottle = 0.0f;
	Flag->HelmTurn = 1.0f;
	const float Yaw0 = Flag->GetActorRotation().Yaw;
	W.Run(1.0f);
	const float Turned = FMath::Abs(FRotator::NormalizeAxis(Flag->GetActorRotation().Yaw - Yaw0));
	TestTrue(TEXT("Turns at its turn rate"), FMath::IsNearlyEqual(Turned, Flag->TurnSpeed, Flag->TurnSpeed * 0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleHelmFireTest, "Aetheria.Battle.HelmHoldsFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleHelmFireTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaShipBase* Flag = Ship(W.World, FVector::ZeroVector, E_Faction::Player);
	AAetheriaShipBase* Foe = Ship(W.World, FVector(1500.0f, 0.0f, 0.0f), E_Faction::VanceRemnant, 180.0f);
	Foe->MaxHull = Foe->Hull = 1.0e6f;
	Flag->bHelmControlled = true;
	W.Run(3.0f);
	TestEqual(TEXT("Holds fire at the helm"), Flag->ShotsFired, 0);
	Flag->bHelmFiring = true;
	Flag->HelmAim = Foe->GetActorLocation();
	W.Run(3.0f);
	TestTrue(TEXT("Fires where aimed"), Flag->ShotsFired >= 2);
	Flag->bHelmFiring = false;
	Flag->bHelmControlled = false;
	const int32 Before = Flag->ShotsFired;
	W.Run(3.0f);
	TestTrue(TEXT("Back to firing on its own"), Flag->ShotsFired > Before);
	return true;
}

// ---- Task 4: waves ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleWaveEarlyTest, "Aetheria.Battle.WaveComesEarlyWhenCleared",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleWaveEarlyTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaCombatManager* M = W.World->SpawnActor<AAetheriaCombatManager>();
	M->StageBattle(TwoGroupBattle(60.0f));
	TestEqual(TEXT("Only the first group at the start"), LiveEnemies(M), 1);
	TestTrue(TEXT("A wave pending"), M->HasPendingWaves());
	if (!TestTrue(TEXT("Staged"), M->EnemyShips.Num() > 0))
	{
		return false;
	}
	Kill(M->EnemyShips[0]);
	TestFalse(TEXT("Not won while a wave is due"), M->bBattleOver);
	TestEqual(TEXT("The wave came at once"), LiveEnemies(M), 2);
	TestFalse(TEXT("None pending"), M->HasPendingWaves());
	for (AAetheriaShipBase* S : TArray<TObjectPtr<AAetheriaShipBase>>(M->EnemyShips))
	{
		if (S && S->IsAlive())
		{
			Kill(S);
		}
	}
	TestTrue(TEXT("Won once the wave is down"), M->bBattleOver);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleWaveOnTimeTest, "Aetheria.Battle.WaveArrivesOnTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleWaveOnTimeTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaCombatManager* M = W.World->SpawnActor<AAetheriaCombatManager>();
	M->StageBattle(TwoGroupBattle(60.0f));
	M->SpawnDueWaves(59.0f);
	TestEqual(TEXT("Not yet"), LiveEnemies(M), 1);
	M->SpawnDueWaves(60.0f);
	TestEqual(TEXT("Arrived"), LiveEnemies(M), 3);
	TestFalse(TEXT("None pending"), M->HasPendingWaves());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleWaveHullTest, "Aetheria.Battle.WaveHullNotCounted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleWaveHullTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaCombatManager* M = W.World->SpawnActor<AAetheriaCombatManager>();
	M->StageBattle(TwoGroupBattle(60.0f, 0.5f));
	if (!TestTrue(TEXT("Staged"), M->EnemyShips.Num() > 0))
	{
		return false;
	}
	AAetheriaShipBase* First = M->EnemyShips[0];
	First->Hull = First->MaxHull * 0.4f;
	M->SpawnDueWaves(10.0f); // a battle tick with the wave still away
	W.Run(1.5f);
	TestFalse(TEXT("No withdrawal while a wave is due"), M->bBattleOver);
	return true;
}

// ---- Task 5: cinematic moments ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleCinematicTest, "Aetheria.Battle.CinematicRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleCinematicTest::RunTest(const FString& Parameters)
{
	FBattleWorld W;
	AAetheriaTacticalController* PC = W.World->SpawnActor<AAetheriaTacticalController>();
	AAetheriaShipBase* Focus = Ship(W.World, FVector::ZeroVector, E_Faction::VanceRemnant);
	TestTrue(TEXT("Allowed when idle"), PC->CanPlayCinematic(100.0));
	PC->bTacPaused = true;
	TestFalse(TEXT("Never while paused"), PC->CanPlayCinematic(100.0));
	PC->bTacPaused = false;
	PC->PlayCinematic(Focus);
	TestTrue(TEXT("Playing"), PC->bInCinematic);
	TestTrue(TEXT("Time slowed"), W.World->GetWorldSettings()->TimeDilation < 1.0f);
	const double Last = PC->LastCinematicRealTime;
	PC->PlayCinematic(Focus); // a second one a moment later is ignored
	TestEqual(TEXT("Second ignored"), PC->LastCinematicRealTime, Last);
	PC->EndCinematic();
	TestFalse(TEXT("Ended"), PC->bInCinematic);
	TestEqual(TEXT("Time restored"), W.World->GetWorldSettings()->TimeDilation, 1.0f);
	TestFalse(TEXT("Within 10 s of the last"), PC->CanPlayCinematic(Last + 5.0));
	TestTrue(TEXT("After 10 s"), PC->CanPlayCinematic(Last + 10.5));

	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	TestTrue(TEXT("On by default"), GI->CinematicCamerasEnabled());
	GI->SetCinematicCameras(false);
	TestFalse(TEXT("Switched off"), GI->CinematicCamerasEnabled());
	GI->SetCinematicCameras(true);

	// a click while the cinematic camera holds the view (or blends back from it) is never read as an order
	TestTrue(TEXT("Click during a cinematic is swallowed"), AetheriaTactical::SwallowsClick(true, 50.0, 0.0));
	TestTrue(TEXT("Click while blending back is swallowed"), AetheriaTactical::SwallowsClick(false, 50.1, 50.0));
	TestFalse(TEXT("Click after the blend lands"), AetheriaTactical::SwallowsClick(false, 50.5, 50.0));
	TestFalse(TEXT("Click with no cinematic ever played lands"), AetheriaTactical::SwallowsClick(false, 0.1, -1000.0));

	// paused from the helm: the helm is retaken on resume unless the Captain gave the flagship orders meanwhile
	TestTrue(TEXT("Helm retaken when no flagship order"), AetheriaTactical::ResumeAtHelm(true, false));
	TestFalse(TEXT("Flagship order during the pause keeps the command view"), AetheriaTactical::ResumeAtHelm(true, true));
	TestFalse(TEXT("Never taken when it was not held"), AetheriaTactical::ResumeAtHelm(false, false));
	return true;
}

// ---- Task 6: arenas ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleArenaTest, "Aetheria.Battle.ArenaByStar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleArenaTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	const FString Drift = TEXT("/Game/Aetheria/Maps/L_Combat_LanternDrift.L_Combat_LanternDrift");
	const FString Graveyard = TEXT("/Game/Aetheria/Maps/L_Combat_Graveyard.L_Combat_Graveyard");
	const FString Field = TEXT("/Game/Aetheria/Maps/L_Combat_AsteroidField.L_Combat_AsteroidField");
	GI->ArenaOverridesForTest.Add(TEXT("Node:TestStar"), Graveyard);
	TestEqual(TEXT("The star's arena"), GI->ResolveArena(TEXT("NoSuchBattle"), TEXT("TestStar")).ToSoftObjectPath().ToString(), Graveyard);
	GI->ArenaOverridesForTest.Add(TEXT("Battle:TestBattle"), Field);
	TestEqual(TEXT("The battle's own wins"), GI->ResolveArena(TEXT("TestBattle"), TEXT("TestStar")).ToSoftObjectPath().ToString(), Field);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleArenaFallbackTest, "Aetheria.Battle.ArenaFallsBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleArenaFallbackTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	const FString Drift = TEXT("/Game/Aetheria/Maps/L_Combat_LanternDrift.L_Combat_LanternDrift");
	TestEqual(TEXT("Neither set"), GI->ResolveArena(TEXT("NoSuchBattle"), TEXT("NoSuchStar")).ToSoftObjectPath().ToString(), Drift);
	GI->ArenaOverridesForTest.Add(TEXT("Node:TestStar"), TEXT("/Game/Aetheria/Maps/L_Combat_Missing.L_Combat_Missing"));
	TestEqual(TEXT("A missing level"), GI->ResolveArena(TEXT("NoSuchBattle"), TEXT("TestStar")).ToSoftObjectPath().ToString(), Drift);
	return true;
}

#endif
