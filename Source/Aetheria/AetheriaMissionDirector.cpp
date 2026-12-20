// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaMissionDirector.h"
#include "AetheriaScanTargetComponent.h"
#include "AetheriaArchiveSentry.h"

AAetheriaMissionDirector::AAetheriaMissionDirector() {}
void AAetheriaMissionDirector::BeginPlay() { Super::BeginPlay(); }
E_MissionBeat AAetheriaMissionDirector::GetBeat() const { return E_MissionBeat::Done; }
void AAetheriaMissionDirector::AdvanceTo(E_MissionBeat NewBeat) {}
void AAetheriaMissionDirector::LockRoute(E_SurfaceRoute NewRoute) {}
E_SurfaceRoute AAetheriaMissionDirector::GetRoute() const { return E_SurfaceRoute::None; }
void AAetheriaMissionDirector::SetCheckpoint(AActor* Point) {}
AActor* AAetheriaMissionDirector::GetCheckpoint() const { return nullptr; }
void AAetheriaMissionDirector::OnCaptainDowned() {}
void AAetheriaMissionDirector::RecordScan(const UAetheriaScanTargetComponent* Target) {}
const TArray<FName>& AAetheriaMissionDirector::GetMissionLog() const { return Log; }
void AAetheriaMissionDirector::CompleteMission() {}
void AAetheriaMissionDirector::PlayComm(E_Speaker Speaker, const FText& Line) {}
FText AAetheriaMissionDirector::GetObjective() const { return FText::GetEmpty(); }
AAetheriaMissionDirector* AAetheriaMissionDirector::Find(const UObject* WorldContext) { return nullptr; }
