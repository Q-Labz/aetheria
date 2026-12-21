// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "AetheriaSaveGame.generated.h"

/** The three volume channels the settings screen controls */
UENUM(BlueprintType)
enum class E_Volume : uint8
{
	Master,
	Music,
	Effects
};

/**
 *  The one campaign slot ("Campaign"). The campaign itself is the game instance's SaveGame-tagged properties,
 *  stored as bytes; the summary fields are copies for the title screen, so it never has to read the campaign.
 */
UCLASS()
class UAetheriaSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	static constexpr int32 CurrentVersion = 4; // 3: surface missions; 4: rescues and companions (older saves load with none)

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	FString CaptainName;

	UPROPERTY()
	int32 CurrentAct = 6;

	UPROPERTY()
	FName CurrentNode;

	UPROPERTY()
	FDateTime SavedAt;

	UPROPERTY()
	TArray<uint8> CampaignBytes;
};

/** Player settings that UGameUserSettings does not keep: the volumes ("Settings" slot) */
UCLASS()
class UAetheriaSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:

	UPROPERTY()
	float Master = 1.0f;

	UPROPERTY()
	float Music = 0.8f;

	UPROPERTY()
	float Effects = 1.0f;

	/** Close cameras when the beam fires or a capital ship dies */
	UPROPERTY()
	bool bCinematicCameras = true;
};
