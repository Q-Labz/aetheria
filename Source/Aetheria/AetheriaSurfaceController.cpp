// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceController.h"
#include "AetheriaSurfaceHUD.h"
#include "InputActionValue.h"

AAetheriaSurfaceController::AAetheriaSurfaceController() {}
UAetheriaSurfaceHUD* AAetheriaSurfaceController::GetSurfaceHUD() const { return HUD; }
void AAetheriaSurfaceController::BeginPlay() { Super::BeginPlay(); }
void AAetheriaSurfaceController::SetupInputComponent() { Super::SetupInputComponent(); }
void AAetheriaSurfaceController::PlayerTick(float DeltaTime) { Super::PlayerTick(DeltaTime); }
void AAetheriaSurfaceController::HandleMove(const FInputActionValue& Value) {}
void AAetheriaSurfaceController::HandleLook(const FInputActionValue& Value) {}
void AAetheriaSurfaceController::HandleJump() {}
void AAetheriaSurfaceController::HandleStopJump() {}
void AAetheriaSurfaceController::HandleSprint(const FInputActionValue& Value) {}
void AAetheriaSurfaceController::HandleScan() {}
void AAetheriaSurfaceController::HandleFire() {}
void AAetheriaSurfaceController::HandleAim(const FInputActionValue& Value) {}
void AAetheriaSurfaceController::HandleLog() {}
void AAetheriaSurfaceController::HandlePause() {}
