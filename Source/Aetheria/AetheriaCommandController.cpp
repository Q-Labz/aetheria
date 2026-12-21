// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCommandController.h"
#include "AetheriaCrewRoster.h"
#include "AetheriaStarChartHolo.h"
#include "AetheriaSurfaceOffer.h"
#include "AetheriaBridgeDirector.h"
#include "AetheriaCommandWidgets.h"
#include "AetheriaGameInstance.h"
#include "Aetheria.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/CameraActor.h"
#include "Engine/DataTable.h"
#include "Kismet/GameplayStatics.h"

namespace AetheriaFlow
{
	const FName NewGame(TEXT("NewGame"));
	const FName PostCombat(TEXT("PostCombat"));
	const FName StarMap(TEXT("StarMap"));

	const FName ToMap(TEXT("ToMap"));
	const FName ToCombat(TEXT("ToCombat"));
	const FName AfterCombat(TEXT("AfterCombat"));
	const FName AfterRelay(TEXT("AfterRelay"));
	const FName AfterReveal(TEXT("AfterReveal"));
	const FName AfterDirective(TEXT("AfterDirective"));
	const FName End(TEXT("End"));

	const FName Relay(TEXT("Relay"));
	const FName Directive(TEXT("Directive"));
	const FName EmberRelay(TEXT("EmberRelay"));
	const FName LanternCleared(TEXT("LanternCleared"));
	const FName CameraTag(TEXT("CommandCamera"));
}

AAetheriaCommandController::AAetheriaCommandController()
{
	bShowMouseCursor = true;

	CreationClass = TSoftClassPtr<UAetheriaCaptainCreation>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_CaptainCreation.WBP_CaptainCreation_C")));
	DialogueClass = TSoftClassPtr<UAetheriaDialogue>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_Dialogue.WBP_Dialogue_C")));
	StarMapClass = TSoftClassPtr<UAetheriaStarMap>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_StarMap.WBP_StarMap_C")));
	CouncilClass = TSoftClassPtr<UAetheriaCouncil>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_Council.WBP_Council_C")));
	SliceEndClass = TSoftClassPtr<UAetheriaSliceEnd>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_SliceEnd.WBP_SliceEnd_C")));

	SequencesTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Aetheria/Data/DT_Sequences.DT_Sequences")));
	RelayTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Aetheria/Data/DT_Council_Relay.DT_Council_Relay")));
	DirectiveTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Aetheria/Data/DT_Council_Directive.DT_Council_Directive")));

	CombatLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Aetheria/Maps/L_Combat_LanternDrift.L_Combat_LanternDrift")));
	CommandLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Aetheria/Maps/L_Command.L_Command")));
}

void AAetheriaCommandController::BeginPlay()
{
	Super::BeginPlay();

	using namespace AetheriaFlow;

	GI = Cast<UAetheriaGameInstance>(GetGameInstance());
	Director = AAetheriaBridgeDirector::Find(this);
	UseCommandCamera();
	FocusWidget(nullptr);

	if (GI)
	{
		GI->ApplyAudioSettings();
	}
	if (!GI)
	{
		UE_LOG(LogAetheria, Error, TEXT("PC_Command needs BP_AetheriaGameInstance as the Game Instance."));
		return;
	}

	if (GI->CurrentAct >= 7 && GI->NextScreen == TEXT("ActStart"))
	{
		GI->NextScreen = StarMap;
		PlaySequence(FName(*FString::Printf(TEXT("Act%s_Opening"), *UAetheriaGameInstance::ActNumeral(GI->CurrentAct))), TEXT("ToNode"));
	}
	else if (GI->CurrentAct >= 7 && GI->NextScreen == PostCombat)
	{
		AfterDataBattle();
	}
	else if (GI->NextScreen == PostCombat)
	{
		PlaySequence(TEXT("PostCombat"), AfterCombat);
	}
	else if (GI->NextScreen == StarMap)
	{
		ShowStarMap();
	}
	else if (GI->NextScreen == TEXT("NodeCouncils"))
	{
		// back from a lost council battle: the council is open again at this node
		GI->NextScreen = StarMap;
		ContinueNode();
	}
	else if (GI->NextScreen == TEXT("SurfaceOffer") && !GI->PendingSurfaceMission.IsNone())
	{
		// resumed mid-offer or mid-mission: ask again
		ShowSurfaceOffer(GI->PendingSurfaceMission);
	}
	else if (GI->NextScreen == TEXT("PostSurface"))
	{
		ReturnFromSurface();
	}
	else
	{
		ShowCreation();
	}
}

void AAetheriaCommandController::UseCommandCamera()
{
	if (Director)
	{
		Director->ShowShot(Director->WideShot);
		return;
	}

	TArray<AActor*> Cameras;
	UGameplayStatics::GetAllActorsOfClassWithTag(this, ACameraActor::StaticClass(), AetheriaFlow::CameraTag, Cameras);
	if (Cameras.Num() == 0)
	{
		UGameplayStatics::GetAllActorsOfClass(this, ACameraActor::StaticClass(), Cameras);
	}
	if (Cameras.Num() > 0)
	{
		SetViewTarget(Cameras[0]);
	}
}

void AAetheriaCommandController::FocusWidget(UUserWidget* Widget)
{
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	if (Widget)
	{
		Mode.SetWidgetToFocus(Widget->TakeWidget());
	}
	SetInputMode(Mode);
}

void AAetheriaCommandController::ShowCreation()
{
	ShowShot(Director ? Director->WideShot : NAME_None);
	if (UClass* Class = CreationClass.LoadSynchronous())
	{
		if (UAetheriaCaptainCreation* Creation = CreateWidget<UAetheriaCaptainCreation>(this, Class))
		{
			Creation->AddToViewport();
			FocusWidget(Creation);
		}
	}
}

void AAetheriaCommandController::ShowStarMap()
{
	UWidgetLayoutLibrary::RemoveAllWidgets(this);

	if (GI)
	{
		GI->NextScreen = AetheriaFlow::StarMap;
	}
	ShowShot(Director ? Director->ChartShot : NAME_None);

	if (UClass* Class = StarMapClass.LoadSynchronous())
	{
		if (UAetheriaStarMap* Map = CreateWidget<UAetheriaStarMap>(this, Class))
		{
			Map->AddToViewport();
			FocusWidget(Map);
		}
	}

	// the hologram over the holotable: build the act's chart, look through its camera, let the mouse reach it
	if (AAetheriaStarChartHolo* Holo = AAetheriaStarChartHolo::Find(this))
	{
		Holo->Rebuild();
		Holo->SetInteractive(true);
		SetViewTargetWithBlend(Holo, 0.8f, VTBlend_Cubic);
		bEnableClickEvents = true;
		bEnableMouseOverEvents = true;
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}

	AutosaveIfIdle();
}

bool AAetheriaCommandController::IsIdleForSave() const
{
	return GI && PendingNextCouncil.IsNone() && PendingStartBattle.IsNone() && PendingAftermath.IsNone()
		&& GI->PendingBattle.IsNone();
}

void AAetheriaCommandController::AutosaveIfIdle()
{
	if (IsIdleForSave() && !GI->SaveCampaign())
	{
		UE_LOG(LogAetheria, Warning, TEXT("Autosave failed."));
	}
}

void AAetheriaCommandController::PlaySequence(FName Row, FName AfterKey)
{
	const UDataTable* Table = SequencesTable.LoadSynchronous();
	const FS_Sequence* Sequence = Table ? Table->FindRow<FS_Sequence>(Row, TEXT("PlaySequence"), false) : nullptr;
	if (!Sequence)
	{
		UE_LOG(LogAetheria, Error, TEXT("PlaySequence: DT_Sequences has no row %s"), *Row.ToString());
		AfterDialogue = AfterKey;
		OnSequenceDone();
		return;
	}

	if (GI)
	{
		GI->StoryFlags.Append(Sequence->SetFlags);
	}
	PlayLines(Sequence->Lines, AfterKey);
}

void AAetheriaCommandController::PlayLines(const TArray<FS_Line>& Lines, FName AfterKey)
{
	// a dialogue may open over the star map: the hologram under it stops reacting to the mouse
	if (AAetheriaStarChartHolo* Holo = AAetheriaStarChartHolo::Find(this))
	{
		Holo->SetInteractive(false);
	}
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	UClass* Class = DialogueClass.LoadSynchronous();
	UAetheriaDialogue* Dialogue = Class ? CreateWidget<UAetheriaDialogue>(this, Class) : nullptr;
	AfterDialogue = AfterKey;
	if (!Dialogue)
	{
		OnSequenceDone();
		return;
	}

	Dialogue->SetLines(Lines);
	Dialogue->OnDialogueFinished.AddDynamic(this, &AAetheriaCommandController::OnSequenceDone);
	Dialogue->OnLineShown.AddDynamic(this, &AAetheriaCommandController::OnLineShown);
	Dialogue->AddToViewport(5);
	FocusWidget(Dialogue);
}

void AAetheriaCommandController::OnSequenceDone()
{
	using namespace AetheriaFlow;

	const FName After = AfterDialogue;
	AfterDialogue = NAME_None;

	if (After == ToMap)
	{
		ShowStarMap();
	}
	else if (After == ToCombat)
	{
		if (GI)
		{
			GI->NextScreen = PostCombat;
		}
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, GI ? GI->ResolveArena(GI->PendingBattle, GI->CurrentNode) : CombatLevel);
	}
	else if (After == AfterCombat)
	{
		if (GI && GI->CurrentNode == EmberRelay)
		{
			ShowCouncil(GetRelayTable(), Relay);
		}
		else
		{
			ShowStarMap();
		}
	}
	else if (After == AfterRelay)
	{
		PlaySequence(TEXT("ArchitectReveal"), AfterReveal);
	}
	else if (After == AfterReveal)
	{
		ShowCouncil(GetDirectiveTable(), Directive);
	}
	else if (After == AfterDirective)
	{
		ApplyArchitectConsequence();
		PlaySequence(FName(*(TEXT("Consequence_") + (GI ? GI->LeaningState().ToString() : FString(TEXT("Undetermined"))))), End);
	}
	else if (After == End)
	{
		ShowSliceEnd();
	}
	else if (After == TEXT("ToNode"))
	{
		RunNode(GI ? GI->CurrentNode : NAME_None);
	}
	else if (After == TEXT("AfterArrival"))
	{
		ContinueNode();
	}
	else if (After == TEXT("SurfaceOffer"))
	{
		// the landing pitch is done: the Captain decides
		UWidgetLayoutLibrary::RemoveAllWidgets(this);
		ShowShot(Director ? Director->CouncilShot : NAME_None);
		// the styled screen is the Widget Blueprint child; the C++ class is the fallback
		UClass* Class = SurfaceOfferClass.IsNull()
			? LoadClass<UAetheriaSurfaceOffer>(nullptr, TEXT("/Game/Aetheria/UI/WBP_SurfaceOffer.WBP_SurfaceOffer_C"))
			: SurfaceOfferClass.LoadSynchronous();
		if (!Class)
		{
			Class = UAetheriaSurfaceOffer::StaticClass(); // builds its own layout
		}
		if (UAetheriaSurfaceOffer* Offer = Class ? CreateWidget<UAetheriaSurfaceOffer>(this, Class) : nullptr)
		{
			Offer->AddToViewport(); // builds the layout first, so Setup has a title to fill
			Offer->Setup(GI ? GI->PendingSurfaceMission : NAME_None);
			FocusWidget(Offer);
		}
		else
		{
			UE_LOG(LogAetheria, Error, TEXT("Could not create the surface offer screen; continuing the node without deciding for the Captain."));
			ContinueNode(); // the offer stays open for a later visit; nothing is declined on the player's behalf
		}
	}
	else if (After == TEXT("ToMap"))
	{
		ShowStarMap();
	}
	else if (After == TEXT("CouncilIntro"))
	{
		const FName Council = PendingNextCouncil;
		PendingNextCouncil = NAME_None;
		ShowDataCouncil(Council);
	}
	else if (After == TEXT("AfterCouncil"))
	{
		if (!PendingStartBattle.IsNone())
		{
			const FName Battle = PendingStartBattle;
			PendingStartBattle = NAME_None;
			StartBattle(Battle);
		}
		else if (!PendingNextCouncil.IsNone() && CanHoldCouncil(PendingNextCouncil))
		{
			const FName Council = PendingNextCouncil;
			PendingNextCouncil = NAME_None;
			ShowDataCouncil(Council);
		}
		else
		{
			PendingNextCouncil = NAME_None;
			ContinueNode();
		}
	}
	else if (After == TEXT("ToBattle"))
	{
		const FName Battle = PendingStartBattle;
		PendingStartBattle = NAME_None;
		StartBattle(Battle);
	}
	else if (After == TEXT("AfterDebrief"))
	{
		if (!PendingAftermath.IsNone())
		{
			const FName Aftermath = PendingAftermath;
			PendingAftermath = NAME_None;
			PlaySequence(Aftermath, TEXT("AfterDebrief"));
		}
		else if (GI && GI->StoryFlags.Contains(GI->ActFlag(TEXT("FinaleWon"))) && !GI->StoryFlags.Contains(GI->ActFlag(TEXT("Complete"))))
		{
			PlayActEnd();
		}
		else
		{
			ContinueNode();
		}
	}
	else if (After == TEXT("AfterRevelation"))
	{
		PlayActReport();
	}
	else if (After == TEXT("AfterEnding"))
	{
		// Act X: the ending, then the epilogues (lines gated by state, loyalty band and flags), then the report
		PlaySequence(TEXT("X_Epilogue"), TEXT("AfterRevelation"));
	}
}

bool AAetheriaCommandController::CanHoldCouncil(FName Council) const
{
	if (!GI || Council.IsNone() || GI->StoryFlags.Contains(FName(*(TEXT("Council_") + Council.ToString()))))
	{
		return false;
	}
	const UDataTable* Defs = GI->CouncilsTable.LoadSynchronous();
	const FS_CouncilDef* Def = Defs ? Defs->FindRow<FS_CouncilDef>(Council, TEXT("CanHoldCouncil"), false) : nullptr;
	if (!Def)
	{
		return false;
	}
	for (const FName& Flag : Def->RequiredFlags)
	{
		if (!GI->HasFlag(Flag))
		{
			return false;
		}
	}
	const UDataTable* Options = Def->Options.LoadSynchronous();
	bool bAny = false;
	if (Options)
	{
		Options->ForeachRow<FS_CouncilOption>(TEXT("CanHoldCouncil"), [this, &bAny](const FName&, const FS_CouncilOption& Option)
		{
			bAny |= GI->IsOptionAvailable(Option);
		});
	}
	return bAny;
}

void AAetheriaCommandController::StartActVII()
{
	StartAct(7);
}

void AAetheriaCommandController::StartAct(int32 Act)
{
	if (!GI || !GI->HasActData(Act))
	{
		UE_LOG(LogAetheria, Error, TEXT("StartAct(%d): the act has no chart yet."), Act);
		return;
	}
	GI->StartAct(Act);
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, CommandLevel);
}

void AAetheriaCommandController::StartNextAct()
{
	if (GI)
	{
		StartAct(GI->CurrentAct < 7 ? 7 : GI->CurrentAct + 1);
	}
}

void AAetheriaCommandController::RunNode(FName Node)
{
	if (!GI)
	{
		return;
	}
	UWidgetLayoutLibrary::RemoveAllWidgets(this);

	// Iron Tithe ambush: the pursuit caught up (Act VII keeps its original names: AmbushSprung, Ambush, Ambush_Intro)
	const bool bActVII = GI->CurrentAct == 7;
	const FString ActTag = TEXT("_Act") + UAetheriaGameInstance::ActNumeral(GI->CurrentAct);
	const FName AmbushFlag(*(TEXT("AmbushSprung") + (bActVII ? FString() : ActTag)));
	if (GI->PursuitClock >= 5 && !GI->StoryFlags.Contains(AmbushFlag))
	{
		GI->StoryFlags.Add(AmbushFlag);
		GI->PursuitClock = 0;
		PendingStartBattle = FName(*(TEXT("Ambush") + (bActVII ? FString() : ActTag)));
		PlaySequence(FName(*(TEXT("Ambush") + (bActVII ? FString() : ActTag) + TEXT("_Intro"))), TEXT("ToBattle"));
		return;
	}

	const UDataTable* Events = GI->GetNodeEvents();
	const FS_NodeEvent* Event = Events ? Events->FindRow<FS_NodeEvent>(Node, TEXT("RunNode"), false) : nullptr;
	// nodes recur across acts (TitheMarker, Grieve, SerenVael): from Act VIII on, a visit counts for its own act only
	const FName Visited(*(TEXT("Visited_") + (bActVII ? FString() : ActTag.Mid(1) + TEXT("_")) + Node.ToString()));
	if (Event && !GI->StoryFlags.Contains(Visited))
	{
		GI->StoryFlags.Add(Visited);
		for (const FName& Flag : Event->ArrivalFlags)
		{
			GI->StoryFlags.Add(Flag);
		}
		if (!Event->ArrivalSequence.IsNone())
		{
			PlaySequence(Event->ArrivalSequence, TEXT("AfterArrival"));
			return;
		}
	}
	// a quiet star (its story spent): a distress call may come in; the Captain decides whether to answer
	if (!GI->RollDistressCall(Node).IsNone())
	{
		ShowDistressCall();
		return;
	}
	ContinueNode();
}

void AAetheriaCommandController::ContinueNode()
{
	if (!GI)
	{
		return;
	}
	const UDataTable* Events = GI->GetNodeEvents();
	if (const FS_NodeEvent* Event = Events ? Events->FindRow<FS_NodeEvent>(GI->CurrentNode, TEXT("ContinueNode"), false) : nullptr)
	{
		// a ground mission is offered once, after the arrival and before the node's councils
		if (!Event->SurfaceMission.IsNone() && GI->ShouldOfferSurface(Event->SurfaceMission))
		{
			ShowSurfaceOffer(Event->SurfaceMission);
			return;
		}
		for (const FName& Council : Event->Councils)
		{
			if (CanHoldCouncil(Council))
			{
				const UDataTable* Defs = GI->CouncilsTable.LoadSynchronous();
				const FS_CouncilDef* Def = Defs ? Defs->FindRow<FS_CouncilDef>(Council, TEXT("ContinueNode"), false) : nullptr;
				if (Def && !Def->Intro.IsNone())
				{
					PendingNextCouncil = Council;
					PlaySequence(Def->Intro, TEXT("CouncilIntro"));
				}
				else
				{
					ShowDataCouncil(Council);
				}
				return;
			}
		}
	}
	// an act whose finale is decided in a council after its last battle (Act VIII) ends once no council is left
	if (GI->StoryFlags.Contains(GI->ActFlag(TEXT("FinaleWon"))) && !GI->StoryFlags.Contains(GI->ActFlag(TEXT("Complete"))))
	{
		PlayActEnd();
		return;
	}
	ShowStarMap();
}

void AAetheriaCommandController::ShowDataCouncil(FName Council)
{
	UWidgetLayoutLibrary::RemoveAllWidgets(this);
	ShowShot(Director ? Director->CouncilShot : NAME_None);

	if (UClass* Class = CouncilClass.LoadSynchronous())
	{
		if (UAetheriaCouncil* Widget = CreateWidget<UAetheriaCouncil>(this, Class))
		{
			Widget->SetupDef(Council);
			Widget->AddToViewport();
			FocusWidget(Widget);
		}
	}
}

void AAetheriaCommandController::OnCouncilChosen(FName Council, const FS_CouncilOption& Opt)
{
	if (GI)
	{
		GI->StoryFlags.Add(FName(*(TEXT("Council_") + Council.ToString())));
		for (E_Speaker Who : GI->CompanionsAboard())
		{
			GI->TakeAboard(Who); // a council that set Companion_<Key>_Aboard: starting loyalty, once
		}
		GI->PendingBattleCouncil = Opt.StartBattle.IsNone() ? NAME_None : Council;
	}
	PendingNextCouncil = Opt.NextCouncil;
	PendingStartBattle = Opt.StartBattle;
	// a crew talk is held from the star map and goes back to it: it never resumes the node's flow
	// (a pending council or landing pitch at the fleet's star would otherwise take over after a private talk)
	bool bTalk = false;
	if (const UDataTable* Talks = GI ? GI->GetCrewTalks() : nullptr)
	{
		for (const FName& Name : Talks->GetRowNames())
		{
			const FS_CrewTalk* Talk = Talks->FindRow<FS_CrewTalk>(Name, TEXT("OnCouncilChosen"), false);
			bTalk |= Talk && Talk->Council == Council;
		}
	}
	if (bTalk)
	{
		PendingNextCouncil = NAME_None;
		PendingStartBattle = NAME_None;
		PlayLines(Opt.Outcome, TEXT("ToMap"));
		return;
	}
	PlayLines(Opt.Outcome, TEXT("AfterCouncil"));
}

void AAetheriaCommandController::StartBattle(FName Battle)
{
	if (GI)
	{
		GI->PendingBattle = Battle;
		GI->NextScreen = AetheriaFlow::PostCombat;
	}
	// the battlefield: the battle's own, else the star's, else the Lantern Drift
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, GI ? GI->ResolveArena(Battle, GI->CurrentNode) : CombatLevel);
}

void AAetheriaCommandController::AfterDataBattle()
{
	const FName Battle = GI ? GI->PendingBattle : NAME_None;
	if (GI)
	{
		GI->PendingBattle = NAME_None;
		GI->NextScreen = AetheriaFlow::StarMap;
	}
	const UDataTable* Battles = GI ? GI->BattlesTable.LoadSynchronous() : nullptr;
	const FS_Battle* Row = Battles ? Battles->FindRow<FS_Battle>(Battle, TEXT("AfterDataBattle"), false) : nullptr;
	const FName* Aftermath = Row && GI ? Row->BackgroundAftermath.Find(GI->Background) : nullptr;
	PendingAftermath = Aftermath && GI->StoryFlags.Contains(FName(*(TEXT("Won_") + Battle.ToString()))) ? *Aftermath : NAME_None;
	if (Row && !Row->Debrief.IsNone())
	{
		PlaySequence(Row->Debrief, TEXT("AfterDebrief"));
	}
	else
	{
		AfterDialogue = TEXT("AfterDebrief");
		OnSequenceDone();
	}
}

void AAetheriaCommandController::PlayActEnd()
{
	if (!GI)
	{
		return;
	}
	if (GI->CurrentAct == 10)
	{
		PlaySequence(FName(*(TEXT("X_Ending_") + GI->GetState(TEXT("Ending")).ToString())), TEXT("AfterEnding"));
		return;
	}
	if (GI->CurrentAct != 7)
	{
		PlayActReport();
		return;
	}
	const FName State = GI->LeaningState();
	const FName Revelation = State == TEXT("Custodian") ? FName(TEXT("Guardian"))
		: State == TEXT("Dominion") ? FName(TEXT("Warden")) : FName(TEXT("Unresolved"));
	GI->States.Add(TEXT("ArchitectRevelation2"), Revelation);
	PlaySequence(FName(*(TEXT("Revelation_") + Revelation.ToString())), TEXT("AfterRevelation"));
}

void AAetheriaCommandController::PlayActReport()
{
	using namespace AetheriaFlow;

	if (!GI)
	{
		return;
	}
	FString Text;
	if (GI->CurrentAct == 7)
	{
		Text = FString::Printf(
			TEXT("MISSION REPORT — THE CINDER ARCHIVE. The Vault of Records is %s. Severant standing: %s. The Silence: %s. Supply line: %s. Phantom Fleet strength: %d of 200. Commander Vance's fleet withdrew toward Tithe Anchorage. Report ends."),
			*GI->GetState(TEXT("ArchiveState")).ToString(), *GI->StandingBand().ToString(),
			GI->StoryFlags.Contains(TEXT("CureDelivered")) ? TEXT("cured") : TEXT("untreated"),
			*GI->GetState(TEXT("SupplyLine")).ToString(), GI->PhantomShipsActive);
	}
	else if (GI->CurrentAct == 8)
	{
		const FName Fate = GI->GetState(TEXT("VanceFate"));
		const TCHAR* FateText = Fate == TEXT("Tried") ? TEXT("tried before the fleet")
			: Fate == TEXT("Absorbed") ? TEXT("held; the Remnant absorbed into the fleet")
			: Fate == TEXT("Severants") ? TEXT("handed to the Severant council")
			: Fate == TEXT("Released") ? TEXT("released with his crews, unarmed") : TEXT("unresolved");
		const FName Forge = GI->GetState(TEXT("GraftForgeState"));
		const FName Allies = GI->GetState(TEXT("SeverantAllies"));
		Text = FString::Printf(
			TEXT("MISSION REPORT — THE IRON TITHE. Tithe Anchorage is in fleet hands. Commander Vance: %s. The Graft Forge: %s. Severant vessels standing with the fleet: %s. The Corsair Armada: %s. Phantom Fleet strength: %d of 200. Report ends."),
			FateText, Forge == TEXT("None") ? TEXT("intact") : *Forge.ToString().ToLower(),
			Allies == TEXT("None") ? TEXT("0") : *Allies.ToString(),
			GI->StoryFlags.Contains(TEXT("CorsairsDeparted")) ? TEXT("departed for Rustmarch") : TEXT("with the fleet"),
			GI->PhantomShipsActive);
	}
	else if (GI->CurrentAct == 9)
	{
		const FName Key = GI->GetState(TEXT("FleetKey"));
		const TCHAR* KeyText = Key == TEXT("Crew") ? TEXT("re-rooted in the crew's sandbox; the Architect is cut out")
			: Key == TEXT("Shared") ? TEXT("shared between the Key-Bearer and the Architect")
			: Key == TEXT("Vex") ? TEXT("held by Vex AI") : Key == TEXT("Captain") ? TEXT("held by the Key-Bearer alone") : TEXT("unresolved");
		const TCHAR* SquadronText = GI->StoryFlags.Contains(TEXT("SquadronIIIReleased")) ? TEXT("released to answer the Listener")
			: GI->StoryFlags.Contains(TEXT("SquadronIIIReclaimed")) ? TEXT("reclaimed")
			: GI->StoryFlags.Contains(TEXT("SquadronIIIAlienated")) ? TEXT("beyond the fleet's reach") : TEXT("with the fleet");
		const FName Inversion = GI->GetState(TEXT("CureInversion"));
		const TCHAR* InversionText = Inversion == TEXT("Destroyed") ? TEXT("destroyed")
			: Inversion == TEXT("Kept") ? TEXT("kept under the Key-Bearer's seal")
			: Inversion == TEXT("Given") ? TEXT("given to the Severant council") : TEXT("not found");
		Text = FString::Printf(
			TEXT("MISSION REPORT — THE THRESHOLD. The root of the Automated Fleet Key is %s. Squadron III: %s. The cure's inversion: %s. The Listener's question: %s. Phantom Fleet strength: %d of 200. Report ends."),
			KeyText, SquadronText, InversionText,
			GI->StoryFlags.Contains(TEXT("ListenerQuestionHeard")) ? TEXT("received") : TEXT("not yet received"),
			GI->PhantomShipsActive);
	}
	else if (GI->CurrentAct == 10)
	{
		const FName Ending = GI->GetState(TEXT("Ending"));
		const TCHAR* AnswerText = Ending == TEXT("Envoy") ? TEXT("given by the Key-Bearer, for the fleet")
			: Ending == TEXT("Chorus") ? TEXT("given by every crew in the fleet")
			: Ending == TEXT("Accord") ? TEXT("woven by Lyra, for the fleet and the Severants together")
			: Ending == TEXT("Door") ? TEXT("carried through Gate Zero by the Core Architect")
			: Ending == TEXT("Wall") ? TEXT("withheld; Gate Zero is sealed again") : TEXT("not given");
		const int32 Hulls = 2 + GI->PhantomShipsActive + (GI->StoryFlags.Contains(TEXT("CorsairsDeparted")) ? 0 : 12);
		Text = FString::Printf(
			TEXT("FINAL REPORT — GATE ZERO. Two hundred and fourteen vessels crossed the Omega Arch. %d report position. The Listener's question was answered: %s. Phantom Fleet strength: %d of 200. Report ends."),
			Hulls, AnswerText, GI->PhantomShipsActive);
	}
	else
	{
		Text = FString::Printf(TEXT("MISSION REPORT — %s. Phantom Fleet strength: %d of 200. Report ends."),
			*UAetheriaGameInstance::ActTitle(GI->CurrentAct).ToUpper(), GI->PhantomShipsActive);
	}

	TArray<FS_Line> Report;
	FS_Line Line;
	Line.Speaker = E_Speaker::Narrator;
	Line.Text = FText::FromString(Text);
	Report.Add(Line);
	GI->StoryFlags.Add(GI->ActFlag(TEXT("Complete")));
	PlayLines(Report, End);
}

void AAetheriaCommandController::OnArrive(E_Encounter Encounter)
{
	using namespace AetheriaFlow;

	if (GI && GI->CurrentAct >= 7)
	{
		RunNode(GI->CurrentNode);
		return;
	}

	const bool bCleared = GI && GI->StoryFlags.Contains(LanternCleared);
	const bool bAtRelay = GI && GI->CurrentNode == EmberRelay;

	if (!bCleared && Encounter == E_Encounter::Combat)
	{
		PlaySequence(TEXT("CombatIntro"), ToCombat);
	}
	else if (!bCleared && bAtRelay)
	{
		PlaySequence(TEXT("VanceIntercept"), ToCombat);
	}
	else if (bCleared && bAtRelay)
	{
		ShowCouncil(GetRelayTable(), Relay);
	}
	else
	{
		ShowStarMap();
	}
}

void AAetheriaCommandController::OnLineShown(E_Speaker Speaker)
{
	if (Director)
	{
		Director->ShowSpeaker(Speaker);
	}
}

void AAetheriaCommandController::ShowShot(FName Shot)
{
	// any other screen takes the view back from the hologram and stops it taking clicks or hover
	if (AAetheriaStarChartHolo* Holo = AAetheriaStarChartHolo::Find(this))
	{
		Holo->SetInteractive(false);
	}
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	if (Director && !Shot.IsNone())
	{
		Director->ShowShot(Shot);
	}
}

void AAetheriaCommandController::ShowCouncil(UDataTable* Table, FName Key)
{
	UWidgetLayoutLibrary::RemoveAllWidgets(this);
	ShowShot(Director ? Director->CouncilShot : NAME_None);

	if (UClass* Class = CouncilClass.LoadSynchronous())
	{
		if (UAetheriaCouncil* Council = CreateWidget<UAetheriaCouncil>(this, Class))
		{
			Council->Setup(Table, Key);
			Council->AddToViewport();
			FocusWidget(Council);
		}
	}
}

void AAetheriaCommandController::ApplyArchitectConsequence()
{
	if (!GI)
	{
		return;
	}

	const FName State = GI->LeaningState();
	if (State == TEXT("Custodian"))
	{
		GI->Instability = FMath::Max(0.0f, GI->Instability - 30.0f);
		GI->SpireRecalibrations += 1;
	}
	else if (State == TEXT("Dominion"))
	{
		GI->PhantomShipsActive -= 20;
		GI->StoryFlags.Add(TEXT("SquadronIIIAlienated"));
	}
	else
	{
		GI->StoryFlags.Add(TEXT("ArchitectSilent"));
	}
	GI->OnCampaignStateChanged.Broadcast();
}

void AAetheriaCommandController::ShowSliceEnd()
{
	UWidgetLayoutLibrary::RemoveAllWidgets(this);
	ShowShot(Director ? Director->WideShot : NAME_None);

	if (UClass* Class = SliceEndClass.LoadSynchronous())
	{
		if (UAetheriaSliceEnd* SliceEnd = CreateWidget<UAetheriaSliceEnd>(this, Class))
		{
			SliceEnd->AddToViewport();
			FocusWidget(SliceEnd);
		}
	}
}

void AAetheriaCommandController::NewCommand()
{
	if (GI)
	{
		GI->ResetCampaign();
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, CommandLevel);
}

// ---- Ground missions (filled in by the planet-missions plan) ----

void AAetheriaCommandController::ShowSurfaceOffer(FName Mission)
{
	if (!GI || Mission.IsNone())
	{
		return;
	}
	UWidgetLayoutLibrary::RemoveAllWidgets(this);
	GI->PendingSurfaceMission = Mission;
	GI->NextScreen = TEXT("SurfaceOffer");
	GI->SaveCampaign(); // quitting from here (or from the surface) resumes at this question

	const FS_SurfaceMission* Row = GI->GetSurfaceMission(Mission);
	if (Row && !Row->LandingSequence.IsNone())
	{
		PlaySequence(Row->LandingSequence, TEXT("SurfaceOffer"));
	}
	else
	{
		AfterDialogue = TEXT("SurfaceOffer");
		OnSequenceDone();
	}
}

void AAetheriaCommandController::ResolveSurfaceOffer(bool bGoDown)
{
	if (!GI)
	{
		return;
	}
	const FName Mission = GI->PendingSurfaceMission;
	const FS_SurfaceMission* Row = GI->GetSurfaceMission(Mission);
	UWidgetLayoutLibrary::RemoveAllWidgets(this);

	if (bGoDown && Row && !Row->Level.IsNull())
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, Row->Level);
		return;
	}
	if (bGoDown)
	{
		UE_LOG(LogAetheria, Error, TEXT("Surface mission %s has no level; holding the node's councils instead."), *Mission.ToString());
	}
	// Pull back: the node continues exactly as before, and the offer is not made again.
	// A distress call or a personal mission only closes: another call may come, and a personal mission comes again later.
	if (!Mission.IsNone() && Mission == GI->OpenRescue)
	{
		GI->CloseRescue();
	}
	else
	{
		GI->MarkSurfaceDeclined(Mission);
	}
	GI->PendingSurfaceMission = NAME_None;
	GI->NextScreen = AetheriaFlow::StarMap;
	ContinueNode();
}

void AAetheriaCommandController::ReturnFromSurface()
{
	if (!GI)
	{
		return;
	}
	const FS_SurfaceMission* Row = GI->GetSurfaceMission(GI->PendingSurfaceMission);
	const FName Debrief = !Row ? NAME_None : (GI->LastSurfaceRoute == E_SurfaceRoute::Quiet ? Row->DebriefQuiet : Row->DebriefFought);
	if (GI->PendingSurfaceMission == GI->OpenRescue)
	{
		GI->CloseRescue();
	}
	GI->PendingSurfaceMission = NAME_None;
	GI->NextScreen = AetheriaFlow::StarMap;
	if (Row && Row->bRescue && !Row->SurvivorCouncil.IsNone())
	{
		// the survivors' fate is the Captain's to decide; the crew advise
		PendingNextCouncil = Row->SurvivorCouncil;
		if (!Debrief.IsNone())
		{
			PlaySequence(Debrief, TEXT("CouncilIntro"));
		}
		else
		{
			const FName Council = PendingNextCouncil;
			PendingNextCouncil = NAME_None;
			ShowDataCouncil(Council);
		}
		return;
	}
	if (!Debrief.IsNone())
	{
		PlaySequence(Debrief, TEXT("AfterArrival")); // then the node's councils, as before
	}
	else
	{
		ContinueNode();
	}
}

// ---- Crew bonds (stubs) ----

void AAetheriaCommandController::ShowCrewRoster()
{
	UWidgetLayoutLibrary::RemoveAllWidgets(this);
	ShowShot(Director ? Director->CouncilShot : NAME_None); // also takes the chart out of reach behind the roster
	if (UAetheriaCrewRoster* Roster = CreateWidget<UAetheriaCrewRoster>(this, UAetheriaCrewRoster::StaticClass()))
	{
		Roster->AddToViewport();
		Roster->Setup();
		FocusWidget(Roster);
	}
}

void AAetheriaCommandController::OpenCrewTalk(FName Talk)
{
	const UDataTable* Talks = GI ? GI->GetCrewTalks() : nullptr;
	const FS_CrewTalk* Row = Talks ? Talks->FindRow<FS_CrewTalk>(Talk, TEXT("OpenCrewTalk"), false) : nullptr;
	if (!Row || !GI->AvailableCrewTalks(Row->Officer).Contains(Talk))
	{
		ShowStarMap();
		return;
	}
	if (Row->bAlwaysAvailable)
	{
		// held again whenever its flags hold (ending a bond is always possible)
		GI->StoryFlags.Remove(FName(*(TEXT("Council_") + Row->Council.ToString())));
	}
	ShowDataCouncil(Row->Council); // after the outcome the node flow ends on the star map
}

void AAetheriaCommandController::ShowDistressCall()
{
	if (GI && !GI->OpenRescue.IsNone() && GI->OpenRescueNode == GI->CurrentNode)
	{
		ShowSurfaceOffer(GI->OpenRescue); // its landing sequence carries the call; the offer screen follows
	}
	else
	{
		ContinueNode();
	}
}
