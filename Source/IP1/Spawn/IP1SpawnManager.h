// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IP1SpawnPointData.h"
#include "IP1SpawnPointSummary.h"
#include "IP1SpawnManager.generated.h"

class AIP1GameState;
class AIP1PlayerState;
class AIP1PlayerStart;

/**
 * 
 */
UCLASS()
class IP1_API UIP1SpawnManager : public UObject
{
	GENERATED_BODY()
	
public:
	
	// ----------------------------------------
	// Initialization
	// ----------------------------------------
	
	void Initialize(AIP1GameState* InGameState);
	
	// ----------------------------------------
	// Spawn Point Registration
	// ----------------------------------------
	
	void RegisterLevelSpawnPoints();
	
	bool RegisterSpawnPoint(AIP1PlayerStart* PlayerStart);
	
	// ----------------------------------------
	// Spawn Point Queries
	// ----------------------------------------

	AIP1PlayerStart* FindSpawnPointByID(int32 SpawnPointID) const;
	
	TArray<FIP1SpawnPointSummary> BuildSpawnPointSummaries() const;
	
	int32 GetRegisteredSpawnPointCount() const
	{
		return SpawnPoints.Num();
	}
	
	// ----------------------------------------
	// Spawn Point Selection
	// ----------------------------------------

	bool CanSelectSpawnPoint(
		const AIP1PlayerState* PlayerState,
		int32 SpawnPointID) const;

	bool AssignPlayerToSpawnPoint(
		AIP1PlayerState* PlayerState,
		int32 SpawnPointID);

	bool RemovePlayerFromSpawnPoint(
		AIP1PlayerState* PlayerState);
	
	// ----------------------------------------
	// UI
	// ----------------------------------------
	
	void RefreshSpawnPointSummaries();
	
private:
	
	// ----------------------------------------
	// Manager Ownership
	// ----------------------------------------
	
	UPROPERTY()
	TObjectPtr<AIP1GameState> OwningGameState;
	
	// ----------------------------------------
	// Authoritative Spawn Point Data
	// ----------------------------------------
	
	UPROPERTY()
	TArray<FIP1SpawnPointData> SpawnPoints;
	
};
