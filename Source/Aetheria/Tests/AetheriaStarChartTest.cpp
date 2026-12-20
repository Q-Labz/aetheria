// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AetheriaGameInstance.h"
#include "AetheriaStarChartHolo.h"
#include "AetheriaTypes.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace AetheriaStarChartTest
{
	/** Unordered From|To pairs in a route table */
	int32 DistinctPairs(const UDataTable* Routes)
	{
		TSet<FString> Pairs;
		if (Routes)
		{
			Routes->ForeachRow<FS_LeapRoute>(TEXT("StarChartTest"), [&](const FName&, const FS_LeapRoute& Route)
			{
				Pairs.Add(Route.FromNode.LexicalLess(Route.ToNode)
					? Route.FromNode.ToString() + TEXT("|") + Route.ToNode.ToString()
					: Route.ToNode.ToString() + TEXT("|") + Route.FromNode.ToString());
			});
		}
		return Pairs.Num();
	}

	AAetheriaStarChartHolo* Spawn(UWorld* World)
	{
		return World ? World->SpawnActor<AAetheriaStarChartHolo>() : nullptr;
	}

	/** A throwaway game world, torn down when this goes out of scope */
	struct FTestWorld
	{
		UWorld* World = nullptr;
		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AetheriaStarChartTestWorld"));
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaStarChartBuildTest, "Aetheria.StarChart.Build",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaStarChartBuildTest::RunTest(const FString& Parameters)
{
	// the disc mapping: lone stars sit at the centre, nothing falls outside the radius, no NaN
	TestTrue(TEXT("A single star sits at the centre"),
		AAetheriaStarChartHolo::MapToDisc(FVector2D(5, 5), FBox2D(FVector2D(5, 5), FVector2D(5, 5)), 140.0f).IsNearlyZero());
	const FVector2D Corner = AAetheriaStarChartHolo::MapToDisc(FVector2D(0, 0), FBox2D(FVector2D(0, 0), FVector2D(100, 50)), 140.0f);
	TestTrue(TEXT("A corner lands inside the disc"), Corner.Size() <= 140.01f && !Corner.ContainsNaN());

	AetheriaStarChartTest::FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	for (const int32 Act : { 6, 7 })
	{
		UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
		GI->CurrentAct = Act;
		GI->CurrentNode = Act >= 7 ? UAetheriaGameInstance::ActStartNode(Act) : FName(TEXT("ArchWake"));
		const UDataTable* Nodes = GI->GetStarNodes();
		if (!TestNotNull(*FString::Printf(TEXT("Act %d has a star table"), Act), Nodes))
		{
			continue;
		}

		AAetheriaStarChartHolo* Holo = AetheriaStarChartTest::Spawn(World);
		if (!TestNotNull(TEXT("Hologram spawns"), Holo))
		{
			return false;
		}
		Holo->BuildFrom(GI);
		TestEqual(*FString::Printf(TEXT("Act %d: one node per star"), Act), Holo->GetNodeCount(), Nodes->GetRowMap().Num());
		TestEqual(*FString::Printf(TEXT("Act %d: one beam per route pair"), Act), Holo->GetBeamCount(),
			AetheriaStarChartTest::DistinctPairs(GI->GetLeapRoutes()));
		TestEqual(*FString::Printf(TEXT("Act %d: the current star is ringed"), Act), Holo->GetCurrent(), GI->CurrentNode);
		Holo->Destroy();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaStarChartSelectTest, "Aetheria.StarChart.Select",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaStarChartSelectTest::RunTest(const FString& Parameters)
{
	AetheriaStarChartTest::FTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	AAetheriaStarChartHolo* Holo = AetheriaStarChartTest::Spawn(World);
	if (!TestNotNull(TEXT("Hologram spawns"), Holo))
	{
		return false;
	}
	Holo->BuildFrom(GI);
	Holo->SetInteractive(true);

	// the star map's part, standing in: a click selects
	Holo->OnStarClicked.AddUniqueDynamic(Holo, &AAetheriaStarChartHolo::SetSelected);

	Holo->SimulateClick(TEXT("EmberRelay"));
	TestEqual(TEXT("A click selects the star"), Holo->GetSelected(), FName(TEXT("EmberRelay")));

	Holo->PlayLeap(TEXT("EmberRelay"), 1.5f);
	TestTrue(TEXT("The leap sequence is running"), Holo->IsLeaping());
	Holo->SimulateClick(TEXT("ArchWake"));
	TestEqual(TEXT("Clicks are ignored while leaping"), Holo->GetSelected(), FName(TEXT("EmberRelay")));

	Holo->SetInteractive(false);
	Holo->SimulateClick(TEXT("ArchWake"));
	TestEqual(TEXT("Clicks are ignored when the map is not open"), Holo->GetSelected(), FName(TEXT("EmberRelay")));

	Holo->Destroy();
	return true;
}

#endif
