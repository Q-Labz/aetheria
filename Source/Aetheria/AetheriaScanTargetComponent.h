// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "AetheriaTypes.h"
#include "AetheriaScanTargetComponent.generated.h"

/** Something the Captain can scan (E): a record for the mission log, with a comm line */
UCLASS(ClassGroup=(Aetheria), meta=(BlueprintSpawnableComponent))
class AETHERIA_API UAetheriaScanTargetComponent : public USceneComponent
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scan")
	FName RecordID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scan")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scan")
	FText CommLine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scan")
	E_Speaker Speaker = E_Speaker::VexAI;

	/** Off the main path: shown as Optional in the log */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scan")
	bool bOptional = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scan")
	float ScanRange = 350.0f;

	UFUNCTION(BlueprintPure, Category="Scan")
	bool IsScanned() const;

	UFUNCTION(BlueprintCallable, Category="Scan")
	void MarkScanned();

private:

	bool bScanned = false;
};
