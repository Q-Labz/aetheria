// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "AetheriaArchiveSentry.h"
#include "AetheriaCaptainCharacter.h"
#include "AetheriaGameInstance.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaMissionDirector.h"
#include "AetheriaMissionTrigger.h"
#include "AetheriaSaveGame.h"
#include "AetheriaScanTargetComponent.h"
#include "AetheriaSurfaceBolt.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AetheriaSurfaceOffer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace AetheriaSurfaceTest
{
	/** A throwaway game world, torn down when this goes out of scope */
	struct FTestWorld
	{
		UWorld* World = nullptr;
		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AetheriaSurfaceTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
		}
		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	/** Ticks a health component as if Seconds passed, in 0.1 s steps */
	void TickHealth(UAetheriaHealthComponent* Health, float Seconds)
	{
		for (float T = 0.0f; T < Seconds - KINDA_SMALL_NUMBER; T += 0.1f)
		{
			Health->TickComponent(0.1f, LEVELTICK_All, nullptr);
		}
	}

	/** Ticks an actor as if Seconds passed, in 0.05 s steps */
	void TickActor(AActor* Actor, float Seconds)
	{
		for (float T = 0.0f; T < Seconds - KINDA_SMALL_NUMBER; T += 0.05f)
		{
			Actor->Tick(0.05f);
		}
	}

	/** A test world has no game mode, so it never begins play: start spawned actors by hand, as the game would */
	template <typename T>
	T* SpawnStarted(UWorld* World, const FVector& Location)
	{
		T* Actor = World->SpawnActor<T>(Location, FRotator::ZeroRotator);
		if (Actor && !Actor->HasActorBegunPlay())
		{
			Actor->DispatchBeginPlay();
		}
		return Actor;
	}

	int32 CountBolts(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AAetheriaSurfaceBolt> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				++Count;
			}
		}
		return Count;
	}

	/** An actor holding one scan target at Location */
	UAetheriaScanTargetComponent* SpawnScanTarget(UWorld* World, FName ID, const FVector& Location)
	{
		AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Location));
		UAetheriaScanTargetComponent* Target = NewObject<UAetheriaScanTargetComponent>(Holder);
		Holder->SetRootComponent(Target);
		Target->RecordID = ID;
		Target->RegisterComponent();
		Target->SetWorldLocation(Location);
		return Target;
	}
}

using namespace AetheriaSurfaceTest;

// ---- Task 2: health, scanning, bolts ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceHealthTest, "Aetheria.Surface.Health.DamageAndRegen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceHealthTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	AActor* Holder = TestWorld.World->SpawnActor<AActor>();
	UAetheriaHealthComponent* Health = NewObject<UAetheriaHealthComponent>(Holder);
	Health->MaxHealth = 100.0f;
	Health->RegisterComponent();
	Health->Restore();

	TestEqual(TEXT("30 damage leaves 70"), Health->ApplyDamage(30.0f), 70.0f);
	TickHealth(Health, 3.9f);
	TestEqual(TEXT("No regeneration before the delay"), Health->GetHealth(), 70.0f);
	TickHealth(Health, 1.1f);
	TestTrue(TEXT("Regenerates after the delay"), Health->GetHealth() > 80.0f && Health->GetHealth() <= 100.0f);

	Health->ApplyDamage(200.0f);
	TestTrue(TEXT("Downed at zero"), Health->IsDown());
	TestEqual(TEXT("Health floors at zero"), Health->GetHealth(), 0.0f);
	Health->ApplyDamage(10.0f);
	TestTrue(TEXT("Still down"), Health->IsDown());
	TickHealth(Health, 10.0f);
	TestEqual(TEXT("No regeneration while down"), Health->GetHealth(), 0.0f);
	Health->Restore();
	TestEqual(TEXT("Restore fills"), Health->GetHealth(), 100.0f);
	TestFalse(TEXT("Restore clears down"), Health->IsDown());

	Health->bRegenerates = false;
	Health->ApplyDamage(40.0f);
	TickHealth(Health, 10.0f);
	TestEqual(TEXT("No regeneration when off"), Health->GetHealth(), 60.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceScanTest, "Aetheria.Surface.Scan.NoDuplicates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceScanTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = World->SpawnActor<AAetheriaMissionDirector>();
	AAetheriaCaptainCharacter* Captain = SpawnStarted<AAetheriaCaptainCharacter>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("Captain spawns"), Captain) || !TestNotNull(TEXT("Director spawns"), Director))
	{
		return false;
	}
	UAetheriaScanTargetComponent* A = SpawnScanTarget(World, TEXT("A"), FVector(200.0f, 0.0f, 0.0f));
	UAetheriaScanTargetComponent* B = SpawnScanTarget(World, TEXT("B"), FVector(2000.0f, 0.0f, 0.0f));

	TestTrue(TEXT("The near target is found"), Captain->FindScanTarget() == A);
	TestTrue(TEXT("Scanning A does something"), Captain->TryScanOrInteract());
	TestTrue(TEXT("A is scanned"), A->IsScanned());
	TestFalse(TEXT("B is not"), B->IsScanned());
	TestEqual(TEXT("The log holds A"), Director->GetMissionLog(), TArray<FName>{ TEXT("A") });
	TestFalse(TEXT("Nothing left in range"), Captain->TryScanOrInteract());
	TestEqual(TEXT("The log is unchanged"), Director->GetMissionLog().Num(), 1);

	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	GI->AddSurfaceLog(TEXT("A"));
	GI->AddSurfaceLog(TEXT("A"));
	TestEqual(TEXT("The campaign log has no duplicates"), GI->SurfaceLog.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceBoltTest, "Aetheria.Surface.Bolt.IgnoresShooter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceBoltTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaArchiveSentry* Shooter = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(0.0f, 0.0f, 100.0f));
	AAetheriaArchiveSentry* Target = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(500.0f, 0.0f, 100.0f));
	AAetheriaSurfaceBolt* Bolt = World->SpawnActor<AAetheriaSurfaceBolt>(FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Actors spawn"), Bolt) || !Shooter || !Target)
	{
		return false;
	}
	Shooter->Health->Restore();
	Target->Health->Restore();
	Bolt->Launch(FVector::ForwardVector, 1000.0f, 12.0f, Shooter);
	TestFalse(TEXT("The shooter is not hit"), Bolt->TryHit(Shooter));
	TestEqual(TEXT("Shooter undamaged"), Shooter->Health->GetHealth(), 60.0f);
	TestTrue(TEXT("The target is hit"), Bolt->TryHit(Target));
	TestEqual(TEXT("Target took the bolt's damage"), Target->Health->GetHealth(), 48.0f);
	return true;
}

// ---- Task 3: the mission director ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceBeatsTest, "Aetheria.Surface.Director.Beats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceBeatsTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	AAetheriaMissionDirector* Director = TestWorld.World->SpawnActor<AAetheriaMissionDirector>();
	TestTrue(TEXT("Starts at the landing"), Director->GetBeat() == E_MissionBeat::Landing);
	Director->AdvanceTo(E_MissionBeat::Descent);
	Director->AdvanceTo(E_MissionBeat::Fork);
	TestTrue(TEXT("Moves forward"), Director->GetBeat() == E_MissionBeat::Fork);
	Director->AdvanceTo(E_MissionBeat::Landing);
	TestTrue(TEXT("Never moves back"), Director->GetBeat() == E_MissionBeat::Fork);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceRouteTest, "Aetheria.Surface.Director.RouteLock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceRouteTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	AAetheriaMissionDirector* Director = TestWorld.World->SpawnActor<AAetheriaMissionDirector>();
	TestTrue(TEXT("No route yet"), Director->GetRoute() == E_SurfaceRoute::None);
	Director->LockRoute(E_SurfaceRoute::Quiet);
	TestTrue(TEXT("Quiet locked"), Director->GetRoute() == E_SurfaceRoute::Quiet);
	Director->LockRoute(E_SurfaceRoute::Fought);
	TestTrue(TEXT("The first lock wins"), Director->GetRoute() == E_SurfaceRoute::Quiet);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceCheckpointTest, "Aetheria.Surface.Director.CheckpointAfterLock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceCheckpointTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = World->SpawnActor<AAetheriaMissionDirector>();
	AAetheriaCaptainCharacter* Captain = SpawnStarted<AAetheriaCaptainCharacter>(World, FVector(0.0f, 0.0f, 200.0f));
	AActor* P1 = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(0.0f, 0.0f, 200.0f)));
	AActor* P2 = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(3000.0f, 0.0f, 200.0f)));
	AAetheriaArchiveSentry* Dead = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(1000.0f, 0.0f, 200.0f));
	AAetheriaArchiveSentry* Live = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(1500.0f, 0.0f, 200.0f));
	if (!TestNotNull(TEXT("Actors spawn"), Captain) || !Dead || !Live || !P1 || !P2)
	{
		return false;
	}
	Director->CaptainOverride = Captain;
	Director->Sentries = { Dead, Live };
	Dead->Health->Restore();
	Live->Health->Restore();

	Director->SetCheckpoint(P1);
	Director->LockRoute(E_SurfaceRoute::Fought);
	Director->SetCheckpoint(P2);
	Dead->Health->ApplyDamage(100.0f);
	Live->Health->ApplyDamage(20.0f);
	Live->SetActorLocation(FVector(1700.0f, 400.0f, 200.0f));
	Captain->Health->ApplyDamage(500.0f);

	Director->OnCaptainDowned();
	TestTrue(TEXT("Back at the fork checkpoint"), Captain->GetActorLocation().Equals(P2->GetActorLocation(), 100.0f));
	TestEqual(TEXT("Captain at full health"), Captain->Health->GetHealth(), Captain->Health->MaxHealth);
	TestTrue(TEXT("The route stays locked"), Director->GetRoute() == E_SurfaceRoute::Fought);
	TestTrue(TEXT("A dead sentry stays dead"), Dead->IsDead());
	TestEqual(TEXT("A live sentry is back to full"), Live->Health->GetHealth(), 60.0f);
	TestTrue(TEXT("A live sentry is back at its spawn"), Live->GetActorLocation().Equals(FVector(1500.0f, 0.0f, 200.0f), 100.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceCompleteTest, "Aetheria.Surface.Director.Complete",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceCompleteTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = World->SpawnActor<AAetheriaMissionDirector>();
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	Director->CampaignOverride = GI;
	Director->MissionID = TEXT("Vault"); // no DT_SurfaceMissions row: flags fall back to <Mission>Descended/RouteFought/RouteQuiet

	UAetheriaScanTargetComponent* R1 = SpawnScanTarget(World, TEXT("R1"), FVector::ZeroVector);
	UAetheriaScanTargetComponent* R2 = SpawnScanTarget(World, TEXT("R2"), FVector::ZeroVector);
	Director->RecordScan(R1);
	Director->RecordScan(R2);
	Director->RecordScan(R1);
	Director->LockRoute(E_SurfaceRoute::Quiet);
	Director->CompleteMission();

	TestTrue(TEXT("Descended flag"), GI->StoryFlags.Contains(TEXT("VaultDescended")));
	TestTrue(TEXT("Quiet route flag"), GI->StoryFlags.Contains(TEXT("VaultRouteQuiet")));
	TestFalse(TEXT("No fought route flag"), GI->StoryFlags.Contains(TEXT("VaultRouteFought")));
	TestEqual(TEXT("The campaign log holds both records once"), GI->SurfaceLog, TArray<FName>{ TEXT("R1"), TEXT("R2") });
	TestEqual(TEXT("The mission stays pending for its debrief"), GI->PendingSurfaceMission, FName(TEXT("Vault")));
	TestTrue(TEXT("The route is kept for the debrief"), GI->LastSurfaceRoute == E_SurfaceRoute::Quiet);
	TestEqual(TEXT("Next screen is the debrief"), GI->NextScreen, FName(TEXT("PostSurface")));
	return true;
}

// ---- Task 4: sentries ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceTelegraphTest, "Aetheria.Surface.Sentry.Telegraph",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceTelegraphTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaArchiveSentry* Sentry = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(0.0f, 0.0f, 200.0f));
	if (!TestNotNull(TEXT("Sentry spawns"), Sentry))
	{
		return false;
	}
	Sentry->Health->Restore();
	Sentry->SetAimTarget(FVector(1000.0f, 0.0f, 200.0f));
	TestTrue(TEXT("Ready to telegraph"), Sentry->CanTelegraph());
	Sentry->BeginTelegraph();
	TestTrue(TEXT("Telegraphing"), Sentry->IsTelegraphing());
	TickActor(Sentry, 0.5f);
	TestEqual(TEXT("No bolt before the telegraph ends"), CountBolts(World), 0);
	TickActor(Sentry, 0.2f);
	TestEqual(TEXT("One bolt after it"), CountBolts(World), 1);
	TestFalse(TEXT("Telegraph over"), Sentry->IsTelegraphing());
	TestFalse(TEXT("Not ready again straight away"), Sentry->CanTelegraph());
	TickActor(Sentry, 2.3f);
	TestTrue(TEXT("Ready after the fire interval"), Sentry->CanTelegraph());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceSentryDeathTest, "Aetheria.Surface.Sentry.DiesAndStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceSentryDeathTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaArchiveSentry* Sentry = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(0.0f, 0.0f, 200.0f));
	if (!TestNotNull(TEXT("Sentry spawns"), Sentry))
	{
		return false;
	}
	Sentry->Health->Restore();
	Sentry->Health->ApplyDamage(60.0f);
	TestTrue(TEXT("Dead at 60 damage"), Sentry->IsDead());
	TestFalse(TEXT("A dead sentry cannot telegraph"), Sentry->CanTelegraph());
	Sentry->BeginTelegraph();
	TickActor(Sentry, 1.0f);
	TestEqual(TEXT("A dead sentry never fires"), CountBolts(World), 0);
	TestTrue(TEXT("Collision off"), Sentry->GetActorEnableCollision() == false);
	Sentry->ResetToSpawn();
	TestTrue(TEXT("Still dead after a checkpoint reset"), Sentry->IsDead());
	return true;
}

// ---- Task 5: campaign hand-off ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceOfferTest, "Aetheria.Surface.Handoff.Offer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceOfferTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	TestTrue(TEXT("Offered at first"), GI->ShouldOfferSurface(TEXT("VaultOfRecords")));
	GI->ApplySurfaceResult(TEXT("VaultOfRecords"), E_SurfaceRoute::Fought, {});
	TestFalse(TEXT("Not offered once finished"), GI->ShouldOfferSurface(TEXT("VaultOfRecords")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfacePullBackTest, "Aetheria.Surface.Handoff.PullBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfacePullBackTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	GI->MarkSurfaceDeclined(TEXT("VaultOfRecords"));
	TestFalse(TEXT("Not offered after Pull back"), GI->ShouldOfferSurface(TEXT("VaultOfRecords")));
	TestFalse(TEXT("No descended flag"), GI->StoryFlags.Contains(TEXT("VaultDescended")));
	TestFalse(TEXT("No fought flag"), GI->StoryFlags.Contains(TEXT("VaultRouteFought")));
	TestFalse(TEXT("No quiet flag"), GI->StoryFlags.Contains(TEXT("VaultRouteQuiet")));
	TestEqual(TEXT("Nothing pending"), GI->PendingSurfaceMission, FName(NAME_None));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceQuitTest, "Aetheria.Surface.Handoff.QuitMidMission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceQuitTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	GI->CurrentAct = 7;
	GI->CurrentNode = TEXT("VaultOfRecords");
	GI->NextScreen = TEXT("SurfaceOffer");
	GI->PendingSurfaceMission = TEXT("VaultOfRecords");
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Serializes"), GI->SerializeCampaign(Bytes)))
	{
		return false;
	}
	UAetheriaGameInstance* Loaded = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	TestTrue(TEXT("Deserializes"), Loaded->DeserializeCampaign(Bytes, UAetheriaSaveGame::CurrentVersion));
	TestEqual(TEXT("Continue lands on the offer"), Loaded->NextScreen, FName(TEXT("SurfaceOffer")));
	TestEqual(TEXT("The offered mission is kept"), Loaded->PendingSurfaceMission, FName(TEXT("VaultOfRecords")));
	TestFalse(TEXT("Not descended"), Loaded->StoryFlags.Contains(TEXT("VaultDescended")));
	TestTrue(TEXT("Still offered"), Loaded->ShouldOfferSurface(TEXT("VaultOfRecords")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceSaveTest, "Aetheria.Surface.Handoff.SaveRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceSaveTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	GI->ApplySurfaceResult(TEXT("Vault"), E_SurfaceRoute::Fought, { TEXT("R1"), TEXT("R2"), TEXT("R1") });
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Serializes"), GI->SerializeCampaign(Bytes)))
	{
		return false;
	}
	UAetheriaGameInstance* Loaded = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	TestTrue(TEXT("Deserializes"), Loaded->DeserializeCampaign(Bytes, UAetheriaSaveGame::CurrentVersion));
	TestEqual(TEXT("The log survives, no duplicates"), Loaded->SurfaceLog, TArray<FName>{ TEXT("R1"), TEXT("R2") });
	TestTrue(TEXT("Flags survive"), Loaded->StoryFlags.Contains(TEXT("VaultDescended")) && Loaded->StoryFlags.Contains(TEXT("VaultRouteFought")));
	TestTrue(TEXT("The route survives"), Loaded->LastSurfaceRoute == E_SurfaceRoute::Fought);
	return true;
}


// ---- Task 7: level pieces ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceTriggerLockTest, "Aetheria.Surface.Level.RouteLockSealsDoor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceTriggerLockTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = SpawnStarted<AAetheriaMissionDirector>(World, FVector::ZeroVector);
	AAetheriaMissionDoor* FoughtDoor = SpawnStarted<AAetheriaMissionDoor>(World, FVector(500.0f, 0.0f, 0.0f));
	AAetheriaMissionDoor* QuietDoor = SpawnStarted<AAetheriaMissionDoor>(World, FVector(-500.0f, 0.0f, 0.0f));
	AAetheriaMissionTrigger* Fought = SpawnStarted<AAetheriaMissionTrigger>(World, FVector(400.0f, 0.0f, 0.0f));
	AAetheriaMissionTrigger* Quiet = SpawnStarted<AAetheriaMissionTrigger>(World, FVector(-400.0f, 0.0f, 0.0f));
	Fought->Action = E_MissionTriggerAction::LockFought;
	Fought->SealDoor = FoughtDoor;
	Quiet->Action = E_MissionTriggerAction::LockQuiet;
	Quiet->SealDoor = QuietDoor;

	TestTrue(TEXT("Doors start open"), FoughtDoor->IsOpen() && QuietDoor->IsOpen());
	Fought->Fire();
	TestEqual(TEXT("Route locked to Fought"), Director->GetRoute(), E_SurfaceRoute::Fought);
	TestFalse(TEXT("The fought door seals behind the Captain"), FoughtDoor->IsOpen());
	TestTrue(TEXT("Sealed door blocks"), FoughtDoor->GetActorEnableCollision());
	TestEqual(TEXT("Checkpoint at the lock"), Director->GetCheckpoint(), static_cast<AActor*>(Fought));

	Quiet->Fire();
	TestEqual(TEXT("A later lock does not change the route"), Director->GetRoute(), E_SurfaceRoute::Fought);
	TestTrue(TEXT("The other door stays open"), QuietDoor->IsOpen());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceCodedDoorTest, "Aetheria.Surface.Level.CodedDoorOpensOnScan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceCodedDoorTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = SpawnStarted<AAetheriaMissionDirector>(World, FVector::ZeroVector);
	AAetheriaMissionDoor* Door = World->SpawnActor<AAetheriaMissionDoor>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	Door->bStartsOpen = false;
	Door->OpenOnRecord = TEXT("Code");
	Door->DispatchBeginPlay();

	TestFalse(TEXT("Starts shut"), Door->IsOpen());
	Director->RecordScan(SpawnScanTarget(World, TEXT("Other"), FVector(50.0f, 0.0f, 0.0f)));
	TickActor(Door, 0.5f);
	TestFalse(TEXT("Another record does not open it"), Door->IsOpen());
	Director->RecordScan(SpawnScanTarget(World, TEXT("Code"), FVector(60.0f, 0.0f, 0.0f)));
	TickActor(Door, 0.5f);
	TestTrue(TEXT("Its record opens it"), Door->IsOpen());
	TestFalse(TEXT("Open door does not block"), Door->GetActorEnableCollision());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceCoreTest, "Aetheria.Surface.Level.CoreAndShuttle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceCoreTest::RunTest(const FString& Parameters)
{
	// quiet route, patrol slipped past: the ambush stays asleep
	{
		FTestWorld TestWorld;
		UWorld* World = TestWorld.World;
		AAetheriaMissionDirector* Director = SpawnStarted<AAetheriaMissionDirector>(World, FVector::ZeroVector);
		UAetheriaGameInstance* Campaign = NewObject<UAetheriaGameInstance>();
		Director->CampaignOverride = Campaign;
		Director->LockRoute(E_SurfaceRoute::Quiet);
		AAetheriaArchiveSentry* Patrol = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(2000.0f, 0.0f, 200.0f));
		AAetheriaArchiveSentry* Ambush = World->SpawnActor<AAetheriaArchiveSentry>(FVector(3000.0f, 0.0f, 200.0f), FRotator::ZeroRotator);
		Ambush->bDormant = true;
		Ambush->DispatchBeginPlay();
		AAetheriaMissionInteractable* Shuttle = SpawnStarted<AAetheriaMissionInteractable>(World, FVector(-200.0f, 0.0f, 0.0f));
		Shuttle->Interaction = E_MissionInteraction::Extract;
		AAetheriaMissionInteractable* Core = SpawnStarted<AAetheriaMissionInteractable>(World, FVector(200.0f, 0.0f, 0.0f));
		Core->AmbushSentries = { Ambush };
		Core->QuietPatrols = { Patrol };

		TestTrue(TEXT("Dormant sentry is hidden"), Ambush->IsHidden());
		TestFalse(TEXT("Dormant sentry cannot fire"), Ambush->CanTelegraph());

		Shuttle->Tags.Remove(TEXT("Interactable")); // as the Captain's interact does
		Shuttle->OnInteract();
		TestFalse(TEXT("The shuttle will not leave before the core"), Shuttle->IsUsed());
		TestTrue(TEXT("...and stays usable"), Shuttle->ActorHasTag(TEXT("Interactable")));
		TestEqual(TEXT("Mission not complete"), Campaign->NextScreen, FName(TEXT("NewGame")));

		Core->OnInteract();
		TestEqual(TEXT("Core moves the mission to extraction"), Director->GetBeat(), E_MissionBeat::Extraction);
		TestTrue(TEXT("Quiet route, unseen: ambush stays dormant"), Ambush->bDormant);

		Shuttle->OnInteract();
		TestTrue(TEXT("Shuttle leaves after the core"), Shuttle->IsUsed());
		TestEqual(TEXT("Mission complete"), Campaign->NextScreen, FName(TEXT("PostSurface")));
	}
	// quiet route, the patrol saw the Captain: the ambush wakes
	{
		FTestWorld TestWorld;
		UWorld* World = TestWorld.World;
		AAetheriaMissionDirector* Director = SpawnStarted<AAetheriaMissionDirector>(World, FVector::ZeroVector);
		Director->CampaignOverride = NewObject<UAetheriaGameInstance>();
		Director->LockRoute(E_SurfaceRoute::Quiet);
		AAetheriaArchiveSentry* Patrol = SpawnStarted<AAetheriaArchiveSentry>(World, FVector(2000.0f, 0.0f, 200.0f));
		Patrol->bHasSeenCaptain = true;
		AAetheriaArchiveSentry* Ambush = World->SpawnActor<AAetheriaArchiveSentry>(FVector(3000.0f, 0.0f, 200.0f), FRotator::ZeroRotator);
		Ambush->bDormant = true;
		Ambush->DispatchBeginPlay();
		AAetheriaMissionInteractable* Core = SpawnStarted<AAetheriaMissionInteractable>(World, FVector(200.0f, 0.0f, 0.0f));
		Core->AmbushSentries = { Ambush };
		Core->QuietPatrols = { Patrol };
		Core->OnInteract();
		TestFalse(TEXT("Seen on the quiet route: ambush wakes"), Ambush->bDormant);
		TestFalse(TEXT("Woken sentry is visible"), Ambush->IsHidden());
	}
	return true;
}

// ---- Review fixes ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceOfferFallbackTest, "Aetheria.Surface.Fixes.OfferHasAFallback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceOfferFallbackTest::RunTest(const FString& Parameters)
{
	// the bridge must always be able to put the question; it never declines for the player
	TestFalse(TEXT("The offer screen's C++ class can be created on its own"),
		UAetheriaSurfaceOffer::StaticClass()->HasAnyClassFlags(CLASS_Abstract));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceDormantStillTest, "Aetheria.Surface.Fixes.DormantSentryHoldsStill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceDormantStillTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaArchiveSentry* Ambush = World->SpawnActor<AAetheriaArchiveSentry>(FVector(0.0f, 0.0f, 200.0f), FRotator::ZeroRotator);
	Ambush->bDormant = true;
	Ambush->DispatchBeginPlay();
	UCharacterMovementComponent* Move = Ambush->GetCharacterMovement();
	TestEqual(TEXT("A dormant sentry does not move (or fall through the floor)"), Move->MovementMode.GetValue(), MOVE_None);
	Ambush->Wake();
	TestEqual(TEXT("Woken, it walks"), Move->MovementMode.GetValue(), MOVE_Walking);
	Ambush->Health->ApplyDamage(10000.0f);
	TestTrue(TEXT("Killed"), Ambush->IsDead());
	TestEqual(TEXT("A dead sentry does not move (or fall through the floor)"), Move->MovementMode.GetValue(), MOVE_None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceResetForgetsTest, "Aetheria.Surface.Fixes.ResetForgetsCaptain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceResetForgetsTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	AAetheriaArchiveSentry* Patrol = SpawnStarted<AAetheriaArchiveSentry>(TestWorld.World, FVector(0.0f, 0.0f, 200.0f));
	Patrol->bHasSeenCaptain = true;
	Patrol->ResetToSpawn();
	TestFalse(TEXT("After a checkpoint restart the patrol has not seen this attempt"), Patrol->bHasSeenCaptain);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceLateLockTest, "Aetheria.Surface.Fixes.LateLockKeepsCheckpoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceLateLockTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = SpawnStarted<AAetheriaMissionDirector>(World, FVector::ZeroVector);
	AAetheriaMissionTrigger* Quiet = SpawnStarted<AAetheriaMissionTrigger>(World, FVector(-400.0f, 0.0f, 0.0f));
	AAetheriaMissionTrigger* Fought = SpawnStarted<AAetheriaMissionTrigger>(World, FVector(400.0f, 0.0f, 0.0f));
	Quiet->Action = E_MissionTriggerAction::LockQuiet;
	Fought->Action = E_MissionTriggerAction::LockFought;
	Quiet->Fire();
	AActor* Later = SpawnStarted<AAetheriaMissionTrigger>(World, FVector(0.0f, 900.0f, 0.0f));
	Director->SetCheckpoint(Later); // e.g. the core
	Fought->Fire(); // walking back up the gallery ramp after the core
	TestEqual(TEXT("Route stays Quiet"), Director->GetRoute(), E_SurfaceRoute::Quiet);
	TestEqual(TEXT("The losing route's lock does not move the checkpoint back"), Director->GetCheckpoint(), Later);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceCoreNeedsRouteTest, "Aetheria.Surface.Fixes.CoreNeedsRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceCoreNeedsRouteTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = SpawnStarted<AAetheriaMissionDirector>(World, FVector::ZeroVector);
	Director->CampaignOverride = NewObject<UAetheriaGameInstance>();
	AAetheriaMissionInteractable* Core = SpawnStarted<AAetheriaMissionInteractable>(World, FVector(200.0f, 0.0f, 0.0f));
	Core->Tags.Remove(TEXT("Interactable"));
	Core->OnInteract();
	TestFalse(TEXT("No route chosen at the fork: the core is not taken"), Core->IsUsed());
	TestTrue(TEXT("...and stays usable"), Core->ActorHasTag(TEXT("Interactable")));
	TestNotEqual(TEXT("Mission not at extraction"), Director->GetBeat(), E_MissionBeat::Extraction);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSurfaceFatalFallTest, "Aetheria.Surface.Fixes.FatalFall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSurfaceFatalFallTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AAetheriaMissionDirector* Director = SpawnStarted<AAetheriaMissionDirector>(World, FVector::ZeroVector);
	AActor* Checkpoint = SpawnStarted<AAetheriaMissionTrigger>(World, FVector(0.0f, 0.0f, 3000.0f));
	Director->SetCheckpoint(Checkpoint);
	AAetheriaCaptainCharacter* Captain = SpawnStarted<AAetheriaCaptainCharacter>(World, FVector(5000.0f, 0.0f, 200.0f));
	Director->CaptainOverride = Captain;

	Captain->GetCharacterMovement()->Velocity = FVector(0.0f, 0.0f, -600.0f);
	Captain->Landed(FHitResult());
	TestTrue(TEXT("A jump's landing does nothing"), Captain->GetActorLocation().X > 4000.0f);

	Captain->GetCharacterMovement()->Velocity = FVector(0.0f, 0.0f, -2000.0f);
	Captain->Landed(FHitResult());
	TestTrue(TEXT("A fall into the shaft restarts at the checkpoint"), Captain->GetActorLocation().Z > 2500.0f);
	TestEqual(TEXT("...at full health"), Captain->Health->GetHealth(), Captain->Health->MaxHealth);
	TestTrue(TEXT("...without the fall's speed"), Captain->GetCharacterMovement()->Velocity.Z > -100.0f);
	return true;
}

#endif
