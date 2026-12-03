// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1SpawnManager.h"
#include "IP1/Player/IP1PlayerState.h"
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

