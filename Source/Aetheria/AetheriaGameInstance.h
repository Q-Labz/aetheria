// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "AetheriaTypes.h"
#include "AetheriaSaveGame.h"
#include "AetheriaSurfaceTypes.h"
#include "AetheriaGameInstance.generated.h"

class UDataTable;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCampaignStateChanged);

/**
 *  Campaign state and rules for the vertical slice (SLICE_SPEC.md section 4).
 *  BP_AetheriaGameInstance is an empty Blueprint child of this class;
 *  variable and function names match the spec so Blueprints and toolsets use them as written.
 */
UCLASS(Blueprintable)
class UAetheriaGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:

	UAetheriaGameInstance();

	// ---- Campaign state ----

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	FString CaptainName;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	E_Background Background = E_Background::SynodEnvoy;

	/** Star-Drive containment stress, 0-100; above 100 the drive ruptures */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	float Instability = 25.0f;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	float ChronoCharge = 60.0f;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	float FlagshipHullPct = 1.0f;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 CrewInjured = 0;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 BioGelDoses = 2;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 SpireRecalibrations = 1;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 PhantomShipsActive = 200;

	/** Phantom vessels destroyed in battle (Act IX): gone for good, unlike desynchronised or alienated ships */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 PhantomShipsDestroyed = 0;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 PursuitClock = 0;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	FName CurrentNode = TEXT("ArchWake");

	/** Route names (From_To) whose lanes have been charted */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	TSet<FName> ChartedRoutes;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	TSet<FName> StoryFlags;

	/** -100 (Dominion) to 100 (Custodian) */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 ArchitectLeaning = 0;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	int32 ArchitectExposure = 0;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	bool FirstRuptureAbsorbed = false;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Campaign")
	TMap<E_Speaker, int32> CrewLoyalty;

	/** Screen the command level opens on: NewGame, PostCombat or StarMap */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign")
	FName NextScreen = TEXT("NewGame");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign")
	FText LastReport;

	// ---- Act VII (ACT_VII_CINDER_ARCHIVE.md) ----

	/** 6 = the slice (Act VI), 7 = The Cinder Archive, 8 = The Iron Tithe, 9 = The Threshold, 10 = Gate Zero */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Act VII")
	int32 CurrentAct = 6;

	/** How the Severants see the fleet, -100 .. 100 */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Act VII")
	int32 SeverantStanding = -20;

	/** Named campaign states: SupplyLine, ArchiveState, ExarchStatus, ArchitectRevelation2 */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Act VII")
	TMap<FName, FName> States;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Act VII")
	TArray<FS_Shipment> PendingShipments;

	/** Leaps left during which Outpost One sends nothing (Canopy Probe: go dark) */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Act VII")
	int32 OutpostDarkLeaps = 0;

	/** Battle (DT_Battles row) the combat level should stage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Act VII")
	FName PendingBattle = NAME_None;

	/** Council (DT_Councils row) whose option started PendingBattle; reopened if the battle is lost */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Act VII")
	FName PendingBattleCouncil = NAME_None;

	// ---- Ground missions ----

	/** Ground mission (DT_SurfaceMissions row) being offered, played or debriefed */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Surface")
	FName PendingSurfaceMission = NAME_None;

	/** Records scanned on ground missions, in order, no duplicates */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Surface")
	TArray<FName> SurfaceLog;

	/** Route of the last finished ground mission (for its debrief) */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Surface")
	E_SurfaceRoute LastSurfaceRoute = E_SurfaceRoute::None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UDataTable> SurfaceMissionsTable;

	const FS_SurfaceMission* GetSurfaceMission(FName Mission) const;

	/** Writes a finished mission: flags, log, route; NextScreen = PostSurface */
	void ApplySurfaceResult(FName Mission, E_SurfaceRoute Route, const TArray<FName>& Log);

	/** Adds a record to SurfaceLog unless it is already there */
	UFUNCTION(BlueprintCallable, Category="Surface")
	void AddSurfaceLog(FName RecordID);

	/** False once the mission was declined or finished */
	UFUNCTION(BlueprintPure, Category="Surface")
	bool ShouldOfferSurface(FName Mission) const;

	/** Sets SurfaceDeclined_<Mission> */
	UFUNCTION(BlueprintCallable, Category="Surface")
	void MarkSurfaceDeclined(FName Mission);

	/** The landing (DT_SurfaceMissions row) still on offer at a node of the current act, or None */
	UFUNCTION(BlueprintPure, Category="Surface")
	FName LandingAvailable(FName Node) const;

	// ---- Crew bonds ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UDataTable> CrewProfilesTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UDataTable> CrewTalksTable;

	UDataTable* GetCrewProfiles() const;
	UDataTable* GetCrewTalks() const;
	const FS_CrewProfile* GetCrewProfile(E_Speaker Officer) const;

	/** Talks (DT_CrewTalks rows) on offer with an officer now, in table order */
	UFUNCTION(BlueprintPure, Category="Crew")
	TArray<FName> AvailableCrewTalks(E_Speaker Officer) const;

	/** None, Active or Ended (flags Romance_<Officer>_Active / _Ended) */
	UFUNCTION(BlueprintPure, Category="Crew")
	FName RomanceState(E_Speaker Officer) const;

	/** Speaker name used in flags and table rows, e.g. TalaVane */
	static FString OfficerKey(E_Speaker Officer);

	// ---- Rescues and companions ----

	/** The distress call open now (a DT_SurfaceMissions rescue row) and the star it was picked up at */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Rescue")
	FName OpenRescue = NAME_None;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Rescue")
	FName OpenRescueNode = NAME_None;

	/** Seed and count of distress rolls this campaign (a reload rolls the same calls) */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Rescue")
	int32 RescueSeed = 0;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Rescue")
	int32 RescueRolls = 0;

	/** Chance of a distress call on arrival at a quiet star */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rescue")
	float RescueChance = 0.35f;

	/** The companion brought down on the next ground mission (OfficerKey), None for none */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Rescue")
	FName Squadmate = NAME_None;

	/** True for a star whose node event carries story (arrival sequence, flags, councils or a landing) */
	UFUNCTION(BlueprintPure, Category="Rescue")
	bool IsStoryStar(FName Node) const;

	/** Rolls a distress call at a quiet star; returns the rescue template or None. Never stacks a second call. */
	UFUNCTION(BlueprintCallable, Category="Rescue")
	FName RollDistressCall(FName Node);

	UFUNCTION(BlueprintCallable, Category="Rescue")
	void CloseRescue();

	UFUNCTION(BlueprintCallable, Category="Rescue")
	void TakeAboard(E_Speaker Survivor);

	UFUNCTION(BlueprintCallable, Category="Rescue")
	void LeaveBehind(E_Speaker Survivor);

	UFUNCTION(BlueprintPure, Category="Rescue")
	bool IsAboard(E_Speaker Who) const;

	UFUNCTION(BlueprintPure, Category="Rescue")
	TArray<E_Speaker> CompanionsAboard() const;

	/** True for the companions recruited from rescues */
	static bool IsCompanion(E_Speaker Who);

	/** The arena for a battle at a star: the battle's own, else the star's, else the Lantern Drift; never a missing level */
	UFUNCTION(BlueprintPure, Category="Battle")
	TSoftObjectPtr<UWorld> ResolveArena(FName Battle, FName Node) const;

	/** Tests: arena paths by "Battle:<id>" / "Node:<id>", consulted before the tables */
	TMap<FString, FString> ArenaOverridesForTest;

	UFUNCTION(BlueprintPure, Category="Settings")
	bool CinematicCamerasEnabled() const;

	UFUNCTION(BlueprintCallable, Category="Settings")
	void SetCinematicCameras(bool bOn);

	// ---- Data ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UDataTable> LeapRoutesTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UDataTable> StarNodesTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UDataTable> CouncilsTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
	TSoftObjectPtr<UDataTable> BattlesTable;

	/** The star chart of the current act */
	UFUNCTION(BlueprintPure, Category="Data")
	UDataTable* GetStarNodes() const;

	UFUNCTION(BlueprintPure, Category="Data")
	UDataTable* GetLeapRoutes() const;

	/** Arrival events of the current data-driven act (DT_NodeEvents_Act<N>); null in the slice */
	UFUNCTION(BlueprintPure, Category="Data")
	UDataTable* GetNodeEvents() const;

	/** A per-act table, /Game/Aetheria/Data/DT_<Kind>_Act<Numeral> (Kind: StarNodes, LeapRoutes, NodeEvents) */
	UDataTable* GetActTable(int32 Act, const TCHAR* Kind) const;

	/** Roman numeral used in act asset and flag names (7 -> "VII") */
	static FString ActNumeral(int32 Act);

	/** "The Cinder Archive", "The Iron Tithe" */
	static FString ActTitle(int32 Act);

	/** Node a data-driven act starts at */
	static FName ActStartNode(int32 Act);

	/** Whether an act's chart has been built (its star-node table exists) */
	UFUNCTION(BlueprintPure, Category="Data")
	bool HasActData(int32 Act) const;

	/** Act-scoped flag name: "Act<Numeral><Suffix>" for the current act (ActVIIIFinaleWon) */
	FName ActFlag(const TCHAR* Suffix) const;

	// ---- Events ----

	UPROPERTY(BlueprintAssignable, Category="Campaign")
	FOnCampaignStateChanged OnCampaignStateChanged;

	// ---- Stellar Leap ----

	/** CurrentNode_To, the row name of the lane from the current node */
	UFUNCTION(BlueprintPure, Category="Stellar Leap")
	FName RouteName(FName To) const;

	/** Cost of leaping to To; Found is false when no lane exists */
	UFUNCTION(BlueprintPure, Category="Stellar Leap")
	void GetLeapCost(FName To, float& Cost, float& Projected, bool& WillOverflow, bool& Found) const;

	/** Damage a rupture of the given excess would cause; HullLossPct is a fraction of full hull */
	UFUNCTION(BlueprintPure, Category="Stellar Leap")
	void PreviewRupture(float Excess, float& HullLossPct, int32& Injured, int32& Desync) const;

	/** Leaps to To and returns the encounter waiting there (None if no lane) */
	UFUNCTION(BlueprintCallable, Category="Stellar Leap")
	E_Encounter ExecuteLeap(FName To);

	UFUNCTION(BlueprintCallable, Category="Stellar Leap")
	void ResolveRupture(float Excess);

	UFUNCTION(BlueprintCallable, Category="Stellar Leap")
	void ChartRoute(FName To);

	UFUNCTION(BlueprintCallable, Category="Stellar Leap")
	void VentChrono();

	UFUNCTION(BlueprintCallable, Category="Stellar Leap")
	void HoldStation();

	UFUNCTION(BlueprintCallable, Category="Stellar Leap")
	void SpireRecalibrate();

	// ---- Crew and council ----

	UFUNCTION(BlueprintCallable, Category="Crew")
	void TreatInjured();

	UFUNCTION(BlueprintCallable, Category="Crew")
	void ModifyLoyalty(E_Speaker Who, int32 Delta);

	UFUNCTION(BlueprintCallable, Category="Council")
	void ApplyOption(const FS_CouncilOption& Opt);

	/** Custodian, Dominion or Undetermined */
	UFUNCTION(BlueprintPure, Category="Council")
	FName LeaningState() const;

	/** Whether a council option's requirements are met (flags, standing, loyalty, states, background) */
	UFUNCTION(BlueprintPure, Category="Council")
	bool IsOptionAvailable(const FS_CouncilOption& Opt) const;

	UFUNCTION(BlueprintPure, Category="Council")
	FName GetState(FName Key) const;

	/**
	 *  Whether a story flag or a campaign condition holds. Besides story flags it reads
	 *  State_<Key>_<Value> (VanceFate = Tried), Leaning_<Custodian|Dominion|Undetermined>,
	 *  Loyalty_<Officer>_<Devoted|Trusting|Steady|Strained|Estranged> and Standing_<Hostile|Wary|Trusted>;
	 *  Not_<X> negates and A+B requires every part (CureDelivered+Not_InversionUsed).
	 *  Every requirement in lines, counsel, options, councils and battle groups goes through here.
	 */
	UFUNCTION(BlueprintPure, Category="Council")
	bool HasFlag(FName Flag) const;

	/** Devoted (>= 75), Trusting (60-74), Steady (20-59), Strained (0-19) or Estranged (< 0) (WORLD_BIBLE.md 6) */
	UFUNCTION(BlueprintPure, Category="Crew")
	FName LoyaltyBand(E_Speaker Who) const;

	/** Brings up to Count Phantom vessels back into the fleet's sync, never past 200 minus the destroyed */
	UFUNCTION(BlueprintCallable, Category="Crew")
	int32 ResyncPhantoms(int32 Count);

	// ---- Act VII ----

	/** Carries the campaign into a data-driven act at its start node (7 from the slice's end, then 8, ...) */
	UFUNCTION(BlueprintCallable, Category="Act VII")
	void StartAct(int32 Act);

	/** Carries the campaign from the slice's end into Act VII at the Ember Relay */
	UFUNCTION(BlueprintCallable, Category="Act VII")
	void StartActVII();

	UFUNCTION(BlueprintPure, Category="Act VII")
	bool IsSupplyLineReady() const;

	/** Whether a shipment can be ordered at the current node (one per node, line ready, outpost not dark) */
	UFUNCTION(BlueprintPure, Category="Act VII")
	bool CanOrderShipment() const;

	/** Orders BioGel, Seeds, Refit or Spire from Outpost One over the chosen supply line */
	UFUNCTION(BlueprintCallable, Category="Act VII")
	void OrderShipment(FName Kind);

	/** Standing band: Hostile (<= -40), Wary, or Trusted (>= 30) */
	UFUNCTION(BlueprintPure, Category="Act VII")
	FName StandingBand() const;

	/** The cure track for the status line: none, sample, synthesising, ready, delivered */
	UFUNCTION(BlueprintPure, Category="Act VII")
	FString CureStatus() const;

	// ---- Dialogue ----

	/** The line's text for this Captain, and whether its required flag is set */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	void ResolveLine(const FS_Line& L, FText& Out, bool& Show) const;

	UFUNCTION(BlueprintPure, Category="Dialogue")
	FString BackgroundTitle() const;

	UFUNCTION(BlueprintPure, Category="Dialogue")
	FText SpeakerName(E_Speaker S) const;

	// ---- Campaign lifecycle ----

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void ApplyBackgroundStart();

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void ResetCampaign();

	// ---- Save (one slot, "Campaign"; volumes in "Settings") ----

	static const FString CampaignSlot;
	static const FString SettingsSlot;

	/** The SaveGame-tagged campaign fields as bytes (with a checksum header) */
	bool SerializeCampaign(TArray<uint8>& Out) const;

	/** Applies saved bytes; false, with this object untouched, if the bytes are unreadable or from a newer game */
	bool DeserializeCampaign(const TArray<uint8>& In, int32 Version);

	/** Writes the campaign to the slot */
	UFUNCTION(BlueprintCallable, Category="Save")
	bool SaveCampaign();

	/** Reads the slot into the campaign; false, with nothing changed, if there is none or it can't be read */
	UFUNCTION(BlueprintCallable, Category="Save")
	bool LoadCampaign();

	UFUNCTION(BlueprintPure, Category="Save")
	bool HasSave() const;

	UFUNCTION(BlueprintCallable, Category="Save")
	void DeleteSave();

	/** The slot's summary for the title screen, or null if there is none or it can't be read */
	UFUNCTION(BlueprintCallable, Category="Save")
	UAetheriaSaveGame* PeekSave() const;

	UFUNCTION(BlueprintPure, Category="Settings")
	float GetVolume(E_Volume Which) const;

	/** Clamps to 0..1, applies at once and persists */
	UFUNCTION(BlueprintCallable, Category="Settings")
	void SetVolume(E_Volume Which, float Value);

	/** Pushes the stored volumes onto the sound mix */
	UFUNCTION(BlueprintCallable, Category="Settings")
	void ApplyAudioSettings();

	/** Sets and applies a volume without writing it (for a dragged slider); SaveSettings writes it */
	void PreviewVolume(E_Volume Which, float Value);
	void SaveSettings();

	virtual void Init() override;

private:

	UPROPERTY(Transient)
	TObjectPtr<UAetheriaSettingsSave> Settings;

	UAetheriaSettingsSave* GetSettings() const;

	static constexpr float OverflowThreshold = 100.0f;

	/** Shipment timers and arrivals, the cure's lab time and the outpost blackout, once per leap */
	void AdvanceSupplies(FString& Report);

	void ApplyShipment(FName Kind, FString& Report);
};
