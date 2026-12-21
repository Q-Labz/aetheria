// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AetheriaTypes.h"
#include "AetheriaCombatManager.generated.h"

class AAetheriaShipBase;
class AAetheriaFlagship;
class AAetheriaPhantomSquadron;
class AAetheriaTacticalController;
class UAetheriaGameInstance;
class UAetheriaAfterAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCinematicEvent, AActor*, Focus);

/**
 *  Runs the Lantern Drift engagement (SLICE_SPEC.md section 10): spawns both fleets at tagged
 *  TargetPoints, opens the battle paused, handles the Chrono Surge, and ends in victory or defeat.
 *  BP_CombatManager is a Blueprint child placed at the level origin.
 */
UCLASS(Blueprintable)
class AAetheriaCombatManager : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaCombatManager();

	// ---- Classes spawned (Blueprint children by default) ----

	UPROPERTY(EditDefaultsOnly, Category="Spawning")
	TSoftClassPtr<AAetheriaFlagship> FlagshipClass;

	UPROPERTY(EditDefaultsOnly, Category="Spawning")
	TSoftClassPtr<AAetheriaPhantomSquadron> SquadronClass;

	UPROPERTY(EditDefaultsOnly, Category="Spawning")
	TSoftClassPtr<AAetheriaShipBase> CorsairClass;

	UPROPERTY(EditDefaultsOnly, Category="Spawning")
	TSoftClassPtr<AAetheriaShipBase> CruiserClass;

	UPROPERTY(EditDefaultsOnly, Category="Spawning")
	TSoftClassPtr<AAetheriaShipBase> InterceptorClass;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSoftClassPtr<UAetheriaAfterAction> AfterActionClass;

	/** Level opened by Return to Command */
	UPROPERTY(EditDefaultsOnly, Category="Flow")
	TSoftObjectPtr<UWorld> CommandLevel;

	// ---- Battle state ----

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	TObjectPtr<AAetheriaFlagship> Flagship;

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	TArray<TObjectPtr<AAetheriaPhantomSquadron>> Squadrons;

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	TArray<TObjectPtr<AAetheriaShipBase>> PlayerShips;

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	int32 AliveEnemies = 0;

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	bool bSurgeActive = false;

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	bool bBattleOver = false;

	/** The flagship was lost (Return to Command then reopens the council that started the battle) */
	bool bDefeated = false;

	/** Battle staged from DT_Battles (Act VII); None = the slice's Lantern Drift engagement */
	UPROPERTY(BlueprintReadOnly, Category="Battle")
	FName BattleId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	FS_Battle Battle;

	UPROPERTY(BlueprintReadOnly, Category="Battle")
	TArray<TObjectPtr<AAetheriaShipBase>> EnemyShips;

	/** Objective ships still alive (battle won when it reaches 0, if the battle has objectives) */
	UPROPERTY(BlueprintReadOnly, Category="Battle")
	int32 AliveObjectives = 0;

	/** Defend battles: seconds left to hold */
	UPROPERTY(BlueprintReadOnly, Category="Battle")
	float HoldRemaining = 0.0f;

	// ---- Values restored by Retry Engagement ----

	UPROPERTY(BlueprintReadOnly, Category="Retry")
	float CachedInstability = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Retry")
	float CachedFlagshipHullPct = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category="Retry")
	int32 CachedPhantomShipsActive = 200;

	// ---- Actions ----

	/** Spends 30 Chrono charge: living fleet ships run at double time and double damage for 6 s */
	UFUNCTION(BlueprintCallable, Category="Battle")
	void StartSurge();

	UFUNCTION(BlueprintCallable, Category="Battle")
	void EndSurge();

	UFUNCTION(BlueprintCallable, Category="Flow")
	void ReturnToCommand();

	UFUNCTION(BlueprintCallable, Category="Flow")
	void RetryEngagement();

	/** Ends the battle as won now, as if the objective fell or the hold ran out (playtest: win_battle) */
	UFUNCTION(BlueprintCallable, Category="Battle")
	void ForceVictory();

	/** Ends the battle as lost now, as if the flagship fell (playtest: lose_battle) */
	UFUNCTION(BlueprintCallable, Category="Battle")
	void ForceDefeat();

	/** Phantom vessels lost so far in this battle */
	UFUNCTION(BlueprintPure, Category="Battle")
	int32 GetPhantomLosses() const;

	/** Phantom Fleet strength including this battle's losses */
	UFUNCTION(BlueprintPure, Category="Battle")
	int32 GetPhantomFleetStrength() const;

	/** Posts a line to the HUD comms log */
	UFUNCTION(BlueprintCallable, Category="Battle")
	void Log(E_Speaker Speaker, const FString& Text);

	// ---- Reinforcement waves ----

	/** Seconds since the battle began (counts only while unpaused) */
	UPROPERTY(BlueprintReadOnly, Category="Battle")
	float BattleSeconds = 0.0f;

	UFUNCTION(BlueprintPure, Category="Battle")
	bool HasPendingWaves() const;

	/** Spawns every wave whose time has come */
	UFUNCTION(BlueprintCallable, Category="Battle")
	void SpawnDueWaves(float Seconds);

	/** Stages a battle definition: groups present at the start spawn now, waves wait (also used by tests; GI flags
	    are checked when there is a game instance) */
	UFUNCTION(BlueprintCallable, Category="Battle")
	void StageBattle(const FS_Battle& InBattle);

	/** Brings the earliest pending wave in now (the field was cleared before it was due) */
	UFUNCTION(BlueprintCallable, Category="Battle")
	void ArriveNextWave();

	/** The beam fired or a capital ship died: a cinematic moment */
	UPROPERTY(BlueprintAssignable, Category="Battle")
	FOnCinematicEvent OnCinematicEvent;

	/** Groups held back as waves (indices into Battle.Groups), with their arrival time */
	TArray<TPair<int32, float>> PendingWaves;

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void OnEnemyLost(AAetheriaShipBase* Ship);

	UFUNCTION()
	void OnPlayerLost(AAetheriaShipBase* Ship);

	UFUNCTION()
	void OnShipMessage(AAetheriaShipBase* Ship, E_Speaker Speaker, const FText& Message);

	void OpenBattle();
	void Victory();
	void Defeat();

	/** Puts the Instability, hull and Phantom Fleet values cached at BeginPlay back on the game instance */
	void RestoreCachedCampaign();

	void ShowAfterAction(bool bWon, const FText& Title, const FText& Body);

	/** Spawns a ship at a tagged TargetPoint, wiring its messages before BeginPlay runs */
	AAetheriaShipBase* SpawnShip(UClass* Class, const FTransform& Where, const FText& Name);

	/** TargetPoints carrying Tag, in level order */
	TArray<AActor*> FindSpawnPoints(FName Tag) const;

	UAetheriaGameInstance* GetAetheriaGameInstance() const;
	AAetheriaTacticalController* GetTacticalController() const;

	/** Posts lines held back until the HUD existed */
	void FlushPendingLog();

	/** Spawns a DT_Battles row's groups; false when the row is missing or empty */
	bool SpawnBattle(UAetheriaGameInstance* GI, TArray<AAetheriaShipBase*>& OutEnemies);

	/** Defend timer and the enemies' withdrawal check, once a second */
	void BattleTick();

	FTimerHandle BattleTimer;

	UPROPERTY()
	TArray<TObjectPtr<AAetheriaShipBase>> SurgedShips;

	TArray<TPair<E_Speaker, FString>> PendingLog;

	FTimerHandle OpenTimer;
	FTimerHandle SurgeTimer;
};
