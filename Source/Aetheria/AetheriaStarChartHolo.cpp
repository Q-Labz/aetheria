// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaStarChartHolo.h"
#include "CineCameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

AAetheriaStarChartHolo::AAetheriaStarChartHolo()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	ChartRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ChartRoot"));
	ChartRoot->SetupAttachment(Root);
	ChartCamera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("ChartCamera"));
	ChartCamera->SetupAttachment(Root);
}

void AAetheriaStarChartHolo::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

void AAetheriaStarChartHolo::Rebuild() {}
void AAetheriaStarChartHolo::BuildFrom(const UAetheriaGameInstance* Campaign) {}
void AAetheriaStarChartHolo::SetCurrent(FName NodeID) {}
void AAetheriaStarChartHolo::SetSelected(FName NodeID) {}
void AAetheriaStarChartHolo::SetProjected(float Projected01, bool bRupture) {}
void AAetheriaStarChartHolo::PlayLeap(FName Destination, float Duration) {}
void AAetheriaStarChartHolo::SetInteractive(bool bOn) {}
void AAetheriaStarChartHolo::SimulateClick(FName NodeID) {}
void AAetheriaStarChartHolo::SetHovered(FName NodeID) {}
bool AAetheriaStarChartHolo::IsLeaping() const { return false; }
int32 AAetheriaStarChartHolo::GetNodeCount() const { return 0; }
int32 AAetheriaStarChartHolo::GetBeamCount() const { return 0; }
FVector AAetheriaStarChartHolo::GetNodeLocation(FName NodeID) const { return FVector::ZeroVector; }

AAetheriaStarChartHolo* AAetheriaStarChartHolo::Find(const UObject* WorldContext)
{
	return nullptr;
}

FVector2D AAetheriaStarChartHolo::MapToDisc(const FVector2D& MapPos, const FBox2D& Bounds, float Radius)
{
	return FVector2D(Radius * 2.0f, 0.0f);
}

void AAetheriaStarChartHolo::HandleNodeClicked(UPrimitiveComponent* Component, FKey Button) {}
void AAetheriaStarChartHolo::HandleNodeBeginOver(UPrimitiveComponent* Component) {}
void AAetheriaStarChartHolo::HandleNodeEndOver(UPrimitiveComponent* Component) {}
FName AAetheriaStarChartHolo::NodeFor(const UPrimitiveComponent* Component) const { return NAME_None; }
void AAetheriaStarChartHolo::ClearChart() {}
void AAetheriaStarChartHolo::PlaceCamera(float DeltaSeconds) {}
