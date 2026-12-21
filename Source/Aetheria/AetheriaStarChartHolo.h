// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AetheriaStarChartHolo.generated.h"

class UCineCameraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNiagaraSystem;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UPrimitiveComponent;
class UAetheriaGameInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHoloStar, FName, NodeID);

/**
 * The Stellar Leap chart as a hologram over the bridge holotable. Built from the act's star and route tables;
 * owns the chart camera. UAetheriaStarMap keeps every decision: it feeds selection and projections in and
 * listens for clicks.
 */
UCLASS()
class AETHERIA_API AAetheriaStarChartHolo : public AActor
{
	GENERATED_BODY()

public:
	AAetheriaStarChartHolo();

	virtual void Tick(float DeltaSeconds) override;

	/** Radius (uu) of the disc the chart's stars are spread over */
	UPROPERTY(EditAnywhere, Category="Chart")
	float ChartRadius = 140.0f;

	/** Height (uu) of the chart above this actor */
	UPROPERTY(EditAnywhere, Category="Chart")
	float ChartHeight = 95.0f;

	UPROPERTY(EditAnywhere, Category="Chart")
	float NodeScale = 0.06f;

	UPROPERTY(EditAnywhere, Category="Chart")
	float LabelSize = 9.0f;

	UPROPERTY(EditAnywhere, Category="Chart")
	float IdleSpinDegPerSec = 2.0f;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UStaticMesh> NodeMesh;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UStaticMesh> RingMesh;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UStaticMesh> BeamMesh;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UMaterialInterface> NeutralMaterial;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UMaterialInterface> HazardMaterial;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UMaterialInterface> HostileMaterial;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UMaterialInterface> RingMaterial;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UMaterialInterface> BeamMaterial;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UMaterialInterface> UnchartedBeamMaterial;

	/** Optional drifting motes over the chart */
	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<UNiagaraSystem> AmbientFX;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<USoundBase> HoverSound;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<USoundBase> SelectSound;

	UPROPERTY(EditAnywhere, Category="Chart|Assets")
	TSoftObjectPtr<USoundBase> LeapSound;

	UPROPERTY(VisibleAnywhere, Category="Chart")
	TObjectPtr<USceneComponent> Root;

	/** Turns slowly when nothing is selected; every star, label and beam hangs under it */
	UPROPERTY(VisibleAnywhere, Category="Chart")
	TObjectPtr<USceneComponent> ChartRoot;

	UPROPERTY(VisibleAnywhere, Category="Chart")
	TObjectPtr<UCineCameraComponent> ChartCamera;

	UPROPERTY(BlueprintAssignable, Category="Chart")
	FOnHoloStar OnStarClicked;

	UPROPERTY(BlueprintAssignable, Category="Chart")
	FOnHoloStar OnStarHovered;

	/** Rebuilds every star, label, ring and beam from the running game's act tables */
	void Rebuild();
	/** Builds the chart from a given campaign (its act's tables and charted routes) */
	void BuildFrom(const UAetheriaGameInstance* Campaign);
	void SetCurrent(FName NodeID);
	UFUNCTION()
	void SetSelected(FName NodeID);
	/** Projected instability 0..1 after the selected leap; bRupture turns the ring red */
	void SetProjected(float Projected01, bool bRupture);
	void PlayLeap(FName Destination, float Duration);
	void SetInteractive(bool bOn);

	/** What a click on a star does; ignored while leaping or not interactive */
	void SimulateClick(FName NodeID);
	/** What hovering a star does; NAME_None clears. Broadcasts and chirps only when the star changes */
	void SetHovered(FName NodeID);

	/** Shows a landing marker over each star with a landing on offer */
	void RefreshMarkers(const UAetheriaGameInstance* Campaign);
	bool HasMarker(FName NodeID) const;

	bool IsLeaping() const;
	int32 GetNodeCount() const;
	int32 GetBeamCount() const;
	FName GetSelected() const { return Selected; }
	FName GetCurrent() const { return Current; }
	FVector GetNodeLocation(FName NodeID) const;

	static AAetheriaStarChartHolo* Find(const UObject* WorldContext);

	/** A chart position mapped onto a disc of Radius: bounds centre at 0, the larger extent fills it */
	static FVector2D MapToDisc(const FVector2D& MapPos, const FBox2D& Bounds, float Radius);

private:
	UFUNCTION()
	void HandleNodeClicked(UPrimitiveComponent* Component, FKey Button);
	UFUNCTION()
	void HandleNodeBeginOver(UPrimitiveComponent* Component);
	UFUNCTION()
	void HandleNodeEndOver(UPrimitiveComponent* Component);

	FName NodeFor(const UPrimitiveComponent* Component) const;
	void ClearChart();
	void PlaceCamera(float DeltaSeconds);

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UStaticMeshComponent>> Nodes;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTextRenderComponent>> Labels;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UStaticMeshComponent>> Markers;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Beams;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CurrentRing;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SelectRing;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SelectRingMID;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GlowMIDs;

	TMap<FName, FVector> NodeHome;
	FName Current;
	FName Selected;
	FName Hovered;
	FName LeapTarget;
	float LeapTime = -1.0f;
	float LeapDuration = 1.5f;
	float CameraAlpha = 0.0f;
	bool bInteractive = false;
};
