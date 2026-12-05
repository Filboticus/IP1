// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1PlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

AIP1PlayerState::AIP1PlayerState()
{
	Team = EIP1Team::None;
	Kills = 0;
	Deaths = 0;

	// Enable replication of this PlayerState
	bReplicates = true;
}

void AIP1PlayerState::BeginPlay()
{
	Super::BeginPlay();

	// This is just for testing and should be removed once the squad manager is setup.
	if (HasAuthority())
	{
		//SetSquadId(1);
		//SetIsSquadLeader(true);
	}

	UE_LOG(
	LogTemp,
	Log,
	TEXT("Player SquadID: %d | Is Leader: %s"),
	GetSquadId(),
	IsSquadLeader() ? TEXT("true") : TEXT("false"));
}

void AIP1PlayerState::SetTeam(EIP1Team NewTeam)
{
	// Only the server should assign teams.
	if (!HasAuthority())
	{
		return;
	}

	if(Team == NewTeam)
	{
		return;
	}

	Team = NewTeam;

	UE_LOG(LogTemp, Log,
		TEXT("SetTeam: %s"),
		*UEnum::GetValueAsString(Team));
	
	// The server doesn't automatically execute OnRep_Team
	// when it changes the value itself.
	OnRep_Team();
	
	ForceNetUpdate();
}

void AIP1PlayerState::SetSelectedRole(EIP1Role NewSelectedRole)
{
	if (!HasAuthority())
	{
		return;
	}
	
	if (SelectedRole == NewSelectedRole)
	{
		return;
	}
	
	SelectedRole = NewSelectedRole;
	
	// Notify the listen-server player's UI.
	OnSelectedRoleChanged.Broadcast(SelectedRole);
		
}

int32 AIP1PlayerState::GetSelectedSpawnPointID() const
{
	return SelectedSpawnPointID;
}

void AIP1PlayerState::SetSelectedSpawnPointID(int32 NewSpawnPointID)
{
	if (!HasAuthority())
	{
		return;
	}
	
	if (SelectedSpawnPointID == NewSpawnPointID)
	{
		return;
	}
	
	SelectedSpawnPointID = NewSpawnPointID;
	
	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][PlayerState] Player %s selected spawn point ID %d."),
		*GetPlayerName(), SelectedSpawnPointID);
	
	OnSelectedSpawnPointChanged.Broadcast(SelectedSpawnPointID);
}

EIP1DeploymentState AIP1PlayerState::GetDeploymentState() const
{
		return DeploymentState;
}

void AIP1PlayerState::SetDeploymentState(EIP1DeploymentState NewDeploymentState)
{
	if (!HasAuthority())
	{
		return;
	}

	if (DeploymentState == NewDeploymentState)
	{
		return;
	}

	DeploymentState = NewDeploymentState;

	UE_LOG(LogTemp, Log,
		TEXT("[SERVER][PlayerState] Player=%s, DeploymentState=%s"),
		*GetPlayerName(),
		*UEnum::GetValueAsString(DeploymentState));

	OnDeploymentStateChanged.Broadcast(
		DeploymentState);
}

bool AIP1PlayerState::IsDeploying() const
{
	return DeploymentState == EIP1DeploymentState::Deploying;
}

bool AIP1PlayerState::IsQueuedForDeployment() const
{
		return DeploymentState == EIP1DeploymentState::Queued;
}

EIP1PlayerLifeState AIP1PlayerState::GetLifeState() const
{
	return LifeState;
}

void AIP1PlayerState::SetLifeState(EIP1PlayerLifeState NewLifeState, float NewDownedEndTime)
{
	if (!HasAuthority())
	{
		return;
	}

	const bool bLifeStateChanged = LifeState != NewLifeState;
	const float EndTime = NewLifeState == EIP1PlayerLifeState::Downed ? NewDownedEndTime : 0.0f;
	if (!bLifeStateChanged && DownedEndTime == EndTime)
	{
		return;
	}

	LifeState = NewLifeState;
	DownedEndTime = EndTime;

	if (bLifeStateChanged)
	{
		OnRep_LifeState();
	}

	ForceNetUpdate();
}

void AIP1PlayerState::OnRep_LifeState()
{
	OnLifeStateChanged.Broadcast(LifeState);
}

bool AIP1PlayerState::IsAlive() const
{
	return LifeState == EIP1PlayerLifeState::Alive;
}

bool AIP1PlayerState::IsDowned() const
{
	return LifeState == EIP1PlayerLifeState::Downed;
}

bool AIP1PlayerState::IsDead() const
{
	return LifeState == EIP1PlayerLifeState::Dead;
}

float AIP1PlayerState::GetDownedEndTime() const
{
	return DownedEndTime;
}

float AIP1PlayerState::GetRemainingDownedTime() const
{
	if (!IsDowned() || DownedEndTime <= 0.0f)
	{
		return 0.0f;
	}

	const UWorld* World = GetWorld();
	
	if (!IsValid(World))
	{
		return 0.0f;
	}
	
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	
	if (!GameState)
	{
		return 0.0f;
	}

	return static_cast<float>(FMath::Max(0.0, DownedEndTime - GameState->GetServerWorldTimeSeconds()));
}

void AIP1PlayerState::OnRep_SelectedRole()
{
	UE_LOG(
		LogTemp,
		Log,
		TEXT("PlayerState: SelectedRole replicated: %s"),
		*UEnum::GetValueAsString(SelectedRole)
	);
	
	// Notify HUD / role selection UI.
	OnSelectedRoleChanged.Broadcast(SelectedRole);
	
	// One detail worth noting: OnRep_SelectedRole() is a client-side replication notification. 
	// If you want identical notification behavior on the server, 
	// call a shared handler explicitly from SetSelectedRole() as well.
}

void AIP1PlayerState::OnRep_SelectedSpawnPointID()
{
	UE_LOG(LogTemp, Log,
		TEXT("[CLIENT][PlayerState] SelectedSpawnPointID replicated: %d."),
		SelectedSpawnPointID);

	OnSelectedSpawnPointChanged.Broadcast(
		SelectedSpawnPointID);
}

void AIP1PlayerState::OnRep_DeploymentState()
{
	UE_LOG(LogTemp, Log,
		TEXT("[CLIENT][PlayerState] DeploymentState replicated: %s"),
		*UEnum::GetValueAsString(DeploymentState));

	OnDeploymentStateChanged.Broadcast(
		DeploymentState);
}

int32 AIP1PlayerState::GetSquadId() const
{
	return SquadId;
}

void AIP1PlayerState::SetSquadId(int32 NewSquadId)
{
	if (!HasAuthority())
	{
		return;
	}

	SquadId = NewSquadId;
	
	// RepNotify does not automatically run on the server.
	OnRep_SquadId();
	
	ForceNetUpdate();
}

bool AIP1PlayerState::IsSquadLeader() const
{
	return bIsSquadLeader;
}

void AIP1PlayerState::SetIsSquadLeader(bool bNewIsSquadLeader)
{
	if (!HasAuthority())
	{
		return;
	}

	bIsSquadLeader = bNewIsSquadLeader;
}

void AIP1PlayerState::AddKill()
{
	if (!HasAuthority())
	{
		return;
	}

	++Kills;

	// APlayerState::Score is a float
	SetScore(GetScore() + 100.f);
}

void AIP1PlayerState::AddDeath()
{
	if (!HasAuthority())
	{
		return;
	}

	++Deaths;
}

void AIP1PlayerState::OnRep_Team()
{
	UE_LOG(
	  LogTemp,
	  Warning,
	  TEXT("CLIENT: OnRep_Team | PlayerState: %s | Team: %d | Pawn: %s"),
	  *GetName(),
	  static_cast<int32>(Team),
	  *GetNameSafe(GetPawn())
  );
	
	OnTeamChanged.Broadcast(Team);
}

void AIP1PlayerState::OnRep_SquadId()
{
	// ToDo: Notify squad UI when membership changes.
}

void AIP1PlayerState::OnRep_IsSquadLeader()
{
	// ToDo: Notifty squad UI when leadership changes. 
}

void AIP1PlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AIP1PlayerState, Team);
	DOREPLIFETIME(AIP1PlayerState, SquadId);
	DOREPLIFETIME(AIP1PlayerState, bIsSquadLeader);
	DOREPLIFETIME(AIP1PlayerState, SelectedRole);
	DOREPLIFETIME(AIP1PlayerState, SelectedSpawnPointID);
	DOREPLIFETIME(AIP1PlayerState, DeploymentState);
	DOREPLIFETIME(AIP1PlayerState, LifeState);
	DOREPLIFETIME(AIP1PlayerState, DownedEndTime);
}

