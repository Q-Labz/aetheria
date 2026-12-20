// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaScanTargetComponent.h"

bool UAetheriaScanTargetComponent::IsScanned() const
{
	return bScanned;
}

void UAetheriaScanTargetComponent::MarkScanned()
{
	bScanned = true;
}
