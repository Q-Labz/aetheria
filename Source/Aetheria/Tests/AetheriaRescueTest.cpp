// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "AetheriaArchiveSentry.h"
#include "AetheriaCompanionAIController.h"
#include "AetheriaCompanionCharacter.h"
#include "AetheriaGameInstance.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaMissionDirector.h"
#include "AetheriaSaveGame.h"
#include "AetheriaSurfaceTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace AetheriaRescueTest
{
	struct FRescueWorld
	{
		UWorld* World = nullptr;
		FRescueWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AetheriaRescueTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
		}
		~FRescueWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	UAetheriaGameInstance* Campaign()
	{
		UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
		GI->CurrentAct = 7;
		GI->RescueChance = 1.0f;
		return GI;
	}

	/** Every star of the chart carries story on its first visit; a star is quiet once that story is spent:
	    visited, every council held, its landing declined or done. Settles one star that way. */
	void Settle(UAetheriaGameInstance* GI, FName Node)
	{
		GI->StoryFlags.Add(FName(*(TEXT("Visited_") + Node.ToString())));
		const UDataTable* Events = GI->GetNodeEvents();
		if (const FS_NodeEvent* Event = Events ? Events->FindRow<FS_NodeEvent>(Node, TEXT("Test"), false) : nullptr)
		{
			for (const FName& Council : Event->Councils)
			{
				GI->StoryFlags.Add(FName(*(TEXT("Council_") + Council.ToString())));
			}
			if (!Event->SurfaceMission.IsNone())
			{
				GI->MarkSurfaceDeclined(Event->SurfaceMission);
			}
		}
	}

	TArray<FName> Stars(const UAetheriaGameInstance* GI)
	{
		const UDataTable* Nodes = GI->GetStarNodes();
		return Nodes ? Nodes->GetRowNames() : TArray<FName>();
	}

	bool IsRescue(const UAetheriaGameInstance* GI, FName Mission)
	{
		const FS_SurfaceMission* Row = Mission.IsNone() ? nullptr : GI->GetSurfaceMission(Mission);
		return Row && Row->bRescue;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaRescueStoryStarsTest, "Aetheria.Rescue.NeverOnStoryStars",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAetheriaRescueStoryStarsTest::RunTest(const FString& Parameters)
{
	using namespace AetheriaRescueTest;
	UAetheriaGameInstance* GI = Campaign();
	const UDataTable* Nodes = GI->GetStarNodes();
	if (!TestNotNull(TEXT("Act VII chart"), Nodes))
	{
		return false;
	}
	int32 Quiet = 0;
	for (const FName& Node : Nodes->GetRowNames())
	{
		// first arrival: the star's story is pending, no call
		GI->CloseRescue();
		TestTrue(*FString::Printf(TEXT("%s carries story on arrival"), *Node.ToString()), GI->IsStoryStar(Node));
		TestTrue(*FString::Printf(TEXT("No call at %s on arrival"), *Node.ToString()), GI->RollDistressCall(Node).IsNone());
		// visited but a council still to hold (if it has one): still story
		GI->StoryFlags.Add(FName(*(TEXT("Visited_") + Node.ToString())));
		const UDataTable* Events = GI->GetNodeEvents();
		const FS_NodeEvent* Event = Events ? Events->FindRow<FS_NodeEvent>(Node, TEXT("Test"), false) : nullptr;
		if (Event && Event->Councils.Num() > 0)
		{
			TestTrue(*FString::Printf(TEXT("%s still has a council to hold"), *Node.ToString()), GI->IsStoryStar(Node));
			TestTrue(*FString::Printf(TEXT("No call at %s before its council"), *Node.ToString()), GI->RollDistressCall(Node).IsNone());
		}
		// spent: a call may come
		Settle(GI, Node);
		TestFalse(*FString::Printf(TEXT("%s is quiet once its story is spent"), *Node.ToString()), GI->IsStoryStar(Node));
		GI->CloseRescue();
		TestTrue(*FString::Printf(TEXT("A rescue at quiet %s"), *Node.ToString()), IsRescue(GI, GI->RollDistressCall(Node)));
		++Quiet;
	}
	TestTrue(TEXT("The chart has quiet stars"), Quiet > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaRescueOneOpenTest, "Aetheria.Rescue.OneOpenAndClosesOnLeap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAetheriaRescueOneOpenTest::RunTest(const FString& Parameters)
{
	using namespace AetheriaRescueTest;
	UAetheriaGameInstance* GI = Campaign();
	TArray<FName> QuietStars = Stars(GI);
	for (const FName& Node : QuietStars)
	{
		Settle(GI, Node);
	}
	if (!TestTrue(TEXT("Two quiet stars"), QuietStars.Num() >= 2))
	{
		return false;
	}
	const FName First = GI->RollDistressCall(QuietStars[0]);
	TestTrue(TEXT("A call opens"), IsRescue(GI, First));
	TestEqual(TEXT("The landing follows the call"), GI->LandingAvailable(QuietStars[0]), First);
	TestTrue(TEXT("A second call never stacks"), GI->RollDistressCall(QuietStars[1]).IsNone());
	TestEqual(TEXT("The first call stays"), GI->OpenRescue, First);
	TestEqual(TEXT("At the first star"), GI->OpenRescueNode, QuietStars[0]);
	GI->CloseRescue();
	TestTrue(TEXT("Closed"), GI->OpenRescue.IsNone() && GI->OpenRescueNode.IsNone());
	TestTrue(TEXT("Its landing is gone"), GI->LandingAvailable(QuietStars[0]).IsNone());

	// the unnamed outpost can come again after it was flown: the new call is a new rescue, not the old one finished
	GI->StoryFlags.Add(TEXT("Companion_WrenHollis_Left"));
	GI->StoryFlags.Add(TEXT("Companion_BrotherOstrin_Left"));
	GI->StoryFlags.Add(TEXT("SurfaceDone_RescueOutpost"));
	const FName Again = GI->RollDistressCall(QuietStars[0]);
	TestEqual(TEXT("The outpost calls again"), Again, FName(TEXT("RescueOutpost")));
	TestFalse(TEXT("Not already done"), GI->StoryFlags.Contains(TEXT("SurfaceDone_RescueOutpost")));
	TestTrue(TEXT("Its landing is offered"), GI->ShouldOfferSurface(Again));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaRescueLeftBehindTest, "Aetheria.Rescue.LeftBehindStaysGone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAetheriaRescueLeftBehindTest::RunTest(const FString& Parameters)
{
	using namespace AetheriaRescueTest;
	UAetheriaGameInstance* GI = Campaign();
	GI->CrewLoyalty.Add(E_Speaker::WrenHollis, 0);
	GI->LeaveBehind(E_Speaker::WrenHollis);
	TestTrue(TEXT("Left flag"), GI->StoryFlags.Contains(TEXT("Companion_WrenHollis_Left")));
	TestFalse(TEXT("Not aboard"), GI->IsAboard(E_Speaker::WrenHollis));
	TestEqual(TEXT("Leaving costs no loyalty"), GI->CrewLoyalty.FindRef(E_Speaker::WrenHollis), 0);
	const FName Quiet = Stars(GI).Num() > 0 ? Stars(GI)[0] : NAME_None;
	Settle(GI, Quiet);
	int32 Rescues = 0;
	for (int32 i = 0; i < 40; ++i)
	{
		GI->CloseRescue();
		const FName Rolled = GI->RollDistressCall(Quiet);
		const FS_SurfaceMission* Row = Rolled.IsNone() ? nullptr : GI->GetSurfaceMission(Rolled);
		Rescues += Row ? 1 : 0;
		TestFalse(TEXT("Wren's rescue never comes back"), Row && Row->Survivor == E_Speaker::WrenHollis);
	}
	TestTrue(TEXT("Other calls still come"), Rescues > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaRescueTakeAboardTest, "Aetheria.Rescue.TakeAboard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAetheriaRescueTakeAboardTest::RunTest(const FString& Parameters)
{
	using namespace AetheriaRescueTest;
	UAetheriaGameInstance* GI = Campaign();
	GI->CrewLoyalty.Add(E_Speaker::WrenHollis, 30);
	GI->CrewLoyalty.Add(E_Speaker::BrotherOstrin, 30);
	TestTrue(TEXT("No talks with a companion not aboard"), GI->AvailableCrewTalks(E_Speaker::WrenHollis).Num() == 0);
	GI->TakeAboard(E_Speaker::WrenHollis);
	TestTrue(TEXT("Aboard"), GI->IsAboard(E_Speaker::WrenHollis));
	TestTrue(TEXT("Only Wren aboard"), GI->CompanionsAboard() == TArray<E_Speaker>{ E_Speaker::WrenHollis });
	TestTrue(TEXT("Her talks open once aboard"), GI->AvailableCrewTalks(E_Speaker::WrenHollis).Num() > 0);
	TestTrue(TEXT("Ostrin's do not"), GI->AvailableCrewTalks(E_Speaker::BrotherOstrin).Num() == 0);
	TestTrue(TEXT("Canon crew are not companions"), !UAetheriaGameInstance::IsCompanion(E_Speaker::TalaVane));

	// a landing flown together builds the bond, so the Trusting talk (60) is within reach from the start (30)
	const int32 Before = GI->CrewLoyalty.FindRef(E_Speaker::WrenHollis);
	GI->Squadmate = TEXT("WrenHollis");
	GI->ApplySurfaceResult(TEXT("RescueOutpost"), E_SurfaceRoute::Fought, {});
	TestEqual(TEXT("A landing together builds loyalty"), GI->CrewLoyalty.FindRef(E_Speaker::WrenHollis), Before + 10);
	GI->Squadmate = NAME_None;
	GI->ApplySurfaceResult(TEXT("RescueOutpost"), E_SurfaceRoute::Quiet, {});
	TestEqual(TEXT("Not without her"), GI->CrewLoyalty.FindRef(E_Speaker::WrenHollis), Before + 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSquadNeverBlocksTest, "Aetheria.Squad.NeverBlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAetheriaSquadNeverBlocksTest::RunTest(const FString& Parameters)
{
	using namespace AetheriaRescueTest;
	FRescueWorld TestWorld;
	AAetheriaCompanionCharacter* Wren = TestWorld.World->SpawnActor<AAetheriaCompanionCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Spawned"), Wren))
	{
		return false;
	}
	if (!Wren->HasActorBegunPlay())
	{
		Wren->DispatchBeginPlay();
	}
	Wren->Who = E_Speaker::WrenHollis;
	Wren->Health->ApplyDamage(1000.0f);
	TestTrue(TEXT("Downed"), Wren->IsDowned());
	TestFalse(TEXT("A downed companion does not fire"), Wren->CanFire());
	for (float T = 0.0f; T < Wren->RecoverSeconds + 0.5f; T += 0.1f)
	{
		Wren->Tick(0.1f);
	}
	TestFalse(TEXT("Back on her feet"), Wren->IsDowned());
	TestTrue(TEXT("At full health"), Wren->Health->GetHealth() >= Wren->Health->MaxHealth - KINDA_SMALL_NUMBER);
	TestTrue(TEXT("Can fire again"), Wren->CanFire());

	// restored by a checkpoint respawn, she is on her feet at once, not after the recovery wait
	Wren->Health->ApplyDamage(1000.0f);
	Wren->Health->Restore();
	Wren->Tick(0.01f);
	TestFalse(TEXT("Up with the Captain"), Wren->IsDowned());

	// the squadmate holds fire on sentries that have not seen the Captain: slipping past stays the player's call
	AAetheriaCompanionAIController* AI = Cast<AAetheriaCompanionAIController>(Wren->GetController());
	if (!AI)
	{
		AI = TestWorld.World->SpawnActor<AAetheriaCompanionAIController>();
		AI->Possess(Wren);
	}
	AAetheriaArchiveSentry* Patrol = TestWorld.World->SpawnActor<AAetheriaArchiveSentry>(FVector(800.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Controller"), AI) && TestNotNull(TEXT("Sentry"), Patrol))
	{
		TestNull(TEXT("Unseen patrol is left alone"), AI->FindTarget());
		Patrol->bHasSeenCaptain = true;
		TestEqual(TEXT("Once it has seen the Captain it is fair game"), AI->FindTarget(), Patrol);
		Patrol->Destroy();
	}

	// a downed squadmate never blocks completing the mission
	AAetheriaMissionDirector* Director = TestWorld.World->SpawnActor<AAetheriaMissionDirector>();
	UAetheriaGameInstance* GI = Campaign();
	Director->CampaignOverride = GI;
	Director->MissionID = TEXT("Vault");
	Director->SquadmateActor = Wren;
	Wren->Health->ApplyDamage(1000.0f);
	Director->LockRoute(E_SurfaceRoute::Quiet);
	Director->CompleteMission();
	TestEqual(TEXT("Completes with the squadmate down"), GI->NextScreen, FName(TEXT("PostSurface")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSaveV3Test, "Aetheria.Save.V3StillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAetheriaSaveV3Test::RunTest(const FString& Parameters)
{
	// a version-3 campaign (no rescue fields) loads with no call open and nobody aboard
	UAetheriaGameInstance* Old = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	Old->CurrentAct = 7;
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Serializes"), Old->SerializeCampaign(Bytes)))
	{
		return false;
	}
	UAetheriaGameInstance* Loaded = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	TestTrue(TEXT("A version-3 save loads"), Loaded->DeserializeCampaign(Bytes, 3));
	TestTrue(TEXT("No call open"), Loaded->OpenRescue.IsNone());
	TestEqual(TEXT("Nobody aboard"), Loaded->CompanionsAboard().Num(), 0);

	// and a version-4 save keeps them
	UAetheriaGameInstance* Now = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	Now->CurrentAct = 7;
	Now->OpenRescue = TEXT("RescueCrashSite");
	Now->OpenRescueNode = TEXT("Somewhere");
	Now->TakeAboard(E_Speaker::BrotherOstrin);
	TArray<uint8> NowBytes;
	Now->SerializeCampaign(NowBytes);
	UAetheriaGameInstance* Back = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	TestTrue(TEXT("Version 4 loads"), Back->DeserializeCampaign(NowBytes, UAetheriaSaveGame::CurrentVersion));
	TestEqual(TEXT("The call survives"), Back->OpenRescue, FName(TEXT("RescueCrashSite")));
	TestTrue(TEXT("Ostrin is still aboard"), Back->IsAboard(E_Speaker::BrotherOstrin));
	return true;
}

#endif
