// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1SpawnManager.h"
#include "IP1PlayerStart.h"
#include "IP1/GameModes/IP1GameState.h"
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
	return nullptr;
}
