// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AetheriaGameInstance.h"
#include "AetheriaSaveGame.h"
#include "Kismet/GameplayStatics.h"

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
