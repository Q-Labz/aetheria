// Copyright Epic Games, Inc. All Rights Reserved.

// UAetheriaGameInstance: saving the campaign and the player's volume settings.

#include "AetheriaGameInstance.h"
#include "AetheriaSaveGame.h"
#include "Aetheria.h"
#include "Engine/DataTable.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/CustomVersion.h"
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

	/** The engine and custom versions the campaign bytes were written with, so a later engine reads them as written */
	struct FVersions
	{
		int32 UE4 = 0;
		int32 UE5 = 0;
		int32 Licensee = 0;
		FCustomVersionContainer Custom;

		/** Custom versions as a count then (key, version) pairs; on read the count is capped by the bytes left */
		void Serialize(FArchive& Ar)
		{
			Ar << UE4 << UE5 << Licensee;
			int32 Count = 0;
			if (Ar.IsSaving())
			{
				const FCustomVersionArray& All = Custom.GetAllVersions();
				Count = All.Num();
				Ar << Count;
				for (const FCustomVersion& Entry : All)
				{
					FGuid Key = Entry.Key;
					int32 Value = Entry.Version;
					Ar << Key << Value;
				}
				return;
			}
			Ar << Count;
			constexpr int64 EntrySize = sizeof(FGuid) + sizeof(int32);
			if (Count < 0 || Count > (Ar.TotalSize() - Ar.Tell()) / EntrySize)
			{
				Ar.SetError();
				return;
			}
			for (int32 Index = 0; Index < Count && !Ar.IsError(); ++Index)
			{
				FGuid Key;
				int32 Value = 0;
				Ar << Key << Value;
				Custom.SetVersion(Key, Value, NAME_None);
			}
		}
	};

	/**
	 * The SaveGame-tagged properties of a game instance, in tagged form (missing fields keep their defaults on read).
	 * Reading applies Read's versions first; writing reports the versions used in Written.
	 */
	void SerializeTagged(UAetheriaGameInstance* GI, FArchive& Inner, const FVersions* Read, FVersions* Written)
	{
		FObjectAndNameAsStringProxyArchive Ar(Inner, true);
		Ar.ArIsSaveGame = true;
		if (Read)
		{
			Ar.SetUEVer(FPackageFileVersion(Read->UE4, static_cast<EUnrealEngineObjectCurrentVersion>(Read->UE5)));
			Ar.SetLicenseeUEVer(Read->Licensee);
			Ar.SetCustomVersions(Read->Custom);
		}
		GI->GetClass()->SerializeTaggedProperties(Ar, reinterpret_cast<uint8*>(GI), GI->GetClass(), nullptr);
		if (Written)
		{
			Written->UE4 = Ar.UEVer().FileVersionUE4;
			Written->UE5 = static_cast<int32>(Ar.UEVer().FileVersionUE5);
			Written->Licensee = Ar.LicenseeUEVer();
			Written->Custom = Ar.GetCustomVersions();
		}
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
	AetheriaSave::FVersions Versions;
	AetheriaSave::SerializeTagged(const_cast<UAetheriaGameInstance*>(this), Writer, nullptr, &Versions);
	if (Writer.IsError())
	{
		return false;
	}

	// body: the versions the payload was written with, then the payload
	TArray<uint8> Body;
	FMemoryWriter BodyWriter(Body, true);
	Versions.Serialize(BodyWriter);
	Body.Append(Payload);

	// header: magic, body length, body CRC; the CRC covers the version block too, so nothing is parsed unchecked
	Out.Reset();
	FMemoryWriter Header(Out, true);
	uint32 Magic = AetheriaSave::Magic;
	int32 Length = Body.Num();
	uint32 Crc = FCrc::MemCrc32(Body.GetData(), Body.Num());
	Header << Magic << Length << Crc;
	Out.Append(Body);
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

	// version 1 saves carry no version block: they were written by this engine's format
	const TArray<uint8> Body(In.GetData() + AetheriaSave::HeaderSize, Length);
	FMemoryReader BodyReader(Body, true);
	AetheriaSave::FVersions Versions;
	const bool bHasVersions = Version >= 2;
	if (bHasVersions)
	{
		Versions.Serialize(BodyReader);
		if (BodyReader.IsError())
		{
			return false;
		}
	}
	const int64 Offset = BodyReader.Tell();
	const TArray<uint8> Payload(Body.GetData() + Offset, Body.Num() - Offset);

	// read into a scratch game instance, so a failure leaves this campaign untouched
	UAetheriaGameInstance* Loaded = NewObject<UAetheriaGameInstance>(GetTransientPackage(), GetClass());
	FMemoryReader Reader(Payload, true);
	AetheriaSave::SerializeTagged(Loaded, Reader, bHasVersions ? &Versions : nullptr, nullptr);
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
	// where Continue resumes: a ground mission offered but not finished reopens its offer; a finished one its debrief
	if (!PendingSurfaceMission.IsNone())
	{
		NextScreen = StoryFlags.Contains(FName(*(TEXT("SurfaceDone_") + PendingSurfaceMission.ToString()))) ? TEXT("PostSurface") : TEXT("SurfaceOffer");
	}
	else
	{
		NextScreen = TEXT("StarMap");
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
	PreviewVolume(Which, Value);
	SaveSettings();
}

void UAetheriaGameInstance::SaveSettings()
{
	if (UAetheriaSettingsSave* S = GetSettings())
	{
		UGameplayStatics::SaveGameToSlot(S, SettingsSlot, 0);
	}
}

void UAetheriaGameInstance::PreviewVolume(E_Volume Which, float Value)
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
