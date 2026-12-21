// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaTacticalController.h"
#include "AetheriaTacticalRules.h"
#include "AetheriaCombatHUD.h"
#include "AetheriaCombatManager.h"
#include "AetheriaCommandPawn.h"
#include "AetheriaFlagship.h"
#include "AetheriaGameInstance.h"
#include "AetheriaMoveMarker.h"
#include "AetheriaPhantomSquadron.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/WorldSettings.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace AetheriaTactical
{
	template <typename T>
	T* FindInputAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<T> Finder(Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}
}

AAetheriaTacticalController::AAetheriaTacticalController()
{
	bShowMouseCursor = true;
	bShouldPerformFullTickWhenPaused = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	using AetheriaTactical::FindInputAsset;
	TacticalContext = FindInputAsset<UInputMappingContext>(TEXT("/Game/Aetheria/Input/IMC_Tactical.IMC_Tactical"));
	SelectAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Select.IA_Select"));
	CommandAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Command.IA_Command"));
	TogglePauseAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_TogglePause.IA_TogglePause"));
	AimBeamAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_AimBeam.IA_AimBeam"));
	ChronoSurgeAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_ChronoSurge.IA_ChronoSurge"));
	Group1Action = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Group1.IA_Group1"));
	Group2Action = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Group2.IA_Group2"));
	Group3Action = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Group3.IA_Group3"));
	CameraPanAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_CameraPan.IA_CameraPan"));
	ZoomAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Zoom.IA_Zoom"));
	TakeHelmAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_TakeHelm.IA_TakeHelm"));
	ThrottleAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Throttle.IA_Throttle"));
	TurnAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_Turn.IA_Turn"));
	FireAction = FindInputAsset<UInputAction>(TEXT("/Game/Aetheria/Input/IA_HelmFire.IA_HelmFire"));

	HUDClass = TSoftClassPtr<UAetheriaCombatHUD>(FSoftObjectPath(TEXT("/Game/Aetheria/UI/WBP_CombatHUD.WBP_CombatHUD_C")));
	MoveMarkerClass = TSoftClassPtr<AAetheriaMoveMarker>(FSoftObjectPath(TEXT("/Game/Aetheria/Combat/BP_MoveMarker.BP_MoveMarker_C")));
}

void AAetheriaTacticalController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (TacticalContext)
		{
			Subsystem->AddMappingContext(TacticalContext, 0);
		}
	}

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);

	if (UClass* Class = HUDClass.LoadSynchronous())
	{
		HUD = CreateWidget<UAetheriaCombatHUD>(this, Class);
		if (HUD)
		{
			HUD->AddToViewport();
		}
	}
}

void AAetheriaTacticalController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		return;
	}

	auto BindStarted = [this, Input](UInputAction* Action, void (AAetheriaTacticalController::*Handler)())
	{
		if (Action)
		{
			Input->BindAction(Action, ETriggerEvent::Started, this, Handler);
		}
	};

	BindStarted(SelectAction, &AAetheriaTacticalController::OnSelect);
	BindStarted(CommandAction, &AAetheriaTacticalController::OnCommand);
	BindStarted(TogglePauseAction, &AAetheriaTacticalController::OnTogglePause);
	BindStarted(AimBeamAction, &AAetheriaTacticalController::OnAimBeam);
	BindStarted(ChronoSurgeAction, &AAetheriaTacticalController::OnChronoSurge);
	BindStarted(Group1Action, &AAetheriaTacticalController::OnGroup1);
	BindStarted(Group2Action, &AAetheriaTacticalController::OnGroup2);
	BindStarted(Group3Action, &AAetheriaTacticalController::OnGroup3);

	if (CameraPanAction)
	{
		Input->BindAction(CameraPanAction, ETriggerEvent::Triggered, this, &AAetheriaTacticalController::OnCameraPan);
	}
	if (ZoomAction)
	{
		Input->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &AAetheriaTacticalController::OnZoom);
	}

	// the helm
	auto Load = [](TObjectPtr<UInputAction>& Action, const TCHAR* Path)
	{
		if (!Action)
		{
			Action = LoadObject<UInputAction>(nullptr, Path);
		}
	};
	Load(TakeHelmAction, TEXT("/Game/Aetheria/Input/IA_TakeHelm.IA_TakeHelm"));
	Load(ThrottleAction, TEXT("/Game/Aetheria/Input/IA_Throttle.IA_Throttle"));
	Load(TurnAction, TEXT("/Game/Aetheria/Input/IA_Turn.IA_Turn"));
	Load(FireAction, TEXT("/Game/Aetheria/Input/IA_HelmFire.IA_HelmFire"));
	BindStarted(TakeHelmAction, &AAetheriaTacticalController::OnTakeHelm);
	BindStarted(FireAction, &AAetheriaTacticalController::OnFirePressed);
	if (FireAction)
	{
		Input->BindAction(FireAction, ETriggerEvent::Completed, this, &AAetheriaTacticalController::OnFireReleased);
	}
	if (ThrottleAction)
	{
		Input->BindAction(ThrottleAction, ETriggerEvent::Started, this, &AAetheriaTacticalController::OnThrottle);
	}
	if (TurnAction)
	{
		Input->BindAction(TurnAction, ETriggerEvent::Triggered, this, &AAetheriaTacticalController::OnTurn);
		Input->BindAction(TurnAction, ETriggerEvent::Completed, this, &AAetheriaTacticalController::OnTurn);
	}

	// any key cuts a cinematic short; the key still does its own job
	FInputKeyBinding& AnyKey = InputComponent->BindKey(EKeys::AnyKey, IE_Pressed, this, &AAetheriaTacticalController::OnAnyKeyDuringCinematic);
	AnyKey.bConsumeInput = false;
}

void AAetheriaTacticalController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (bAimingBeam && Flagship)
	{
		Flagship->ShowPreview(CursorToPlane());
	}

	// the battle's cinematic moments come to this controller
	if (Manager && !Manager->OnCinematicEvent.IsAlreadyBound(this, &AAetheriaTacticalController::HandleCinematicEvent))
	{
		Manager->OnCinematicEvent.AddDynamic(this, &AAetheriaTacticalController::HandleCinematicEvent);
	}
	if (bInCinematic)
	{
		const double Now = GetWorld()->GetRealTimeSeconds();
		if (Now >= CinematicEndsAt || (Manager && Manager->bBattleOver) || !IsValid(CinematicCamera))
		{
			EndCinematic();
		}
		else if (IsValid(CinematicFocus))
		{
			// a slow orbit around the moment, on real time
			const double Into = CinematicSeconds - (CinematicEndsAt - Now);
			const FVector Focus = CinematicFocus->GetActorLocation();
			const float Yaw = float(LastCinematicRealTime * 37.0 + Into * 22.0);
			const FVector Offset = FRotator(-14.0f, Yaw, 0.0f).Vector() * -2500.0f;
			CinematicCamera->SetActorLocationAndRotation(Focus + Offset, (Focus - (Focus + Offset)).Rotation());
		}
	}

	if (bAtHelm)
	{
		if (!Flagship || !Flagship->IsAlive())
		{
			SetHelm(false);
			bResumeAtHelm = false;
		}
		else
		{
			// the cinematic camera is not the Captain's view: hold the aim until it hands back
			if (!AetheriaTactical::SwallowsClick(bInCinematic, GetWorld()->GetRealTimeSeconds(), CinematicEndsAt))
			{
				Flagship->HelmAim = CursorToPlane();
			}
			if (HUD)
			{
				HUD->SetThrottle(Flagship->HelmThrottle);
			}
		}
	}
}

FVector AAetheriaTacticalController::CursorToPlane() const
{
	FVector Origin, Direction;
	if (!DeprojectMousePositionToWorld(Origin, Direction) || FMath::IsNearlyZero(Direction.Z))
	{
		return FVector::ZeroVector;
	}

	return FMath::LinePlaneIntersection(Origin, Origin + Direction * 1000000.0f, FVector::ZeroVector, FVector::UpVector);
}

AAetheriaShipBase* AAetheriaTacticalController::ShipUnderCursor() const
{
	FHitResult Hit;
	if (GetHitResultUnderCursor(ECC_Visibility, false, Hit))
	{
		AAetheriaShipBase* Ship = Cast<AAetheriaShipBase>(Hit.GetActor());
		if (Ship && Ship->IsAlive())
		{
			return Ship;
		}
	}
	return nullptr;
}

void AAetheriaTacticalController::SetTacPause(bool bPaused)
{
	if (bPaused && bInCinematic)
	{
		EndCinematic();
	}
	// a pause is always planned from the command view; resuming goes back to the helm if the Captain had it
	if (bPaused && bAtHelm)
	{
		bResumeAtHelm = true;
		SetHelm(false);
	}
	bTacPaused = bPaused;
	UGameplayStatics::SetGamePaused(this, bPaused);

	if (HUD)
	{
		HUD->SetPausedBanner(bPaused);
	}
	if (!bPaused)
	{
		ExecuteQueued();
		if (bResumeAtHelm)
		{
			bResumeAtHelm = false;
			SetHelm(true);
		}
	}
}

void AAetheriaTacticalController::ExecuteQueued()
{
	if (bBeamQueued)
	{
		bBeamQueued = false;
		if (Flagship)
		{
			Flagship->FireBeam(QueuedBeamTarget);
			Flagship->HidePreview();
		}
	}

	if (bSurgeQueued)
	{
		bSurgeQueued = false;
		if (Manager)
		{
			Manager->StartSurge();
		}
	}
}

void AAetheriaTacticalController::Log(E_Speaker Speaker, const FString& Text)
{
	if (HUD)
	{
		HUD->Log(Speaker, FText::FromString(Text));
	}
}

void AAetheriaTacticalController::SelectShips(const TArray<AAetheriaShipBase*>& Ships)
{
	for (AAetheriaShipBase* Ship : Selected)
	{
		if (Ship)
		{
			Ship->SetSelected(false);
		}
	}

	Selected.Reset();
	for (AAetheriaShipBase* Ship : Ships)
	{
		if (Ship && Ship->IsAlive() && Ship->Faction == E_Faction::Player)
		{
			Selected.AddUnique(Ship);
			Ship->SetSelected(true);
		}
	}
}

void AAetheriaTacticalController::PruneSelection()
{
	Selected.RemoveAll([](const AAetheriaShipBase* Ship) { return !Ship || !Ship->IsAlive(); });
}

void AAetheriaTacticalController::OnTogglePause()
{
	SetTacPause(!bTacPaused);
	Log(E_Speaker::VexAI, bTacPaused ? TEXT("Tactical pause. Fleet awaiting orders.") : TEXT("Resuming. Orders executing."));
}

void AAetheriaTacticalController::OnSelect()
{
	if (bAtHelm)
	{
		return; // at the helm the left button is the trigger
	}
	if (AetheriaTactical::SwallowsClick(bInCinematic, GetWorld()->GetRealTimeSeconds(), CinematicEndsAt))
	{
		if (bInCinematic)
		{
			EndCinematic(); // the click hands the view back; it is not an order aimed through the cinematic camera
		}
		return;
	}
	if (bAimingBeam)
	{
		AAetheriaShipBase* Target = ShipUnderCursor();
		const FVector Point = (Target && Flagship && Flagship->IsHostileTo(Target)) ? Target->GetActorLocation() : CursorToPlane();

		bAimingBeam = false;
		if (HUD)
		{
			HUD->SetAimBanner(false);
		}
		if (!Flagship)
		{
			return;
		}

		if (bTacPaused)
		{
			bBeamQueued = true;
			QueuedBeamTarget = Point;
			Flagship->ShowPreview(Point);
			Log(E_Speaker::TalaVane, TEXT("Firing solution locked. Prismatic Stellar Beam will discharge on resume."));
		}
		else
		{
			Flagship->HidePreview();
			Flagship->FireBeam(Point);
		}
		return;
	}

	AAetheriaShipBase* Ship = ShipUnderCursor();
	if (Ship && Ship->Faction == E_Faction::Player)
	{
		const bool bAdd = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		TArray<AAetheriaShipBase*> NewSelection;
		if (bAdd)
		{
			for (AAetheriaShipBase* Existing : Selected)
			{
				NewSelection.Add(Existing);
			}
		}
		NewSelection.Add(Ship);
		SelectShips(NewSelection);
	}
	else
	{
		SelectShips({});
	}
}

void AAetheriaTacticalController::OnCommand()
{
	if (bAtHelm)
	{
		return;
	}
	if (AetheriaTactical::SwallowsClick(bInCinematic, GetWorld()->GetRealTimeSeconds(), CinematicEndsAt))
	{
		if (bInCinematic)
		{
			EndCinematic();
		}
		return;
	}
	PruneSelection();
	if (Selected.Num() == 0)
	{
		return;
	}

	// an order to the flagship while paused from the helm is the Captain's choice: keep it, and stay in command view
	const bool bFlagshipOrdered = Flagship && Selected.Contains(Flagship);
	if (bResumeAtHelm && !AetheriaTactical::ResumeAtHelm(bResumeAtHelm, bFlagshipOrdered))
	{
		bResumeAtHelm = false;
		Log(E_Speaker::VexAI, TEXT("Flagship orders received. Command view retained on resume."));
	}

	AAetheriaShipBase* Target = ShipUnderCursor();
	if (Target && Target->Faction != E_Faction::Player)
	{
		for (AAetheriaShipBase* Ship : Selected)
		{
			Ship->IssueAttack(Target);
		}
		Log(E_Speaker::TalaVane, FString::Printf(TEXT("Engaging %s."), *Target->DisplayName.ToString()));
		return;
	}

	const FVector Dest = CursorToPlane();

	FVector Average = FVector::ZeroVector;
	for (const AAetheriaShipBase* Ship : Selected)
	{
		Average += Ship->GetActorLocation();
	}
	Average /= Selected.Num();

	// spread the group across the line of advance
	FVector Right = FVector::CrossProduct((Dest - Average).GetSafeNormal2D(), FVector::UpVector);
	if (Right.IsNearlyZero())
	{
		Right = FVector::RightVector;
	}

	const float Centre = (Selected.Num() - 1) * 0.5f;
	for (int32 Index = 0; Index < Selected.Num(); ++Index)
	{
		Selected[Index]->IssueMove(Dest + Right * ((Index - Centre) * FormationSpacing));
	}

	if (UClass* MarkerClass = MoveMarkerClass.LoadSynchronous())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<AAetheriaMoveMarker>(MarkerClass, FTransform(Dest), Params);
	}
}

void AAetheriaTacticalController::OnAimBeam()
{
	if (!Flagship || !Flagship->IsAlive())
	{
		return;
	}

	// at the helm there is no aiming mode: the beam goes where the crosshair is
	if (bAtHelm)
	{
		if (Flagship->CanFireBeam())
		{
			Flagship->FireBeam(Flagship->HelmAim);
		}
		else
		{
			Log(E_Speaker::TalaVane, TEXT("Beam not ready, Captain."));
		}
		return;
	}

	if (Flagship->CanFireBeam() && !bBeamQueued)
	{
		bAimingBeam = true;
		if (HUD)
		{
			HUD->SetAimBanner(true);
		}
		Log(E_Speaker::TalaVane, TEXT("Designate beam vector. Left-click to confirm."));
	}
	else
	{
		const int32 Seconds = FMath::CeilToInt(Flagship->GetBeamCooldownRemaining());
		Log(E_Speaker::JaxMercer, Flagship->bBeamCharging || bBeamQueued
			? FString(TEXT("Prismatic array is already committed, Captain."))
			: FString::Printf(TEXT("Prismatic array recharging. %d seconds."), Seconds));
	}
}

void AAetheriaTacticalController::OnChronoSurge()
{
	const UAetheriaGameInstance* GI = Cast<UAetheriaGameInstance>(GetGameInstance());
	if (!GI || GI->ChronoCharge < 30.0f || (Manager && Manager->bSurgeActive) || bSurgeQueued)
	{
		Log(E_Speaker::JaxMercer, TEXT("Insufficient Chrono charge, Captain."));
		return;
	}

	if (bTacPaused)
	{
		bSurgeQueued = true;
		Log(E_Speaker::JaxMercer, TEXT("Chrono-Core primed. Surge will engage on resume."));
	}
	else if (Manager)
	{
		Manager->StartSurge();
	}
}

void AAetheriaTacticalController::OnGroup1()
{
	if (bAtHelm)
	{
		return;
	}
	SelectShips({ Flagship.Get() });
}

void AAetheriaTacticalController::OnGroup2()
{
	if (bAtHelm)
	{
		return;
	}
	SelectShips({ Squadron1.Get() });
}

void AAetheriaTacticalController::OnGroup3()
{
	if (bAtHelm)
	{
		return;
	}
	SelectShips({ Squadron2.Get() });
}

void AAetheriaTacticalController::OnCameraPan(const FInputActionValue& Value)
{
	if (bAtHelm)
	{
		return; // W/S and A/D are throttle and rudder at the helm
	}
	if (AAetheriaCommandPawn* CommandPawn = Cast<AAetheriaCommandPawn>(GetPawn()))
	{
		CommandPawn->Pan(Value.Get<FVector2D>());
	}
}

void AAetheriaTacticalController::OnZoom(const FInputActionValue& Value)
{
	if (AAetheriaCommandPawn* CommandPawn = Cast<AAetheriaCommandPawn>(GetPawn()))
	{
		CommandPawn->Zoom(Value.Get<float>());
	}
}

// ---- Helm and cinematic moments (stubs until Task 3/5) ----
void AAetheriaTacticalController::SetHelm(bool bNewAtHelm)
{
	if (bNewAtHelm && (!Flagship || !Flagship->IsAlive()))
	{
		return;
	}
	if (bNewAtHelm == bAtHelm)
	{
		return;
	}
	bAtHelm = bNewAtHelm;

	if (Flagship)
	{
		Flagship->bHelmControlled = bNewAtHelm;
		Flagship->bHelmFiring = false;
		Flagship->HelmTurn = 0.0f;
		if (bNewAtHelm)
		{
			Flagship->HelmAim = Flagship->GetActorLocation() + Flagship->GetActorForwardVector() * Flagship->WeaponRange;
			// its last orders would take over again when the Captain lets go of the helm
			Flagship->bHasMoveOrder = false;
			Flagship->AttackTarget = nullptr;
		}
		// the throttle setting is kept, so a pause at full ahead resumes at full ahead
	}
	if (bAimingBeam)
	{
		bAimingBeam = false;
		if (HUD)
		{
			HUD->SetAimBanner(false);
		}
		if (Flagship)
		{
			Flagship->HidePreview();
		}
	}
	if (AAetheriaCommandPawn* CommandPawn = Cast<AAetheriaCommandPawn>(GetPawn()))
	{
		CommandPawn->SetHelmTarget(bNewAtHelm ? Flagship.Get() : nullptr);
	}
	if (HUD)
	{
		HUD->SetHelmMode(bNewAtHelm);
	}
	CurrentMouseCursor = bNewAtHelm ? EMouseCursor::Crosshairs : EMouseCursor::Default;
	Log(E_Speaker::VexAI, bNewAtHelm ? TEXT("Helm transferred. The Dreadnought answers to you, Captain.") : TEXT("Command view. The fleet awaits your orders."));
}
bool AAetheriaTacticalController::CanPlayCinematic(double RealNow) const
{
	if (bTacPaused || bInCinematic || (Manager && Manager->bBattleOver))
	{
		return false;
	}
	if (RealNow - LastCinematicRealTime < CinematicCooldown)
	{
		return false;
	}
	const UAetheriaGameInstance* GI = Cast<UAetheriaGameInstance>(GetGameInstance());
	return !GI || GI->CinematicCamerasEnabled();
}

void AAetheriaTacticalController::PlayCinematic(AActor* Focus)
{
	UWorld* World = GetWorld();
	if (!IsValid(Focus) || !World)
	{
		return;
	}
	const double Now = World->GetRealTimeSeconds();
	if (!CanPlayCinematic(Now))
	{
		return;
	}
	LastCinematicRealTime = Now;
	CinematicEndsAt = Now + CinematicSeconds;
	CinematicFocus = Focus;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector At = Focus->GetActorLocation() + FRotator(-14.0f, float(Now * 37.0), 0.0f).Vector() * -2500.0f;
	ACameraActor* Camera = World->SpawnActor<ACameraActor>(At, (Focus->GetActorLocation() - At).Rotation(), Params);
	if (!Camera)
	{
		return;
	}
	Camera->GetCameraComponent()->SetFieldOfView(50.0f);
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	CinematicCamera = Camera;
	bInCinematic = true;
	if (PlayerCameraManager)
	{
		SetViewTargetWithBlend(Camera, 0.3f);
	}
	UGameplayStatics::SetGlobalTimeDilation(this, CinematicDilation);
}

void AAetheriaTacticalController::EndCinematic()
{
	// always restores, whatever ended it
	UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
	if (bInCinematic)
	{
		if (UWorld* World = GetWorld())
		{
			CinematicEndsAt = World->GetRealTimeSeconds();   // clicks are held for the blend back from here
		}
		// with no pawn there is nothing to hand the view back to (pointing it at the controller itself recurses
		// through ClientSetViewTarget and overflows the stack); the camera actor is still destroyed below
		if (PlayerCameraManager && GetPawn())
		{
			SetViewTargetWithBlend(GetPawn(), float(AetheriaTactical::CinematicBlendBack));
		}
	}
	bInCinematic = false;
	CinematicFocus = nullptr;
	if (IsValid(CinematicCamera))
	{
		CinematicCamera->Destroy();
	}
	CinematicCamera = nullptr;
}
void AAetheriaTacticalController::OnTakeHelm()
{
	if (bTacPaused)
	{
		// planning stays in the command view; the helm is taken (or given up) when the pause ends
		bResumeAtHelm = !bResumeAtHelm && Flagship && Flagship->IsAlive();
		Log(E_Speaker::VexAI, bResumeAtHelm ? TEXT("You will take the helm on resume, Captain.") : TEXT("Command view on resume."));
		return;
	}
	SetHelm(!bAtHelm);
}

void AAetheriaTacticalController::OnThrottle(const FInputActionValue& Value)
{
	// three settings: all stop, half ahead, full ahead
	if (bAtHelm && Flagship)
	{
		const float Step = Value.Get<float>() >= 0.0f ? 0.5f : -0.5f;
		Flagship->HelmThrottle = FMath::Clamp(Flagship->HelmThrottle + Step, 0.0f, 1.0f);
	}
}

void AAetheriaTacticalController::OnTurn(const FInputActionValue& Value)
{
	if (bAtHelm && Flagship)
	{
		Flagship->HelmTurn = FMath::Clamp(Value.Get<float>(), -1.0f, 1.0f);
	}
}

void AAetheriaTacticalController::OnFirePressed()
{
	if (bAtHelm && Flagship)
	{
		Flagship->bHelmFiring = true;
	}
}

void AAetheriaTacticalController::OnFireReleased()
{
	if (Flagship)
	{
		Flagship->bHelmFiring = false;
	}
}
void AAetheriaTacticalController::OnAnyKeyDuringCinematic()
{
	if (bInCinematic)
	{
		EndCinematic();
	}
}

void AAetheriaTacticalController::HandleCinematicEvent(AActor* Focus)
{
	PlayCinematic(Focus);
}
