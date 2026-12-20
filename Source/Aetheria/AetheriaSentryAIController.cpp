// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSentryAIController.h"
#include "AetheriaArchiveSentry.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"

AAetheriaSentryAIController::AAetheriaSentryAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

bool AAetheriaSentryAIController::CanSeeCaptain() const
{
	const AAetheriaArchiveSentry* Sentry = Cast<AAetheriaArchiveSentry>(GetPawn());
	const APawn* Captain = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Sentry || !Captain || Sentry->IsDead() || Sentry->bDormant || !GetWorld())
	{
		return false;
	}
	const FVector Eye = Sentry->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	const FVector Head = Captain->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	if (FVector::Dist(Eye, Head) > Sentry->SightRange)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SentrySight), false, Sentry);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Head, ECC_Visibility, Params) || Hit.GetActor() == Captain;
}

void AAetheriaSentryAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AAetheriaArchiveSentry* Sentry = Cast<AAetheriaArchiveSentry>(GetPawn());
	if (!Sentry || Sentry->IsDead() || Sentry->bDormant)
	{
		return;
	}
	const APawn* Captain = UGameplayStatics::GetPlayerPawn(this, 0);

	if (Captain && CanSeeCaptain())
	{
		SinceSeen = 0.0f;
		Sentry->bHasSeenCaptain = true;
		// turn to face the Captain
		const FRotator Want = (Captain->GetActorLocation() - Sentry->GetActorLocation()).Rotation();
		Sentry->SetActorRotation(FMath::RInterpTo(Sentry->GetActorRotation(), FRotator(0.0f, Want.Yaw, 0.0f), DeltaSeconds, 6.0f));

		// into the nearest cover within 800 uu, once
		if (!bInCover && Sentry->CoverPoints.Num() > 0)
		{
			const AActor* Best = nullptr;
			float BestDist = 800.0f;
			for (const AActor* Cover : Sentry->CoverPoints)
			{
				const float Dist = Cover ? FVector::Dist(Cover->GetActorLocation(), Sentry->GetActorLocation()) : BIG_NUMBER;
				if (Dist <= BestDist)
				{
					Best = Cover;
					BestDist = Dist;
				}
			}
			if (Best)
			{
				MoveToLocation(Best->GetActorLocation(), 40.0f);
			}
			bInCover = true;
		}

		Sentry->SetAimTarget(Captain->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f));
		if (Sentry->CanTelegraph())
		{
			Sentry->BeginTelegraph();
		}
		return;
	}

	// lost the Captain for 4 s: back to the patrol
	SinceSeen += DeltaSeconds;
	if (SinceSeen > 4.0f && Sentry->bPatrol && Sentry->PatrolPoints.Num() > 0 && GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		bInCover = false;
		if (const AActor* Point = Sentry->PatrolPoints[PatrolIndex % Sentry->PatrolPoints.Num()])
		{
			MoveToLocation(Point->GetActorLocation(), 40.0f);
		}
		PatrolIndex = (PatrolIndex + 1) % Sentry->PatrolPoints.Num();
	}
}

void AAetheriaSentryAIController::ResetBrain()
{
	StopMovement();
	SinceSeen = 100.0f;
	PatrolIndex = 0;
	bInCover = false;
}
