// Copyright Epic Games, Inc. All Rights Reserved.

#include "AetheriaSurfaceController.h"
#include "AetheriaCaptainCharacter.h"
#include "AetheriaHealthComponent.h"
#include "AetheriaMissionDirector.h"
#include "AetheriaScanTargetComponent.h"
#include "AetheriaSurfaceHUD.h"
#include "AetheriaTitle.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"

namespace AetheriaSurfaceInput
{
	/** A Blueprint child may set these; otherwise the project's assets are found by path */
	template <typename T>
	T* Resolve(const TSoftObjectPtr<T>& Soft, const TCHAR* Name)
	{
		if (!Soft.IsNull())
		{
			return Soft.LoadSynchronous();
		}
		const FString Path = FString::Printf(TEXT("/Game/Aetheria/Input/%s.%s"), Name, Name);
		return LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

AAetheriaSurfaceController::AAetheriaSurfaceController()
{
	bShowMouseCursor = false;
}

UAetheriaSurfaceHUD* AAetheriaSurfaceController::GetSurfaceHUD() const
{
	return HUD;
}

void AAetheriaSurfaceController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (UInputMappingContext* Context = AetheriaSurfaceInput::Resolve(MappingContext, TEXT("IMC_Surface")))
		{
			Input->AddMappingContext(Context, 1);
			AddedContext = Context;
		}
	}
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;

	UClass* Class = HUDClass.IsNull() ? nullptr : HUDClass.LoadSynchronous();
	if (!Class)
	{
		Class = LoadClass<UAetheriaSurfaceHUD>(nullptr, TEXT("/Game/Aetheria/UI/WBP_SurfaceHUD.WBP_SurfaceHUD_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	HUD = CreateWidget<UAetheriaSurfaceHUD>(this, Class ? Class : UAetheriaSurfaceHUD::StaticClass());
	if (HUD)
	{
		HUD->AddToViewport();
		if (AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this))
		{
			Director->OnComm.AddUniqueDynamic(HUD, &UAetheriaSurfaceHUD::ShowComm);
		}
	}
}

void AAetheriaSurfaceController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AddedContext)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Input->RemoveMappingContext(AddedContext);
		}
		AddedContext = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AAetheriaSurfaceController::SetupInputComponent()
{
	Super::SetupInputComponent();
	using namespace AetheriaSurfaceInput;
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		return;
	}
	if (UInputAction* A = Resolve(MoveAction, TEXT("IA_Move"))) Input->BindAction(A, ETriggerEvent::Triggered, this, &AAetheriaSurfaceController::HandleMove);
	if (UInputAction* A = Resolve(LookAction, TEXT("IA_Look"))) Input->BindAction(A, ETriggerEvent::Triggered, this, &AAetheriaSurfaceController::HandleLook);
	if (UInputAction* A = Resolve(JumpAction, TEXT("IA_Jump")))
	{
		Input->BindAction(A, ETriggerEvent::Started, this, &AAetheriaSurfaceController::HandleJump);
		Input->BindAction(A, ETriggerEvent::Completed, this, &AAetheriaSurfaceController::HandleStopJump);
	}
	if (UInputAction* A = Resolve(SprintAction, TEXT("IA_Sprint")))
	{
		Input->BindAction(A, ETriggerEvent::Started, this, &AAetheriaSurfaceController::HandleSprint);
		Input->BindAction(A, ETriggerEvent::Completed, this, &AAetheriaSurfaceController::HandleSprint);
	}
	if (UInputAction* A = Resolve(ScanAction, TEXT("IA_Scan"))) Input->BindAction(A, ETriggerEvent::Started, this, &AAetheriaSurfaceController::HandleScan);
	if (UInputAction* A = Resolve(FireAction, TEXT("IA_Fire"))) Input->BindAction(A, ETriggerEvent::Triggered, this, &AAetheriaSurfaceController::HandleFire);
	if (UInputAction* A = Resolve(AimAction, TEXT("IA_Aim")))
	{
		Input->BindAction(A, ETriggerEvent::Started, this, &AAetheriaSurfaceController::HandleAim);
		Input->BindAction(A, ETriggerEvent::Completed, this, &AAetheriaSurfaceController::HandleAim);
	}
	if (UInputAction* A = Resolve(LogAction, TEXT("IA_Log"))) Input->BindAction(A, ETriggerEvent::Started, this, &AAetheriaSurfaceController::HandleLog);
	if (UInputAction* A = Resolve(PauseAction, TEXT("IA_Pause"))) Input->BindAction(A, ETriggerEvent::Started, this, &AAetheriaSurfaceController::HandlePause);
}

void AAetheriaSurfaceController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	// the settings menu closed itself (Back): resume
	if (IsPaused())
	{
		TArray<UUserWidget*> Open;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Open, UAetheriaSettingsMenu::StaticClass(), true);
		if (Open.IsEmpty())
		{
			SetPause(false);
			SetInputMode(FInputModeGameOnly());
			bShowMouseCursor = false;
		}
		return;
	}

	AAetheriaCaptainCharacter* Captain = Cast<AAetheriaCaptainCharacter>(GetPawn());
	if (!HUD || !Captain)
	{
		return;
	}
	HUD->SetHealth(Captain->Health ? Captain->Health->GetHealth() / FMath::Max(Captain->Health->MaxHealth, 1.0f) : 1.0f);

	if (const UAetheriaScanTargetComponent* Target = Captain->FindScanTarget())
	{
		HUD->ShowScanPrompt(FText::Format(NSLOCTEXT("Aetheria", "ScanPrompt", "[E]  Scan: {0}"), Target->Title));
	}
	else if (Captain->FindInteractable())
	{
		HUD->ShowScanPrompt(NSLOCTEXT("Aetheria", "InteractPrompt", "[E]  Interact"));
	}
	else
	{
		HUD->HideScanPrompt();
	}

	if (const AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this))
	{
		HUD->SetObjective(Director->GetObjective());
	}
}

void AAetheriaSurfaceController::HandleMove(const FInputActionValue& Value)
{
	APawn* Captain = GetPawn();
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Captain || Axis.IsNearlyZero())
	{
		return;
	}
	const FRotator Yaw(0.0f, GetControlRotation().Yaw, 0.0f);
	Captain->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	Captain->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void AAetheriaSurfaceController::HandleLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddYawInput(Axis.X);
	AddPitchInput(Axis.Y);
}

void AAetheriaSurfaceController::HandleJump()
{
	if (ACharacter* Captain = Cast<ACharacter>(GetPawn()))
	{
		Captain->Jump();
	}
}

void AAetheriaSurfaceController::HandleStopJump()
{
	if (ACharacter* Captain = Cast<ACharacter>(GetPawn()))
	{
		Captain->StopJumping();
	}
}

void AAetheriaSurfaceController::HandleSprint(const FInputActionValue& Value)
{
	if (AAetheriaCaptainCharacter* Captain = Cast<AAetheriaCaptainCharacter>(GetPawn()))
	{
		Captain->SetSprinting(Value.Get<bool>());
	}
}

void AAetheriaSurfaceController::HandleScan()
{
	if (AAetheriaCaptainCharacter* Captain = Cast<AAetheriaCaptainCharacter>(GetPawn()))
	{
		Captain->TryScanOrInteract();
	}
}

void AAetheriaSurfaceController::HandleFire()
{
	if (AAetheriaCaptainCharacter* Captain = Cast<AAetheriaCaptainCharacter>(GetPawn()))
	{
		Captain->Fire();
	}
}

void AAetheriaSurfaceController::HandleAim(const FInputActionValue& Value)
{
	const bool bAim = Value.Get<bool>();
	if (AAetheriaCaptainCharacter* Captain = Cast<AAetheriaCaptainCharacter>(GetPawn()))
	{
		Captain->SetAiming(bAim);
	}
	if (HUD)
	{
		HUD->SetAiming(bAim);
	}
}

void AAetheriaSurfaceController::HandleLog()
{
	if (HUD)
	{
		const AAetheriaMissionDirector* Director = AAetheriaMissionDirector::Find(this);
		HUD->ToggleLog(Director ? Director->GetMissionLog() : TArray<FName>());
	}
}

void AAetheriaSurfaceController::HandlePause()
{
	UClass* Class = LoadClass<UAetheriaSettingsMenu>(nullptr, TEXT("/Game/Aetheria/UI/WBP_SettingsMenu.WBP_SettingsMenu_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UAetheriaSettingsMenu* Settings = CreateWidget<UAetheriaSettingsMenu>(this, Class ? Class : UAetheriaSettingsMenu::StaticClass());
	if (!Settings)
	{
		return;
	}
	Settings->AddToViewport(10);
	SetPause(true);
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetWidgetToFocus(Settings->TakeWidget());
	SetInputMode(Mode);
	bShowMouseCursor = true;
}
