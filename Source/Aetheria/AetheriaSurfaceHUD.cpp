// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceHUD.h"
#include "AetheriaGameInstance.h"
#include "AetheriaScanTargetComponent.h"
#include "AetheriaUI.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UObject/UObjectIterator.h"

namespace AetheriaSurfaceHUDStyle
{
	constexpr float CommSeconds = 6.0f;
}

TSharedRef<SWidget> UAetheriaSurfaceHUD::RebuildWidget()
{
	const UWorld* World = GetWorld();
	if (!IsDesignTime() && World && World->IsGameWorld())
	{
		if (!WidgetTree)
		{
			WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
		}
		if (!WidgetTree->RootWidget)
		{
			BuildDefaultLayout();
		}
	}
	return Super::RebuildWidget();
}

void UAetheriaSurfaceHUD::BuildDefaultLayout()
{
	using namespace AetheriaUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;
	SetVisibility(ESlateVisibility::HitTestInvisible); // never takes the mouse or focus

	// objective, top left
	ObjectiveText = MakeText(WidgetTree, TEXT("ObjectiveText"), FString(), 16, TextColor, true);
	AddToCanvas(Canvas, ObjectiveText, FAnchors(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FMargin(48.0f, 40.0f, 560.0f, 60.0f));

	// health: a thin cyan line, bottom left
	HealthBar = MakeBar(WidgetTree, TEXT("HealthBar"), Cyan);
	HealthBar->SetPercent(1.0f);
	AddToCanvas(Canvas, HealthBar, FAnchors(0.0f, 1.0f), FVector2D(0.0f, 1.0f), FMargin(48.0f, -48.0f, 260.0f, 4.0f));

	// crosshair, centre, only while aiming
	Crosshair = MakeText(WidgetTree, TEXT("Crosshair"), TEXT("+"), 22, Cyan);
	Crosshair->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, Crosshair, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.0f, 0.0f, 0.0f, 0.0f), true);

	// scan prompt, just under centre
	ScanPrompt = MakeText(WidgetTree, TEXT("ScanPrompt"), FString(), 15, Cyan);
	ScanPrompt->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, ScanPrompt, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.0f), FMargin(0.0f, 70.0f, 0.0f, 0.0f), true);

	// comm subtitle, bottom centre
	CommText = MakeText(WidgetTree, TEXT("CommText"), FString(), 17, TextColor, true);
	CommText->SetJustification(ETextJustify::Center);
	CommText->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, CommText, FAnchors(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FMargin(0.0f, -110.0f, 980.0f, 90.0f));

	// mission log, right, on Tab
	LogPanel = MakePanel(WidgetTree, TEXT("LogPanel"), PanelBackground, FMargin(24.0f, 20.0f));
	LogPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, LogPanel, FAnchors(1.0f, 0.5f), FVector2D(1.0f, 0.5f), FMargin(-48.0f, 0.0f, 420.0f, 0.0f), true);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LogBox"));
	LogPanel->SetContent(Box);
	AddToBox(Box, MakeText(WidgetTree, TEXT("LogHeader"), TEXT("MISSION LOG"), 14, Cyan), FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	LogText = MakeText(WidgetTree, TEXT("LogText"), FString(), 14, TextColor, true);
	AddToBox(Box, LogText);
}

void UAetheriaSurfaceHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (CommLeft > 0.0f)
	{
		CommLeft -= InDeltaTime;
		if (CommLeft <= 0.0f)
		{
			if (CommQueue.Num() > 0)
			{
				const TPair<E_Speaker, FText> Next = CommQueue[0];
				CommQueue.RemoveAt(0);
				DisplayComm(Next.Key, Next.Value);
			}
			else if (CommText)
			{
				CommText->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
}

void UAetheriaSurfaceHUD::SetObjective(const FText& Text)
{
	if (ObjectiveText && !ObjectiveText->GetText().EqualTo(Text))
	{
		ObjectiveText->SetText(Text);
	}
}

void UAetheriaSurfaceHUD::SetHealth(float Fraction)
{
	if (HealthBar)
	{
		Fraction = FMath::Clamp(Fraction, 0.0f, 1.0f);
		HealthBar->SetPercent(Fraction);
		// cyan when healthy, amber when hurt: never a warm colour on the Captain's own gear, only the warning
		HealthBar->SetFillColorAndOpacity(Fraction < 0.35f ? AetheriaUI::Amber : AetheriaUI::Cyan);
	}
}

void UAetheriaSurfaceHUD::ShowScanPrompt(const FText& Text)
{
	if (ScanPrompt)
	{
		ScanPrompt->SetText(Text);
		ScanPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UAetheriaSurfaceHUD::HideScanPrompt()
{
	if (ScanPrompt)
	{
		ScanPrompt->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UAetheriaSurfaceHUD::ShowComm(E_Speaker Speaker, const FText& Line)
{
	if (Line.IsEmpty())
	{
		return;
	}
	if (CommLeft > 0.0f)
	{
		CommQueue.Emplace(Speaker, Line); // let the current line finish: advice is never talked over
		return;
	}
	DisplayComm(Speaker, Line);
}

void UAetheriaSurfaceHUD::DisplayComm(E_Speaker Speaker, const FText& Line)
{
	if (!CommText || Line.IsEmpty())
	{
		return;
	}
	const UAetheriaGameInstance* GI = Cast<UAetheriaGameInstance>(GetGameInstance());
	const FText Name = GI ? GI->SpeakerName(Speaker) : FText::GetEmpty();
	CommText->SetText(Name.IsEmpty() ? Line : FText::Format(NSLOCTEXT("Aetheria", "CommLine", "{0}:  {1}"), Name, Line));
	CommText->SetVisibility(ESlateVisibility::HitTestInvisible);
	CommLeft = AetheriaSurfaceHUDStyle::CommSeconds;
}

void UAetheriaSurfaceHUD::ToggleLog(const TArray<FName>& Entries)
{
	if (!LogPanel || !LogText)
	{
		return;
	}
	if (LogPanel->GetVisibility() != ESlateVisibility::Collapsed)
	{
		LogPanel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	// entries are record IDs: show the titles their scan targets carry
	TMap<FName, FText> Titles;
	for (TObjectIterator<UAetheriaScanTargetComponent> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && !It->RecordID.IsNone())
		{
			Titles.Add(It->RecordID, It->Title);
		}
	}
	FString Body;
	for (const FName& Entry : Entries)
	{
		const FText* Title = Titles.Find(Entry);
		Body += FString::Printf(TEXT("-  %s\n"), Title && !Title->IsEmpty() ? *Title->ToString() : *Entry.ToString());
	}
	LogText->SetText(FText::FromString(Body.IsEmpty() ? TEXT("No records recovered yet.") : Body.TrimEnd()));
	LogPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UAetheriaSurfaceHUD::SetAiming(bool bAim)
{
	if (Crosshair)
	{
		Crosshair->SetVisibility(bAim ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}
