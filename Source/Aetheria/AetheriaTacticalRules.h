// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** Small decisions of the tactical controller, kept free of the controller so they can be tested on their own. */
namespace AetheriaTactical
{
	/** Seconds the camera takes to blend back from a cinematic to the command view */
	constexpr double CinematicBlendBack = 0.3;

	/** True if a click must not be read as an order: the view is a cinematic camera, or still blending back from one */
	inline bool SwallowsClick(bool bInCinematic, double RealNow, double CinematicEndedAt)
	{
		return bInCinematic || (RealNow >= CinematicEndedAt && RealNow - CinematicEndedAt < CinematicBlendBack);
	}

	/** True if resuming should retake the helm: it was held when paused, and no order went to the flagship since */
	inline bool ResumeAtHelm(bool bResumeAtHelm, bool bFlagshipOrderedWhilePaused)
	{
		return bResumeAtHelm && !bFlagshipOrderedWhilePaused;
	}
}
