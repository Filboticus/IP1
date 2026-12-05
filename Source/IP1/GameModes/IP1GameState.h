// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "IP1MatchTypes.h"
#include "IP1/Squad/IP1Role.h"
#include "IP1/Squad/IP1SquadSummary.h"
#include "IP1/Squad/IP1SquadData.h"
#include "IP1/Spawn/IP1SpawnPointSummary.h"
#include "IP1GameState.generated.h"

class UIP1SquadManager;
class UIP1RoleManager;
class UIP1SpawnManager;

/**
 * 
 */

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIP1OnSquadSummariesChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIP1OnSpawnPointSummariesChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIP1OnSpawnWaveTimeChanged);

UCLASS()
class IP1_API AIP1GameState : public AGameState
{
	GENERATED_BODY()

public:

	AIP1GameState();

	virtual void BeginPlay() override;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	bool AreGameplayManagersInitialized() const;

	// Current phase of the match.
	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase, BlueprintReadOnly, Category = "Match")
	EIP1MatchPhase MatchPhase = EIP1MatchPhase::WaitingToStart;

	// Server world time when the current countdown expires.
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float MatchEndServerTime = 0.0f;

	// Server-side functions used by GameMode.
	void SetMatchPhase(EIP1MatchPhase NewPhase);

	void SetMatchEndServerTime(float NewEndTime);

	// Available to C++ and Blueprints
	UFUNCTION(BlueprintPure, Category = "Match")
	float GetMatchTimeRemaining() const;
	
	UFUNCTION(BlueprintPure, Category = "Match")
	EIP1MatchPhase GetMatchPhase() const;

	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsDeploymentAllowed() const;

	UFUNCTION(BlueprintPure, Category = "Match")
	FString GetMatchPhaseString() const;
	
	// Returns the authoritative SquadManager on the server.
	UFUNCTION(BlueprintPure, Category = "Squads")
	UIP1SquadManager* GetSquadManager() const;
	
	// Returns the authoritative RoleManager on the server.
	UFUNCTION(BlueprintPure, Category = "Squads")
	UIP1RoleManager* GetRoleManager() const;
	
	// Returns the authoritative SpawnManger on the server. 
	UFUNCTION(BlueprintPure, Category = "Squads")
	UIP1SpawnManager* GetSpawnManager() const;
	
	// Replicated snapshot of the authoritative squad roster.
	UPROPERTY(ReplicatedUsing = OnRep_ReplicatedSquads, BlueprintReadOnly, Category = "Squads")
	TArray<FIP1SquadData> ReplicatedSquads;

	// Called by the manager to publish authoritative squad data.
	void UpdateReplicatedSquads(const TArray<FIP1SquadData>& NewSquads);
	
	UPROPERTY(BlueprintAssignable, Category = "Squads")
	FIP1OnSquadSummariesChanged OnSquadSummariesChanged;
	
	// Read-only access for the deployment UI.
	UFUNCTION(BlueprintPure, Category = "Squads")
	TArray<FIP1SquadSummary> GetSquadSummaries() const;
	
	// Server publishes the latest squad summaries.
	void PublishSquadSummaries(const TArray<FIP1SquadSummary>& NewSummaries);
	
	UPROPERTY(ReplicatedUsing = OnRep_SelectedRole, BlueprintReadOnly, Category = "Roles")
	EIP1Role SelectedRole = EIP1Role::None;
	
	
	// ----------------------------------------
	// Spawn Point Summaries
	// ----------------------------------------
	
	// Read-only access for the deployment UI.
	UFUNCTION(BlueprintPure, Category = "Spawns")
	TArray<FIP1SpawnPointSummary> GetSpawnPointSummaries() const;
	
	// Server publishes the latest spawn summaries.
	void PublishSpawnPointSummaries(const TArray<FIP1SpawnPointSummary>& NewSummaries);
	
	UPROPERTY(BlueprintAssignable, Category = "Spawns")
	FIP1OnSpawnPointSummariesChanged OnSpawnPointSummariesChanged;
	
	// ----------------------------------------
	// Spawn Wave
	// ----------------------------------------

	UFUNCTION(BlueprintPure, Category = "Spawn Wave")
	double GetNextSpawnWaveTime() const;
	
	UFUNCTION(BlueprintPure, Category = "Spawn Wave")
	float GetTimeUntilNextSpawnWave() const;

	UFUNCTION(BlueprintPure, Category = "Spawn Wave")
	bool IsSpawnWaveActive() const;
	
	void SetNextSpawnWaveTime(double NewSpawnWaveTime);

	UPROPERTY(BlueprintAssignable, Category = "Spawn Wave")
	FIP1OnSpawnWaveTimeChanged OnSpawnWaveTimeChanged;
	
	void RefreshSpawnWaveTimerState();

private:
	bool bGameplayManagersInitialized = false;
	
	// Server-authoritative Squad Manager.
	UPROPERTY(Transient)
	TObjectPtr<UIP1SquadManager> SquadManager = nullptr;
	
	// Server-authoritative Role Manager.
	UPROPERTY(Transient)
	TObjectPtr<UIP1RoleManager> RoleManager = nullptr;
	
	// Server-authoritative Spawn Manger.
	UPROPERTY(Transient)
	TObjectPtr<UIP1SpawnManager> SpawnManager = nullptr;
	
	// ----------------------------------------
	// Replicated Squad Data
	// ----------------------------------------
	
	UPROPERTY(ReplicatedUsing = OnRep_SquadSummaries)
	TArray<FIP1SquadSummary> SquadSummaries;
	
	UFUNCTION()
	void OnRep_SquadSummaries();
	
	// ----------------------------------------
	// Replicated Spawn Point Data
	// ----------------------------------------
	
	UPROPERTY(ReplicatedUsing = OnRep_SpawnPointSummaries)
	TArray<FIP1SpawnPointSummary> SpawnPointSummaries;
	
	UFUNCTION()
	void OnRep_SpawnPointSummaries();
	
	// ----------------------------------------
	// Replicated Spawn Wave Data
	// ----------------------------------------

	UPROPERTY(ReplicatedUsing = OnRep_NextSpawnWaveTime)
	double NextSpawnWaveTime = 0.0;

	UFUNCTION()
	void OnRep_NextSpawnWaveTime();

protected:
	UFUNCTION()
	void OnRep_MatchPhase();

	UFUNCTION()
	void OnRep_ReplicatedSquads();
	
	UFUNCTION()
	void OnRep_SelectedRole();

public:
	void virtual GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
