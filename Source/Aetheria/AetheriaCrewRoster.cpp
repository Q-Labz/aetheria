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
}

void UAetheriaCrewRoster::OnTalkChosen(FName Talk)
{
}

void UAetheriaCrewRoster::BuildDefaultLayout()
{
	using namespace AetheriaUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;
}

void UAetheriaCrewRoster::NativeConstruct()
{
	Super::NativeConstruct();
}

void UAetheriaCrewRoster::HandleBack()
{
}
