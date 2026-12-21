// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "AetheriaArchiveSentry.h"
#include "AetheriaGameInstance.h"
#include "AetheriaMissionDirector.h"
#include "AetheriaMissionTrigger.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace AetheriaBondsTest
{
	struct FWorld
	{
		UWorld* World = nullptr;
		FWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AetheriaBondsTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
		}
		~FWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	template <typename T>
	T* Spawn(UWorld* World, const FVector& Location)
	{
		T* Actor = World->SpawnActor<T>(Location, FRotator::ZeroRotator);
		if (Actor && !Actor->HasActorBegunPlay())
		{
			Actor->DispatchBeginPlay();
		}
		return Actor;
	}

	UAetheriaGameInstance* Campaign(int32 TalaLoyalty)
	{
		UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>();
		GI->CurrentAct = 7;
		GI->CrewLoyalty.Add(E_Speaker::TalaVane, TalaLoyalty);
		return GI;
	}

	/** The options of a talk's council */
	TArray<const FS_CouncilOption*> TalkOptions(const UAetheriaGameInstance* GI, FName Talk)
	{
		TArray<const FS_CouncilOption*> Out;
		const UDataTable* Talks = GI->GetCrewTalks();
		const FS_CrewTalk* Row = Talks ? Talks->FindRow<FS_CrewTalk>(Talk, TEXT("Test"), false) : nullptr;
		const UDataTable* Defs = GI->CouncilsTable.LoadSynchronous();
		const FS_CouncilDef* Def = Row && Defs ? Defs->FindRow<FS_CouncilDef>(Row->Council, TEXT("Test"), false) : nullptr;
		if (const UDataTable* Options = Def ? Def->Options.LoadSynchronous() : nullptr)
		{
			Options->GetAllRows(TEXT("Test"), Out);
		}
		return Out;
	}

	// functions, not namespace-scope FNames: those would be built before the name table at module load
	FName Active() { return FName(TEXT("Romance_TalaVane_Active")); }
	FName Ended() { return FName(TEXT("Romance_TalaVane_Ended")); }
}

using namespace AetheriaBondsTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaBondsBandTest, "Aetheria.Bonds.TalkNeedsBand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaBondsBandTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Below Steady: no Steady talk"), Campaign(19)->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaSteady")));
	UAetheriaGameInstance* GI = Campaign(20);
	TestTrue(TEXT("At Steady: the Steady talk is offered"), GI->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaSteady")));
	TestFalse(TEXT("...but not the Trusting one"), GI->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaTrusting")));
	GI->StoryFlags.Add(TEXT("Council_Talk_TalaSteady"));
	TestFalse(TEXT("A talk is held once"), GI->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaSteady")));
	TestEqual(TEXT("The bible's band is shown, not the number"), GI->LoyaltyBand(E_Speaker::TalaVane), FName(TEXT("Steady")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaBondsChosenTest, "Aetheria.Bonds.RomanceIsChosen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaBondsChosenTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = Campaign(80);
	TestEqual(TEXT("No bond until the Captain chooses one"), GI->RomanceState(E_Speaker::TalaVane), FName(NAME_None));
	TestFalse(TEXT("No private scene without a bond"), GI->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaPrivate")));

	const TArray<const FS_CouncilOption*> Options = TalkOptions(GI, TEXT("TalaTrusting"));
	int32 Opening = 0;
	for (const FS_CouncilOption* Option : Options)
	{
		Opening += Option->SetFlags.Contains(Active()) ? 1 : 0;
	}
	TestEqual(TEXT("The Trusting talk has one option that opens the bond"), Opening, 1);
	TestTrue(TEXT("...and it is never the only option"), Options.Num() >= 2);

	const FS_CrewProfile* Tala = GI->GetCrewProfile(E_Speaker::TalaVane);
	const FS_CrewProfile* Thorne = GI->GetCrewProfile(E_Speaker::ArisThorne);
	TestTrue(TEXT("Tala is open to romance"), Tala && Tala->bRomanceable);
	TestTrue(TEXT("Thorne is not, and says why"), Thorne && !Thorne->bRomanceable && !Thorne->RomanceNote.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaBondsEndTest, "Aetheria.Bonds.EndIsAlwaysAvailable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaBondsEndTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = Campaign(-50);
	GI->StoryFlags.Add(Active());
	TestEqual(TEXT("Active"), GI->RomanceState(E_Speaker::TalaVane), FName(TEXT("Active")));
	TestTrue(TEXT("Ending is offered even when estranged"), GI->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaEnd")));

	bool bEnds = false;
	for (const FS_CouncilOption* Option : TalkOptions(GI, TEXT("TalaEnd")))
	{
		if (Option->SetFlags.Contains(Ended()))
		{
			bEnds = Option->ClearFlags.Contains(Active());
			for (const TPair<E_Speaker, int32>& Delta : Option->LoyaltyDeltas)
			{
				TestTrue(TEXT("Ending costs no loyalty"), Delta.Value >= 0);
			}
		}
	}
	TestTrue(TEXT("One option ends the bond"), bEnds);

	GI->StoryFlags.Remove(Active());
	GI->StoryFlags.Add(Ended());
	TestEqual(TEXT("Ended"), GI->RomanceState(E_Speaker::TalaVane), FName(TEXT("Ended")));
	TestFalse(TEXT("No end talk once ended"), GI->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaEnd")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaBondsDropTest, "Aetheria.Bonds.DropKeepsRomance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaBondsDropTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = Campaign(10);
	GI->StoryFlags.Add(Active());
	TestEqual(TEXT("Loyalty falling does not end a bond"), GI->RomanceState(E_Speaker::TalaVane), FName(TEXT("Active")));
	TestFalse(TEXT("...but no bond-opening talk is offered below Trusting"), GI->AvailableCrewTalks(E_Speaker::TalaVane).Contains(TEXT("TalaTrusting")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSideMarkerTest, "Aetheria.SideQuest.MarkerFollowsOffer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSideMarkerTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = Campaign(50);
	TestEqual(TEXT("Ashfall Verge offers the convoy landing"), GI->LandingAvailable(TEXT("AshfallVerge")), FName(TEXT("AshfallConvoy")));
	const FS_SurfaceMission* Row = GI->GetSurfaceMission(TEXT("AshfallConvoy"));
	TestTrue(TEXT("...a side quest"), Row && Row->bSideQuest);
	TestEqual(TEXT("A star without a landing has none"), GI->LandingAvailable(TEXT("TetherPoint")), FName(NAME_None));
	GI->MarkSurfaceDeclined(TEXT("AshfallConvoy"));
	TestEqual(TEXT("Declined: no marker, no offer"), GI->LandingAvailable(TEXT("AshfallVerge")), FName(NAME_None));
	TestEqual(TEXT("The Glass Sea still offers the yard"), GI->LandingAvailable(TEXT("GlassSea")), FName(TEXT("GlassSeaYard")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSideNoForkTest, "Aetheria.SideQuest.NoForkCore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSideNoForkTest::RunTest(const FString& Parameters)
{
	for (const bool bSeen : { false, true })
	{
		FWorld TestWorld;
		UWorld* World = TestWorld.World;
		AAetheriaMissionDirector* Director = Spawn<AAetheriaMissionDirector>(World, FVector::ZeroVector);
		Director->bHasFork = false;
		UAetheriaGameInstance* GI = Campaign(50);
		Director->CampaignOverride = GI;
		Director->MissionID = TEXT("AshfallConvoy");
		AAetheriaArchiveSentry* Warden = Spawn<AAetheriaArchiveSentry>(World, FVector(2000.0f, 0.0f, 200.0f));
		Warden->bHasSeenCaptain = bSeen;
		Director->Sentries = { Warden };
		AAetheriaMissionInteractable* Core = Spawn<AAetheriaMissionInteractable>(World, FVector(200.0f, 0.0f, 0.0f));
		Core->OnInteract();
		TestTrue(TEXT("No fork: the core is taken without a route"), Core->IsUsed());
		TestEqual(TEXT("...and the mission moves to extraction"), Director->GetBeat(), E_MissionBeat::Extraction);
		TestEqual(TEXT("Route from whether a sentry saw the Captain"), Director->GetRoute(), bSeen ? E_SurfaceRoute::Fought : E_SurfaceRoute::Quiet);
		Director->CompleteMission();
		TestEqual(TEXT("Debrief follows it"), GI->LastSurfaceRoute, bSeen ? E_SurfaceRoute::Fought : E_SurfaceRoute::Quiet);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaBondsDeadTalkHidden, "Aetheria.Bonds.DeadTalkIsHidden",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAetheriaBondsDeadTalkHidden::RunTest(const FString& Parameters)
{
	using namespace AetheriaBondsTest;
	UAetheriaGameInstance* GI = Campaign(65);
	// a talk row whose council is missing from DT_Councils (a stale or renamed table) must not be offered:
	// the roster would show a button that opens an empty council with no way back
	UDataTable* Talks = NewObject<UDataTable>(GetTransientPackage());
	Talks->RowStruct = FS_CrewTalk::StaticStruct();
	FS_CrewTalk Ghost;
	Ghost.Officer = E_Speaker::TalaVane;
	Ghost.Council = TEXT("Talk_NoSuchCouncil");
	Ghost.bAlwaysAvailable = true;
	Talks->AddRow(TEXT("Ghost"), Ghost);
	FS_CrewTalk Real;
	Real.Officer = E_Speaker::TalaVane;
	Real.Council = TEXT("Talk_TalaSteady");
	Real.MinLoyalty = 20;
	Talks->AddRow(TEXT("TalaSteady"), Real);
	GI->CrewTalksTable = Talks;
	const TArray<FName> Offered = GI->AvailableCrewTalks(E_Speaker::TalaVane);
	TestFalse(TEXT("A talk with no council is not offered"), Offered.Contains(FName(TEXT("Ghost"))));
	TestTrue(TEXT("A talk with a council still is"), Offered.Contains(FName(TEXT("TalaSteady"))));
	return true;
}

#endif
