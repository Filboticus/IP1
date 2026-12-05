// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1GameState.h"
#include "IP1/Squad/IP1SquadManager.h"
#include "IP1/Squad/IP1RoleManager.h"
#include "IP1/Spawn/IP1SpawnManager.h"
#include "Net/UnrealNetwork.h"

AIP1GameState::AIP1GameState()
{
	bReplicates = true;
}

void AIP1GameState::BeginPlay()
{
	Super::BeginPlay();

	// Initialize Squad Manager
	
	// Gameplay Manager are server-authoritative.
	if (!HasAuthority())
	{
		return;
	}
	
	// Create Gameplay Managers.
	SquadManager = NewObject<UIP1SquadManager>(this, TEXT("SquadManager"));
	
	RoleManager = NewObject<UIP1RoleManager>(this, TEXT("RoleManager"));
	
	SpawnManager = NewObject<UIP1SpawnManager>(this, TEXT("SpawnManager"));
	
	// Initialize Squad Manager
	if (IsValid(SquadManager))
	{
		SquadManager->Initialize(this);
		
		UE_LOG(LogTemp, Log,
			TEXT("[SERVER][IP1GameState]: SquadManager initialized."));
	}
	
	// Initialize Role Manager
	if (IsValid(RoleManager))
	{
		RoleManager->Initialize(this);
			
		UE_LOG(LogTemp, Log,
			TEXT("[SERVER][IP1GameState]: RoleManager initialized."));
	}
	
	// Initialize Spawn Manager.
	if (IsValid(SpawnManager))
	{
		SpawnManager->Initialize(this);
		
		UE_LOG(LogTemp, Log,
			TEXT("[SERVER][IP1GameState]: SpawnManager initialized."));
	}
	
	// Refresh replicated gameplay data.
	if (IsValid(SquadManager))
	{
		SquadManager->RefreshSquadSummaries();
	}
	
	if (IsValid(SpawnManager))
	{
		SpawnManager->RefreshSpawnPointSummaries();
		
		RefreshSpawnWaveTimerState();
	}
}

void AIP1GameState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && IsValid(SpawnManager))
	{
		SpawnManager->StopSpawnWaveTimer();
	}

	Super::EndPlay(EndPlayReason);
}

bool AIP1GameState::AreGameplayManagersInitialized() const
{
	return bGameplayManagersInitialized;
}

void AIP1GameState::SetMatchPhase(EIP1MatchPhase NewPhase)
{
	if (!HasAuthority())
	{
		return;
	}

	MatchPhase = NewPhase;

	// RepNotify runs automatically on clients when the replicated value changes, not on the server.
	OnRep_MatchPhase();
	
	// Update the spawn wave timer.
	RefreshSpawnWaveTimerState();

	ForceNetUpdate();
}

void AIP1GameState::SetMatchEndServerTime(float NewEndTime)
{
	if (!HasAuthority())
	{
		return;
	}

	MatchEndServerTime = NewEndTime;

	ForceNetUpdate();
}

float AIP1GameState::GetMatchTimeRemaining() const
{
	if (MatchEndServerTime <= 0.0f)
	{
		return 0.0f;
	}

	return FMath::Max(0.0f, MatchEndServerTime - GetServerWorldTimeSeconds());
}

EIP1MatchPhase AIP1GameState::GetMatchPhase() const
{
	return MatchPhase;
}

bool AIP1GameState::IsDeploymentAllowed() const
{
	return MatchPhase == EIP1MatchPhase::InProgress;
}

FString AIP1GameState::GetMatchPhaseString() const
{
	switch (MatchPhase)
	{
	case EIP1MatchPhase::WaitingToStart:
		return TEXT("Waiting To Start");

	case EIP1MatchPhase::InProgress:
		return TEXT("In Progress");

	case EIP1MatchPhase::PostMatch:
		return TEXT("Post Match");

	default:
		return TEXT("Unknown");
	}
}

UIP1SquadManager* AIP1GameState::GetSquadManager() const
{
	return SquadManager;
}

UIP1RoleManager* AIP1GameState::GetRoleManager() const
{
	return RoleManager;
}

UIP1SpawnManager* AIP1GameState::GetSpawnManager() const
{
	return SpawnManager;
}

void AIP1GameState::UpdateReplicatedSquads(const TArray<FIP1SquadData>& NewSquads)
{
	if (!HasAuthority())
	{
		return;
	}

	ReplicatedSquads = NewSquads;

	// Notify locally; RepNotify is primarily for clients.
	ForceNetUpdate();
}

TArray<FIP1SquadSummary> AIP1GameState::GetSquadSummaries() const
{
	return SquadSummaries;
}

void AIP1GameState::PublishSquadSummaries(const TArray<FIP1SquadSummary>& NewSummaries)
{
	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("PublishSquadSummaries: Called without authority."));
		
		return;
	}

	SquadSummaries = NewSummaries;

	// Notify server-side listeners.
	OnSquadSummariesChanged.Broadcast();

	// Request prompt replication.
	ForceNetUpdate();
}

void AIP1GameState::PublishSpawnPointSummaries(const TArray<FIP1SpawnPointSummary>& NewSummaries)
{
	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("PublishSpawnPointSummaries: Called without authority."));
		
		return;
	}
	
	SpawnPointSummaries = NewSummaries;
	
	// Notify server-side listeners.
	OnSpawnPointSummariesChanged.Broadcast();
	
	// Request prompt replication.
	ForceNetUpdate();
}

double AIP1GameState::GetNextSpawnWaveTime() const
{
		return NextSpawnWaveTime;
}

float AIP1GameState::GetTimeUntilNextSpawnWave() const
{
	if (!IsSpawnWaveActive())
	{
		return 0.0f;
	}

	const double ServerTime =
		GetServerWorldTimeSeconds();

	const double RemainingTime =
		NextSpawnWaveTime - ServerTime;

	return static_cast<float>(
		FMath::Max(0.0, RemainingTime));
}

bool AIP1GameState::IsSpawnWaveActive() const
{
		return NextSpawnWaveTime > 0.0;
}

void AIP1GameState::SetNextSpawnWaveTime(double NewSpawnWaveTime)
{
	if (!HasAuthority())
	{
		return;
	}

	if (NextSpawnWaveTime == NewSpawnWaveTime)
	{
		return;
	}

	NextSpawnWaveTime = NewSpawnWaveTime;

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][GameState] NextSpawnWaveTime=%.2f"),
		NextSpawnWaveTime);

	ForceNetUpdate();

	OnSpawnWaveTimeChanged.Broadcast();
}

void AIP1GameState::RefreshSpawnWaveTimerState()
{
	if (!HasAuthority() ||
		!IsValid(SpawnManager))
	{
		return;
	}

	const EIP1MatchPhase CurrentPhase =
		GetMatchPhase();

	const bool bAllowsDeployment = CurrentPhase == EIP1MatchPhase::InProgress;

	if (bAllowsDeployment)
	{
		SpawnManager->StartSpawnWaveTimer();
	}
	else
	{
		SpawnManager->StopSpawnWaveTimer();

		SpawnManager->RefreshAllQueuedPlayers();
	}
}

TArray<FIP1SpawnPointSummary> AIP1GameState::GetSpawnPointSummaries() const
{
	return SpawnPointSummaries;
}

void AIP1GameState::OnRep_SquadSummaries()
{
	UE_LOG(
		LogTemp,
		Log,
		TEXT("OnRep_SquadSummaries: Received %d squads."),
		SquadSummaries.Num());

	OnSquadSummariesChanged.Broadcast();
}

void AIP1GameState::OnRep_SpawnPointSummaries()
{
	UE_LOG(LogTemp, Log,
		TEXT("[CLIENT][GameState] Received %d spawn point summaries."),
		SpawnPointSummaries.Num());
	
	OnSpawnPointSummariesChanged.Broadcast();
}

void AIP1GameState::OnRep_NextSpawnWaveTime()
{
	UE_LOG(LogTemp, Log,
		TEXT("[CLIENT][GameState] NextSpawnWaveTime replicated: %.2f"),
		NextSpawnWaveTime);

	OnSpawnWaveTimeChanged.Broadcast();
}

void AIP1GameState::OnRep_MatchPhase()
{
	FString PhaseName;

	switch (MatchPhase)
	{
	case EIP1MatchPhase::WaitingToStart:
		PhaseName = TEXT("Waiting To Start");
		break;

	case EIP1MatchPhase::InProgress:
		PhaseName = TEXT("In Progress");
		break;
		
	case EIP1MatchPhase::PostMatch:
		PhaseName = TEXT("Post Match");
		break;

	default:
		PhaseName = TEXT("Unknown");
	}
	
	UE_LOG(LogTemp,
		Log,
		TEXT("MATCH PHASE | %s | Time Remaining: %.1f"),
		*PhaseName,
		GetMatchTimeRemaining());

	// Later: notify the HUD or update match widgets here. 
}

void AIP1GameState::OnRep_ReplicatedSquads()
{
	// ToDo:
	// notify squad HUD, deployment screen,
	// scoreboard, or other client-side UI
}

void AIP1GameState::OnRep_SelectedRole()
{
	// ToDo:
	// notify squad HUD, deployment screen,
	// scoreboard, or other client-side UI 
}

void AIP1GameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AIP1GameState, MatchPhase);
	DOREPLIFETIME(AIP1GameState, MatchEndServerTime);
	DOREPLIFETIME(AIP1GameState, ReplicatedSquads);
	DOREPLIFETIME(AIP1GameState, SquadSummaries);
	DOREPLIFETIME(AIP1GameState, SpawnPointSummaries);
	DOREPLIFETIME(AIP1GameState, NextSpawnWaveTime);
}
