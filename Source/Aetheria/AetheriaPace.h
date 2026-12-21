// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

/** Epic battles: every ship class keeps its spec stats (validate_fleet pins them); a battle runs at this pace,
    applied once as each ship begins play. Faster ships and guns, tougher hulls, so fights are quick to move and
    still last a few minutes. */
namespace AetheriaPace
{
	constexpr float Move = 2.5f;
	constexpr float Turn = 2.0f;
	constexpr float Fire = 0.5f;
	constexpr float Bolt = 1.6f;
	/** Hull and shield; the Flagship's Beam scales with it so it stays decisive */
	constexpr float Durability = 2.5f;
}
