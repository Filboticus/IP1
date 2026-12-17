// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1GameMode.h"
#include "IP1GameState.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Components/CapsuleComponent.h"
#include "IP1/Player/IP1PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/GameStateBase.h"
#include "IP1/Spawn/IP1PlayerStart.h"
#include "IP1/Player/IP1PlayerState.h"
#include "IP1/Squad/IP1RoleManager.h"
#include "IP1/Squad/IP1SquadManager.h"
#include "IP1/SPAWN/IP1SpawnManager.h"
#include "IP1/Spawn/IP1DeploymentTypes.h"
#include "GameFramework/SpectatorPawn.h"
#include "Kismet/GameplayStatics.h"


AIP1GameMode::AIP1GameMode()
{
	GameStateClass = AIP1GameState::StaticClass();

	// Multiplayer defaults.
	MaxPlayersPerTeam = 5;
	MaxPlayers = 10;

	// Framework classes.
	GameStateClass = AIP1GameState::StaticClass(); // *REQUIRES IP1GameState Class
	PlayerStateClass = AIP1PlayerState::StaticClass(); // *REQUIRES IP1PlayerState Class
	
	bStartPlayersAsSpectators = true;

	// PlayerController Class. **Calling BP Class for Prototyping
	
	static ConstructorHelpers::FClassFinder<APlayerController> PlayerControllerBPClass(TEXT("/Game/Blueprints/Player/BP_IP1PlayerController"));

	if (PlayerControllerBPClass.Class != nullptr)
	{
		PlayerControllerClass = PlayerControllerBPClass.Class; 
	}
	
	//Default player character. **Calling BP Class for Prototyping
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnBPClass(TEXT("/Game/Blueprints/Character/BP_IP1Character"));

	if (PlayerPawnBPClass.Class != nullptr)
	{
		DefaultPawnClass = PlayerPawnBPClass.Class;
	}
	
	static ConstructorHelpers::FClassFinder<AIP1Character> AlliedPawnBPClass(TEXT("/Game/Blueprints/Character/BP_IP1Character_Allies"));

	if (AlliedPawnBPClass.Succeeded())
	{
		AlliedCharacterClass = AlliedPawnBPClass.Class;
	}

	static ConstructorHelpers::FClassFinder<AIP1Character> AxisPawnBPClass(TEXT("/Game/Blueprints/Character/BP_IP1Character_Axis"));

	if (AxisPawnBPClass.Succeeded())
	{
		AxisCharacterClass = AxisPawnBPClass.Class;
	}
}

void AIP1GameMode::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	UE_LOG(LogTemp, Error, TEXT("GAME-MODE BEGIN PLAY: BEGIN WARMUP"));
	BeginWarmup();
	
	AIP1GameState* GS = GetGameState<AIP1GameState>();
	
	if (!IsValid(GS))
	{
		return;
	}

	UIP1SquadManager* SquadManager = GS->GetSquadManager();
	
	if (!IsValid(SquadManager))
	{
		return;
	}
}

void AIP1GameMode::StartPlay()
{
	Super::StartPlay();

	UE_LOG(LogTemp, Log, TEXT("IP1 GameMode Started"));
	UE_LOG(LogTemp, Log, TEXT("Maximum Players: %d"), MaxPlayers);
	UE_LOG(LogTemp, Log, TEXT("Maximum Players Per Team: %d"), MaxPlayersPerTeam);

	UE_LOG(LogTemp, Warning, TEXT("WW2GameMode StartPlay - DefaultPawnClass: %s"), *GetNameSafe(DefaultPawnClass));
}

void AIP1GameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	
	if (!HasAuthority() || !IsValid(NewPlayer))
	{
		return;
	}
	
	AIP1PlayerController* PC =
		Cast<AIP1PlayerController>(NewPlayer);

	AIP1PlayerState* PS =
		NewPlayer->GetPlayerState<AIP1PlayerState>();

	if (!PS)
	{
		UE_LOG(LogTemp, Error,
			TEXT("PostLogin: IP1PlayerState missing."));

		return;
	}

	// Initialize team.
	PS->SetTeam(EIP1Team::None);

	UE_LOG(LogTemp, Warning,
		TEXT("POST LOGIN: %s | Team: None"),
		*PS->GetPlayerName());
	
	// Display team selection UI.
	PC->Client_ShowTeamSelection();
}

void AIP1GameMode::Logout(AController* Exiting)
{
	if(HasAuthority() && Exiting)
	{
		AIP1PlayerState* IP1State = Exiting->GetPlayerState<AIP1PlayerState>();

		if(IP1State)
		{
			RemovePlayerFromTeam(IP1State);
		}
	}
	
	AIP1PlayerController* PC =
	   Cast<AIP1PlayerController>(Exiting);

	if (IsValid(PC))
	{
		AIP1GameState* GS =
			GetGameState<AIP1GameState>();

		if (IsValid(GS))
		{
			UIP1SpawnManager* SpawnManager =
				GS->GetSpawnManager();

			if (IsValid(SpawnManager))
			{
				SpawnManager->
					RemovePlayerFromDeploymentQueue(PC);
			}
		}
	}
	
	Super::Logout(Exiting); 

	UpdateTeamCounts();

	UE_LOG(LogTemp,Log, TEXT("PLayer left. Allies: %d | Axis: %d"), AlliedPlayerCount, AxisPlayerCount);
}

void AIP1GameMode::StartMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	AIP1GameState* GS = GetGameState<AIP1GameState>();

	if (!GS)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(MatchPhaseTimerHandle);

	// Update Unreal's native match state.
	Super::StartMatch();

	// Update our custom replicated match state.
	GS->SetMatchPhase(EIP1MatchPhase::InProgress);

	GS->SetMatchEndServerTime(GS->GetServerWorldTimeSeconds() + MatchDuration);

	UE_LOG(LogTemp,
		Log,
		TEXT("MATCH: Started. Duration: %.1f"), MatchDuration);

	if (MatchDuration <= 0.0f)
	{
		EndMatch();
		return;
	}

	GetWorldTimerManager().SetTimer(
		MatchPhaseTimerHandle,
		this,
		&AIP1GameMode::EndMatch,
		MatchDuration,
		false);
}

void AIP1GameMode::EndMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	AIP1GameState* GS = GetGameState<AIP1GameState>();

	if(!GS)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(MatchPhaseTimerHandle);

	// Update Unreal's native match state.
	Super::EndMatch();

	// Update our custom replicated match state.
	GS->SetMatchPhase(EIP1MatchPhase::PostMatch);

	BeginPostMatch();

	UE_LOG(LogTemp,
		Log,
		TEXT("MATCH: Ended."))
}

void AIP1GameMode::HandleSpawnPointSelection(AIP1PlayerController* PlayerController, int32 RequestedSpawnPointID)
{
	if (!HasAuthority() || !IsValid(PlayerController))
	{
		return;
	}
	
	// Retrieve PlayerState.
	
	AIP1PlayerState* PS = PlayerController->GetPlayerState<AIP1PlayerState>();
	
	if (!IsValid(PS))
	{
		return;
	}
	
	// Retrieve GameState.
	
	AIP1GameState* GS = GetGameState<AIP1GameState>();
	
	if (!IsValid(GS))
	{
		return;
	}
	
	// Retrieve SpawnManager.

	UIP1SpawnManager* SpawnManager =
		GS->GetSpawnManager();

	if (!IsValid(SpawnManager))
	{
		return;
	}
	
	// Validate and assign the requested spawn point.

	if (!SpawnManager->AssignPlayerToSpawnPoint(PS, RequestedSpawnPointID))
	{
		PlayerController->ClientSpawnPointSelectionRejected();

		return;
	}
	
	// Refresh deployment queue after successful selection.
	RefreshPlayerDeploymentQueue(PlayerController);
	
	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][GameMode] Spawn point selection approved. Player=%s, SpawnPointID=%d."),
		*PS->GetPlayerName(),
		RequestedSpawnPointID);
	
	// ----------------------------------------
	// TEMP: Test Deployment Validation
	// ----------------------------------------

	const EIP1DeploymentValidationResult DeploymentResult =
		SpawnManager->ValidatePlayerDeployment(
			PlayerController);

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][GameMode] Deployment validation: %s"),
		*UEnum::GetValueAsString(DeploymentResult));
}

bool AIP1GameMode::DeployPlayer(AIP1PlayerController* PlayerController)
{
	// ----------------------------------------
	// Validate authority and controller
	// ----------------------------------------
	
	 if (!HasAuthority() ||
        !IsValid(PlayerController))
    {
        return false;
    }

    AIP1PlayerState* PS =
        PlayerController->GetPlayerState<AIP1PlayerState>();

    if (!IsValid(PS))
    {
        return false;
    }

    // ----------------------------------------
    // Retrieve SpawnManager
    // ----------------------------------------

    AIP1GameState* GS =
        GetGameState<AIP1GameState>();

    if (!IsValid(GS))
    {
        return false;
    }

    UIP1SpawnManager* SpawnManager =
        GS->GetSpawnManager();

    if (!IsValid(SpawnManager))
    {
        return false;
    }

    // ----------------------------------------
    // Verify deployment queue membership
    // ----------------------------------------

    if (!SpawnManager->IsPlayerQueuedForDeployment(
            PlayerController))
    {
        return false;
    }

    if (PS->GetDeploymentState() !=
        EIP1DeploymentState::Queued)
    {
        return false;
    }

    // ----------------------------------------
    // Revalidate deployment requirements
    // ----------------------------------------

    const EIP1DeploymentValidationResult Result =
        SpawnManager->ValidatePlayerDeployment(
            PlayerController);

    if (Result !=
        EIP1DeploymentValidationResult::Success)
    {
        SpawnManager->RemovePlayerFromDeploymentQueue(
            PlayerController);

        return false;
    }

    // ----------------------------------------
    // Resolve selected spawn point
    // ----------------------------------------

    const int32 SpawnPointID =
        PS->GetSelectedSpawnPointID();

    AIP1PlayerStart* PlayerStart =
        SpawnManager->FindSpawnPointByID(
            SpawnPointID);

    if (!IsValid(PlayerStart))
    {
        SpawnManager->RemovePlayerFromDeploymentQueue(
            PlayerController);

        return false;
    }

    // ----------------------------------------
    // Prevent spawning over an existing pawn
    // ----------------------------------------

    if (IsValid(PlayerController->GetPawn()))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[SERVER][GameMode] Deployment blocked. Player already possesses a pawn."));

        return false;
    }

    // ----------------------------------------
    // Begin deployment
    // ----------------------------------------

    PS->SetDeploymentState(
        EIP1DeploymentState::Deploying);

    UE_LOG(LogTemp, Log,
        TEXT("[SERVER][GameMode] Deploying player=%s, SpawnPointID=%d"),
        *PS->GetPlayerName(),
        SpawnPointID);

    // ----------------------------------------
    // Spawn player
    // ----------------------------------------

    RestartPlayerAtPlayerStart(
        PlayerController,
        PlayerStart);

    // ----------------------------------------
    // Verify successful spawning
    // ----------------------------------------

    AIP1Character* SpawnedCharacter =
        Cast<AIP1Character>(
            PlayerController->GetPawn());

    if (!IsValid(SpawnedCharacter))
    {
        PS->SetDeploymentState(
            EIP1DeploymentState::Queued);

        UE_LOG(LogTemp, Warning,
            TEXT("[SERVER][GameMode] Deployment failed. Player=%s"),
            *PS->GetPlayerName());

        return false;
    }

    // ----------------------------------------
    // Finalize successful deployment
    // ----------------------------------------

    PS->SetDeploymentState(
        EIP1DeploymentState::Deployed);

    SpawnManager->RemovePlayerFromDeploymentQueue(
        PlayerController);

    // Notify owning client.

    PlayerController->ClientDeploymentSucceeded();

    UE_LOG(LogTemp, Log,
        TEXT("[SERVER][GameMode] Deployment successful. Player=%s, SpawnPointID=%d"),
        *PS->GetPlayerName(),
        SpawnPointID);

    return true;
}

void AIP1GameMode::BeginWarmup()
{
	AIP1GameState* GS = GetGameState<AIP1GameState>();

	if (!GS)
	{
		UE_LOG(LogTemp,
			Error,
			TEXT("MATCH ERROR: IP1GameState not found."));

		return;
	}

	GS->SetMatchPhase(EIP1MatchPhase::WaitingToStart);

	GS->SetMatchEndServerTime(GS->GetServerWorldTimeSeconds() + WarmupDuration);

	UE_LOG(LogTemp,
		Error,
		TEXT("MATCH: Warmup started. Duration: %.1f"), WarmupDuration);

	if (WarmupDuration <= 0.0f)
	{
		StartMatch();
		return;
	}

	GetWorldTimerManager().SetTimer(
		MatchPhaseTimerHandle,
		this,
		&AIP1GameMode::StartMatch,
		WarmupDuration,
		false);
}

void AIP1GameMode::BeginPostMatch()
{
	AIP1GameState* GS = GetGameState<AIP1GameState>();

	if(!GS)
	{
		return;
	}

	GS->SetMatchEndServerTime(
		GS->GetServerWorldTimeSeconds() + PostMatchDuration);

	UE_LOG(LogTemp,
		Log,
		TEXT("MATCH: Post-match phase started."));

	if (PostMatchDuration <= 0.0f)
	{
		HandlePostMatchFinished();
		return;
	}

	GetWorldTimerManager().SetTimer(
		MatchPhaseTimerHandle,
		this,
		&AIP1GameMode::HandlePostMatchFinished,
		PostMatchDuration,
		false);
}

void AIP1GameMode::HandlePostMatchFinished()
{
	GetWorldTimerManager().ClearTimer(
		MatchPhaseTimerHandle);

	UE_LOG(LogTemp,
		Log,
		TEXT("MATCH: Post-match period finished."));

	// Prototype 03: remain in PostMatch
	// Later: restart the round or return to a lobby
}

AActor* AIP1GameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (!IsValid(Player))
	{
		UE_LOG(LogTemp, Error, TEXT("ChoosePlayerStart: Player controller is invalid."));
		return nullptr;
	}

	AIP1PlayerState* PS = Player->GetPlayerState<AIP1PlayerState>();

	if (!IsValid(PS))
	{
		UE_LOG(LogTemp, Error, TEXT("ChoosePlayerStart: PlayerState is invalid."));
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	const EIP1Team Team = PS->GetTeam();

	UE_LOG(LogTemp, Warning,
		TEXT("SPAWN DEBUG: Controller=%s PlayerState=%s Team=%d"),
		*GetNameSafe(Player),
		*GetNameSafe(PS),
		static_cast<uint8>(Team));

	if (Team == EIP1Team::None)
	{
		UE_LOG(LogTemp, Error,
			TEXT("SPAWN DEBUG: Team is None; this player should not be spawning yet."));
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	int32 CustomStartCount = 0;

	for (TActorIterator<AIP1PlayerStart> It(GetWorld()); It; ++It)
	{
		AIP1PlayerStart* Start = *It;

		if (!IsValid(Start))
		{
			continue;
		}

		++CustomStartCount;

		UE_LOG(LogTemp, Warning,
			TEXT("SPAWN DEBUG: Start=%s Team=%d Location=%s"),
			*GetNameSafe(Start),
			static_cast<uint8>(Start->GetTeam()),
			*Start->GetActorLocation().ToString());

		if (Start->GetTeam() == Team)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("SPAWN DEBUG: MATCH FOUND: %s"),
				*GetNameSafe(Start));

			return Start;
		}
	}

	UE_LOG(LogTemp, Error,
		TEXT("SPAWN DEBUG: No matching team start. Custom AIP1PlayerStart count=%d"),
		CustomStartCount);
	
	return nullptr;
}

UClass* AIP1GameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const AIP1PlayerState* IP1PlayerState =
		IsValid(InController)
			? InController->GetPlayerState<AIP1PlayerState>()
			: nullptr;

	if (IsValid(IP1PlayerState))
	{
		switch (IP1PlayerState->GetTeam())
		{
		case EIP1Team::Allies:
			return AlliedCharacterClass
				? AlliedCharacterClass.Get()
				: Super::GetDefaultPawnClassForController_Implementation(InController);

		case EIP1Team::Axis:
			return AxisCharacterClass
				? AxisCharacterClass.Get()
				: Super::GetDefaultPawnClassForController_Implementation(InController);

		case EIP1Team::None:
		default:
			break;
		}
	}

	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

bool AIP1GameMode::CanJoinTeam(EIP1Team Team) const
{
	switch(Team)
	{
	case EIP1Team::Allies:
		return AlliedPlayerCount < MaxPlayersPerTeam;

	case EIP1Team::Axis:
		return AxisPlayerCount < MaxPlayersPerTeam;

	default:
		return false;
	}
}

void AIP1GameMode::AssignPlayerTeam(AIP1PlayerState* PlayerState, EIP1Team Team)
{
	if (!HasAuthority())
	{
		return;
	}

	if (!PlayerState)
	{
		return;
	}

	// Make sure the request team is valid.
	if (!CanJoinTeam(Team))
	{
		UE_LOG(LogTemp, Warning, TEXT("Cannot add player %s to %d: team is full or invalid"), *PlayerState->GetPlayerName(), static_cast<uint8>(Team));

		return;
	}

	
	// If the player is already assigned to this team, there is nothing to do.
	if (PlayerState->Team == Team)
	{
		return;
	}

	// If the player already belongs to another team, remove them from that team first.
	if (PlayerState->Team != EIP1Team::None)
	{
		RemovePlayerFromTeam(PlayerState);
	}

	PlayerState->SetTeam(Team);

	UE_LOG(LogTemp, Warning, TEXT("AddPlayerToTeam(): UpdateTeamCounts()."))
	UpdateTeamCounts();

	UE_LOG(LogTemp, Log, TEXT("AddPlayerToTeam: Player %s assigned to team %d"), *PlayerState->GetPlayerName(), static_cast<uint8>(Team));
}


void AIP1GameMode::RemovePlayerFromTeam(AIP1PlayerState* PlayerState)
{
	if (!HasAuthority())
	{
		return;
	}

	if (!PlayerState)
	{
		return;
	}

	if(PlayerState->Team == EIP1Team::None)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("Removing player %s from team %d."), *PlayerState->GetPlayerName(), static_cast<uint8>(PlayerState->Team));

	PlayerState->SetTeam(EIP1Team::None);

	UpdateTeamCounts();
}

void AIP1GameMode::UpdateTeamCounts()
{
	if(!GameState)
	{
		return;
	}

	AlliedPlayerCount = 0;
	AxisPlayerCount = 0;

	for(APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AIP1PlayerState* IP1PlayerState = Cast<AIP1PlayerState>(PlayerState);

		if(!IP1PlayerState)
		{
			continue;
		}

		switch (IP1PlayerState->Team)
		{
		case EIP1Team::Allies:
			AlliedPlayerCount++;
			break;

		case EIP1Team::Axis:
			AxisPlayerCount++;
			break;

		case EIP1Team::None:
		default:
			break;
		}
	}
	
	UE_LOG(LogTemp, Log, TEXT("UpdateTeamCounts(): Team Counts Update - Allies: %d | Axis: %d"), AlliedPlayerCount, AxisPlayerCount);
}

void AIP1GameMode::RefreshPlayerDeploymentQueue(AIP1PlayerController* PlayerController)
{
	if (!HasAuthority() ||
		!IsValid(PlayerController))
	{
		return;
	}

	AIP1GameState* GS =
		GetGameState<AIP1GameState>();

	if (!IsValid(GS))
	{
		return;
	}

	UIP1SpawnManager* SpawnManager =
		GS->GetSpawnManager();

	if (!IsValid(SpawnManager))
	{
		return;
	}

	SpawnManager->RefreshPlayerDeploymentQueue(
		PlayerController);
}

void AIP1GameMode::HandleTeamSelection(AIP1PlayerController* PlayerController, EIP1Team RequestedTeamID)
{
	if (!HasAuthority() || !IsValid(PlayerController))
	{
		return;
	}

	AIP1PlayerState* PS =
		PlayerController->GetPlayerState<AIP1PlayerState>();

	if (!IsValid(PS))
	{
		return;
	}

	// Prevent changing teams through repeated selection.
	if (PS->GetTeam() != EIP1Team::None)
	{
		return;
	}

	if (RequestedTeamID != EIP1Team::Allies &&
		RequestedTeamID != EIP1Team::Axis)
	{
		return;
	}

	// Refresh team counts before checking capacity.
	UpdateTeamCounts();

	if (!CanJoinTeam(RequestedTeamID))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("Team selection rejected: Team is full."));

		return;
	}

	// Assign the requested team.
	PS->SetTeam(RequestedTeamID);

	UpdateTeamCounts();

	UE_LOG(LogTemp, Warning,
		TEXT("SERVER: %s assigned to team %d"),
		*PS->GetPlayerName(),
		static_cast<int32>(PS->GetTeam()));
	
	// Refresh deployment queue after successful selection.
	RefreshPlayerDeploymentQueue(PlayerController);

	// Notify the owning client that team selection is complete.
	// Close selection UI. 
	PlayerController->Client_TeamSelectionComplete();
}

void AIP1GameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	UE_LOG(LogTemp, Warning,
		TEXT("HandleStartingNewPlayer called."));
	
	// Intentionally do not call Super.
	// Players must select a team and role before a separate spawn request.
}

void AIP1GameMode::RestartPlayer(AController* NewPlayer)
{
	if (!HasAuthority() ||
		!IsValid(NewPlayer))
	{
		return;
	}

	AIP1PlayerController* PC =
		Cast<AIP1PlayerController>(NewPlayer);

	if (IsValid(PC))
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("[SERVER][GameMode] Automatic RestartPlayer blocked. Player must deploy through spawn wave."));

		return;
	}

	// Preserve normal behavior for other
	// controller types, such as future AI.

	Super::RestartPlayer(NewPlayer);
}

void AIP1GameMode::HandleRoleSelection(AIP1PlayerController* PlayerController, EIP1Role RequestedRole)
{
	if (!HasAuthority() || !IsValid(PlayerController))
	{
		return;
	}

	AIP1PlayerState* PS =
		PlayerController->GetPlayerState<AIP1PlayerState>();

	if (!IsValid(PS))
	{
		return;
	}
	
	// Player must belong to a team and squad.
	if (PS->GetTeam() == EIP1Team::None || PS->GetSquadId() == INDEX_NONE)
	{
		return;
	}
	
	// Reject invalid role values.
	if (RequestedRole == EIP1Role::None)
	{
		return;
	}

	AIP1GameState* GS = GetGameState<AIP1GameState>();

	if (!IsValid(GS))
	{
		return;
	}

	UIP1SquadManager* SquadManager =
		GS->GetSquadManager();

	if (!SquadManager)
	{
		return;
	}
	
	UIP1RoleManager* RoleManager = 
		GS->GetRoleManager();
	
	if (!IsValid(RoleManager))
	{
		return;
	}

	const bool bSuccess = RoleManager->AssignPlayerToRole(PS, RequestedRole);
	
	if (!bSuccess)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("GameMode: Role assignment failed for %s"),
			*PS->GetPlayerName());
		
		PlayerController->ClientRoleSelectionRejected();
		return;
	}
	
	// Refresh deployment queue after successful selection.
	RefreshPlayerDeploymentQueue(PlayerController);
	
	UE_LOG(LogTemp, Log,
		TEXT("GameMode: Role assignment successful for %s. Role: %d"),
		*PS->GetPlayerName(),
		static_cast<int32>(RequestedRole));
}

int32 AIP1GameMode::GetTeamPlayerCount(EIP1Team Team) const
{
	switch(Team)
	{
	case EIP1Team::Allies:
		return AlliedPlayerCount;

	case EIP1Team::Axis:
		return AxisPlayerCount;

	default:
		return 0;
	}
}

void AIP1GameMode::HandleJoinSquad(AIP1PlayerController* PlayerController, int32 SquadID)
{
	if (!HasAuthority() || !IsValid(PlayerController))
	{
		return;
	}

	AIP1PlayerState* PS =
		PlayerController->GetPlayerState<AIP1PlayerState>();

	if (!IsValid(PS))
	{
		return;
	}

	if (PS->GetTeam() == EIP1Team::None)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("HandleJoinSquad: Player has no team."));
		return;
	}

	AIP1GameState* GS = GetGameState<AIP1GameState>();

	if (!IsValid(GS))
	{
		return;
	}

	UIP1SquadManager* SquadManager = GS->GetSquadManager();

	if (!IsValid(SquadManager))
	{
		return;
	}
	
	const bool bJoined =
		SquadManager->AssignPlayerToSquad(PS, SquadID);

	if (!bJoined)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("GM: HandleJoinSquad() FAILED | Player=%s | SquadID=%d"),
			*PS->GetPlayerName(),
			SquadID);

		return;
	}
	
	// Refresh deployment queue after successful selection.
	RefreshPlayerDeploymentQueue(PlayerController);

	UE_LOG(LogTemp, Log,
		TEXT("GM: HandleJoinSquad() SUCCESS | Player=%s | SquadID=%d"),
		*PS->GetPlayerName(),
		SquadID);
}

void AIP1GameMode::HandleCreateSquad(AIP1PlayerController* PlayerController)
{
	if (!HasAuthority() || !IsValid(PlayerController))
	{
		return;
	}
	
	AIP1PlayerState* PS = PlayerController->GetPlayerState<AIP1PlayerState>();
	
	if (!IsValid(PS))
	{
		return;
	}
	
	// Player must select a team first.
	if (PS->GetTeam() == EIP1Team::None)
	{
		UE_LOG(LogTemp, Warning, TEXT("HandleCreateSquad: Player has no team."));
		return;
	}
	
	// Prevent creating another squad while already in one.
	if (PS->GetSquadId() != INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("HandleCreateSquad: Player already in squad %d."), PS->GetSquadId());
		return;
	}
	
	AIP1GameState* GS = GetGameState<AIP1GameState>();
	
	if (!IsValid(GS))
	{
		return;
	}
	
	UIP1SquadManager* SquadManager = GS->GetSquadManager();
	
	if (!IsValid(SquadManager))
	{
		return;
	}
	
	// Create the squad on the server.
	const bool bCreated = SquadManager->CreateSquad(PS);
	
	if (!bCreated)
	{
		UE_LOG(LogTemp, Warning, TEXT("HandleCreateSquad FAILED | Player: %s"), *PS->GetPlayerName());
	}
	
	// Refresh deployment queue after successful selection.
	RefreshPlayerDeploymentQueue(PlayerController);
	
	UE_LOG(LogTemp, Log, TEXT("HandleCreateSquad SUCCESS | Player: %s"), *PS->GetPlayerName())
}


void AIP1GameMode::ScheduleRespawn(AController* Controller)
{
	if (!HasAuthority() || !IsValid(Controller))
	{
		return;
	}

	if (AIP1PlayerController* PlayerController = Cast<AIP1PlayerController>(Controller))
	{
		AIP1Character* Corpse = PlayerController->GetPawn<AIP1Character>();
		if (!IsValid(Corpse) || !Corpse->IsDead())
		{
			return;
		}

		AIP1PlayerState* State = PlayerController->GetPlayerState<AIP1PlayerState>();
		if (IsValid(State))
		{
			State->SetLifeState(EIP1PlayerLifeState::Dead);
		}

		PlayerController->UnPossess();
		if (IsValid(Corpse))
		{
			if (RespawnDelay > 0.0f)
			{
				Corpse->SetLifeSpan(RespawnDelay);
			}
			else
			{
				Corpse->Destroy();
			}
		}

		if (IsValid(State))
		{
			State->SetSelectedSpawnPointID(INDEX_NONE);
			if (AIP1GameState* CurrentGameState = GetGameState<AIP1GameState>())
			{
				if (UIP1SpawnManager* SpawnManager = CurrentGameState->GetSpawnManager())
				{
					SpawnManager->RemovePlayerFromDeploymentQueue(PlayerController);
				}
			}

			State->SetDeploymentState(EIP1DeploymentState::Configuring);
			State->SetLifeState(EIP1PlayerLifeState::AwaitingDeployment);
		}
		return;
	}

	FTimerHandle LocalRespawnTimer;

	FTimerDelegate RespawnDelegate = FTimerDelegate::CreateUObject(this,
		&AIP1GameMode::RespawnPlayer,
		Controller);

	GetWorldTimerManager().SetTimer(LocalRespawnTimer, RespawnDelegate,
		RespawnDelay, false);
}

void AIP1GameMode::RespawnPlayer(AController* Controller)
{
	if (!HasAuthority() || !IsValid(Controller))
	{
		return;
	}

	// 1. Remove the dead pawn.
	APawn* OldPawn = Controller->GetPawn();

	UE_LOG(LogTemp,
		Warning,
		TEXT("RESPAWN BEFORE | Controller: %s | Pawn: %s | Address: %p"),
		*GetNameSafe(Controller),
		*GetNameSafe(OldPawn),
		OldPawn);

	if (OldPawn)
	{
		UE_LOG(LogTemp,
			Warning,
			TEXT("RESPAWN: Destroying old pawn %s"),
			*GetNameSafe(OldPawn));

		Controller->UnPossess();
		OldPawn->Destroy();
	}

	// 2. Spawn and possess a fresh pawn.
	RestartPlayer(Controller);

	// 3. Verify the result.
	APawn* NewPawn = Controller->GetPawn();

	UE_LOG(LogTemp,
		Warning,
		TEXT("RESPAWN AFTER | Controller: %s | Pawn: %s | Address: %p"),
		*GetNameSafe(Controller),
		*GetNameSafe(NewPawn),
		NewPawn);

	if (OldPawn == NewPawn)
	{
		UE_LOG(LogTemp,
			Error,
			TEXT("RESPAWN WARNING: Controller still possesses the same pawn."));
	}

	if (!NewPawn)
	{
		UE_LOG(LogTemp,
			Error,
			TEXT("RESPAWN FAILED: No pawn was spawned for %s"),
			*GetNameSafe(Controller));

		return;
	}
	
	UCapsuleComponent* Capsule =
	   NewPawn->FindComponentByClass<UCapsuleComponent>();

	if (Capsule)
	{
		UE_LOG(LogTemp,
			Warning,
			TEXT("RESPAWN CAPSULE | Collision: %d | Profile: %s"),
			static_cast<int32>(Capsule->GetCollisionEnabled()),
			*Capsule->GetCollisionProfileName().ToString());
	}

	AIP1Character* Character = Cast<AIP1Character>(NewPawn);

	if (Character)
	{
		UE_LOG(LogTemp,
			Warning,
			TEXT("RESPAWN STATE | IsDead: %s | Location: %s"),
			Character->IsDead() ? TEXT("TRUE") : TEXT("FALSE"),
			*Character->GetActorLocation().ToString());
	}
}


