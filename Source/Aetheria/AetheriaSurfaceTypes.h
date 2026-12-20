// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "AetheriaSurfaceTypes.generated.h"

/** Which way the Captain went at a mission's fork */
UENUM(BlueprintType)
enum class E_SurfaceRoute : uint8
{
	None,
	Fought,
	Quiet
};

/** A ground mission's beats; they only move forward */
UENUM(BlueprintType)
enum class E_MissionBeat : uint8
{
	Landing,
	Descent,
	Fork,
	Core,
	Extraction,
	Done
};

/** DT_SurfaceMissions row: one ground mission */
USTRUCT(BlueprintType)
struct FS_SurfaceMission : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	FText Title;

	/** An optional side landing (marked on the chart), not part of the main story */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	bool bSideQuest = false;

	/** The surface level the mission plays in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	TSoftObjectPtr<UWorld> Level;

	/** Sequence that proposes going down, before the Go down / Pull back choice */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	FName LandingSequence = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	FName DebriefFought = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	FName DebriefQuiet = NAME_None;

	/** Flags written on completion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	FName DescendedFlag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	FName FoughtFlag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Surface Mission")
	FName QuietFlag = NAME_None;
};
