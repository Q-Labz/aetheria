// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceHUD.h"

TSharedRef<SWidget> UAetheriaSurfaceHUD::RebuildWidget() { return Super::RebuildWidget(); }
void UAetheriaSurfaceHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime) { Super::NativeTick(MyGeometry, InDeltaTime); }
void UAetheriaSurfaceHUD::BuildDefaultLayout() {}
void UAetheriaSurfaceHUD::SetObjective(const FText& Text) {}
void UAetheriaSurfaceHUD::SetHealth(float Fraction) {}
void UAetheriaSurfaceHUD::ShowScanPrompt(const FText& Text) {}
void UAetheriaSurfaceHUD::HideScanPrompt() {}
void UAetheriaSurfaceHUD::ShowComm(E_Speaker Speaker, const FText& Line) {}
void UAetheriaSurfaceHUD::ToggleLog(const TArray<FName>& Entries) {}
void UAetheriaSurfaceHUD::SetAiming(bool bAim) {}
