// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceGameMode.h"
#include "AetheriaCaptainCharacter.h"
#include "AetheriaSurfaceController.h"

AAetheriaSurfaceGameMode::AAetheriaSurfaceGameMode()
{
	DefaultPawnClass = AAetheriaCaptainCharacter::StaticClass();
	PlayerControllerClass = AAetheriaSurfaceController::StaticClass();
}
