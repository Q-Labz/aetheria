// Copyright Epic Games, Inc. All Rights Reserved.

// UAetheriaGameInstance: saving the campaign and the player's volume settings.

#include "AetheriaGameInstance.h"
#include "AetheriaSaveGame.h"
#include "Aetheria.h"
#include "Engine/DataTable.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

const FString UAetheriaGameInstance::CampaignSlot = TEXT("Campaign");
const FString UAetheriaGameInstance::SettingsSlot = TEXT("Settings");

namespace AetheriaSave
{
	/** "AETH": the campaign bytes start with this, their payload length and a CRC of the payload */
	constexpr uint32 Magic = 0x48544541;
	constexpr int32 HeaderSize = sizeof(uint32) + sizeof(int32) + sizeof(uint32);

	const TCHAR* MixPath = TEXT("/Game/Aetheria/Audio/Mix/SCM_Aetheria.SCM_Aetheria");
	const TCHAR* ClassPath(E_Volume Which)
	{
		switch (Which)
		{
		case E_Volume::Music:   return TEXT("/Game/Aetheria/Audio/Mix/SC_Music.SC_Music");
		case E_Volume::Effects: return TEXT("/Game/Aetheria/Audio/Mix/SC_Effects.SC_Effects");
		default:                return TEXT("/Game/Aetheria/Audio/Mix/SC_Master.SC_Master");
		}
	}

	/** The SaveGame-tagged properties of a game instance, in tagged form (missing fields keep their defaults on read) */
	void SerializeTagged(UAetheriaGameInstance* GI, FArchive& Inner)
	{
		FObjectAndNameAsStringProxyArchive Ar(Inner, true);
		Ar.ArIsSaveGame = true;
		GI->GetClass()->SerializeTaggedProperties(Ar, reinterpret_cast<uint8*>(GI), GI->GetClass(), nullptr);
	}
}

void UAetheriaGameInstance::Init()
{
	Super::Init();
	ApplyAudioSettings();
}

bool UAetheriaGameInstance::SerializeCampaign(TArray<uint8>& Out) const
{
	TArray<uint8> Payload;
	FMemoryWriter Writer(Payload, true);
	AetheriaSave::SerializeTagged(const_cast<UAetheriaGameInstance*>(this), Writer);
	if (Writer.IsError())
	{
		return false;
	}

	Out.Reset(AetheriaSave::HeaderSize + Payload.Num());
	FMemoryWriter Header(Out, true);
	uint32 Magic = AetheriaSave::Magic;
	int32 Length = Payload.Num();
	uint32 Crc = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
	Header << Magic << Length << Crc;
	Out.Append(Payload);
	return true;
}

bool UAetheriaGameInstance::DeserializeCampaign(const TArray<uint8>& In, int32 Version)
{
	if (Version > UAetheriaSaveGame::CurrentVersion || In.Num() < AetheriaSave::HeaderSize)
	{
		return false;
	}

	// check the header and checksum before parsing anything
	FMemoryReader Header(In, true);
	uint32 Magic = 0;
	int32 Length = 0;
	uint32 Crc = 0;
	Header << Magic << Length << Crc;
	if (Magic != AetheriaSave::Magic || Length < 0 || Length != In.Num() - AetheriaSave::HeaderSize
		|| FCrc::MemCrc32(In.GetData() + AetheriaSave::HeaderSize, Length) != Crc)
	{
		return false;
	}

	// read into a scratch game instance, so a failure leaves this campaign untouched
	const TArray<uint8> Payload(In.GetData() + AetheriaSave::HeaderSize, Length);
	UAetheriaGameInstance* Loaded = NewObject<UAetheriaGameInstance>(GetTransientPackage(), GetClass());
	FMemoryReader Reader(Payload, true);
	AetheriaSave::SerializeTagged(Loaded, Reader);
	if (Reader.IsError())
	{
		return false;
	}

	ResetCampaign();
	for (TFieldIterator<FProperty> It(GetClass()); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_SaveGame))
		{
			It->CopyCompleteValue_InContainer(this, Loaded);
		}
	}

	// a save from an older chart may name a star the act no longer has: start the act over at its start node
	if (const UDataTable* Nodes = GetStarNodes(); Nodes && !Nodes->GetRowMap().Contains(CurrentNode))
	{
		UE_LOG(LogAetheria, Warning, TEXT("Saved node %s is not on the act's chart; resuming at the act's start."), *CurrentNode.ToString());
		CurrentNode = CurrentAct >= 7 ? ActStartNode(CurrentAct) : GetClass()->GetDefaultObject<UAetheriaGameInstance>()->CurrentNode;
	}
	OnCampaignStateChanged.Broadcast();
	return true;
}

bool UAetheriaGameInstance::SaveCampaign()
{
	UAetheriaSaveGame* Save = Cast<UAetheriaSaveGame>(UGameplayStatics::CreateSaveGameObject(UAetheriaSaveGame::StaticClass()));
	if (!Save || !SerializeCampaign(Save->CampaignBytes))
	{
		return false;
	}
	Save->Version = UAetheriaSaveGame::CurrentVersion;
	Save->CaptainName = CaptainName;
	Save->CurrentAct = CurrentAct;
	Save->CurrentNode = CurrentNode;
	Save->SavedAt = FDateTime::Now();
	return UGameplayStatics::SaveGameToSlot(Save, CampaignSlot, 0);
}

bool UAetheriaGameInstance::LoadCampaign()
{
	const UAetheriaSaveGame* Save = PeekSave();
	return Save && DeserializeCampaign(Save->CampaignBytes, Save->Version);
}

bool UAetheriaGameInstance::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(CampaignSlot, 0);
}

void UAetheriaGameInstance::DeleteSave()
{
	if (HasSave())
	{
		UGameplayStatics::DeleteGameInSlot(CampaignSlot, 0);
	}
}

UAetheriaSaveGame* UAetheriaGameInstance::PeekSave() const
{
	if (!HasSave())
	{
		return nullptr;
	}
	UAetheriaSaveGame* Save = Cast<UAetheriaSaveGame>(UGameplayStatics::LoadGameFromSlot(CampaignSlot, 0));
	return Save && Save->Version <= UAetheriaSaveGame::CurrentVersion ? Save : nullptr;
}

UAetheriaSettingsSave* UAetheriaGameInstance::GetSettings() const
{
	if (!Settings)
	{
		UAetheriaGameInstance* Self = const_cast<UAetheriaGameInstance*>(this);
		if (UGameplayStatics::DoesSaveGameExist(SettingsSlot, 0))
		{
			Self->Settings = Cast<UAetheriaSettingsSave>(UGameplayStatics::LoadGameFromSlot(SettingsSlot, 0));
		}
		if (!Self->Settings)
		{
			Self->Settings = Cast<UAetheriaSettingsSave>(UGameplayStatics::CreateSaveGameObject(UAetheriaSettingsSave::StaticClass()));
		}
	}
	return Settings;
}

float UAetheriaGameInstance::GetVolume(E_Volume Which) const
{
	const UAetheriaSettingsSave* S = GetSettings();
	if (!S)
	{
		return 1.0f;
	}
	switch (Which)
	{
	case E_Volume::Music:   return S->Music;
	case E_Volume::Effects: return S->Effects;
	default:                return S->Master;
	}
}

void UAetheriaGameInstance::SetVolume(E_Volume Which, float Value)
{
	UAetheriaSettingsSave* S = GetSettings();
	if (!S)
	{
		return;
	}
	Value = FMath::Clamp(Value, 0.0f, 1.0f);
	switch (Which)
	{
	case E_Volume::Music:   S->Music = Value; break;
	case E_Volume::Effects: S->Effects = Value; break;
	default:                S->Master = Value; break;
	}
	UGameplayStatics::SaveGameToSlot(S, SettingsSlot, 0);
	ApplyAudioSettings();
}

void UAetheriaGameInstance::ApplyAudioSettings()
{
	UWorld* World = GetWorld();
	USoundMix* Mix = LoadObject<USoundMix>(nullptr, AetheriaSave::MixPath);
	if (!World || !Mix)
	{
		return;
	}
	// Master scales the two channels; each override is applied to its own class only, so none undoes another
	const float Master = GetVolume(E_Volume::Master);
	for (E_Volume Which : { E_Volume::Master, E_Volume::Music, E_Volume::Effects })
	{
		if (USoundClass* Class = LoadObject<USoundClass>(nullptr, AetheriaSave::ClassPath(Which)))
		{
			const float Volume = Which == E_Volume::Master ? Master : Master * GetVolume(Which);
			UGameplayStatics::SetSoundMixClassOverride(World, Mix, Class, Volume, 1.0f, 0.0f, false);
		}
	}
	UGameplayStatics::PushSoundMixModifier(World, Mix);
}
