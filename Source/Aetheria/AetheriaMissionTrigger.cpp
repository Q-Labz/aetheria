// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaMissionTrigger.h"
#include "EngineUtils.h"
#include "AetheriaArchiveSentry.h"
#include "AetheriaCaptainCharacter.h"
#include "AetheriaMissionDirector.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

// ---- Trigger ----

AAetheriaMissionTrigger::AAetheriaMissionTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(200.0f, 200.0f, 150.0f));
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->SetGenerateOverlapEvents(true);
	RootComponent = Box;
}

void AAetheriaMissionTrigger::BeginPlay()
{
	Super::BeginPlay();
	Box->OnComponentBeginOverlap.AddUniqueDynamic(this, &AAetheriaMissionTrigger::HandleOverlap);
}

void AAetheriaMissionTrigger::HandleOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (Cast<AAetheriaCaptainCharacter>(Other))
	{
		Fire();
	}
}

void AAetheriaMissionTrigger::Fire()
{
	if (bFired)
	{
		return;
	}
	AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this);
	if (!Director)
	{
		return;
	}
	bFired = true;

	switch (Action)
	{
	case E_MissionTriggerAction::Checkpoint:
		Director->SetCheckpoint(CheckpointPoint ? CheckpointPoint.Get() : this);
		break;
	case E_MissionTriggerAction::LockFought:
	case E_MissionTriggerAction::LockQuiet:
	{
		const E_SurfaceRoute Want = Action == E_MissionTriggerAction::LockFought ? E_SurfaceRoute::Fought : E_SurfaceRoute::Quiet;
		const bool bFirst = Director->GetRoute() == E_SurfaceRoute::None;
		Director->LockRoute(Want);
		// the door behind seals only for the route actually taken
		if (bFirst && SealDoor)
		{
			SealDoor->SetOpen(false);
		}
		if (Director->GetRoute() == Want) // walking back over the other route's lock must not move the checkpoint back
		{
			Director->SetCheckpoint(CheckpointPoint ? CheckpointPoint.Get() : this);
		}
		break;
	}
	default:
		break;
	}
	if (Beat != E_MissionBeat::Landing)
	{
		Director->AdvanceTo(Beat);
	}
	if (!CommLine.IsEmpty())
	{
		Director->PlayComm(Speaker, CommLine);
	}
}

// ---- Door ----

AAetheriaMissionDoor::AAetheriaMissionDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	RootComponent = Panel;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Panel->SetStaticMesh(Cube.Object);
	}
}

void AAetheriaMissionDoor::BeginPlay()
{
	Super::BeginPlay();
	SetOpen(bStartsOpen);
	SetActorTickEnabled(!OpenOnRecord.IsNone());
}

void AAetheriaMissionDoor::SetOpen(bool bOpen)
{
	bIsOpen = bOpen;
	SetActorHiddenInGame(bOpen);
	SetActorEnableCollision(!bOpen);
}

void AAetheriaMissionDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bIsOpen || OpenOnRecord.IsNone())
	{
		SetActorTickEnabled(false);
		return;
	}
	if (const AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this);
		Director && Director->GetMissionLog().Contains(OpenOnRecord))
	{
		SetOpen(true);
		SetActorTickEnabled(false);
	}
}

// ---- Interactable ----

AAetheriaMissionInteractable::AAetheriaMissionInteractable()
{
	PrimaryActorTick.bCanEverTick = false;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Tags.Add(TEXT("Interactable"));
}

void AAetheriaMissionInteractable::OnInteract()
{
	AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this);
	if (bUsed || !Director)
	{
		return;
	}

	if (Interaction == E_MissionInteraction::Extract)
	{
		if (static_cast<uint8>(Director->GetBeat()) < static_cast<uint8>(E_MissionBeat::Extraction))
		{
			// not yet: the shuttle stays usable
			Tags.AddUnique(TEXT("Interactable"));
			Director->PlayComm(E_Speaker::Lyra, NSLOCTEXT("Aetheria", "ShuttleEarly", "The shuttle holds, Captain. The record is still below."));
			return;
		}
		bUsed = true;
		Director->CompleteMission();
		return;
	}

	// RetrieveCore. A level with no fork: the route is how the Captain came, seen or unseen
	if (!Director->bHasFork && Director->GetRoute() == E_SurfaceRoute::None)
	{
		bool bSeen = false;
		if (Director->Sentries.Num() > 0)
		{
			for (const AAetheriaArchiveSentry* Sentry : Director->Sentries) { bSeen |= Sentry && Sentry->bHasSeenCaptain; }
		}
		else
		{
			for (TActorIterator<AAetheriaArchiveSentry> It(GetWorld()); It; ++It) { bSeen |= It->bHasSeenCaptain; }
		}
		Director->LockRoute(bSeen ? E_SurfaceRoute::Fought : E_SurfaceRoute::Quiet);
	}
	// ...otherwise only once a route was chosen at the fork (a fall into the shaft is not a route)
	if (Director->GetRoute() == E_SurfaceRoute::None)
	{
		Tags.AddUnique(TEXT("Interactable"));
		Director->PlayComm(E_Speaker::VexAI, NSLOCTEXT("Aetheria", "CoreNoRoute", "The approach is not secured, Captain. Return to the fork and choose a route down."));
		return;
	}
	bUsed = true;
	Director->AdvanceTo(E_MissionBeat::Extraction);
	if (CheckpointPoint)
	{
		Director->SetCheckpoint(CheckpointPoint);
	}
	bool bAmbush = Director->GetRoute() != E_SurfaceRoute::Quiet;
	for (const AAetheriaArchiveSentry* Patrol : QuietPatrols)
	{
		bAmbush |= Patrol && Patrol->bHasSeenCaptain;
	}
	if (bAmbush)
	{
		for (AAetheriaArchiveSentry* Sentry : AmbushSentries)
		{
			if (Sentry)
			{
				Sentry->Wake();
			}
		}
	}
	if (!CommLine.IsEmpty())
	{
		Director->PlayComm(Speaker, CommLine);
	}
}
