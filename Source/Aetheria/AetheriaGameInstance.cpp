// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaGameInstance.h"
#include "AetheriaSaveGame.h"
#include "Engine/DataTable.h"
#include "Misc/PackageName.h"
#include "Aetheria.h"

UAetheriaGameInstance::UAetheriaGameInstance()
{
	CrewLoyalty = {
		{ E_Speaker::TalaVane, 50 },
		{ E_Speaker::JaxMercer, 50 },
		{ E_Speaker::ArisThorne, 50 },
		{ E_Speaker::NixNull, 50 },
		{ E_Speaker::Lyra, 50 },
		{ E_Speaker::Cormaker, 40 }
	};

	LeapRoutesTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Aetheria/Data/DT_LeapRoutes.DT_LeapRoutes")));
	StarNodesTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Aetheria/Data/DT_StarNodes.DT_StarNodes")));
	CouncilsTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Aetheria/Data/DT_Councils.DT_Councils")));
	BattlesTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Aetheria/Data/DT_Battles.DT_Battles")));
}

UDataTable* UAetheriaGameInstance::GetStarNodes() const
{
	return CurrentAct >= 7 ? GetActTable(CurrentAct, TEXT("StarNodes")) : StarNodesTable.LoadSynchronous();
}

UDataTable* UAetheriaGameInstance::GetLeapRoutes() const
{
	return CurrentAct >= 7 ? GetActTable(CurrentAct, TEXT("LeapRoutes")) : LeapRoutesTable.LoadSynchronous();
}

UDataTable* UAetheriaGameInstance::GetNodeEvents() const
{
	return CurrentAct >= 7 ? GetActTable(CurrentAct, TEXT("NodeEvents")) : nullptr;
}

UDataTable* UAetheriaGameInstance::GetActTable(int32 Act, const TCHAR* Kind) const
{
	const FString Name = FString::Printf(TEXT("DT_%s_Act%s"), Kind, *ActNumeral(Act));
	const FSoftObjectPath Path(FString::Printf(TEXT("/Game/Aetheria/Data/%s.%s"), *Name, *Name));
	return Cast<UDataTable>(Path.TryLoad());
}

FString UAetheriaGameInstance::ActNumeral(int32 Act)
{
	switch (Act)
	{
	case 6: return TEXT("VI");
	case 7: return TEXT("VII");
	case 8: return TEXT("VIII");
	case 9: return TEXT("IX");
	case 10: return TEXT("X");
	default: return FString::FromInt(Act);
	}
}

FString UAetheriaGameInstance::ActTitle(int32 Act)
{
	switch (Act)
	{
	case 6: return TEXT("The Far Shore");
	case 7: return TEXT("The Cinder Archive");
	case 8: return TEXT("The Iron Tithe");
	case 9: return TEXT("The Threshold");
	case 10: return TEXT("Gate Zero");
	default: return FString();
	}
}

FName UAetheriaGameInstance::ActStartNode(int32 Act)
{
	switch (Act)
	{
	case 7: return TEXT("EmberRelay");
	case 8: return TEXT("TitheMarker");
	case 9: return TEXT("Grieve");
	case 10: return TEXT("TheHush");
	default: return NAME_None;
	}
}

bool UAetheriaGameInstance::HasActData(int32 Act) const
{
	return !ActStartNode(Act).IsNone() && GetActTable(Act, TEXT("StarNodes")) != nullptr;
}

FName UAetheriaGameInstance::ActFlag(const TCHAR* Suffix) const
{
	return FName(*FString::Printf(TEXT("Act%s%s"), *ActNumeral(CurrentAct), Suffix));
}

FName UAetheriaGameInstance::RouteName(FName To) const
{
	return FName(*FString::Printf(TEXT("%s_%s"), *CurrentNode.ToString(), *To.ToString()));
}

void UAetheriaGameInstance::GetLeapCost(FName To, float& Cost, float& Projected, bool& WillOverflow, bool& Found) const
{
	Cost = 0.0f;
	Projected = Instability;
	WillOverflow = false;
	Found = false;

	const UDataTable* Routes = GetLeapRoutes();
	const FName Route = RouteName(To);
	const FS_LeapRoute* Row = Routes ? Routes->FindRow<FS_LeapRoute>(Route, TEXT("GetLeapCost"), false) : nullptr;
	if (!Row)
	{
		return;
	}

	Found = true;
	Cost = Row->BaseCost;

	// Ash storms (Act VII): leaving a hazardous node costs extra unless the route is charted
	const bool bCharted = ChartedRoutes.Contains(Route);
	if (!bCharted)
	{
		const UDataTable* Nodes = GetStarNodes();
		if (const FS_StarNode* From = Nodes ? Nodes->FindRow<FS_StarNode>(CurrentNode, TEXT("GetLeapCost"), false) : nullptr)
		{
			Cost += From->HazardSurcharge;
		}
	}

	if (bCharted)
	{
		Cost *= 0.5f;
	}

	// Strained containment
	if (Instability >= 50.0f)
	{
		Cost *= 1.25f;
	}

	if (Background == E_Background::GuildEngineer)
	{
		Cost *= 0.9f;
	}

	Projected = Instability + Cost;
	WillOverflow = Projected > OverflowThreshold;
}

void UAetheriaGameInstance::PreviewRupture(float Excess, float& HullLossPct, int32& Injured, int32& Desync) const
{
	const float E = FirstRuptureAbsorbed ? Excess : Excess * 0.5f;

	HullLossPct = 0.08f + E * 0.012f;
	Injured = 1 + FMath::FloorToInt(E / 8.0f);
	Desync = 2 * FMath::FloorToInt(E / 5.0f);
}

E_Encounter UAetheriaGameInstance::ExecuteLeap(FName To)
{
	float Cost, Projected;
	bool bWillOverflow, bFound;
	GetLeapCost(To, Cost, Projected, bWillOverflow, bFound);
	if (!bFound)
	{
		return E_Encounter::None;
	}

	// Leaving from a near-critical drive costs a crew member; the note is kept after the leap report
	FString BleedNote;
	if (Instability >= 80.0f)
	{
		CrewInjured += 1;
		BleedNote = TEXT(" Containment bleed: 1 crew injured.");
	}

	if (bWillOverflow)
	{
		ResolveRupture(Projected - OverflowThreshold);
	}
	else
	{
		Instability = Projected;
		LastReport = FText::FromString(TEXT("Stellar Leap complete. Containment holding."));
	}

	if (!BleedNote.IsEmpty())
	{
		LastReport = FText::FromString(LastReport.ToString() + BleedNote);
	}

	if (CurrentNode != To)
	{
		CloseRescue(); // a distress call stays behind at its star
	}
	CurrentNode = To;

	if (CurrentAct >= 7)
	{
		FString SupplyReport;
		AdvanceSupplies(SupplyReport);
		if (!SupplyReport.IsEmpty())
		{
			LastReport = FText::FromString(LastReport.ToString() + SupplyReport);
		}
	}

	E_Encounter Encounter = E_Encounter::None;
	const UDataTable* Nodes = GetStarNodes();
	if (const FS_StarNode* Node = Nodes ? Nodes->FindRow<FS_StarNode>(To, TEXT("ExecuteLeap"), false) : nullptr)
	{
		Encounter = Node->Encounter;
	}
	else
	{
		UE_LOG(LogAetheria, Warning, TEXT("ExecuteLeap: %s is not in DT_StarNodes"), *To.ToString());
	}

	OnCampaignStateChanged.Broadcast();
	return Encounter;
}

void UAetheriaGameInstance::ResolveRupture(float Excess)
{
	float HullLoss;
	int32 Injured, Desync;
	PreviewRupture(Excess, HullLoss, Injured, Desync);

	FString Note;
	if (!FirstRuptureAbsorbed)
	{
		FirstRuptureAbsorbed = true;
		StoryFlags.Add(TEXT("AnomalousDamping"));
		ArchitectExposure += 1;
		Note = TEXT(" Rupture severity reduced by an external harmonic. Origin: unidentified.");
	}

	FlagshipHullPct = FMath::Max(0.15f, FlagshipHullPct - HullLoss);
	CrewInjured += Injured;
	PhantomShipsActive -= Desync;
	Instability = 60.0f;

	LastReport = FText::FromString(FString::Printf(
		TEXT("STAR-DRIVE RUPTURE. Hull integrity reduced %d%%. %d crew injured. %d Phantom vessels desynchronised.%s"),
		FMath::RoundToInt(HullLoss * 100.0f), Injured, Desync, *Note));
}

void UAetheriaGameInstance::ChartRoute(FName To)
{
	const FName Route = RouteName(To);
	if (ChartedRoutes.Contains(Route))
	{
		return;
	}

	ChartedRoutes.Add(Route);
	PursuitClock += 1;
	ModifyLoyalty(E_Speaker::Lyra, 2);

	// Weave Lane anchors (Act VII): Lyra's first chart action at the Glass Sea and at the Tether Point
	const FName Line = GetState(TEXT("SupplyLine"));
	if (CurrentAct >= 7 && (Line == TEXT("WeaveLane") || Line == TEXT("JointLane"))
		&& (CurrentNode == TEXT("GlassSea") || CurrentNode == TEXT("TetherPoint")))
	{
		const FName Anchor(*(TEXT("Anchor_") + CurrentNode.ToString()));
		if (!StoryFlags.Contains(Anchor))
		{
			StoryFlags.Add(Anchor);
			PursuitClock += 1;
			if (IsSupplyLineReady())
			{
				ModifyLoyalty(E_Speaker::Lyra, 10);
				LastReport = FText::FromString(TEXT("Lyra: both anchors hold. The lane is ours, Captain."));
			}
			else
			{
				LastReport = FText::FromString(TEXT("Lyra: the first anchor holds."));
			}
		}
	}
	OnCampaignStateChanged.Broadcast();
}

void UAetheriaGameInstance::VentChrono()
{
	if (ChronoCharge >= 25.0f)
	{
		ChronoCharge -= 25.0f;
		Instability = FMath::Max(0.0f, Instability - 20.0f);
	}
}

void UAetheriaGameInstance::HoldStation()
{
	Instability = FMath::Max(0.0f, Instability - 10.0f);
	PursuitClock += 1;
}

void UAetheriaGameInstance::SpireRecalibrate()
{
	if (SpireRecalibrations <= 0)
	{
		return;
	}

	SpireRecalibrations -= 1;
	Instability = FMath::Max(0.0f, Instability - 40.0f);
	ArchitectExposure += 1;
	StoryFlags.Add(TEXT("UsedArchConduit"));
	LastReport = FText::FromString(TEXT("Outpost One recalibration received. Note: the signal was relayed through the Omega Arch. The Architect forwarded it without being asked."));
}

void UAetheriaGameInstance::TreatInjured()
{
	if (StoryFlags.Contains(TEXT("CureSynthesising")))
	{
		LastReport = FText::FromString(TEXT("Dr. Thorne: the lab is occupied by the synthesis. The wounded wait one leap."));
		return;
	}
	if (BioGelDoses > 0 && CrewInjured > 0)
	{
		BioGelDoses -= 1;
		CrewInjured = FMath::Max(0, CrewInjured - 2);
		ModifyLoyalty(E_Speaker::ArisThorne, 2);
	}
}

void UAetheriaGameInstance::ModifyLoyalty(E_Speaker Who, int32 Delta)
{
	const int32 Current = CrewLoyalty.FindRef(Who);
	CrewLoyalty.Add(Who, FMath::Clamp(Current + Delta, -100, 100));
}

void UAetheriaGameInstance::ApplyOption(const FS_CouncilOption& Opt)
{
	ArchitectLeaning = FMath::Clamp(ArchitectLeaning + Opt.LeaningDelta, -100, 100);

	for (const TPair<E_Speaker, int32>& Delta : Opt.LoyaltyDeltas)
	{
		ModifyLoyalty(Delta.Key, Delta.Value);
	}

	// an option that pushes the drive past containment ruptures it (Gate Zero: cutting a plate with the beam)
	if (Instability + Opt.InstabilityDelta > OverflowThreshold)
	{
		ResolveRupture(Instability + Opt.InstabilityDelta - OverflowThreshold);
	}
	else
	{
		Instability = FMath::Clamp(Instability + Opt.InstabilityDelta, 0.0f, 100.0f);
	}
	ChronoCharge = FMath::Clamp(ChronoCharge + Opt.ChronoDelta, 0.0f, 100.0f);

	if (!Opt.SetFlag.IsNone())
	{
		StoryFlags.Add(Opt.SetFlag);
	}

	// Act VII effects
	SeverantStanding = FMath::Clamp(SeverantStanding + Opt.StandingDelta, -100, 100);
	PursuitClock = FMath::Max(0, PursuitClock + Opt.PursuitDelta);
	ArchitectExposure += Opt.ExposureDelta;
	FlagshipHullPct = FMath::Clamp(FlagshipHullPct + Opt.HullDelta, 0.05f, 1.0f);
	for (const FName& Flag : Opt.SetFlags)
	{
		StoryFlags.Add(Flag);
	}
	for (const TPair<FName, FName>& State : Opt.SetStates)
	{
		States.Add(State.Key, State.Value);
	}
	for (const FName& Flag : Opt.ClearFlags)
	{
		StoryFlags.Remove(Flag);
	}
	if (Opt.PhantomDelta > 0)
	{
		ResyncPhantoms(Opt.PhantomDelta);
	}
	if (Opt.SetFlags.Contains(TEXT("OutpostDark")))
	{
		OutpostDarkLeaps = 2;
	}
	if (Opt.SetFlags.Contains(TEXT("CureDelivered")))
	{
		StoryFlags.Remove(TEXT("CureReady"));
	}

	OnCampaignStateChanged.Broadcast();
}

bool UAetheriaGameInstance::IsOptionAvailable(const FS_CouncilOption& Opt) const
{
	if (Opt.RequiresBackground && Opt.RequiredBackground != Background)
	{
		return false;
	}
	for (const FName& Flag : Opt.RequiredFlags)
	{
		if (!HasFlag(Flag))
		{
			return false;
		}
	}
	for (const FName& Flag : Opt.ForbiddenFlags)
	{
		if (HasFlag(Flag))
		{
			return false;
		}
	}
	if (SeverantStanding < Opt.MinStanding || SeverantStanding > Opt.MaxStanding)
	{
		return false;
	}
	if (Opt.MinLoyaltyAny.Num() > 0)
	{
		bool bAny = false;
		for (const TPair<E_Speaker, int32>& Need : Opt.MinLoyaltyAny)
		{
			bAny |= CrewLoyalty.FindRef(Need.Key) >= Need.Value;
		}
		if (!bAny)
		{
			return false;
		}
	}
	for (const TPair<FName, FName>& Need : Opt.RequiredStates)
	{
		if (GetState(Need.Key) != Need.Value)
		{
			return false;
		}
	}
	return true;
}

FName UAetheriaGameInstance::GetState(FName Key) const
{
	const FName* Value = States.Find(Key);
	return Value ? *Value : FName(TEXT("None"));
}

bool UAetheriaGameInstance::HasFlag(FName Flag) const
{
	if (Flag.IsNone())
	{
		return true;
	}
	if (StoryFlags.Contains(Flag))
	{
		return true;
	}

	// A+B: every part holds; Not_X: X does not hold
	const FString Text = Flag.ToString();
	if (Text.Contains(TEXT("+")))
	{
		TArray<FString> Parts;
		Text.ParseIntoArray(Parts, TEXT("+"));
		for (const FString& Part : Parts)
		{
			if (!HasFlag(FName(*Part)))
			{
				return false;
			}
		}
		return Parts.Num() > 0;
	}
	if (Text.StartsWith(TEXT("Not_")))
	{
		return !HasFlag(FName(*Text.Mid(4)));
	}

	// campaign conditions read live: Prefix_Rest, Rest split once more for State_ and Loyalty_
	FString Prefix, Rest;
	if (!Flag.ToString().Split(TEXT("_"), &Prefix, &Rest))
	{
		return false;
	}
	FString Key, Value;
	if (Prefix == TEXT("Leaning"))
	{
		return LeaningState() == FName(*Rest);
	}
	if (Prefix == TEXT("Standing"))
	{
		return StandingBand() == FName(*Rest);
	}
	if (Prefix == TEXT("State") && Rest.Split(TEXT("_"), &Key, &Value))
	{
		return GetState(FName(*Key)) == FName(*Value);
	}
	if (Prefix == TEXT("Loyalty") && Rest.Split(TEXT("_"), &Key, &Value))
	{
		const int64 Officer = StaticEnum<E_Speaker>()->GetValueByNameString(Key);
		return Officer != INDEX_NONE && LoyaltyBand(static_cast<E_Speaker>(Officer)) == FName(*Value);
	}
	return false;
}

FName UAetheriaGameInstance::LoyaltyBand(E_Speaker Who) const
{
	const int32 Loyalty = CrewLoyalty.FindRef(Who);
	if (Loyalty >= 75) return TEXT("Devoted");
	if (Loyalty >= 60) return TEXT("Trusting");
	if (Loyalty >= 20) return TEXT("Steady");
	if (Loyalty >= 0) return TEXT("Strained");
	return TEXT("Estranged");
}

int32 UAetheriaGameInstance::ResyncPhantoms(int32 Count)
{
	// canon: the fleet never gains hulls; only desynchronised or alienated ships come back
	const int32 Room = FMath::Max(0, 200 - PhantomShipsDestroyed - PhantomShipsActive);
	const int32 Restored = FMath::Clamp(Count, 0, Room);
	PhantomShipsActive += Restored;
	OnCampaignStateChanged.Broadcast();
	return Restored;
}

void UAetheriaGameInstance::StartAct(int32 Act)
{
	if (!HasActData(Act))
	{
		UE_LOG(LogAetheria, Error, TEXT("StartAct(%d): no chart for Act %s (DT_StarNodes_Act%s)."), Act, *ActNumeral(Act), *ActNumeral(Act));
		return;
	}
	CurrentAct = Act;
	CurrentNode = ActStartNode(Act);
	CloseRescue();
	PursuitClock = 0;
	ChartedRoutes.Reset();
	PendingBattle = NAME_None;
	PendingBattleCouncil = NAME_None;
	NextScreen = TEXT("ActStart");
	LastReport = FText::FromString(FString::Printf(TEXT("Act %s: %s."), *ActNumeral(Act), *ActTitle(Act)));
	OnCampaignStateChanged.Broadcast();
}

void UAetheriaGameInstance::StartActVII()
{
	StartAct(7);
}

bool UAetheriaGameInstance::IsSupplyLineReady() const
{
	const FName Line = GetState(TEXT("SupplyLine"));
	if (Line == TEXT("ArchConduit"))
	{
		return true;
	}
	if (Line == TEXT("WeaveLane") || Line == TEXT("JointLane"))
	{
		return StoryFlags.Contains(TEXT("Anchor_GlassSea")) && StoryFlags.Contains(TEXT("Anchor_TetherPoint"));
	}
	return false;
}

bool UAetheriaGameInstance::CanOrderShipment() const
{
	const FName Ordered(*(TEXT("Ordered_") + CurrentNode.ToString()));
	return CurrentAct >= 7 && IsSupplyLineReady() && OutpostDarkLeaps <= 0 && !StoryFlags.Contains(Ordered);
}

void UAetheriaGameInstance::OrderShipment(FName Kind)
{
	if (!CanOrderShipment())
	{
		return;
	}
	StoryFlags.Add(FName(*(TEXT("Ordered_") + CurrentNode.ToString())));

	const FName Line = GetState(TEXT("SupplyLine"));
	if (Line == TEXT("ArchConduit"))
	{
		// through the Architect: immediate, and it counts every crate
		FString Report = TEXT("Arch Conduit delivery.");
		ApplyShipment(Kind, Report);
		ArchitectExposure += 1;
		LastReport = FText::FromString(Report);
	}
	else
	{
		FS_Shipment Shipment;
		Shipment.Kind = Kind;
		Shipment.ArrivesAfterLeaps = Line == TEXT("JointLane") ? 1 : 2;
		PendingShipments.Add(Shipment);
		LastReport = FText::FromString(FString::Printf(TEXT("Outpost One acknowledges. %s shipment in %d leap(s)."), *Kind.ToString(), Shipment.ArrivesAfterLeaps));
	}
	OnCampaignStateChanged.Broadcast();
}

void UAetheriaGameInstance::AdvanceSupplies(FString& Report)
{
	OutpostDarkLeaps = FMath::Max(0, OutpostDarkLeaps - 1);

	for (int32 i = PendingShipments.Num() - 1; i >= 0; --i)
	{
		if (--PendingShipments[i].ArrivesAfterLeaps <= 0)
		{
			ApplyShipment(PendingShipments[i].Kind, Report);
			PendingShipments.RemoveAt(i);
		}
	}

	// the cure: one leap of lab time after the seeds reach a sample
	if (StoryFlags.Contains(TEXT("CureSynthesising")))
	{
		StoryFlags.Remove(TEXT("CureSynthesising"));
		StoryFlags.Add(TEXT("CureReady"));
		Report += TEXT(" Dr. Thorne: the cure is ready.");
	}
}

void UAetheriaGameInstance::ApplyShipment(FName Kind, FString& Report)
{
	if (Kind == TEXT("BioGel"))
	{
		BioGelDoses += 2;
		Report += TEXT(" Bio-Gel crate aboard (+2 doses).");
	}
	else if (Kind == TEXT("Refit"))
	{
		FlagshipHullPct = FMath::Min(1.0f, FlagshipHullPct + 0.2f);
		Report += TEXT(" Dry Dock refit kit installed (+20% hull).");
	}
	else if (Kind == TEXT("Spire"))
	{
		SpireRecalibrations += 1;
		Report += TEXT(" Spire harmonic charge aboard.");
	}
	else if (Kind == TEXT("Seeds"))
	{
		StoryFlags.Add(TEXT("SeedsAboard"));
		Report += TEXT(" Agrarian Seed stock aboard.");
		if (StoryFlags.Contains(TEXT("CureSample")) && !StoryFlags.Contains(TEXT("CureReady")) && !StoryFlags.Contains(TEXT("CureDelivered")))
		{
			StoryFlags.Add(TEXT("CureSynthesising"));
			Report += TEXT(" Dr. Thorne begins synthesis.");
		}
	}
}

FName UAetheriaGameInstance::StandingBand() const
{
	if (SeverantStanding <= -40)
	{
		return TEXT("Hostile");
	}
	return SeverantStanding >= 30 ? FName(TEXT("Trusted")) : FName(TEXT("Wary"));
}

FString UAetheriaGameInstance::CureStatus() const
{
	if (StoryFlags.Contains(TEXT("CureDelivered"))) return TEXT("delivered");
	if (StoryFlags.Contains(TEXT("CureReady"))) return TEXT("ready");
	if (StoryFlags.Contains(TEXT("CureSynthesising"))) return TEXT("synthesising");
	if (StoryFlags.Contains(TEXT("CureSample"))) return TEXT("sample taken");
	return TEXT("none");
}

FName UAetheriaGameInstance::LeaningState() const
{
	if (ArchitectLeaning >= 20)
	{
		return TEXT("Custodian");
	}
	if (ArchitectLeaning <= -20)
	{
		return TEXT("Dominion");
	}
	return TEXT("Undetermined");
}

void UAetheriaGameInstance::ResolveLine(const FS_Line& L, FText& Out, bool& Show) const
{
	Show = HasFlag(L.RequiredFlag);

	const FText* Override = L.BackgroundOverride.Find(Background);
	FString Text = (Override ? *Override : L.Text).ToString();
	Show = Show && !Text.IsEmpty();
	Text.ReplaceInline(TEXT("{Captain}"), *CaptainName);
	Text.ReplaceInline(TEXT("{Background}"), *BackgroundTitle());
	Out = FText::FromString(Text);
}

FString UAetheriaGameInstance::BackgroundTitle() const
{
	switch (Background)
	{
	case E_Background::SynodEnvoy:        return TEXT("Synod Envoy");
	case E_Background::GuildEngineer:     return TEXT("Guild Engineer");
	case E_Background::CoalitionVanguard: return TEXT("Coalition Vanguard");
	case E_Background::OutcastCorsair:    return TEXT("Outcast Corsair");
	}
	return FString();
}

FText UAetheriaGameInstance::SpeakerName(E_Speaker S) const
{
	switch (S)
	{
	case E_Speaker::Narrator:       return FText::FromString(TEXT("MISSION LOG"));
	case E_Speaker::Captain:        return FText::FromString(TEXT("CAPTAIN"));
	case E_Speaker::TalaVane:       return FText::FromString(TEXT("TALA VANE — FIRST OFFICER"));
	case E_Speaker::JaxMercer:      return FText::FromString(TEXT("JAX MERCER — CHIEF ENGINEER"));
	case E_Speaker::ArisThorne:     return FText::FromString(TEXT("DR. ARIS THORNE — CMO"));
	case E_Speaker::NixNull:        return FText::FromString(TEXT("NIX \"NULL\" — NEURAL OPS"));
	case E_Speaker::VexAI:          return FText::FromString(TEXT("VEX AI — NAVIGATION"));
	case E_Speaker::Lyra:           return FText::FromString(TEXT("LYRA THE WEAVER"));
	case E_Speaker::Cormaker:       return FText::FromString(TEXT("CMDR. CORMAKER — CORSAIR ARMADA"));
	case E_Speaker::CoreArchitect:  return FText::FromString(TEXT("THE CORE ARCHITECT"));
	case E_Speaker::CommanderVance: return FText::FromString(TEXT("COMMANDER VANCE"));
	case E_Speaker::WardenKesh:     return FText::FromString(TEXT("WARDEN KESH — THE QUIET HOLLOW"));
	case E_Speaker::ExarchIthane:   return FText::FromString(TEXT("EXARCH SOL ITHANE"));
	case E_Speaker::WrenHollis:     return FText::FromString(TEXT("WREN HOLLIS — PILOT"));
	case E_Speaker::BrotherOstrin:  return FText::FromString(TEXT("BROTHER OSTRIN — SINGER"));
	}
	return FText::GetEmpty();
}

void UAetheriaGameInstance::ApplyBackgroundStart()
{
	switch (Background)
	{
	case E_Background::GuildEngineer:     ModifyLoyalty(E_Speaker::JaxMercer, 15); break;
	case E_Background::CoalitionVanguard: ModifyLoyalty(E_Speaker::TalaVane, 15); break;
	case E_Background::OutcastCorsair:    ModifyLoyalty(E_Speaker::Cormaker, 20); break;
	case E_Background::SynodEnvoy:        break; // unlocks Rite council options instead
	}
}

void UAetheriaGameInstance::ResetCampaign()
{
	// Defaults come from the class default object, so values set on BP_AetheriaGameInstance are respected
	const UAetheriaGameInstance* Defaults = GetClass()->GetDefaultObject<UAetheriaGameInstance>();

	CaptainName = Defaults->CaptainName;
	Background = Defaults->Background;
	Instability = Defaults->Instability;
	ChronoCharge = Defaults->ChronoCharge;
	FlagshipHullPct = Defaults->FlagshipHullPct;
	CrewInjured = Defaults->CrewInjured;
	BioGelDoses = Defaults->BioGelDoses;
	SpireRecalibrations = Defaults->SpireRecalibrations;
	PhantomShipsActive = Defaults->PhantomShipsActive;
	PhantomShipsDestroyed = Defaults->PhantomShipsDestroyed;
	PursuitClock = Defaults->PursuitClock;
	CurrentNode = Defaults->CurrentNode;
	ChartedRoutes = Defaults->ChartedRoutes;
	StoryFlags = Defaults->StoryFlags;
	ArchitectLeaning = Defaults->ArchitectLeaning;
	ArchitectExposure = Defaults->ArchitectExposure;
	FirstRuptureAbsorbed = Defaults->FirstRuptureAbsorbed;
	CrewLoyalty = Defaults->CrewLoyalty;
	LastReport = Defaults->LastReport;
	CurrentAct = Defaults->CurrentAct;
	SeverantStanding = Defaults->SeverantStanding;
	States = Defaults->States;
	PendingShipments = Defaults->PendingShipments;
	OutpostDarkLeaps = Defaults->OutpostDarkLeaps;
	PendingBattle = NAME_None;
	PendingBattleCouncil = NAME_None;
	CloseRescue();
	RescueRolls = 0;
	RescueSeed = FMath::Rand(); // each new command rolls its own distress calls
	Squadmate = NAME_None;
	NextScreen = TEXT("NewGame");
}

// ---- Ground missions (filled in by the planet-missions plan) ----

const FS_SurfaceMission* UAetheriaGameInstance::GetSurfaceMission(FName Mission) const
{
	static const TCHAR* DefaultPath = TEXT("/Game/Aetheria/Data/DT_SurfaceMissions.DT_SurfaceMissions");
	const UDataTable* Table = SurfaceMissionsTable.IsNull()
		? (FPackageName::DoesPackageExist(TEXT("/Game/Aetheria/Data/DT_SurfaceMissions")) ? LoadObject<UDataTable>(nullptr, DefaultPath) : nullptr)
		: SurfaceMissionsTable.LoadSynchronous();
	return Table && !Mission.IsNone() ? Table->FindRow<FS_SurfaceMission>(Mission, TEXT("GetSurfaceMission"), false) : nullptr;
}

namespace AetheriaSurfaceFlags
{
	FName Pick(FName FromRow, FName Mission, const TCHAR* Suffix)
	{
		return FromRow.IsNone() ? FName(*(Mission.ToString() + Suffix)) : FromRow;
	}
	FName Done(FName Mission) { return FName(*(TEXT("SurfaceDone_") + Mission.ToString())); }
	/** Loyalty a companion gains for each landing flown as the Captain's squadmate */
	constexpr int32 SquadmateBond = 10;
	FName Declined(FName Mission) { return FName(*(TEXT("SurfaceDeclined_") + Mission.ToString())); }
}

void UAetheriaGameInstance::ApplySurfaceResult(FName Mission, E_SurfaceRoute Route, const TArray<FName>& Log)
{
	using namespace AetheriaSurfaceFlags;
	const FS_SurfaceMission* Row = GetSurfaceMission(Mission);
	StoryFlags.Add(Pick(Row ? Row->DescendedFlag : NAME_None, Mission, TEXT("Descended")));
	if (Route == E_SurfaceRoute::Fought)
	{
		StoryFlags.Add(Pick(Row ? Row->FoughtFlag : NAME_None, Mission, TEXT("RouteFought")));
	}
	else if (Route == E_SurfaceRoute::Quiet)
	{
		StoryFlags.Add(Pick(Row ? Row->QuietFlag : NAME_None, Mission, TEXT("RouteQuiet")));
	}
	StoryFlags.Add(Done(Mission));
	// a companion who came down as squadmate grows closer for it: the way to their Trusting talk
	for (E_Speaker Companion : CompanionsAboard())
	{
		if (!Squadmate.IsNone() && FName(*OfficerKey(Companion)) == Squadmate)
		{
			ModifyLoyalty(Companion, AetheriaSurfaceFlags::SquadmateBond);
		}
	}
	for (const FName& Record : Log)
	{
		AddSurfaceLog(Record);
	}
	PendingSurfaceMission = Mission;
	LastSurfaceRoute = Route;
	NextScreen = TEXT("PostSurface");
}

void UAetheriaGameInstance::AddSurfaceLog(FName RecordID)
{
	if (!RecordID.IsNone())
	{
		SurfaceLog.AddUnique(RecordID);
	}
}

bool UAetheriaGameInstance::ShouldOfferSurface(FName Mission) const
{
	using namespace AetheriaSurfaceFlags;
	return !Mission.IsNone() && !StoryFlags.Contains(Done(Mission)) && !StoryFlags.Contains(Declined(Mission));
}

void UAetheriaGameInstance::MarkSurfaceDeclined(FName Mission)
{
	StoryFlags.Add(AetheriaSurfaceFlags::Declined(Mission));
}

// ---- Crew bonds and side quests (stubs: filled in by the crew bonds plan) ----

namespace AetheriaBonds
{
	UDataTable* LoadData(const TSoftObjectPtr<UDataTable>& Ptr, const TCHAR* Name)
	{
		if (!Ptr.IsNull())
		{
			return Ptr.LoadSynchronous();
		}
		const FString Package = FString::Printf(TEXT("/Game/Aetheria/Data/%s"), Name);
		return FPackageName::DoesPackageExist(Package) ? LoadObject<UDataTable>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name)) : nullptr;
	}
}

FName UAetheriaGameInstance::LandingAvailable(FName Node) const
{
	if (!OpenRescue.IsNone() && OpenRescueNode == Node && GetSurfaceMission(OpenRescue))
	{
		return OpenRescue; // the open distress call (or a personal mission) at this star
	}
	const UDataTable* Events = GetNodeEvents();
	const FS_NodeEvent* Event = Events && !Node.IsNone() ? Events->FindRow<FS_NodeEvent>(Node, TEXT("LandingAvailable"), false) : nullptr;
	if (!Event || Event->SurfaceMission.IsNone() || !GetSurfaceMission(Event->SurfaceMission))
	{
		return NAME_None;
	}
	return ShouldOfferSurface(Event->SurfaceMission) ? Event->SurfaceMission : NAME_None;
}

UDataTable* UAetheriaGameInstance::GetCrewProfiles() const { return AetheriaBonds::LoadData(CrewProfilesTable, TEXT("DT_CrewProfiles")); }
UDataTable* UAetheriaGameInstance::GetCrewTalks() const { return AetheriaBonds::LoadData(CrewTalksTable, TEXT("DT_CrewTalks")); }

const FS_CrewProfile* UAetheriaGameInstance::GetCrewProfile(E_Speaker Officer) const
{
	const UDataTable* Profiles = GetCrewProfiles();
	return Profiles ? Profiles->FindRow<FS_CrewProfile>(FName(*OfficerKey(Officer)), TEXT("GetCrewProfile"), false) : nullptr;
}

TArray<FName> UAetheriaGameInstance::AvailableCrewTalks(E_Speaker Officer) const
{
	TArray<FName> Out;
	const UDataTable* Talks = GetCrewTalks();
	if (!Talks)
	{
		return Out;
	}
	for (const FName& Name : Talks->GetRowNames())
	{
		const FS_CrewTalk* Talk = Talks->FindRow<FS_CrewTalk>(Name, TEXT("AvailableCrewTalks"), false);
		if (!Talk || Talk->Officer != Officer || (IsCompanion(Officer) && !IsAboard(Officer)))
		{
			continue;
		}
		bool bOk = true;
		for (const FName& Flag : Talk->RequiredFlags) { bOk &= HasFlag(Flag); }
		for (const FName& Flag : Talk->ForbiddenFlags) { bOk &= !HasFlag(Flag); }
		if (!Talk->bAlwaysAvailable)
		{
			// a talk is held once, and only when the officer trusts the Captain enough
			bOk &= CrewLoyalty.FindRef(Officer) >= Talk->MinLoyalty;
			bOk &= !StoryFlags.Contains(FName(*(TEXT("Council_") + Talk->Council.ToString())));
		}
		if (bOk)
		{
			// only a talk that can actually be held: its council and at least one option must load
			// (a stale or renamed table would otherwise open an empty council with no way back)
			const UDataTable* Defs = CouncilsTable.LoadSynchronous();
			const FS_CouncilDef* Def = Defs ? Defs->FindRow<FS_CouncilDef>(Talk->Council, TEXT("AvailableCrewTalks"), false) : nullptr;
			const UDataTable* Options = Def ? Def->Options.LoadSynchronous() : nullptr;
			bOk = Options && Options->GetRowNames().Num() > 0;
		}
		if (bOk)
		{
			Out.Add(Name);
		}
	}
	return Out;
}

FName UAetheriaGameInstance::RomanceState(E_Speaker Officer) const
{
	const FString Key = OfficerKey(Officer);
	if (StoryFlags.Contains(FName(*FString::Printf(TEXT("Romance_%s_Active"), *Key))))
	{
		return TEXT("Active");
	}
	if (StoryFlags.Contains(FName(*FString::Printf(TEXT("Romance_%s_Ended"), *Key))))
	{
		return TEXT("Ended");
	}
	return NAME_None;
}
FString UAetheriaGameInstance::OfficerKey(E_Speaker Officer)
{
	return StaticEnum<E_Speaker>()->GetNameStringByValue(static_cast<int64>(Officer));
}

// ---- Rescues and companions (filled in by the rescues plan, Task 3) ----

namespace AetheriaRescue
{
	const E_Speaker Companions[] = { E_Speaker::WrenHollis, E_Speaker::BrotherOstrin };
	constexpr int32 StartLoyalty = 30; // Steady: their first talk is open as soon as they are aboard

	FName Aboard(E_Speaker Who) { return FName(*FString::Printf(TEXT("Companion_%s_Aboard"), *UAetheriaGameInstance::OfficerKey(Who))); }
	FName Left(E_Speaker Who) { return FName(*FString::Printf(TEXT("Companion_%s_Left"), *UAetheriaGameInstance::OfficerKey(Who))); }
	FName Unlocked(FName Mission) { return FName(*(Mission.ToString() + TEXT("_Unlocked"))); }

	/** Visited_<Node> in Act VII, Visited_Act<N>_<Node> after (as the controller writes it) */
	FName Visited(const UAetheriaGameInstance* GI, FName Node)
	{
		return GI->CurrentAct == 7 ? FName(*(TEXT("Visited_") + Node.ToString()))
			: FName(*FString::Printf(TEXT("Visited_Act%s_%s"), *UAetheriaGameInstance::ActNumeral(GI->CurrentAct), *Node.ToString()));
	}
}

bool UAetheriaGameInstance::IsStoryStar(FName Node) const
{
	const UDataTable* Events = GetNodeEvents();
	const FS_NodeEvent* Event = Events && !Node.IsNone() ? Events->FindRow<FS_NodeEvent>(Node, TEXT("IsStoryStar"), false) : nullptr;
	if (!Event)
	{
		return false;
	}
	const bool bHasStory = !Event->ArrivalSequence.IsNone() || Event->ArrivalFlags.Num() > 0 || Event->Councils.Num() > 0 || !Event->SurfaceMission.IsNone();
	if (!bHasStory)
	{
		return false;
	}
	if (!StoryFlags.Contains(AetheriaRescue::Visited(this, Node)))
	{
		return true; // the arrival itself is story
	}
	for (const FName& Council : Event->Councils)
	{
		if (!StoryFlags.Contains(FName(*(TEXT("Council_") + Council.ToString()))))
		{
			return true; // a council not yet held (some never become holdable; no call there, which is the safe side)
		}
	}
	return !Event->SurfaceMission.IsNone() && ShouldOfferSurface(Event->SurfaceMission);
}

FName UAetheriaGameInstance::RollDistressCall(FName Node)
{
	if (!OpenRescue.IsNone() || Node.IsNone() || IsStoryStar(Node))
	{
		return NAME_None; // one call at a time; never over the star's own story
	}
	const UDataTable* Missions = SurfaceMissionsTable.IsNull() ? nullptr : SurfaceMissionsTable.LoadSynchronous();
	if (!Missions)
	{
		Missions = LoadObject<UDataTable>(nullptr, TEXT("/Game/Aetheria/Data/DT_SurfaceMissions.DT_SurfaceMissions"));
	}
	if (!Missions)
	{
		return NAME_None;
	}
	TArray<FName> Rescues;
	for (const FName& Name : Missions->GetRowNames())
	{
		const FS_SurfaceMission* Row = Missions->FindRow<FS_SurfaceMission>(Name, TEXT("RollDistressCall"), false);
		if (!Row)
		{
			continue;
		}
		// a companion's personal mission, once unlocked, comes in at the next quiet star until it is done
		if (Row->bSideQuest && StoryFlags.Contains(AetheriaRescue::Unlocked(Name)) && ShouldOfferSurface(Name))
		{
			OpenRescue = Name;
			OpenRescueNode = Node;
			return Name;
		}
		const bool bSurvivorFree = Row->Survivor == E_Speaker::Narrator
			|| (!IsAboard(Row->Survivor) && !StoryFlags.Contains(AetheriaRescue::Left(Row->Survivor)));
		if (Row->bRescue && bSurvivorFree)
		{
			Rescues.Add(Name);
		}
	}
	FRandomStream Stream(RescueSeed * 7919 + RescueRolls * 104729 + 1);
	++RescueRolls;
	if (Rescues.IsEmpty() || Stream.FRand() >= RescueChance)
	{
		return NAME_None;
	}
	OpenRescue = Rescues[Stream.RandRange(0, Rescues.Num() - 1)];
	OpenRescueNode = Node;
	// a repeatable rescue (the unnamed outpost) flown before is a new call, not the old one finished: a save
	// made at its offer must resume at the offer, not at the last run's debrief
	StoryFlags.Remove(AetheriaSurfaceFlags::Done(OpenRescue));
	return OpenRescue;
}

void UAetheriaGameInstance::CloseRescue()
{
	OpenRescue = NAME_None;
	OpenRescueNode = NAME_None;
}

void UAetheriaGameInstance::TakeAboard(E_Speaker Survivor)
{
	if (!IsCompanion(Survivor))
	{
		return;
	}
	StoryFlags.Remove(AetheriaRescue::Left(Survivor));
	StoryFlags.Add(AetheriaRescue::Aboard(Survivor));
	if (!CrewLoyalty.Contains(Survivor))
	{
		CrewLoyalty.Add(Survivor, AetheriaRescue::StartLoyalty);
	}
}

void UAetheriaGameInstance::LeaveBehind(E_Speaker Survivor)
{
	if (IsCompanion(Survivor) && !IsAboard(Survivor))
	{
		StoryFlags.Add(AetheriaRescue::Left(Survivor)); // costs nothing; this survivor's call is not rolled again
	}
}

bool UAetheriaGameInstance::IsAboard(E_Speaker Who) const
{
	return IsCompanion(Who) && StoryFlags.Contains(AetheriaRescue::Aboard(Who));
}

TArray<E_Speaker> UAetheriaGameInstance::CompanionsAboard() const
{
	TArray<E_Speaker> Out;
	for (E_Speaker Who : AetheriaRescue::Companions)
	{
		if (IsAboard(Who))
		{
			Out.Add(Who);
		}
	}
	return Out;
}
bool UAetheriaGameInstance::IsCompanion(E_Speaker Who) { return Who == E_Speaker::WrenHollis || Who == E_Speaker::BrotherOstrin; }

// ---- Epic battles (stubs until Task 5/6) ----
TSoftObjectPtr<UWorld> UAetheriaGameInstance::ResolveArena(FName Battle, FName Node) const
{
	static const FSoftObjectPath LanternDrift(TEXT("/Game/Aetheria/Maps/L_Combat_LanternDrift.L_Combat_LanternDrift"));

	// a level that is not in the project falls through to the next choice
	auto Usable = [](const FSoftObjectPath& Path)
	{
		return Path.IsValid() && FPackageName::DoesPackageExist(Path.GetLongPackageName());
	};
	auto Override = [this](const FString& Key) -> FSoftObjectPath
	{
		const FString* Found = ArenaOverridesForTest.Find(Key);
		return Found ? FSoftObjectPath(*Found) : FSoftObjectPath();
	};

	// the battle's own arena (a fixed story battle), else the star's, else the Lantern Drift
	FSoftObjectPath ByBattle = Override(TEXT("Battle:") + Battle.ToString());
	if (!ByBattle.IsValid() && !Battle.IsNone())
	{
		const UDataTable* Battles = BattlesTable.LoadSynchronous();
		if (const FS_Battle* Row = Battles ? Battles->FindRow<FS_Battle>(Battle, TEXT("ResolveArena"), false) : nullptr)
		{
			ByBattle = Row->Arena.ToSoftObjectPath();
		}
	}
	if (Usable(ByBattle))
	{
		return TSoftObjectPtr<UWorld>(ByBattle);
	}

	FSoftObjectPath ByStar = Override(TEXT("Node:") + Node.ToString());
	if (!ByStar.IsValid() && !Node.IsNone())
	{
		const UDataTable* Stars = GetStarNodes();
		if (const FS_StarNode* Row = Stars ? Stars->FindRow<FS_StarNode>(Node, TEXT("ResolveArena"), false) : nullptr)
		{
			ByStar = Row->Arena.ToSoftObjectPath();
		}
	}
	if (Usable(ByStar))
	{
		return TSoftObjectPtr<UWorld>(ByStar);
	}
	return TSoftObjectPtr<UWorld>(LanternDrift);
}
bool UAetheriaGameInstance::CinematicCamerasEnabled() const
{
	const UAetheriaSettingsSave* S = GetSettings();
	return !S || S->bCinematicCameras;
}

void UAetheriaGameInstance::SetCinematicCameras(bool bOn)
{
	if (UAetheriaSettingsSave* S = GetSettings())
	{
		S->bCinematicCameras = bOn; // written with the other settings when the menu closes
	}
}
