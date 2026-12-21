// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaStarChartHolo.h"
#include "AetheriaGameInstance.h"
#include "AetheriaTypes.h"
#include "AetheriaSurfaceTypes.h"
#include "CineCameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "Misc/Crc.h"

namespace AetheriaHolo
{
	const FLinearColor Cyan(0.25f, 0.85f, 1.0f);
	const FLinearColor Red(1.0f, 0.18f, 0.12f);

	/** A soft pointer, or the given default when it is unset */
	template <typename T>
	T* LoadOr(const TSoftObjectPtr<T>& Ptr, const TCHAR* Default)
	{
		if (T* Loaded = Ptr.LoadSynchronous())
		{
			return Loaded;
		}
		return LoadObject<T>(nullptr, Default);
	}

	float EaseOut(float T)
	{
		T = FMath::Clamp(T, 0.0f, 1.0f);
		return 1.0f - FMath::Square(1.0f - T);
	}

	FString PairKey(FName A, FName B)
	{
		return A.LexicalLess(B) ? A.ToString() + TEXT("|") + B.ToString() : B.ToString() + TEXT("|") + A.ToString();
	}
}

AAetheriaStarChartHolo::AAetheriaStarChartHolo()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	ChartRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ChartRoot"));
	ChartRoot->SetupAttachment(Root);
	ChartCamera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("ChartCamera"));
	ChartCamera->SetupAttachment(Root);
	ChartCamera->CurrentFocalLength = 30.0f;
	ChartCamera->CurrentAperture = 2.8f;
	ChartCamera->FocusSettings.FocusMethod = ECameraFocusMethod::DoNotOverride;
}

// ---- Building ----

FVector2D AAetheriaStarChartHolo::MapToDisc(const FVector2D& MapPos, const FBox2D& Bounds, float Radius)
{
	const FVector2D Extent = Bounds.GetExtent();
	const float Larger = FMath::Max(Extent.X, Extent.Y);
	if (Larger <= KINDA_SMALL_NUMBER)
	{
		return FVector2D::ZeroVector;
	}
	// the larger extent fills [-1, 1]; dividing by sqrt(2) keeps the bounds' corners inside the disc
	return (MapPos - Bounds.GetCenter()) / Larger * (Radius / UE_SQRT_2);
}

void AAetheriaStarChartHolo::ClearChart()
{
	for (auto& Pair : Nodes) { if (Pair.Value) { Pair.Value->DestroyComponent(); } }
	for (auto& Pair : Labels) { if (Pair.Value) { Pair.Value->DestroyComponent(); } }
	for (auto& Pair : Markers) { if (Pair.Value) { Pair.Value->DestroyComponent(); } }
	Markers.Reset();
	for (UStaticMeshComponent* Beam : Beams) { if (Beam) { Beam->DestroyComponent(); } }
	if (CurrentRing) { CurrentRing->DestroyComponent(); }
	if (SelectRing) { SelectRing->DestroyComponent(); }
	// the ambient system from the last build (spawned attached to the chart)
	TArray<UNiagaraComponent*> Ambient;
	GetComponents<UNiagaraComponent>(Ambient);
	for (UNiagaraComponent* FXComp : Ambient) { if (FXComp) { FXComp->DestroyComponent(); } }
	Nodes.Reset();
	Labels.Reset();
	Beams.Reset();
	NodeHome.Reset();
	GlowMIDs.Reset();
	CurrentRing = nullptr;
	SelectRing = nullptr;
	SelectRingMID = nullptr;
	Current = NAME_None;
	Selected = NAME_None;
	Hovered = NAME_None;
	LeapTime = -1.0f;
}

void AAetheriaStarChartHolo::Rebuild()
{
	BuildFrom(Cast<UAetheriaGameInstance>(UGameplayStatics::GetGameInstance(this)));
}

void AAetheriaStarChartHolo::BuildFrom(const UAetheriaGameInstance* Campaign)
{
	using namespace AetheriaHolo;
	ClearChart();
	const UDataTable* StarTable = Campaign ? Campaign->GetStarNodes() : nullptr;
	if (!StarTable)
	{
		return;
	}

	UStaticMesh* Sphere = LoadOr(NodeMesh, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Plane = LoadOr(RingMesh, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UStaticMesh* Cylinder = LoadOr(BeamMesh, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Neutral = LoadOr(NeutralMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_Holo_Cyan.MI_Holo_Cyan"));
	UMaterialInterface* Hazard = LoadOr(HazardMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_Holo_Amber.MI_Holo_Amber"));
	UMaterialInterface* Hostile = LoadOr(HostileMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_Holo_Red.MI_Holo_Red"));
	UMaterialInterface* Ring = LoadOr(RingMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_HoloRing.MI_HoloRing"));
	UMaterialInterface* Charted = LoadOr(BeamMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_HoloBeam_Charted.MI_HoloBeam_Charted"));
	UMaterialInterface* Uncharted = LoadOr(UnchartedBeamMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_HoloBeam_Uncharted.MI_HoloBeam_Uncharted"));

	// lay the act's stars out on the disc
	TArray<FS_StarNode*> Rows;
	StarTable->GetAllRows<FS_StarNode>(TEXT("StarChartHolo"), Rows);
	FBox2D Bounds(ForceInit);
	for (const FS_StarNode* Row : Rows)
	{
		Bounds += Row->MapPos;
	}

	for (const FS_StarNode* Row : Rows)
	{
		const FName ID = Row->NodeID;
		if (ID.IsNone() || Nodes.Contains(ID))
		{
			continue;
		}
		// screen-like chart positions: right stays right, up on the chart is away from the camera
		const FVector2D Disc = MapToDisc(Row->MapPos, Bounds, ChartRadius);
		const float Lift = static_cast<float>(static_cast<int32>(FCrc::StrCrc32(*ID.ToString()) % 21) - 10);
		const FVector Home(-Disc.Y, Disc.X, ChartHeight + Lift);
		NodeHome.Add(ID, Home);

		UStaticMeshComponent* Node = NewObject<UStaticMeshComponent>(this);
		Node->SetupAttachment(ChartRoot);
		Node->SetStaticMesh(Sphere);
		Node->SetRelativeLocation(Home);
		Node->SetRelativeScale3D(FVector(NodeScale));
		Node->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Node->SetCollisionResponseToAllChannels(ECR_Ignore);
		Node->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Node->CastShadow = false;
		UMaterialInterface* Look = Row->Encounter == E_Encounter::Combat ? Hostile : Row->HazardSurcharge > 0.0f ? Hazard : Neutral;
		UMaterialInstanceDynamic* MID = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr;
		if (MID)
		{
			Node->SetMaterial(0, MID);
			GlowMIDs.Add(MID);
		}
		Node->OnClicked.AddUniqueDynamic(this, &AAetheriaStarChartHolo::HandleNodeClicked);
		Node->OnBeginCursorOver.AddUniqueDynamic(this, &AAetheriaStarChartHolo::HandleNodeBeginOver);
		Node->OnEndCursorOver.AddUniqueDynamic(this, &AAetheriaStarChartHolo::HandleNodeEndOver);
		Node->RegisterComponent();
		Nodes.Add(ID, Node);

		UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
		Label->SetupAttachment(ChartRoot);
		Label->SetText(Row->DisplayName.IsEmpty() ? FText::FromName(ID) : Row->DisplayName);
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextBottom);
		Label->SetWorldSize(LabelSize);
		Label->SetTextRenderColor(AetheriaHolo::Cyan.ToFColor(true));
		Label->SetRelativeLocation(Home + FVector(0.0f, 0.0f, 6.0f));
		Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Label->CastShadow = false;
		Label->RegisterComponent();
		Labels.Add(ID, Label);
	}

	// one beam per pair of stars a route joins, whichever way the table lists it
	TSet<FString> Drawn;
	if (const UDataTable* Routes = Campaign->GetLeapRoutes())
	{
		Routes->ForeachRow<FS_LeapRoute>(TEXT("StarChartHolo"), [&](const FName&, const FS_LeapRoute& Route)
		{
			const FVector* From = NodeHome.Find(Route.FromNode);
			const FVector* To = NodeHome.Find(Route.ToNode);
			const FString Key = PairKey(Route.FromNode, Route.ToNode);
			if (!From || !To || Drawn.Contains(Key))
			{
				return;
			}
			Drawn.Add(Key);
			if ((*To - *From).IsNearlyZero())
			{
				return; // two stars on one spot: no beam to draw
			}
			const bool bCharted = Campaign->ChartedRoutes.Contains(FName(*(Route.FromNode.ToString() + TEXT("_") + Route.ToNode.ToString())))
				|| Campaign->ChartedRoutes.Contains(FName(*(Route.ToNode.ToString() + TEXT("_") + Route.FromNode.ToString())));

			const FVector Span = *To - *From;
			UStaticMeshComponent* Beam = NewObject<UStaticMeshComponent>(this);
			Beam->SetupAttachment(ChartRoot);
			Beam->SetStaticMesh(Cylinder);
			Beam->SetRelativeLocation((*From + *To) * 0.5f);
			Beam->SetRelativeRotation(FRotationMatrix::MakeFromZ(Span.GetSafeNormal()).Rotator());
			Beam->SetRelativeScale3D(FVector(bCharted ? 0.008f : 0.005f, bCharted ? 0.008f : 0.005f, Span.Size() / 100.0f));
			Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Beam->CastShadow = false;
			if (UMaterialInterface* Look = bCharted ? Charted : Uncharted)
			{
				Beam->SetMaterial(0, Look);
			}
			Beam->RegisterComponent();
			Beams.Add(Beam);
		});
	}

	// rings: the current star's pulses; the selection's fills with projected instability
	auto MakeRing = [&](float Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* RingComp = NewObject<UStaticMeshComponent>(this);
		RingComp->SetupAttachment(ChartRoot);
		RingComp->SetStaticMesh(Plane);
		RingComp->SetRelativeScale3D(FVector(Scale));
		RingComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		RingComp->CastShadow = false;
		RingComp->SetVisibility(false);
		RingComp->RegisterComponent();
		return RingComp;
	};
	CurrentRing = MakeRing(0.2f);
	if (Ring)
	{
		CurrentRing->SetMaterial(0, UMaterialInstanceDynamic::Create(Ring, this));
	}
	SelectRing = MakeRing(0.3f);
	if (Ring)
	{
		SelectRingMID = UMaterialInstanceDynamic::Create(Ring, this);
		SelectRing->SetMaterial(0, SelectRingMID);
	}

	RefreshMarkers(Campaign);

	if (!AmbientFX.IsNull() && GetWorld() && GetWorld()->IsGameWorld())
	{
		if (UNiagaraSystem* FX = AmbientFX.LoadSynchronous())
		{
			UNiagaraFunctionLibrary::SpawnSystemAttached(FX, ChartRoot, NAME_None, FVector(0.0f, 0.0f, ChartHeight),
				FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
		}
	}

	SetCurrent(Campaign->CurrentNode);
}

// ---- State ----

void AAetheriaStarChartHolo::SetCurrent(FName NodeID)
{
	const FVector* Home = NodeHome.Find(NodeID);
	Current = Home ? NodeID : NAME_None;
	if (CurrentRing)
	{
		CurrentRing->SetVisibility(Home != nullptr);
		if (Home)
		{
			CurrentRing->SetRelativeLocation(*Home);
		}
	}
}

void AAetheriaStarChartHolo::SetSelected(FName NodeID)
{
	const FVector* Home = NodeHome.Find(NodeID);
	Selected = Home ? NodeID : NAME_None;
	if (SelectRing)
	{
		SelectRing->SetVisibility(Home != nullptr && Selected != Current);
		if (Home)
		{
			SelectRing->SetRelativeLocation(*Home);
		}
	}
}

void AAetheriaStarChartHolo::SetProjected(float Projected01, bool bRupture)
{
	if (SelectRingMID)
	{
		SelectRingMID->SetScalarParameterValue(TEXT("Fill"), FMath::Clamp(Projected01, 0.0f, 1.0f));
		SelectRingMID->SetVectorParameterValue(TEXT("Color"), bRupture ? AetheriaHolo::Red : AetheriaHolo::Cyan);
	}
}

void AAetheriaStarChartHolo::PlayLeap(FName Destination, float Duration)
{
	if (!NodeHome.Contains(Destination))
	{
		return;
	}
	LeapTarget = Destination;
	LeapDuration = FMath::Max(Duration, 0.1f);
	LeapTime = 0.0f;
	SetHovered(NAME_None);
	if (USoundBase* Sound = AetheriaHolo::LoadOr(LeapSound, TEXT("/Game/Aetheria/Audio/S_Beam_Charge.S_Beam_Charge")))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

void AAetheriaStarChartHolo::SetInteractive(bool bOn)
{
	bInteractive = bOn;
	if (!bOn)
	{
		SetHovered(NAME_None);
	}
}

bool AAetheriaStarChartHolo::IsLeaping() const
{
	return LeapTime >= 0.0f;
}

int32 AAetheriaStarChartHolo::GetNodeCount() const
{
	return Nodes.Num();
}

int32 AAetheriaStarChartHolo::GetBeamCount() const
{
	return Beams.Num();
}

FVector AAetheriaStarChartHolo::GetNodeLocation(FName NodeID) const
{
	const TObjectPtr<UStaticMeshComponent>* Node = Nodes.Find(NodeID);
	return Node && *Node ? (*Node)->GetComponentLocation() : FVector::ZeroVector;
}

AAetheriaStarChartHolo* AAetheriaStarChartHolo::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AAetheriaStarChartHolo> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

// ---- Input ----

void AAetheriaStarChartHolo::SimulateClick(FName NodeID)
{
	if (!bInteractive || IsLeaping() || !Nodes.Contains(NodeID))
	{
		return;
	}
	if (USoundBase* Sound = SelectSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
	OnStarClicked.Broadcast(NodeID);
}

void AAetheriaStarChartHolo::SetHovered(FName NodeID)
{
	if (NodeID == Hovered)
	{
		return;
	}
	Hovered = (bInteractive && !IsLeaping() && Nodes.Contains(NodeID)) ? NodeID : NAME_None;
	if (Hovered.IsNone())
	{
		return;
	}
	if (USoundBase* Sound = HoverSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, Sound, 0.6f);
	}
	OnStarHovered.Broadcast(Hovered);
}

FName AAetheriaStarChartHolo::NodeFor(const UPrimitiveComponent* Component) const
{
	for (const auto& Pair : Nodes)
	{
		if (Pair.Value == Component)
		{
			return Pair.Key;
		}
	}
	return NAME_None;
}

void AAetheriaStarChartHolo::HandleNodeClicked(UPrimitiveComponent* Component, FKey Button)
{
	SimulateClick(NodeFor(Component));
}

void AAetheriaStarChartHolo::HandleNodeBeginOver(UPrimitiveComponent* Component)
{
	SetHovered(NodeFor(Component));
}

void AAetheriaStarChartHolo::HandleNodeEndOver(UPrimitiveComponent* Component)
{
	if (NodeFor(Component) == Hovered)
	{
		SetHovered(NAME_None);
	}
}

// ---- Motion ----

void AAetheriaStarChartHolo::PlaceCamera(float DeltaSeconds)
{
	if (!ChartCamera)
	{
		return;
	}
	// fill the screen at any aspect; no letterbox bars
	ChartCamera->bConstrainAspectRatio = false;
	// ease toward the selection (or the leap's destination), back out when nothing is chosen
	const FName Focus = IsLeaping() ? LeapTarget : Selected;
	const float Target = Focus.IsNone() ? 0.0f : (IsLeaping() ? 0.6f : 0.4f);
	CameraAlpha = FMath::FInterpTo(CameraAlpha, Target, DeltaSeconds, 2.0f);

	const FVector Centre = Root->GetComponentTransform().TransformPosition(FVector(0.0f, 0.0f, ChartHeight));
	const FVector FocusPoint = Focus.IsNone() ? Centre : GetNodeLocation(Focus);
	// the right-hand panel covers the right of the screen: aim right of the chart so it sits in the open part
	const FVector PanelOffset = Root->GetComponentTransform().TransformVector(FVector(0.0f, 60.0f, 0.0f));
	const FVector LookAt = FMath::Lerp(Centre, FocusPoint, CameraAlpha) + PanelOffset;
	const FVector Back = Root->GetComponentTransform().TransformVector(FVector(-430.0f, 0.0f, 170.0f));
	const FVector Eye = LookAt + Back * (1.0f - 0.35f * CameraAlpha);
	ChartCamera->SetWorldLocationAndRotation(Eye, (LookAt - Eye).Rotation());
}

void AAetheriaStarChartHolo::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	// the chart turns slowly only when nothing is chosen and nothing is moving
	if (Selected.IsNone() && !IsLeaping() && ChartRoot)
	{
		ChartRoot->AddLocalRotation(FRotator(0.0f, IdleSpinDegPerSec * DeltaSeconds, 0.0f));
	}

	// leap: every star folds toward the destination and brightens, then fades
	float LeapGlow = 1.0f;
	if (IsLeaping())
	{
		LeapTime += DeltaSeconds;
		const float T = FMath::Clamp(LeapTime / LeapDuration, 0.0f, 1.0f);
		const FVector* Dest = NodeHome.Find(LeapTarget);
		for (const auto& Pair : Nodes)
		{
			const FVector* Home = NodeHome.Find(Pair.Key);
			if (Pair.Value && Home && Dest)
			{
				Pair.Value->SetRelativeLocation(FMath::Lerp(*Home, *Dest, 0.7f * AetheriaHolo::EaseOut(T)));
			}
		}
		LeapGlow = 1.0f + 1.5f * FMath::Sin(PI * T);
		if (LeapTime >= LeapDuration)
		{
			LeapTime = -1.0f;
			for (const auto& Pair : Nodes)
			{
				if (const FVector* Home = NodeHome.Find(Pair.Key); Pair.Value && Home)
				{
					Pair.Value->SetRelativeLocation(*Home);
				}
			}
		}
	}
	for (UMaterialInstanceDynamic* MID : GlowMIDs)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(TEXT("Intensity"), 6.0f * LeapGlow);
		}
	}

	// sizes: hovered and selected stars stand out
	for (const auto& Pair : Nodes)
	{
		if (Pair.Value)
		{
			const float Scale = Pair.Key == Selected ? 1.5f : Pair.Key == Hovered ? 1.3f : 1.0f;
			Pair.Value->SetRelativeScale3D(FVector(NodeScale * Scale));
		}
	}

	// the current star's ring breathes
	if (CurrentRing && CurrentRing->IsVisible())
	{
		CurrentRing->SetRelativeScale3D(FVector(0.2f * (1.0f + 0.08f * FMath::Sin(Now * 2.4f))));
	}

	PlaceCamera(DeltaSeconds);

	// labels face the chart camera
	if (ChartCamera)
	{
		const FVector Eye = ChartCamera->GetComponentLocation();
		for (const auto& Pair : Labels)
		{
			if (Pair.Value)
			{
				const FVector Facing = Eye - Pair.Value->GetComponentLocation();
				Pair.Value->SetWorldRotation(FRotationMatrix::MakeFromX(Facing.GetSafeNormal()).Rotator());
			}
		}
	}
}

// ---- Landing markers (stubs) ----

void AAetheriaStarChartHolo::RefreshMarkers(const UAetheriaGameInstance* Campaign)
{
	using namespace AetheriaHolo;
	for (auto& Pair : Markers) { if (Pair.Value) { Pair.Value->DestroyComponent(); } }
	Markers.Reset();
	if (!Campaign)
	{
		return;
	}
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UMaterialInterface* Look = LoadOr(NeutralMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_Holo_Cyan.MI_Holo_Cyan"));
	UMaterialInterface* Distress = LoadOr(HostileMaterial, TEXT("/Game/Aetheria/Materials/Holo/MI_Holo_Red.MI_Holo_Red"));
	for (const TPair<FName, TObjectPtr<UStaticMeshComponent>>& Pair : Nodes)
	{
		const FName Landing = Pair.Value ? Campaign->LandingAvailable(Pair.Key) : NAME_None;
		if (Landing.IsNone())
		{
			continue;
		}
		const FS_SurfaceMission* Row = Campaign->GetSurfaceMission(Landing);
		UMaterialInterface* MarkerLook = Row && Row->bRescue && Distress ? Distress : Look;
		// a small inverted chevron over the star: a landing is on offer there
		UStaticMeshComponent* Marker = NewObject<UStaticMeshComponent>(this);
		Marker->SetupAttachment(Pair.Value);
		Marker->SetStaticMesh(Cone);
		Marker->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
		Marker->SetRelativeRotation(FRotator(180.0f, 0.0f, 0.0f));
		Marker->SetRelativeScale3D(FVector(0.45f, 0.45f, 0.35f));
		Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Marker->CastShadow = false;
		if (MarkerLook)
		{
			Marker->SetMaterial(0, MarkerLook);
		}
		Marker->RegisterComponent();
		Markers.Add(Pair.Key, Marker);
	}
}

bool AAetheriaStarChartHolo::HasMarker(FName NodeID) const
{
	return Markers.Contains(NodeID);
}
