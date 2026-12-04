// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IP1SpawnPointData.h"
#include "IP1/GameModes/IP1GameMode.h"
#include "IP1SpawnPointSummary.h"
#include "IP1DeploymentTypes.h"
#include "TimerManager.h"
#include "IP1SpawnManager.generated.h"

class AIP1GameState;
class AIP1PlayerState;
class AIP1PlayerStart;
class AIP1PlayerController;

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
	
	// ----------------------------------------
	// Deployment Validation
	// ----------------------------------------
	
	EIP1DeploymentValidationResult ValidatePlayerDeployment(AIP1PlayerController* PlayerController) const;
	
	bool CanPlayerDeploy(AIP1PlayerController* PlayerController) const;
	
	// ----------------------------------------
	// Deployment Queue
	// ----------------------------------------

	bool QueuePlayerForDeployment(AIP1PlayerController* PlayerController);

	bool RemovePlayerFromDeploymentQueue(AIP1PlayerController* PlayerController);

	bool IsPlayerQueuedForDeployment(const AIP1PlayerController* PlayerController) const;

	void RefreshPlayerDeploymentQueue(AIP1PlayerController* PlayerController);

	int32 GetDeploymentQueueCount() const;

	void CleanupDeploymentQueue();
	
	void RefreshAllQueuedPlayers();
	
	// ----------------------------------------
	// Spawn Wave
	// ----------------------------------------

	void StartSpawnWaveTimer();

	void StopSpawnWaveTimer();

	bool IsSpawnWaveTimerActive() const;

	float GetSpawnWaveInterval() const;
	
	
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
	
	// ----------------------------------------
	// Deployment Queue Data
	// ----------------------------------------

	UPROPERTY()
	TArray<TWeakObjectPtr<AIP1PlayerController>> DeploymentQueue;
	
	// ----------------------------------------
	// Spawn Wave Configuration
	// ----------------------------------------

	UPROPERTY(EditDefaultsOnly, Category = "Spawn Wave",
		meta = (ClampMin = "1.0"))
	float SpawnWaveInterval = 20.0f;

	// ----------------------------------------
	// Spawn Wave Timer
	// ----------------------------------------

	FTimerHandle SpawnWaveTimerHandle;

	bool bSpawnWaveRunning = false;

	double NextScheduledSpawnWaveTime = 0.0;

	// ----------------------------------------
	// Spawn Wave Functions
	// ----------------------------------------

	void ScheduleNextSpawnWave();

	void HandleSpawnWave();

	void ProcessDeploymentQueue();
	
};
