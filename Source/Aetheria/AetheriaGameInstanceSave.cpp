// Copyright Epic Games, Inc. All Rights Reserved.

// UAetheriaGameInstance: saving the campaign and the player's volume settings.

#include "AetheriaGameInstance.h"
#include "AetheriaSaveGame.h"

const FString UAetheriaGameInstance::CampaignSlot = TEXT("Campaign");
const FString UAetheriaGameInstance::SettingsSlot = TEXT("Settings");

void UAetheriaGameInstance::Init()
{
	Super::Init();
	ApplyAudioSettings();
}

bool UAetheriaGameInstance::SerializeCampaign(TArray<uint8>& Out) const
{
	return false;
}

bool UAetheriaGameInstance::DeserializeCampaign(const TArray<uint8>& In, int32 Version)
{
	return false;
}

bool UAetheriaGameInstance::SaveCampaign()
{
	return false;
}

bool UAetheriaGameInstance::LoadCampaign()
{
	return false;
}

bool UAetheriaGameInstance::HasSave() const
{
	return false;
}

void UAetheriaGameInstance::DeleteSave()
{
}

UAetheriaSaveGame* UAetheriaGameInstance::PeekSave() const
{
	return nullptr;
}

UAetheriaSettingsSave* UAetheriaGameInstance::GetSettings() const
{
	return nullptr;
}

float UAetheriaGameInstance::GetVolume(E_Volume Which) const
{
	return 0.0f;
}

void UAetheriaGameInstance::SetVolume(E_Volume Which, float Value)
{
}

void UAetheriaGameInstance::ApplyAudioSettings()
{
}
