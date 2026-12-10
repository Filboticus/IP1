// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Blueprint/UserWidget.h"
#include "IP1/Character/IP1Character.h"
#include "UObject/ConstructorHelpers.h"
#include "IP1/UI/IP1DeploymentWidget.h"
#include "IP1/UI/IP1InfantryMovementDebugWidget.h"
#include "IP1/GameModes/IP1GameMode.h"
#include "IP1PlayerState.h"

AIP1PlayerController::AIP1PlayerController()
{
	static ConstructorHelpers::FClassFinder<UUserWidget> DeathScreenWidgetBPClass(
		TEXT("/Game/UI/Deployment/WBP_DeathScreen"));
	DeathScreenWidgetClass = DeathScreenWidgetBPClass.Class;

	static ConstructorHelpers::FClassFinder<UUserWidget>
	HUDWidgetBPClass(TEXT("/Game/UI/WBP_IP1HUD"));
	
	if (HUDWidgetBPClass.Succeeded())
	{
		HUDWidgetClass = HUDWidgetBPClass.Class;
	}
	else
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Failed to find WBP_IP1HUD!")
		);
	}
	
	static ConstructorHelpers::FClassFinder<UUserWidget>
	TeamSelectionWidgetBPClass(TEXT("/Game/UI/WBP_IP1TeamSelection"));
	
	if (TeamSelectionWidgetBPClass.Succeeded())
	{
		TeamSelectionWidgetClass = TeamSelectionWidgetBPClass.Class;
	}
	else
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Failed to find WBP_IP1TeamSelection!")
		);
	}
}

void AIP1PlayerController::ToggleInfantryMovementDebug()
{
#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)
	if (!IsLocalController())
	{
		return;
	}

	if (InfantryMovementDebugWidget)
	{
		InfantryMovementDebugWidget->RemoveFromParent();
		InfantryMovementDebugWidget = nullptr;
		return;
	}

	InfantryMovementDebugWidget = CreateWidget<UIP1InfantryMovementDebugWidget>(this);
	if (InfantryMovementDebugWidget)
	{
		InfantryMovementDebugWidget->SetPositionInViewport(FVector2D(-24.0, 24.0), false);
		InfantryMovementDebugWidget->SetAnchorsInViewport(FAnchors(1.0f, 0.0f));
		InfantryMovementDebugWidget->SetAlignmentInViewport(FVector2D(1.0, 0.0));
		if (!InfantryMovementDebugWidget->AddToPlayerScreen(100))
		{
			InfantryMovementDebugWidget = nullptr;
		}
	}
#endif
}

void AIP1PlayerController::Client_ShowTeamSelection_Implementation()
{
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("ShowTeamSelection. Showing UI.")
	);
	
	ShowTeamSelection();
}


void AIP1PlayerController::Server_RequestTeamSelection_Implementation(EIP1Team TeamID)
{
	AIP1GameMode* GM = GetWorld()->GetAuthGameMode<AIP1GameMode>();
	
	if (!GM)
	{
		return;
	}
	
	GM->HandleTeamSelection(this, TeamID);
}

void AIP1PlayerController::Client_TeamSelectionComplete_Implementation()
{
	UE_LOG(LogTemp, Warning, TEXT("Team selection completed. Closing UI."));

	// Close the existing team selection UI.
	HideTeamSelection();
	
	// Open the deployment UI.
	ShowDeploymentScreen();
}

void AIP1PlayerController::Client_ShowDeploymentScreen_Implementation()
{
	ShowDeploymentScreen();
}

void AIP1PlayerController::Client_DeploymentScreenComplete_Implementation()
{
	// Close the existing deployment screen UI.
	HideDeploymentScreen();
}

void AIP1PlayerController::SelectAllies()
{
	Server_RequestTeamSelection(EIP1Team::Allies);
}

void AIP1PlayerController::SelectAxis()
{
	Server_RequestTeamSelection(EIP1Team::Axis);
}

void AIP1PlayerController::RequestRoleSelection(EIP1Role RequestedRole)
{
	if (!IsLocalController())
	{
		return;
	}

	ServerRequestRoleSelection(RequestedRole);
}

void AIP1PlayerController::RequestSpawnPointSelection(int32 RequestedSpawnPointID)
{
	if (!IsLocalController())
	{
		return;
	}
	
	ServerRequestSpawnPointSelection(RequestedSpawnPointID);
}

void AIP1PlayerController::ServerRequestSpawnPointSelection_Implementation(int32 RequestedSpawnPointID)
{
	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][PlayerController] ServerRequestSpawnPointSelection: ID=%d."),
		RequestedSpawnPointID);

	AIP1GameMode* GM = GetWorld()->GetAuthGameMode<AIP1GameMode>();

	if (!IsValid(GM))
	{
		return;
	}

	GM->HandleSpawnPointSelection(this, RequestedSpawnPointID);
}

void AIP1PlayerController::ServerRequestRoleSelection_Implementation(EIP1Role RequestedRole)
{
	if (RequestedRole == EIP1Role::None)
	{
		return;
	}
	
	AIP1GameMode* GM = GetWorld()->GetAuthGameMode<AIP1GameMode>();

	if (!GM)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("IP1Player Controller -> ServerRequestRoleSelection RPC: RequestedRole = %s"), 
		*StaticEnum<EIP1Role>()->GetNameStringByValue(static_cast<int64>(RequestedRole)));
	
	GM->HandleRoleSelection(this, RequestedRole);
}

void AIP1PlayerController::ClientRoleSelectionRejected_Implementation()
{
	UE_LOG(LogTemp, Warning,
		TEXT("PlayerController: Role selection rejected by server."));
	
	// Show an error in the selection UI.
	
	// Later, you can expand this function to notify WBP_RolePanel 
	// so the UI can display a message such as "Role unavailable" 
	// or "Role limit reached."
}

void AIP1PlayerController::RequestJoinSquad(int32 SquadID)
{
	if (SquadID == INDEX_NONE)
	{
		return;
	}
	
	if (HasAuthority())
	{
		ServerRequestJoinSquad_Implementation(SquadID);
	}
	else
	{
		ServerRequestJoinSquad(SquadID);
	}
}

void AIP1PlayerController::RequestCreateSquad()
{
	if (IsLocalController())
	{
		ServerRequestCreateSquad();
	}
}

void AIP1PlayerController::ServerRequestCreateSquad_Implementation()
{
	AIP1GameMode* GM = GetWorld()->GetAuthGameMode<AIP1GameMode>();
	
	if (!IsValid(GM))
	{
		return;
	}
	
	GM->HandleCreateSquad(this);
}

void AIP1PlayerController::ServerRequestJoinSquad_Implementation(int32 SquadID)
{
	if (SquadID == INDEX_NONE)
	{
		return;
	}
	
	AIP1GameMode* GM = GetWorld() ?GetWorld()->GetAuthGameMode<AIP1GameMode>() : nullptr;
	
	if (!IsValid(GM))
	{
		return;
	}
	
	GM->HandleJoinSquad(this, SquadID);
}

void AIP1PlayerController::ClientSpawnPointSelectionRejected_Implementation()
{
	UE_LOG(LogTemp, Warning,
		TEXT("[CLIENT][PlayerController] Spawn point selection rejected."));

	BP_OnSpawnPointSelectionRejected();
}

void AIP1PlayerController::ClientDeploymentSucceeded_Implementation()
{
	if (!IsLocalController())
	{
		return;
	}

	const AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>();
	if (CurrentPlayerState && !CurrentPlayerState->IsAlive())
	{
		// The replicated Alive transition will close deployment.
		return;
	}

	UE_LOG(LogTemp, Log,
		TEXT("[LOCAL][PlayerController] Deployment succeeded."));

	HideDeploymentScreen();

	FInputModeGameOnly InputMode;

	SetInputMode(InputMode);

	SetShowMouseCursor(false);
}

void AIP1PlayerController::BeginPlay()
{
	Super::BeginPlay();

	// get the enhanced input subsystem
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		// add the mapping context so we get controls
		Subsystem->AddMappingContext(InputMappingContext, 0);
	}

	if (!IsLocalController())
	{
		return;
	}
	
	if (!HUDWidgetClass)
	{
		UE_LOG(LogTemp,
			Warning,
			TEXT("HUDWidgetClass is not assigned."));
	}
	else
	{
		HUDWidget = CreateWidget<UUserWidget>(this, HUDWidgetClass);
	}

	if (HUDWidget)
	{
		HUDWidget->AddToViewport();
		
		HUDWidget->SetVisibility(ESlateVisibility::Hidden);
	}

	RefreshLifeStateBinding();
}

void AIP1PlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (InfantryMovementDebugWidget)
	{
		InfantryMovementDebugWidget->RemoveFromParent();
		InfantryMovementDebugWidget = nullptr;
	}

	if (AIP1PlayerState* BoundState = BoundLifeStatePlayerState.Get())
	{
		BoundState->OnLifeStateChanged.RemoveDynamic(this, &AIP1PlayerController::HandleLifeStateChanged);
	}
	BoundLifeStatePlayerState.Reset();

	if (DeathScreenWidget)
	{
		DeathScreenWidget->RemoveFromParent();
		DeathScreenWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AIP1PlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	if (HasActorBegunPlay())
	{
		RefreshLifeStateBinding();
	}
}

void AIP1PlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (InPawn && GetPawn() == InPawn && InPawn->IsA<AIP1Character>())
	{
		if (AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>())
		{
			CurrentPlayerState->SetLifeState(EIP1PlayerLifeState::Alive);
		}
	}
}

void AIP1PlayerController::RefreshLifeStateBinding()
{
	if (!IsLocalController())
	{
		return;
	}

	if (AIP1PlayerState* BoundState = BoundLifeStatePlayerState.Get())
	{
		BoundState->OnLifeStateChanged.RemoveDynamic(this, &AIP1PlayerController::HandleLifeStateChanged);
	}

	AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>();
	BoundLifeStatePlayerState = CurrentPlayerState;
	if (CurrentPlayerState)
	{
		CurrentPlayerState->OnLifeStateChanged.AddUniqueDynamic(this, &AIP1PlayerController::HandleLifeStateChanged);
		HandleLifeStateChanged(CurrentPlayerState->GetLifeState());
	}
}

void AIP1PlayerController::HandleLifeStateChanged(EIP1PlayerLifeState NewLifeState)
{
	if (NewLifeState != EIP1PlayerLifeState::Downed)
	{
		HideDeathScreen();
	}

	if (NewLifeState == EIP1PlayerLifeState::AwaitingDeployment)
	{
		if (IsValid(HUDWidget))
		{
			HUDWidget->SetVisibility(ESlateVisibility::Collapsed);
		}

		// Players without a team enter deployment through the team selection flow.
		const AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>();
		if (CurrentPlayerState && CurrentPlayerState->GetTeam() != EIP1Team::None &&
			!IsValid(TeamSelectionWidget))
		{
			ShowDeploymentScreen();
		}
		return;
	}

	if (IsValid(DeploymentWidget))
	{
		HideDeploymentScreen();
	}

	if (IsValid(HUDWidget))
	{
		HUDWidget->SetVisibility(NewLifeState == EIP1PlayerLifeState::Alive
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (NewLifeState == EIP1PlayerLifeState::Downed)
	{
		ShowDeathScreen();
	}
}

void AIP1PlayerController::ShowDeathScreen()
{
	if (!DeathScreenWidgetClass || IsValid(DeathScreenWidget))
	{
		return;
	}

	DeathScreenWidget = CreateWidget<UUserWidget>(this, DeathScreenWidgetClass);
	if (DeathScreenWidget)
	{
		DeathScreenWidget->AddToPlayerScreen(100);
	}
}

void AIP1PlayerController::HideDeathScreen()
{
	if (IsValid(DeathScreenWidget))
	{
		DeathScreenWidget->RemoveFromParent();
		DeathScreenWidget = nullptr;
	}
}

void AIP1PlayerController::ShowTeamSelection()
{
	if (!IsLocalController())
	{
		return;
	}
	
	// Hide the HUD while team selection is active.
	if (HUDWidget)
	{
		HUDWidget->SetVisibility(ESlateVisibility::Hidden);
	}
	
	if (!TeamSelectionWidgetClass)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("TeamSelectionWidgetClass is not assigned."));
		
		return;
	}
	
	if (!TeamSelectionWidget)
	{
		TeamSelectionWidget = CreateWidget<UUserWidget>(this, TeamSelectionWidgetClass);
	}
	
	if (TeamSelectionWidget)
	{
		TeamSelectionWidget->AddToViewport();
		
		bShowMouseCursor = true;
		
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TeamSelectionWidget->TakeWidget());
		
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		
		SetInputMode(InputMode);
	}
}

void AIP1PlayerController::HideTeamSelection()
{
	if (!IsLocalController())
	{
		return;
	}
	
	// Remove team selection widget. 
	if (IsValid(TeamSelectionWidget))
	{
		TeamSelectionWidget->RemoveFromParent();
		TeamSelectionWidget = nullptr;
	}
	
	// Show the HUD again after team selection.
	if (HUDWidget)
	{
		HUDWidget->SetVisibility(ESlateVisibility::Visible);
	}
	
	// Restore gameplay input.
	bShowMouseCursor = false;
	
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Team selection closed. Game input restored.")
	);
}

void AIP1PlayerController::ShowDeploymentScreen()
{
	// UI should only be created on the owning client.
	if (!IsLocalController())
	{
		return;
	}
	
	// Hide the gameplay HUD
	if (IsValid(HUDWidget))
	{
		HUDWidget->SetVisibility(
			ESlateVisibility::Collapsed
		);
	}

	if (!DeploymentWidgetClass)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("DeploymentWidgetClass is not assigned!"));
		return;
	}

	// Create the widget only once.
	if (!IsValid(DeploymentWidget))
	{
		DeploymentWidget =
			CreateWidget<UIP1DeploymentWidget>(
				this,
				DeploymentWidgetClass
			);
	}

	if (!IsValid(DeploymentWidget))
	{
		UE_LOG(LogTemp, Error,
			TEXT("Failed to create deployment widget."));
		return;
	}

	// Prevent adding duplicate widgets.
	if (!DeploymentWidget->IsInViewport())
	{
		DeploymentWidget->AddToViewport(100);
	}

	DeploymentWidget->SetVisibility(
		ESlateVisibility::Visible
	);

	DeploymentWidget->RefreshDeploymentUI();

	// Allow mouse interaction with the UI.
	FInputModeUIOnly InputMode;

	InputMode.SetWidgetToFocus(
		DeploymentWidget->TakeWidget()
	);

	InputMode.SetLockMouseToViewportBehavior(
		EMouseLockMode::DoNotLock
	);

	SetInputMode(InputMode);

	bShowMouseCursor = true;

	UE_LOG(LogTemp, Log,
		TEXT("Deployment screen opened."));
	
	UE_LOG(LogTemp, Warning,
	TEXT("[DEPLOY] Widget=%s | InViewport=%d | Visibility=%d | Local=%d"),
	*GetNameSafe(DeploymentWidget),
	IsValid(DeploymentWidget) ? DeploymentWidget->IsInViewport() : 0,
	IsValid(DeploymentWidget) ? static_cast<int32>(DeploymentWidget->GetVisibility()) : -1,
	IsLocalController());
	
	UE_LOG(LogTemp, Warning,
	TEXT("[DEPLOY] WidgetClass=%s"),
	*GetNameSafe(DeploymentWidgetClass.Get()));
}

void AIP1PlayerController::HideDeploymentScreen()
{
	if (!IsLocalController())
	{
		return;
	}
	
	if (IsValid(DeploymentWidget))
	{
		DeploymentWidget->RemoveFromParent();
		
		DeploymentWidget = nullptr;
	}
	
	// Restore gameplay input.
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	
	bShowMouseCursor = false;
	
	UE_LOG(LogTemp, Log, TEXT("Deployment screen closed."))
	
	// Show gameplay HUD
	if (IsValid(HUDWidget))
	{
		HUDWidget->SetVisibility(
			ESlateVisibility::Visible
		);
	}
	
}

bool AIP1PlayerController::IsDeploymentScreenOpen() const
{
	return IsValid(DeploymentWidget) && DeploymentWidget->IsInViewport();
}
