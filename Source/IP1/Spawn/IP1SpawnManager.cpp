// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1SpawnManager.h"
#include "IP1/Player/IP1PlayerState.h"
#include "IP1/Player/IP1PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/GameModes/IP1GameState.h"
#include "IP1PlayerStart.h"
#include "IP1/Squad/IP1SquadManager.h"
#include "IP1/Squad/IP1RoleManager.h"
#include "IP1/Spawn/IP1SpawnManager.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "EngineUtils.h"



void UIP1SpawnManager::Initialize(AIP1GameState* InGameState)
{
	if (!IsValid(InGameState) || !InGameState->HasAuthority())
	{
		return;
	}
	
	OwningGameState = InGameState;

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Initialized."));
	
	RegisterLevelSpawnPoints();
	
	//* START --- TEST SPAWN POINT LOOK UP & SpawnPointSummaries
	
	AIP1PlayerStart* TestSpawnPoint = FindSpawnPointByID(2);
	
	if (IsValid(TestSpawnPoint))
	{
		UE_LOG(LogTemp, Log,
			TEXT("[SERVER][SpawnManager] Lookup successful: %s"),
			*TestSpawnPoint->GetSpawnPointName().ToString());
	}
	else
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SERVER][SpawnManager] Lookup failed."));
	}
	
	const TArray<FIP1SpawnPointSummary> Summaries =
	BuildSpawnPointSummaries();

	for (const FIP1SpawnPointSummary& Summary : Summaries)
	{
		UE_LOG(LogTemp, Log,
			TEXT("[SERVER][SpawnManager] Summary: ID=%d, Name=%s, Team=%s, Enabled=%s, Location=%s"),
			Summary.SpawnPointID,
			*Summary.SpawnPointName.ToString(),
			*UEnum::GetValueAsString(Summary.Team),
			Summary.bIsSpawnEnabled ? TEXT("True") : TEXT("False"),
			*Summary.WorldLocation.ToString());
	}
	
	//* END --- TEST SPAWN POINT LOOK UP & SpawnPointSummaries
}

void UIP1SpawnManager::RegisterLevelSpawnPoints()
{
	if (!IsValid(OwningGameState) || !OwningGameState->HasAuthority())
	{
		return;
	}
	
	UWorld* World = OwningGameState->GetWorld();
	
	if (!IsValid(World))
	{
		return;
	}
	
	SpawnPoints.Reset();
	
	for (TActorIterator<AIP1PlayerStart> It(World); It; ++It)
	{
		AIP1PlayerStart* PlayerStart = *It;
		
		RegisterSpawnPoint(PlayerStart);
	}
	
	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Registered %d spawn points."), SpawnPoints.Num());
}

bool UIP1SpawnManager::RegisterSpawnPoint(AIP1PlayerStart* PlayerStart)
{
	if (!IsValid(OwningGameState) || !OwningGameState->HasAuthority() 
		|| !IsValid(PlayerStart))
	{
		return false;
	}
	
	const int32 SpawnPointID = PlayerStart->GetSpawnPointID();
	
	// Validate spawn point ID.
	
	if (SpawnPointID <= 0)
	{
		UE_LOG(LogTemp, Warning,
		TEXT("[SERVER][SpawnManager] Invalid SpawnPointID on %s."),
		*GetNameSafe(PlayerStart));
		
		return false;
	}
	
	// Validate team ownership.
	
	if (PlayerStart->GetTeam() != EIP1Team::Allies &&
		PlayerStart->GetTeam() != EIP1Team::Axis)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SERVER][SpawnManager] Invalid team on spawn point %d."),
			SpawnPointID);
		
		return false;
	}
	
	// Validate spawn point type.
	
	if (PlayerStart->GetSpawnPointType() == EIP1SpawnPointType::None)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SERVER][SpawnManager] Invalid SpawnPointType on spawn point %d."), SpawnPointID)
	
		return false;
	}
	
	// Check for duplicate spawn point IDs.
	
	if (IsValid(FindSpawnPointByID(SpawnPointID)))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[SERVER][SpawnManager] Duplicate SpawnPointID: %d on %s."),
			SpawnPointID,
			*GetNameSafe(PlayerStart));

		return false;
	}
	
	// Create authoritative spawn point data.
	
	FIP1SpawnPointData NewSpawnPoint;
	
	NewSpawnPoint.SpawnPointID = SpawnPointID;
	NewSpawnPoint.PlayerStart = PlayerStart;
	
	SpawnPoints.Add(NewSpawnPoint);
	
	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Registered spawn point: ID=%d, Name=%s, Team=%s"),
		SpawnPointID, 
		*PlayerStart->GetSpawnPointName().ToString(),
		*UEnum::GetValueAsString(PlayerStart->GetTeam()));
	
	return true;
}

AIP1PlayerStart* UIP1SpawnManager::FindSpawnPointByID(int32 SpawnPointID) const
{
	if (!IsValid(OwningGameState) || 
		!OwningGameState->HasAuthority())
	{
		return nullptr;
	}
	
	for (const FIP1SpawnPointData& SpawnPoint : SpawnPoints)
	{
		if (SpawnPoint.SpawnPointID == SpawnPointID && 
			SpawnPoint.IsValidSpawnPoint())
		{
			return SpawnPoint.PlayerStart.Get();
		}
	}
	
	return nullptr;
}

TArray<FIP1SpawnPointSummary> UIP1SpawnManager::BuildSpawnPointSummaries() const
{
	TArray<FIP1SpawnPointSummary> Summaries;
	
	if (!IsValid(OwningGameState) || !OwningGameState->HasAuthority())
	{
		return Summaries;
	}
	
	Summaries.Reserve(SpawnPoints.Num());
	
	for (const FIP1SpawnPointData& SpawnPoint : SpawnPoints)
	{
		if (!SpawnPoint.IsValidSpawnPoint())
		{
			continue;
		}
		
		const AIP1PlayerStart* PlayerStart = SpawnPoint.PlayerStart.Get();
		
		FIP1SpawnPointSummary Summary;
		
		Summary.SpawnPointID = SpawnPoint.SpawnPointID;
		
		Summary.SpawnPointName = PlayerStart->GetSpawnPointName();
		
		Summary.Team = PlayerStart->GetTeam();
		
		Summary.SpawnPointType = PlayerStart->GetSpawnPointType();
		
		Summary.WorldLocation = PlayerStart->GetActorLocation();
		
		Summary.bIsSpawnEnabled = PlayerStart->IsSpawnEnabled();
		
		Summaries.Add(Summary);
	}
	
	// Keep the spawn point list in a predictable order.
	
	Summaries.Sort(
		[](const FIP1SpawnPointSummary& A,
					const FIP1SpawnPointSummary& B)
		{
			return A.SpawnPointID < B.SpawnPointID;
		});
	
	return Summaries;
}

bool UIP1SpawnManager::CanSelectSpawnPoint(const AIP1PlayerState* PlayerState, int32 SpawnPointID) const
{
	// Validate server authority.
	
	if (!IsValid(OwningGameState) || !OwningGameState->HasAuthority())
	{
		return false;
	}
	
	// Validate PlayerState.
	
	if (!IsValid(PlayerState))
	{
		return false;
	}
	
	// Validate player Team.
	
	if (PlayerState->GetTeam() != EIP1Team::Allies &&
		PlayerState->GetTeam() != EIP1Team::Axis)
	{
		return false;
	}
	
	// Find the requested spawn point.
	
	const AIP1PlayerStart* PlayerStart = FindSpawnPointByID(SpawnPointID);
	
	if (!IsValid(PlayerStart))
	{
		return false;
	}
	
	// Validate team ownership.
	
	if (PlayerStart->GetTeam() != PlayerState->GetTeam())
	{
		return false;
	}
	
	// Validate spawn point availability.
	
	if (!PlayerStart->IsSpawnEnabled())
	{
		return false;
	}
	
	return true;
}

bool UIP1SpawnManager::AssignPlayerToSpawnPoint(AIP1PlayerState* PlayerState, int32 SpawnPointID)
{
	if (!CanSelectSpawnPoint(PlayerState, SpawnPointID))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SERVER][SpawnManager] Spawn point selection rejected. ID=%d."),
			SpawnPointID);
		
		return false;
	}
	
	PlayerState->SetSelectedSpawnPointID(SpawnPointID);
	
	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Assigned player %s to spawn point %d."),
		*PlayerState->GetPlayerName(),
		SpawnPointID);
	
	return true;
}

bool UIP1SpawnManager::RemovePlayerFromSpawnPoint(AIP1PlayerState* PlayerState)
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority() ||
		!IsValid(PlayerState))
	{
		return false;
	}
	
	PlayerState->SetSelectedSpawnPointID(INDEX_NONE);
	
	return true;
}

void UIP1SpawnManager::RefreshSpawnPointSummaries()
{
	// Get the GameState that owns this SpawnManager.
	AIP1GameState* GS = OwningGameState;
	
	if (!IsValid(GS))
	{
		UE_LOG(LogTemp, Error,
			TEXT("RefreshSpawnPointSummaries: Game State is not valid."));
		
		return;
	}
	
	// Only the server can publish spawn summaries.
	if (!GS->HasAuthority())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("RefreshSpawnPointSummaries: Called without server Authority."));
		
		return;
	}
	
	// Convert authoritative spawn data into lightweight summaries.
	const TArray<FIP1SpawnPointSummary>& NewSummaries = BuildSpawnPointSummaries();
	
	// Update the replicated array in GameState.
	GS->PublishSpawnPointSummaries(NewSummaries);
	
	UE_LOG(LogTemp, Log, 
		TEXT("RefreshSpawnPointSummaries: Published %d Spawn Summaries."),
		NewSummaries.Num());
	
}

EIP1DeploymentValidationResult UIP1SpawnManager::ValidatePlayerDeployment(AIP1PlayerController* PlayerController) const
{
	// A. Validate server authority
	
	if (!IsValid(OwningGameState) || !OwningGameState->HasAuthority())
	{
		return EIP1DeploymentValidationResult::InternalError;
	}
	
	// B. Validate PlayerController & PlayerState
	
	if (!IsValid(PlayerController))
	{
		return EIP1DeploymentValidationResult::InvalidPlayer;
	}

	AIP1PlayerState* PS =
		PlayerController->GetPlayerState<AIP1PlayerState>();

	if (!IsValid(PS))
	{
		return EIP1DeploymentValidationResult::InvalidPlayer;
	}
	
	// C. Validate team assignment
	
	if (PS->GetTeam() != EIP1Team::Allies && PS->GetTeam() != EIP1Team::Axis)
	{
		return EIP1DeploymentValidationResult::NoTeam;
	}
	
	// D. Validate squad membership
	
	if (PS->GetSquadId() == INDEX_NONE)
	{
		return EIP1DeploymentValidationResult::NoSquad;
	}

	const UIP1SquadManager* SquadManager = OwningGameState->GetSquadManager();

	if (!IsValid(SquadManager))
	{
		return EIP1DeploymentValidationResult::InternalError;
	}

	if (!SquadManager->IsPlayerInValidSquad(PS))
	{
		return EIP1DeploymentValidationResult::InvalidSquad;
	}
	
	// E. Validate role assignment
	
	if (PS->GetSelectedRole() == EIP1Role::None)
	{
		return EIP1DeploymentValidationResult::NoRole;
	}

	const UIP1RoleManager* RoleManager =
		OwningGameState->GetRoleManager();

	if (!IsValid(RoleManager))
	{
		return EIP1DeploymentValidationResult::InternalError;
	}

	if (!RoleManager->IsPlayerRoleValid(PS))
	{
		return EIP1DeploymentValidationResult::InvalidRole;
	}
	
	// F. Validate the selected spawn point
	
	const int32 SelectedSpawnPointID =
	PS->GetSelectedSpawnPointID();

	if (SelectedSpawnPointID == INDEX_NONE)
	{
		return EIP1DeploymentValidationResult::NoSpawnPoint;
	}

	const AIP1PlayerStart* PlayerStart =
		FindSpawnPointByID(SelectedSpawnPointID);

	if (!IsValid(PlayerStart))
	{
		return EIP1DeploymentValidationResult::InvalidSpawnPoint;
	}

	if (!PlayerStart->IsSpawnEnabled())
	{
		return EIP1DeploymentValidationResult::SpawnPointUnavailable;
	}

	if (!CanSelectSpawnPoint(PS, SelectedSpawnPointID))
	{
		return EIP1DeploymentValidationResult::InvalidSpawnPoint;
	}
	
	// G. Validate Player Lifecycle

	if (PS->GetLifeState() != EIP1PlayerLifeState::AwaitingDeployment)
	{
		return PS->IsAlive()
			? EIP1DeploymentValidationResult::PlayerAlreadyAlive
			: EIP1DeploymentValidationResult::InvalidPlayer;
	}
	
	if (IsValid(
	Cast<AIP1Character>(PlayerController->GetPawn())))
	{
		return EIP1DeploymentValidationResult::PlayerAlreadyAlive;
	}
	
	// H. Validate Match Phase
	
	const EIP1MatchPhase MatchPhase =
	OwningGameState->GetMatchPhase();

	if (MatchPhase != EIP1MatchPhase::InProgress)
	{
		return EIP1DeploymentValidationResult::MatchNotReady;
	}
	
	// I. Return Success
	
	return EIP1DeploymentValidationResult::Success;
}

bool UIP1SpawnManager::CanPlayerDeploy(AIP1PlayerController* PlayerController) const
{
	return ValidatePlayerDeployment(PlayerController) ==
	   EIP1DeploymentValidationResult::Success;
}

bool UIP1SpawnManager::QueuePlayerForDeployment(AIP1PlayerController* PlayerController)
{
	// Validate authority and controller.

	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority() ||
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

	// Prevent queuing during active deployment.

	const EIP1DeploymentState CurrentState =
		PS->GetDeploymentState();

	if (CurrentState == EIP1DeploymentState::Deploying ||
		CurrentState == EIP1DeploymentState::Deployed)
	{
		return false;
	}

	// Validate deployment requirements.

	const EIP1DeploymentValidationResult Result =
		ValidatePlayerDeployment(PlayerController);

	if (Result != EIP1DeploymentValidationResult::Success)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SERVER][SpawnManager] Queue request rejected. Player=%s, Reason=%s"),
			*PS->GetPlayerName(),
			*UEnum::GetValueAsString(Result));

		return false;
	}

	// Remove invalid controller references.

	CleanupDeploymentQueue();

	// Prevent duplicate queue entries.

	if (IsPlayerQueuedForDeployment(PlayerController))
	{
		PS->SetDeploymentState(
			EIP1DeploymentState::Queued);

		return true;
	}

	// Add player to deployment queue.

	DeploymentQueue.Add(
		TWeakObjectPtr<AIP1PlayerController>(
			PlayerController));

	// Update replicated deployment state.

	PS->SetDeploymentState(
		EIP1DeploymentState::Queued);

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Player queued. Player=%s, SpawnPointID=%d, QueueCount=%d"),
		*PS->GetPlayerName(),
		PS->GetSelectedSpawnPointID(),
		GetDeploymentQueueCount());

	return true;
}

bool UIP1SpawnManager::RemovePlayerFromDeploymentQueue(AIP1PlayerController* PlayerController)
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority() ||
		!IsValid(PlayerController))
	{
		return false;
	}

	const int32 RemovedCount =
		DeploymentQueue.RemoveAll(
			[PlayerController](
				const TWeakObjectPtr<AIP1PlayerController>&
				QueuedPlayer)
			{
				return QueuedPlayer.Get() ==
					PlayerController;
			});

	AIP1PlayerState* PS =
		PlayerController->GetPlayerState<AIP1PlayerState>();

	if (IsValid(PS))
	{
		if (PS->GetDeploymentState() ==
			EIP1DeploymentState::Queued)
		{
			PS->SetDeploymentState(
				EIP1DeploymentState::Configuring);
		}
	}

	if (RemovedCount > 0)
	{
		UE_LOG(LogTemp, Log,
			TEXT("[SERVER][SpawnManager] Player removed from deployment queue. QueueCount=%d"),
			GetDeploymentQueueCount());
	}

	return RemovedCount > 0;
}

bool UIP1SpawnManager::IsPlayerQueuedForDeployment(const AIP1PlayerController* PlayerController) const
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority() ||
		!IsValid(PlayerController))
	{
		return false;
	}

	for (const TWeakObjectPtr<AIP1PlayerController>&
		QueuedPlayer : DeploymentQueue)
	{
		if (QueuedPlayer.Get() == PlayerController)
		{
			return true;
		}
	}

	return false;
}

void UIP1SpawnManager::RefreshPlayerDeploymentQueue(AIP1PlayerController* PlayerController)
{
	if (!IsValid(OwningGameState) ||
	   !OwningGameState->HasAuthority() ||
	   !IsValid(PlayerController))
	{
		return;
	}

	AIP1PlayerState* PS =
		PlayerController->GetPlayerState<AIP1PlayerState>();

	if (!IsValid(PS))
	{
		RemovePlayerFromDeploymentQueue(
			PlayerController);

		return;
	}

	const EIP1DeploymentState CurrentState =
		PS->GetDeploymentState();

	// Do not modify actively deploying or deployed players.

	if (CurrentState == EIP1DeploymentState::Deploying ||
		CurrentState == EIP1DeploymentState::Deployed)
	{
		RemovePlayerFromDeploymentQueue(
			PlayerController);

		return;
	}

	// Reconcile queue membership with eligibility.

	if (!QueuePlayerForDeployment(PlayerController))
	{
		RemovePlayerFromDeploymentQueue(
			PlayerController);
	}
}

int32 UIP1SpawnManager::GetDeploymentQueueCount() const
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority())
	{
		return 0;
	}

	int32 Count = 0;

	for (const TWeakObjectPtr<AIP1PlayerController>&
		QueuedPlayer : DeploymentQueue)
	{
		if (QueuedPlayer.IsValid())
		{
			++Count;
		}
	}

	return Count;
}

void UIP1SpawnManager::CleanupDeploymentQueue()
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority())
	{
		return;
	}

	const int32 RemovedCount =
		DeploymentQueue.RemoveAll(
			[](const TWeakObjectPtr<AIP1PlayerController>&
				QueuedPlayer)
			{
				return !QueuedPlayer.IsValid();
			});

	if (RemovedCount > 0)
	{
		UE_LOG(LogTemp, Log,
			TEXT("[SERVER][SpawnManager] Removed %d invalid queue entries."),
			RemovedCount);
	}
}

void UIP1SpawnManager::RefreshAllQueuedPlayers()
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority())
	{
		return;
	}

	CleanupDeploymentQueue();

	// Copy the queue because refreshing players
	// can modify the original array.

	const TArray<TWeakObjectPtr<AIP1PlayerController>>
		QueueSnapshot = DeploymentQueue;

	for (const TWeakObjectPtr<AIP1PlayerController>&
		QueuedPlayer : QueueSnapshot)
	{
		AIP1PlayerController* PC =
			QueuedPlayer.Get();

		if (IsValid(PC))
		{
			RefreshPlayerDeploymentQueue(PC);
		}
	}
}

void UIP1SpawnManager::StartSpawnWaveTimer()
{
	// Validate server authority.

	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority())
	{
		return;
	}

	UWorld* World = OwningGameState->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	// Prevent duplicate timer initialization.

	if (bSpawnWaveRunning)
	{
		return;
	}

	// Validate configuration.

	if (!FMath::IsFinite(SpawnWaveInterval) ||
		SpawnWaveInterval <= 0.0f)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[SERVER][SpawnManager] Invalid SpawnWaveInterval."));

		return;
	}

	bSpawnWaveRunning = true;

	// Establish the first spawn wave timestamp.

	NextScheduledSpawnWaveTime =
		OwningGameState->GetServerWorldTimeSeconds()
		+ SpawnWaveInterval;

	ScheduleNextSpawnWave();

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Spawn wave timer started. Interval=%.2f"),
		SpawnWaveInterval);
}

void UIP1SpawnManager::StopSpawnWaveTimer()
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority())
	{
		return;
	}

	bSpawnWaveRunning = false;

	UWorld* World = OwningGameState->GetWorld();

	if (IsValid(World))
	{
		World->GetTimerManager().ClearTimer(
			SpawnWaveTimerHandle);
	}

	NextScheduledSpawnWaveTime = 0.0;

	OwningGameState->SetNextSpawnWaveTime(0.0);

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Spawn wave timer stopped."));
}

bool UIP1SpawnManager::IsSpawnWaveTimerActive() const
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority())
	{
		return false;
	}

	return bSpawnWaveRunning;
}

float UIP1SpawnManager::GetSpawnWaveInterval() const
{
		return SpawnWaveInterval;
}

void UIP1SpawnManager::ScheduleNextSpawnWave()
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority() ||
		!bSpawnWaveRunning)
	{
		return;
	}

	UWorld* World = OwningGameState->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	const double ServerTime =
		OwningGameState->GetServerWorldTimeSeconds();

	const double RemainingTime =
		NextScheduledSpawnWaveTime - ServerTime;

	const float TimerDelay =
		static_cast<float>(
			FMath::Max(0.001, RemainingTime));

	// Schedule the next spawn wave.

	World->GetTimerManager().SetTimer(
		SpawnWaveTimerHandle,
		this,
		&UIP1SpawnManager::HandleSpawnWave,
		TimerDelay,
		false);

	// Publish the timestamp to clients.

	OwningGameState->SetNextSpawnWaveTime(NextScheduledSpawnWaveTime);
}

void UIP1SpawnManager::HandleSpawnWave()
{
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority() ||
		!bSpawnWaveRunning)
	{
		return;
	}

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][SpawnManager] Spawn wave triggered. QueueCount=%d"),
		GetDeploymentQueueCount());

	// Process players waiting to deploy.

	ProcessDeploymentQueue();

	// The timer may have been stopped during processing.

	if (!bSpawnWaveRunning)
	{
		return;
	}

	// Advance to the next scheduled wave.

	NextScheduledSpawnWaveTime += SpawnWaveInterval;

	const double ServerTime =
		OwningGameState->GetServerWorldTimeSeconds();

	// Skip missed waves if the server was delayed.

	if (NextScheduledSpawnWaveTime <= ServerTime)
	{
		const double MissedIntervals =
			FMath::FloorToDouble(
				(ServerTime - NextScheduledSpawnWaveTime)
				/ SpawnWaveInterval) + 1.0;

		NextScheduledSpawnWaveTime +=
			MissedIntervals * SpawnWaveInterval;
	}

	// Schedule the next wave.

	ScheduleNextSpawnWave();
}

void UIP1SpawnManager::ProcessDeploymentQueue()
{
	if (!IsValid(OwningGameState) ||
        !OwningGameState->HasAuthority())
    {
        return;
    }

    UWorld* World =
        OwningGameState->GetWorld();

    if (!IsValid(World))
    {
        return;
    }

    // ----------------------------------------
    // Retrieve GameMode
    // ----------------------------------------

    AIP1GameMode* GM =
        World->GetAuthGameMode<AIP1GameMode>();

    if (!IsValid(GM))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[SERVER][SpawnManager] Invalid GameMode."));

        return;
    }

    // ----------------------------------------
    // Cleanup and snapshot deployment queue
    // ----------------------------------------

    CleanupDeploymentQueue();

    const TArray<TWeakObjectPtr<AIP1PlayerController>>
        QueueSnapshot = DeploymentQueue;

    int32 SuccessfulDeployments = 0;
    int32 FailedDeployments = 0;
    int32 RejectedDeployments = 0;

    // ----------------------------------------
    // Process queued players
    // ----------------------------------------

    for (const TWeakObjectPtr<AIP1PlayerController>&
        QueuedPlayer : QueueSnapshot)
    {
        AIP1PlayerController* PC =
            QueuedPlayer.Get();

        if (!IsValid(PC))
        {
            continue;
        }

        if (!IsPlayerQueuedForDeployment(PC))
        {
            continue;
        }

        AIP1PlayerState* PS =
            PC->GetPlayerState<AIP1PlayerState>();

        if (!IsValid(PS))
        {
            RemovePlayerFromDeploymentQueue(PC);
            continue;
        }

        // Verify lifecycle state.

        if (PS->GetDeploymentState() !=
            EIP1DeploymentState::Queued)
        {
            RemovePlayerFromDeploymentQueue(PC);
            continue;
        }

        // Revalidate deployment configuration.

        const EIP1DeploymentValidationResult Result =
            ValidatePlayerDeployment(PC);

        if (Result !=
            EIP1DeploymentValidationResult::Success)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[SERVER][SpawnManager] Deployment rejected. Player=%s, Reason=%s"),
                *PS->GetPlayerName(),
                *UEnum::GetValueAsString(Result));

            RemovePlayerFromDeploymentQueue(PC);

            ++RejectedDeployments;

            continue;
        }

        // ----------------------------------------
        // Execute deployment
        // ----------------------------------------

        if (GM->DeployPlayer(PC))
        {
            ++SuccessfulDeployments;
        }
        else
        {
            ++FailedDeployments;
        }
    }

    // ----------------------------------------
    // Log spawn wave results
    // ----------------------------------------

    UE_LOG(LogTemp, Log,
        TEXT("[SERVER][SpawnManager] Spawn wave complete. Successful=%d, Failed=%d, Rejected=%d, RemainingQueue=%d"),
        SuccessfulDeployments,
        FailedDeployments,
        RejectedDeployments,
        GetDeploymentQueueCount());
}

