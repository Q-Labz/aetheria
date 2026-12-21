// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceOffer.h"
#include "AetheriaCommandController.h"
#include "AetheriaGameInstance.h"
#include "AetheriaUI.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/PanelWidget.h"

void UAetheriaSurfaceOffer::Setup(FName MissionID)
{
	bChosen = false;
	FText Title = FText::FromString(TEXT("Landing party"));
	if (const UAetheriaGameInstance* GI = Cast<UAetheriaGameInstance>(GetGameInstance()))
	{
		if (const FS_SurfaceMission* Row = GI->GetSurfaceMission(MissionID); Row && !Row->Title.IsEmpty())
		{
			Title = Row->Title;
			auto Relabel = [](UButton* Button, const TCHAR* Text)
			{
				if (UTextBlock* Label = Button ? Cast<UTextBlock>(Button->GetChildAt(0)) : nullptr)
				{
					Label->SetText(FText::FromString(Text));
				}
			};
			if (Row->bRescue)
			{
				Relabel(GoDownButton, TEXT("ANSWER THE CALL  -  lead the rescue"));
				Relabel(PullBackButton, TEXT("HOLD COURSE  -  leave the call unanswered"));
			}
			else if (Row->bSideQuest)
			{
				Relabel(PullBackButton, TEXT("PULL BACK  -  hold course"));
			}
		}
		// a companion may come down as squadmate; the Captain chooses who, or no one
		if (UAetheriaGameInstance* Campaign = const_cast<UAetheriaGameInstance*>(GI))
		{
			Campaign->Squadmate = NAME_None;
			if (Campaign->CompanionsAboard().Num() > 0 && PullBackButton)
			{
				if (!BringButton)
				{
					using namespace AetheriaUI;
					BringButton = MakeButton(WidgetTree, TEXT("BringButton"), TEXT("SQUADMATE: NONE"), 16);
					if (UVerticalBox* Box = Cast<UVerticalBox>(PullBackButton->GetParent()))
					{
						AddToBox(Box, BringButton, FMargin(0.0f, 4.0f));
					}
					else if (UPanelWidget* Parent = PullBackButton->GetParent())
					{
						Parent->AddChild(BringButton);
					}
				}
				BringButton->OnClicked.AddUniqueDynamic(this, &UAetheriaSurfaceOffer::HandleBring);
				BringButton->SetVisibility(ESlateVisibility::Visible);
			}
			else if (BringButton)
			{
				BringButton->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
	if (TitleText)
	{
		TitleText->SetText(Title);
	}
}

void UAetheriaSurfaceOffer::BuildDefaultLayout()
{
	using namespace AetheriaUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	UBorder* Panel = MakePanel(WidgetTree, TEXT("Panel"), PanelBackground, FMargin(36.0f, 28.0f));
	AddToCanvas(Canvas, Panel, FAnchors(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FMargin(0.0f, -80.0f, 640.0f, 0.0f), true);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
	Panel->SetContent(Box);

	AddToBox(Box, MakeText(WidgetTree, TEXT("KickerText"), TEXT("CAPTAIN'S DECISION"), 13, Cyan), FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	TitleText = MakeText(WidgetTree, TEXT("TitleText"), TEXT("Landing party"), 24, TextColor, true);
	AddToBox(Box, TitleText, FMargin(0.0f, 0.0f, 0.0f, 18.0f));
	GoDownButton = MakeButton(WidgetTree, TEXT("GoDownButton"), TEXT("GO DOWN  -  lead the landing party"), 16);
	AddToBox(Box, GoDownButton, FMargin(0.0f, 4.0f));
	PullBackButton = MakeButton(WidgetTree, TEXT("PullBackButton"), TEXT("PULL BACK  -  read the core from orbit"), 16);
	AddToBox(Box, PullBackButton, FMargin(0.0f, 4.0f));
}

void UAetheriaSurfaceOffer::NativeConstruct()
{
	Super::NativeConstruct();
	if (GoDownButton)
	{
		GoDownButton->OnClicked.AddUniqueDynamic(this, &UAetheriaSurfaceOffer::HandleGoDown);
	}
	if (PullBackButton)
	{
		PullBackButton->OnClicked.AddUniqueDynamic(this, &UAetheriaSurfaceOffer::HandlePullBack);
	}
}

void UAetheriaSurfaceOffer::HandleGoDown()
{
	if (bChosen)
	{
		return; // one choice per offer, however fast the clicks
	}
	bChosen = true;
	if (AAetheriaCommandController* PC = GetCommandController())
	{
		PC->ResolveSurfaceOffer(true);
	}
}

void UAetheriaSurfaceOffer::HandlePullBack()
{
	if (bChosen)
	{
		return;
	}
	bChosen = true;
	if (AAetheriaCommandController* PC = GetCommandController())
	{
		PC->ResolveSurfaceOffer(false);
	}
}

void UAetheriaSurfaceOffer::HandleBring()
{
	UAetheriaGameInstance* GI = Cast<UAetheriaGameInstance>(GetGameInstance());
	if (bChosen || !GI)
	{
		return;
	}
	// cycle: no one, then each companion aboard
	TArray<FName> Choices = { NAME_None };
	for (E_Speaker Who : GI->CompanionsAboard())
	{
		Choices.Add(FName(*UAetheriaGameInstance::OfficerKey(Who)));
	}
	const int32 At = Choices.IndexOfByKey(GI->Squadmate);
	GI->Squadmate = Choices[(At + 1) % Choices.Num()];
	FString Name = TEXT("NONE");
	for (E_Speaker Who : GI->CompanionsAboard())
	{
		if (FName(*UAetheriaGameInstance::OfficerKey(Who)) == GI->Squadmate)
		{
			Name = GI->SpeakerName(Who).ToString().ToUpper();
		}
	}
	if (UTextBlock* Label = BringButton ? Cast<UTextBlock>(BringButton->GetChildAt(0)) : nullptr)
	{
		Label->SetText(FText::FromString(TEXT("SQUADMATE: ") + Name));
	}
}
