// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AetheriaTypes.h"
#include "AetheriaSurfaceTypes.h"
#include "AetheriaMissionTrigger.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class AAetheriaArchiveSentry;
class AAetheriaMissionDoor;

UENUM(BlueprintType)
enum class E_MissionTriggerAction : uint8
{
	Checkpoint,
	LockFought,
	LockQuiet,
	AdvanceBeat,
	CommOnly
};

/** A box the Captain walks into: sets a checkpoint, locks the route (and seals its door), advances the beat, or plays a comm line. Fires once. */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaMissionTrigger : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaMissionTrigger();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trigger")
	E_MissionTriggerAction Action = E_MissionTriggerAction::Checkpoint;

	/** For AdvanceBeat, and also applied with any other action when not Landing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trigger")
	E_MissionBeat Beat = E_MissionBeat::Landing;

	/** Where a downed Captain comes back for Checkpoint; this trigger itself when unset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trigger")
	TObjectPtr<AActor> CheckpointPoint;

	/** Sealed behind the Captain when a route locks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trigger")
	TObjectPtr<AAetheriaMissionDoor> SealDoor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trigger")
	E_Speaker Speaker = E_Speaker::VexAI;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trigger", meta=(MultiLine=true))
	FText CommLine;

	UFUNCTION(BlueprintPure, Category="Trigger")
	bool HasFired() const { return bFired; }

	/** What walking in does; public so tests and scripted beats can fire it */
	UFUNCTION(BlueprintCallable, Category="Trigger")
	void Fire();

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* Overlapped, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

	bool bFired = false;
};

/** A lattice door. Starts open and seals when told (route lock), or starts shut and opens once a record is scanned (the coded door). */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaMissionDoor : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaMissionDoor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door")
	bool bStartsOpen = true;

	/** When set, the door opens as soon as the mission log holds this record */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Door")
	FName OpenOnRecord;

	UFUNCTION(BlueprintCallable, Category="Door")
	void SetOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category="Door")
	bool IsOpen() const { return bIsOpen; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	bool bIsOpen = true;
};

UENUM(BlueprintType)
enum class E_MissionInteraction : uint8
{
	RetrieveCore,
	Extract
};

/** Something the Captain uses with E: the core (retrieve the record) or the shuttle (leave). Tagged Interactable. */
UCLASS(Blueprintable)
class AETHERIA_API AAetheriaMissionInteractable : public AActor
{
	GENERATED_BODY()

public:

	AAetheriaMissionInteractable();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	E_MissionInteraction Interaction = E_MissionInteraction::RetrieveCore;

	/** RetrieveCore: checkpoint for the way out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	TObjectPtr<AActor> CheckpointPoint;

	/** RetrieveCore: woken on the fought route, or on the quiet route if a patrol saw the Captain */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	TArray<TObjectPtr<AAetheriaArchiveSentry>> AmbushSentries;

	/** RetrieveCore: the quiet route's patrols; if none of them saw the Captain, the ambush stays asleep */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	TArray<TObjectPtr<AAetheriaArchiveSentry>> QuietPatrols;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	E_Speaker Speaker = E_Speaker::VexAI;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta=(MultiLine=true))
	FText CommLine;

	/** Called by the Captain's interact (by name) */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void OnInteract();

	UFUNCTION(BlueprintPure, Category="Interaction")
	bool IsUsed() const { return bUsed; }

private:
	bool bUsed = false;
};
