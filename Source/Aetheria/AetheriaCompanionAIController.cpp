// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCompanionAIController.h"
#include "AetheriaArchiveSentry.h"
#include "AetheriaCompanionCharacter.h"
#include "AetheriaHealthComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

AAetheriaCompanionAIController::AAetheriaCompanionAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

AAetheriaArchiveSentry* AAetheriaCompanionAIController::FindTarget() const
{
	const AAetheriaCompanionCharacter* Self = Cast<AAetheriaCompanionCharacter>(GetPawn());
	UWorld* World = GetWorld();
	if (!Self || !World)
	{
		return nullptr;
	}
	const FVector Eye = Self->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	AAetheriaArchiveSentry* Best = nullptr;
	float BestDist = Self->EngageRange;
	for (TActorIterator<AAetheriaArchiveSentry> It(World); It; ++It)
	{
		AAetheriaArchiveSentry* Sentry = *It;
		// only sentries that have seen the Captain: slipping past a patrol stays the player's call
		if (!Sentry || Sentry->bDormant || Sentry->IsDead() || !Sentry->bHasSeenCaptain)
		{
			continue;
		}
		const float Dist = FVector::Dist(Self->GetActorLocation(), Sentry->GetActorLocation());
		if (Dist >= BestDist)
		{
			continue;
		}
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CompanionSight), false, Self);
		Params.AddIgnoredActor(Sentry);
		const bool bBlocked = World->LineTraceSingleByChannel(Hit, Eye, Sentry->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), ECC_Visibility, Params);
		if (!bBlocked)
		{
			Best = Sentry;
			BestDist = Dist;
		}
	}
	return Best;
}

void AAetheriaCompanionAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AAetheriaCompanionCharacter* Self = Cast<AAetheriaCompanionCharacter>(GetPawn());
	APawn* Captain = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Self || !Captain)
	{
		return;
	}
	if (Self->IsDowned())
	{
		StopMovement();
		bInCover = false;
		return;
	}
	RepathIn -= DeltaSeconds;
	const float FromCaptain = FVector::Dist(Self->GetActorLocation(), Captain->GetActorLocation());

	if (AAetheriaArchiveSentry* Target = FindTarget())
	{
		// engage: the nearest cover the sentries also use, if one is close, then hold and fire
		if (!bInCover && RepathIn <= 0.0f)
		{
			AActor* Cover = nullptr;
			float CoverDist = 700.0f;
			for (const TObjectPtr<AActor>& Point : Target->CoverPoints)
			{
				const float D = Point ? FVector::Dist(Point->GetActorLocation(), Self->GetActorLocation()) : BIG_NUMBER;
				if (D < CoverDist)
				{
					Cover = Point;
					CoverDist = D;
				}
			}
			if (Cover)
			{
				MoveToActor(Cover, 60.0f);
			}
			else
			{
				StopMovement();
			}
			bInCover = true;
			RepathIn = 2.0f;
		}
		SetFocus(Target);
		if (Self->CanFire())
		{
			Self->FireAt(Target->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f));
		}
		// never strand the Captain: drop the fight and catch up if left far behind
		if (FromCaptain > Self->FollowDistance * 4.0f)
		{
			bInCover = false;
			ClearFocus(EAIFocusPriority::Gameplay);
			MoveToActor(Captain, Self->FollowDistance);
		}
		return;
	}

	bInCover = false;
	ClearFocus(EAIFocusPriority::Gameplay);
	if (FromCaptain > Self->FollowDistance * 6.0f)
	{
		// far behind (a fall, a respawn): rejoin at the Captain's side
		Self->SetActorLocation(Captain->GetActorLocation() - Captain->GetActorRightVector() * 150.0f, false, nullptr, ETeleportType::ResetPhysics);
	}
	else if (FromCaptain > Self->FollowDistance && RepathIn <= 0.0f)
	{
		MoveToActor(Captain, Self->FollowDistance * 0.8f);
		RepathIn = 0.5f;
	}
}
