// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaCrewRoster.h"
#include "AetheriaCommandController.h"
#include "AetheriaGameInstance.h"
#include "AetheriaUI.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void UAetheriaTalkButtonProxy::HandleClicked()
{
	if (UAetheriaCrewRoster* Owner = Roster.Get())
	{
		Owner->OnTalkChosen(Talk);
	}
}

void UAetheriaCrewRoster::Setup()
{
	using namespace AetheriaUI;
	bChosen = false;
	ShownTalks.Reset();
	Proxies.Reset();
	const UAetheriaGameInstance* GI = Cast<UAetheriaGameInstance>(GetGameInstance());
	const UDataTable* Profiles = GI ? GI->GetCrewProfiles() : nullptr;
	const UDataTable* Talks = GI ? GI->GetCrewTalks() : nullptr;
	const UDataTable* Councils = GI ? GI->CouncilsTable.LoadSynchronous() : nullptr;
	if (!Rows || !Profiles)
	{
		return;
	}
	Rows->ClearChildren();
	int32 Index = 0;
	for (const FName& Name : Profiles->GetRowNames())
	{
		const FS_CrewProfile* Profile = Profiles->FindRow<FS_CrewProfile>(Name, TEXT("Roster"), false);
		if (!Profile || (UAetheriaGameInstance::IsCompanion(Profile->Officer) && !GI->IsAboard(Profile->Officer)))
		{
			continue; // a companion is listed once the Captain has taken them aboard
		}
		const FString Who = GI->SpeakerName(Profile->Officer).ToString();
		// where they stand: the bible's band, never the number
		FString Header = FString::Printf(TEXT("%s  -  %s        %s"), *Who.ToUpper(), *Profile->Role.ToString(),
			*GI->LoyaltyBand(Profile->Officer).ToString().ToUpper());
		if (GI->RomanceState(Profile->Officer) == TEXT("Active"))
		{
			Header += TEXT("   |   BOND: PRIVATE");
		}
		AddToBox(Rows, MakeText(WidgetTree, FName(*FString::Printf(TEXT("Head_%d"), Index)), Header, 15, TextColor), FMargin(0.0f, 12.0f, 0.0f, 2.0f));
		AddToBox(Rows, MakeText(WidgetTree, FName(*FString::Printf(TEXT("Profile_%d"), Index)), Profile->Profile.ToString(), 12, Dim, true), FMargin(0.0f, 0.0f, 0.0f, 2.0f));
		AddToBox(Rows, MakeText(WidgetTree, FName(*FString::Printf(TEXT("Note_%d"), Index)), Profile->RomanceNote.ToString(), 11, Dim, true), FMargin(0.0f, 0.0f, 0.0f, 4.0f));
		for (const FName& Talk : GI->AvailableCrewTalks(Profile->Officer))
		{
			const FS_CrewTalk* Row = Talks ? Talks->FindRow<FS_CrewTalk>(Talk, TEXT("Roster"), false) : nullptr;
			const FS_CouncilDef* Def = Row && Councils ? Councils->FindRow<FS_CouncilDef>(Row->Council, TEXT("Roster"), false) : nullptr;
			const FString Label = FString::Printf(TEXT("SPEAK WITH %s: %s"), *Who.ToUpper(), Def ? *Def->Title.ToString() : *Talk.ToString());
			UButton* Button = MakeButton(WidgetTree, FName(*FString::Printf(TEXT("Talk_%s"), *Talk.ToString())), Label, 13);
			UAetheriaTalkButtonProxy* Proxy = NewObject<UAetheriaTalkButtonProxy>(this);
			Proxy->Talk = Talk;
			Proxy->Roster = this;
			Button->OnClicked.AddUniqueDynamic(Proxy, &UAetheriaTalkButtonProxy::HandleClicked);
			Proxies.Add(Proxy);
			ShownTalks.Add(Talk);
			AddToBox(Rows, Button, FMargin(16.0f, 2.0f, 0.0f, 2.0f));
		}
		++Index;
	}
}

void UAetheriaCrewRoster::OnTalkChosen(FName Talk)
{
	if (bChosen)
	{
		return;
	}
	bChosen = true;
	if (AAetheriaCommandController* PC = Cast<AAetheriaCommandController>(GetOwningPlayer()))
	{
		PC->OpenCrewTalk(Talk);
	}
}

void UAetheriaCrewRoster::BuildDefaultLayout()
{
	using namespace AetheriaUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;
	UBorder* Panel = MakePanel(WidgetTree, TEXT("Panel"), PanelBackground, FMargin(36.0f, 28.0f));
	AddToCanvas(Canvas, Panel, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.0f, 0.0f, 900.0f, 0.0f), true);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
	Panel->SetContent(Box);
	AddToBox(Box, MakeText(WidgetTree, TEXT("Kicker"), TEXT("THE CREW"), 13, Cyan), FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	AddToBox(Box, MakeText(WidgetTree, TEXT("Hint"), TEXT("Officers advise; the Captain decides whom to speak with."), 12, Dim), FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Rows"));
	AddToBox(Box, Rows);
	BackButton = MakeButton(WidgetTree, TEXT("BackButton"), TEXT("BACK TO THE STAR MAP"), 14);
	AddToBox(Box, BackButton, FMargin(0.0f, 18.0f, 0.0f, 0.0f));
}

void UAetheriaCrewRoster::NativeConstruct()
{
	Super::NativeConstruct();
	if (BackButton)
	{
		BackButton->OnClicked.AddUniqueDynamic(this, &UAetheriaCrewRoster::HandleBack);
	}
}

void UAetheriaCrewRoster::HandleBack()
{
	if (bChosen)
	{
		return;
	}
	bChosen = true;
	if (AAetheriaCommandController* PC = Cast<AAetheriaCommandController>(GetOwningPlayer()))
	{
		PC->ShowStarMap();
	}
}
