// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCaptainCharacter.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaScanTargetComponent.h"
#include "AetheriaSurfaceBolt.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"

AAetheriaCaptainCharacter::AAetheriaCaptainCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(RootComponent);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom);
	Health = CreateDefaultSubobject<UAetheriaHealthComponent>(TEXT("Health"));
}

void AAetheriaCaptainCharacter::BeginPlay() { Super::BeginPlay(); }
void AAetheriaCaptainCharacter::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
bool AAetheriaCaptainCharacter::TryScanOrInteract() { return false; }
void AAetheriaCaptainCharacter::Fire() {}
void AAetheriaCaptainCharacter::SetAiming(bool bAim) {}
void AAetheriaCaptainCharacter::SetSprinting(bool bSprint) {}
bool AAetheriaCaptainCharacter::IsAiming() const { return false; }
UAetheriaScanTargetComponent* AAetheriaCaptainCharacter::FindScanTarget() const { return nullptr; }
AActor* AAetheriaCaptainCharacter::FindInteractable() const { return nullptr; }
void AAetheriaCaptainCharacter::HandleDowned() {}
