// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaMissionDirector.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AetheriaArchiveSentry.h"
#include "AetheriaCaptainCharacter.h"
#include "AetheriaGameInstance.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaScanTargetComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AAetheriaMissionDirector::AAetheriaMissionDirector()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AAetheriaMissionDirector::BeginPlay()
{
	Super::BeginPlay();
	if (StartCheckpoint)
	{
		Checkpoint = StartCheckpoint;
	}
}

E_MissionBeat AAetheriaMissionDirector::GetBeat() const
{
	return Beat;
}

void AAetheriaMissionDirector::AdvanceTo(E_MissionBeat NewBeat)
{
	if (static_cast<uint8>(NewBeat) <= static_cast<uint8>(Beat))
	{
		return; // beats only move forward
	}
	Beat = NewBeat;
	OnBeatChanged.Broadcast(Beat);
}

void AAetheriaMissionDirector::LockRoute(E_SurfaceRoute NewRoute)
{
	if (Route == E_SurfaceRoute::None && NewRoute != E_SurfaceRoute::None)
	{
		Route = NewRoute;
	}
}

E_SurfaceRoute AAetheriaMissionDirector::GetRoute() const
{
	return Route;
}

void AAetheriaMissionDirector::SetCheckpoint(AActor* Point)
{
	if (Point)
	{
		Checkpoint = Point;
	}
}

AActor* AAetheriaMissionDirector::GetCheckpoint() const
{
	return Checkpoint.Get();
}

void AAetheriaMissionDirector::OnCaptainDowned()
{
	APawn* Pawn = CaptainOverride ? CaptainOverride.Get() : UGameplayStatics::GetPlayerPawn(this, 0);
	AAetheriaCaptainCharacter* Captain = Cast<AAetheriaCaptainCharacter>(Pawn);
	if (!Captain)
	{
		return;
	}
	if (AActor* Point = Checkpoint.Get())
	{
		Captain->SetActorLocationAndRotation(Point->GetActorLocation(), Point->GetActorRotation(), false, nullptr, ETeleportType::ResetPhysics);
		if (AController* Controller = Captain->GetController())
		{
			Controller->SetControlRotation(Point->GetActorRotation());
		}
	}
	Captain->Health->Restore();
	Captain->GetCharacterMovement()->StopMovementImmediately();

	// live sentries go home at full health; the dead stay dead
	TArray<AAetheriaArchiveSentry*> ToReset;
	for (AAetheriaArchiveSentry* Sentry : Sentries)
	{
		if (Sentry)
		{
			ToReset.Add(Sentry);
		}
	}
	if (ToReset.IsEmpty())
	{
		for (TActorIterator<AAetheriaArchiveSentry> It(GetWorld()); It; ++It)
		{
			ToReset.Add(*It);
		}
	}
	for (AAetheriaArchiveSentry* Sentry : ToReset)
	{
		Sentry->ResetToSpawn();
	}

	// out of black, so the jump back reads as a recovery, not a cut
	if (APlayerController* PC = Cast<APlayerController>(Captain->GetController()))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 1.2f, FLinearColor::Black, false, false);
		}
	}
}

void AAetheriaMissionDirector::RecordScan(const UAetheriaScanTargetComponent* Target)
{
	if (!Target || Target->RecordID.IsNone() || Log.Contains(Target->RecordID))
	{
		return;
	}
	Log.Add(Target->RecordID);
	if (!Target->CommLine.IsEmpty())
	{
		PlayComm(Target->Speaker, Target->CommLine);
	}
}

const TArray<FName>& AAetheriaMissionDirector::GetMissionLog() const
{
	return Log;
}

void AAetheriaMissionDirector::CompleteMission()
{
	if (bCompleted)
	{
		return;
	}
	bCompleted = true;
	Beat = E_MissionBeat::Done;

	UAetheriaGameInstance* GI = CampaignOverride ? CampaignOverride.Get() : Cast<UAetheriaGameInstance>(UGameplayStatics::GetGameInstance(this));
	if (!GI)
	{
		return;
	}
	GI->ApplySurfaceResult(MissionID, Route, Log);
	if (!CampaignOverride)
	{
		// saved now, so quitting during the debrief or the council keeps the mission's result
		GI->SaveCampaign();
		// back aboard: the command level plays the debrief and continues the node
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Aetheria/Maps/L_Command.L_Command"))));
	}
}

void AAetheriaMissionDirector::PlayComm(E_Speaker Speaker, const FText& Line)
{
	OnComm.Broadcast(Speaker, Line);
}

FText AAetheriaMissionDirector::GetObjective() const
{
	const FText* Text = Objectives.Find(Beat);
	return Text ? *Text : FText::GetEmpty();
}

AAetheriaMissionDirector* AAetheriaMissionDirector::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AAetheriaMissionDirector> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AAetheriaMissionDirector::PlaceSquadmate() {}
