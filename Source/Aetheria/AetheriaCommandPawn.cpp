// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCommandPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"

AAetheriaCommandPawn::AAetheriaCommandPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Root);
	SpringArm->SetRelativeRotation(FRotator(-60.0f, 0.0f, 0.0f));
	SpringArm->TargetArmLength = 7000.0f;
	SpringArm->bDoCollisionTest = false;
	SpringArm->bEnableCameraLag = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(55.0f);
}

void AAetheriaCommandPawn::BeginPlay()
{
	Super::BeginPlay();
	LastRealTime = GetWorld()->GetRealTimeSeconds();

	FPostProcessSettings& Settings = Camera->PostProcessSettings;
	Settings.bOverride_DepthOfFieldFstop = bFocusBattlePlane;
	Settings.bOverride_DepthOfFieldSensorWidth = bFocusBattlePlane;
	Settings.bOverride_DepthOfFieldFocalDistance = bFocusBattlePlane;
	Settings.DepthOfFieldFstop = FocusFstop;
	Settings.DepthOfFieldSensorWidth = FocusSensorWidth;
}

void AAetheriaCommandPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Now = GetWorld()->GetRealTimeSeconds();
	RealDelta = Now - LastRealTime;
	LastRealTime = Now;

	// helm view: chase the flagship from behind and above; otherwise ease back to the overhead view
	const float Blend = BlendSeconds > 0.0f ? FMath::Clamp(RealDelta * 4.0f / BlendSeconds, 0.0f, 1.0f) : 1.0f;
	const FRotator Overhead(-60.0f, 0.0f, 0.0f);
	if (IsValid(HelmTarget))
	{
		SetActorLocation(FMath::Lerp(GetActorLocation(), HelmTarget->GetActorLocation(), Blend));
		const FRotator Chase(HelmPitch, HelmTarget->GetActorRotation().Yaw, 0.0f);
		SpringArm->SetRelativeRotation(FMath::Lerp(SpringArm->GetRelativeRotation(), Chase, Blend));
		SpringArm->TargetArmLength = FMath::Lerp(SpringArm->TargetArmLength, HelmArmLength, Blend);
	}
	else if (!SpringArm->GetRelativeRotation().Equals(Overhead, 0.25f))
	{
		SpringArm->SetRelativeRotation(FMath::Lerp(SpringArm->GetRelativeRotation(), Overhead, Blend));
		SpringArm->TargetArmLength = FMath::Lerp(SpringArm->TargetArmLength, 7000.0f, Blend);
	}

	if (bFocusBattlePlane)
	{
		// the pawn sits on the battle plane, so the camera's distance to it is the focus distance
		Camera->PostProcessSettings.DepthOfFieldFocalDistance = FVector::Dist(Camera->GetComponentLocation(), GetActorLocation());
	}
}

void AAetheriaCommandPawn::Pan(FVector2D Value)
{
	// the camera looks down +X, so forward input moves along X and right input along Y
	AddActorWorldOffset(FVector(Value.Y, Value.X, 0.0f) * PanSpeed * RealDelta);
}

void AAetheriaCommandPawn::Zoom(float Axis)
{
	SpringArm->TargetArmLength = FMath::Clamp(SpringArm->TargetArmLength - Axis * ZoomStep, MinArmLength, MaxArmLength);
}

void AAetheriaCommandPawn::SetHelmTarget(AActor* Target) { HelmTarget = Target; }
