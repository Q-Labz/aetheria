// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AetheriaSurfaceTypes.h"
#include "AetheriaTypes.h"
#include "AetheriaMissionDirector.generated.h"

class UAetheriaScanTargetComponent;
class AAetheriaArchiveSentry;
class UAetheriaGameInstance;
class AAetheriaCompanionCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMissionBeatChanged, E_MissionBeat, Beat);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMissionComm, E_Speaker, Speaker, const FText&, Line);

/** One per surface level: beats, checkpoints, the route choice, the log, and the hand-back to the campaign */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaMissionDirector : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaMissionDirector();

	/** DT_SurfaceMissions row */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mission")
	FName MissionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mission")
	TMap<E_MissionBeat, FText> Objectives;

	/** Sentries the checkpoint respawn resets (all sentries in the level if empty) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mission")
	TArray<TObjectPtr<AAetheriaArchiveSentry>> Sentries;

	/** False for a level with no route fork (side quests): the core needs no route, and the route is set there
	 *  by whether any sentry saw the Captain */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mission")
	bool bHasFork = true;

	/** First checkpoint (the landing) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mission")
	TObjectPtr<AActor> StartCheckpoint;

	/** Squadmate pawn class (BP_Companion); the companion comes from the campaign's Squadmate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mission")
	TSubclassOf<AAetheriaCompanionCharacter> SquadmateClass;

	/** The squadmate on this mission, if one was brought down */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Mission")
	TObjectPtr<AAetheriaCompanionCharacter> SquadmateActor;

	/** Puts the squadmate (if any) beside the Captain: at the start and after each checkpoint respawn */
	UFUNCTION(BlueprintCallable, Category="Mission")
	void PlaceSquadmate();

	UFUNCTION(BlueprintPure, Category="Mission")
	E_MissionBeat GetBeat() const;

	/** Moves forward only; going back is ignored */
	UFUNCTION(BlueprintCallable, Category="Mission")
	void AdvanceTo(E_MissionBeat Beat);

	/** The first lock wins */
	UFUNCTION(BlueprintCallable, Category="Mission")
	void LockRoute(E_SurfaceRoute Route);

	UFUNCTION(BlueprintPure, Category="Mission")
	E_SurfaceRoute GetRoute() const;

	UFUNCTION(BlueprintCallable, Category="Mission")
	void SetCheckpoint(AActor* Point);

	UFUNCTION(BlueprintPure, Category="Mission")
	AActor* GetCheckpoint() const;

	/** Captain down: fade, back to the checkpoint at full health, live sentries reset */
	UFUNCTION(BlueprintCallable, Category="Mission")
	void OnCaptainDowned();

	UFUNCTION(BlueprintCallable, Category="Mission")
	void RecordScan(const UAetheriaScanTargetComponent* Target);

	UFUNCTION(BlueprintPure, Category="Mission")
	const TArray<FName>& GetMissionLog() const;

	/** Writes the result to the campaign and travels back to the command level */
	UFUNCTION(BlueprintCallable, Category="Mission")
	void CompleteMission();

	UFUNCTION(BlueprintCallable, Category="Mission")
	void PlayComm(E_Speaker Speaker, const FText& Line);

	UFUNCTION(BlueprintPure, Category="Mission")
	FText GetObjective() const;

	UPROPERTY(BlueprintAssignable, Category="Mission")
	FOnMissionBeatChanged OnBeatChanged;

	UPROPERTY(BlueprintAssignable, Category="Mission")
	FOnMissionComm OnComm;

	/** Campaign to write to instead of the world's game instance (tests; a test world has none) */
	UPROPERTY(Transient)
	TObjectPtr<UAetheriaGameInstance> CampaignOverride;

	/** Captain the checkpoint respawn moves (the player's pawn if null) */
	UPROPERTY(Transient)
	TObjectPtr<APawn> CaptainOverride;

	/** The level's director */
	static AAetheriaMissionDirector* Find(const UObject* WorldContext);

	virtual void BeginPlay() override;

private:

	E_MissionBeat Beat = E_MissionBeat::Landing;
	E_SurfaceRoute Route = E_SurfaceRoute::None;
	TWeakObjectPtr<AActor> Checkpoint;
	TArray<FName> Log;
	bool bCompleted = false;
};
