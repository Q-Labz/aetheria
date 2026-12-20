// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AetheriaGameInstance.h"
#include "AetheriaSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/CustomVersion.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/ObjectVersion.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace AetheriaSaveTest
{
	/** A campaign with every kind of saved field set away from its default */
	UAetheriaGameInstance* MakeCampaign()
	{
		UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());
		GI->CaptainName = TEXT("Test Captain");
		GI->Instability = 61.0f;
		GI->PhantomShipsActive = 180;
		GI->CurrentNode = TEXT("EmberRelay");
		GI->ChartedRoutes = { TEXT("R1"), TEXT("R2") };
		GI->StoryFlags = { TEXT("Council_C1") };
		GI->CrewLoyalty.Add(E_Speaker::JaxMercer, 73);
		GI->States.Add(TEXT("Archive"), TEXT("Open"));
		GI->CurrentAct = 7;
		GI->SeverantStanding = 5;
		FS_Shipment Shipment;
		Shipment.Kind = TEXT("BioGel");
		Shipment.ArrivesAfterLeaps = 2;
		GI->PendingShipments = { Shipment };
		GI->LastReport = FText::FromString(TEXT("x"));
		GI->PendingBattle = TEXT("E1");
		return GI;
	}

	/** Keeps whatever the player has in a slot and puts it back after the test */
	struct FSlotGuard
	{
		FString Slot;
		TArray<uint8> Saved;
		bool bHad = false;

		explicit FSlotGuard(const FString& InSlot) : Slot(InSlot)
		{
			bHad = UGameplayStatics::DoesSaveGameExist(Slot, 0) && UGameplayStatics::LoadDataFromSlot(Saved, Slot, 0);
		}
		~FSlotGuard()
		{
			if (bHad)
			{
				UGameplayStatics::SaveDataToSlot(Saved, Slot, 0);
			}
			else
			{
				UGameplayStatics::DeleteGameInSlot(Slot, 0);
			}
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSaveRoundTripTest, "Aetheria.Save.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSaveRoundTripTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = AetheriaSaveTest::MakeCampaign();
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Campaign serializes"), GI->SerializeCampaign(Bytes)))
	{
		return false;
	}
	GI->ResetCampaign();
	TestTrue(TEXT("Campaign deserializes"), GI->DeserializeCampaign(Bytes, UAetheriaSaveGame::CurrentVersion));

	TestEqual(TEXT("CaptainName"), GI->CaptainName, FString(TEXT("Test Captain")));
	TestEqual(TEXT("Instability"), GI->Instability, 61.0f);
	TestEqual(TEXT("PhantomShipsActive"), GI->PhantomShipsActive, 180);
	TestEqual(TEXT("CurrentNode"), GI->CurrentNode, FName(TEXT("EmberRelay")));
	TestTrue(TEXT("ChartedRoutes"), GI->ChartedRoutes.Num() == 2 && GI->ChartedRoutes.Contains(TEXT("R2")));
	TestTrue(TEXT("StoryFlags"), GI->StoryFlags.Contains(TEXT("Council_C1")));
	TestEqual(TEXT("CrewLoyalty JaxMercer"), GI->CrewLoyalty.FindRef(E_Speaker::JaxMercer), 73);
	TestEqual(TEXT("States Archive"), GI->States.FindRef(TEXT("Archive")), FName(TEXT("Open")));
	TestEqual(TEXT("CurrentAct"), GI->CurrentAct, 7);
	TestEqual(TEXT("SeverantStanding"), GI->SeverantStanding, 5);
	TestTrue(TEXT("PendingShipments"), GI->PendingShipments.Num() == 1
		&& GI->PendingShipments[0].Kind == TEXT("BioGel") && GI->PendingShipments[0].ArrivesAfterLeaps == 2);
	TestTrue(TEXT("LastReport is not saved"), GI->LastReport.IsEmpty());
	TestEqual(TEXT("PendingBattle is not saved"), GI->PendingBattle, FName(NAME_None));

	// the bytes carry the engine versions they were written with, after magic, length and CRC
	{
		TArray<uint8> VersionBytes;
		AetheriaSaveTest::MakeCampaign()->SerializeCampaign(VersionBytes);
		FMemoryReader Header(VersionBytes, true);
		uint32 Magic = 0, Crc = 0;
		int32 Length = 0, UE4 = 0, UE5 = 0, Licensee = 0;
		Header << Magic << Length << Crc << UE4 << UE5 << Licensee;
		int32 CustomCount = 0;
		Header << CustomCount;
		TestTrue(TEXT("Custom version count is sane"), CustomCount >= 0 && CustomCount < 1000);
		for (int32 Index = 0; Index < CustomCount; ++Index)
		{
			FGuid Key;
			int32 Value = 0;
			Header << Key << Value;
		}
		TestEqual(TEXT("UE4 version recorded"), UE4, GPackageFileUEVersion.FileVersionUE4);
		TestEqual(TEXT("UE5 version recorded"), UE5, static_cast<int32>(GPackageFileUEVersion.FileVersionUE5));
		TestEqual(TEXT("The CRC covers the version block and payload"), Length, VersionBytes.Num() - 12);

		// a version 1 save: the same payload with no version block still loads
		const TArray<uint8> Payload(VersionBytes.GetData() + Header.Tell(), VersionBytes.Num() - Header.Tell());
		int32 V1Length = Payload.Num();
		uint32 V1Crc = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
		TArray<uint8> V1;
		FMemoryWriter V1Writer(V1, true);
		V1Writer << Magic << V1Length << V1Crc;
		V1.Append(Payload);
		UAetheriaGameInstance* Old = NewObject<UAetheriaGameInstance>(GetTransientPackage());
		TestTrue(TEXT("A version 1 save loads"), Old->DeserializeCampaign(V1, 1));

		// a version 2 header over a body with no version block fails its checks instead of reading garbage counts
		TArray<uint8> NoVersions;
		FMemoryWriter NoVersionsWriter(NoVersions, true);
		NoVersionsWriter << Magic << V1Length << V1Crc;
		NoVersions.Append(Payload);
		UAetheriaGameInstance* Bad = NewObject<UAetheriaGameInstance>(GetTransientPackage());
		Bad->Instability = 7.0f;
		const bool bLoaded = Bad->DeserializeCampaign(NoVersions, UAetheriaSaveGame::CurrentVersion);
		TestTrue(TEXT("A body with no version block is rejected or read safely"), !bLoaded || Bad->Instability == 61.0f);
		TestEqual(TEXT("A version 1 save restores its values"), Old->Instability, 61.0f);
	}

	// a saved star the chart no longer has resumes at the act's start
	{
		UAetheriaGameInstance* Lost = NewObject<UAetheriaGameInstance>(GetTransientPackage());
		Lost->CurrentNode = TEXT("NoSuchStar");
		TArray<uint8> VersionBytes;
		Lost->SerializeCampaign(VersionBytes);
		UAetheriaGameInstance* Found = NewObject<UAetheriaGameInstance>(GetTransientPackage());
		TestTrue(TEXT("A save with an unknown star loads"), Found->DeserializeCampaign(VersionBytes, UAetheriaSaveGame::CurrentVersion));
		TestEqual(TEXT("An unknown star falls back to the act's start"), Found->CurrentNode,
			GetDefault<UAetheriaGameInstance>()->CurrentNode);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSaveRejectsBadDataTest, "Aetheria.Save.RejectsBadData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSaveRejectsBadDataTest::RunTest(const FString& Parameters)
{
	UAetheriaGameInstance* GI = AetheriaSaveTest::MakeCampaign();
	TArray<uint8> Good;
	TestTrue(TEXT("Campaign serializes"), GI->SerializeCampaign(Good));

	const TArray<uint8> Garbage = { 1, 2, 3 };
	TestFalse(TEXT("Garbage is rejected"), GI->DeserializeCampaign(Garbage, UAetheriaSaveGame::CurrentVersion));
	TestEqual(TEXT("Garbage leaves the campaign untouched"), GI->Instability, 61.0f);

	TArray<uint8> Truncated = Good;
	Truncated.SetNum(Truncated.Num() / 2);
	TestFalse(TEXT("A truncated save is rejected"), GI->DeserializeCampaign(Truncated, UAetheriaSaveGame::CurrentVersion));

	TestFalse(TEXT("A newer save is rejected"), GI->DeserializeCampaign(Good, UAetheriaSaveGame::CurrentVersion + 1));
	TestEqual(TEXT("Rejected saves leave the campaign untouched"), GI->CaptainName, FString(TEXT("Test Captain")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSaveSlotTest, "Aetheria.Save.Slot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSaveSlotTest::RunTest(const FString& Parameters)
{
	AetheriaSaveTest::FSlotGuard Guard(UAetheriaGameInstance::CampaignSlot);
	UAetheriaGameInstance* GI = AetheriaSaveTest::MakeCampaign();

	GI->DeleteSave();
	TestFalse(TEXT("No save after delete"), GI->HasSave());
	TestNull(TEXT("Nothing to peek"), GI->PeekSave());

	TestTrue(TEXT("Saves"), GI->SaveCampaign());
	TestTrue(TEXT("Save exists"), GI->HasSave());
	if (UAetheriaSaveGame* Summary = GI->PeekSave(); TestNotNull(TEXT("Summary reads"), Summary))
	{
		TestEqual(TEXT("Summary captain"), Summary->CaptainName, FString(TEXT("Test Captain")));
		TestEqual(TEXT("Summary act"), Summary->CurrentAct, 7);
		TestEqual(TEXT("Summary node"), Summary->CurrentNode, FName(TEXT("EmberRelay")));
	}

	GI->Instability = 5.0f;
	TestTrue(TEXT("Loads"), GI->LoadCampaign());
	TestEqual(TEXT("Load restores the saved value"), GI->Instability, 61.0f);

	GI->DeleteSave();
	TestFalse(TEXT("Deleted"), GI->HasSave());
	TestFalse(TEXT("Nothing to load"), GI->LoadCampaign());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAetheriaSaveVolumeTest, "Aetheria.Save.Volume",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAetheriaSaveVolumeTest::RunTest(const FString& Parameters)
{
	AetheriaSaveTest::FSlotGuard Guard(UAetheriaGameInstance::SettingsSlot);
	UAetheriaGameInstance* GI = NewObject<UAetheriaGameInstance>(GetTransientPackage());

	GI->SetVolume(E_Volume::Music, 0.0f);
	TestEqual(TEXT("Music at zero"), GI->GetVolume(E_Volume::Music), 0.0f);
	GI->SetVolume(E_Volume::Effects, 1.7f);
	TestEqual(TEXT("Effects clamps to 1"), GI->GetVolume(E_Volume::Effects), 1.0f);

	// a fresh game instance reads the stored values, so zero survives a restart
	UAetheriaGameInstance* Next = NewObject<UAetheriaGameInstance>(GetTransientPackage());
	TestEqual(TEXT("Music zero persists"), Next->GetVolume(E_Volume::Music), 0.0f);
	TestEqual(TEXT("Master default"), Next->GetVolume(E_Volume::Master), 1.0f);
	return true;
}

#endif
