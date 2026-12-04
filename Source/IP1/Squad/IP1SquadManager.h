// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IP1SquadData.h"
#include "IP1SquadSummary.h"
#include "IP1/GameModes/IP1TeamTypes.h"
#include "IP1/Squad/IP1Role.h"
#include "IP1SquadManager.generated.h"

class AIP1GameState;
class AIP1PlayerState;
class UIP1RoleManager;

/**
 * 
 */
UCLASS(BlueprintType)
class IP1_API UIP1SquadManager : public UObject
{
	GENERATED_BODY()

public:
	// Initialize the manager with its owning GameState.
	void Initialize(AIP1GameState* InGameState);

	// Create a squad and returns its ID, or INDEX_NONE on failure.
	bool CreateSquad(AIP1PlayerState* CreatingPlayer);
	
	// Create a squad to test 
	bool CreateTestSquad(EIP1Team Team);

	// Assigns a player to an existing squad.
	bool AssignPlayerToSquad(AIP1PlayerState* PlayerState, int32 SquadId);

	// Removes a player from their current squad.
	bool RemovePlayerFromSquad(AIP1PlayerState* PlayerState);

	// Retrieves a copy of the squad data.
	bool GetSquadById(int32 SquadId, FIP1SquadData& OutSquad) const;
	
	// // Returns read-only squad data for the specified SquadID.
	const FIP1SquadData* FindSquadById(int32 SquadId) const;

	//Returns the squad roster for server-side inspection.
	const TArray<FIP1SquadData>& GetSquads() const
	{
		return Squads;
	}
	
	// Does the Player belong to a Valid Squad
	bool IsPlayerInValidSquad(const AIP1PlayerState* PlayerState) const;
	
	// UI 
	TArray<FIP1SquadSummary> BuildSquadSummaries() const;

	void RefreshSquadSummaries();
	
	UFUNCTION(BlueprintPure, Category = "Squads")
	static FText GetSquadNameText(EIP1SquadName SquadName);
	
	
private:
	UPROPERTY()
	TObjectPtr<AIP1GameState> OwningGameState = nullptr;

	// Authoritative squad data, maintained by this manager.
	UPROPERTY()
	TArray<FIP1SquadData> Squads;

	int32 NextSquadId = 1;

	int32 FindSquadIndexById(int32 SquadID) const;

	void RemovePlayerFromSquadInternal(AIP1PlayerState* PlayerState);
	
	// Find the next available squad name.
	EIP1SquadName FindNextAvailableSquadName(EIP1Team Team) const;
	
	// Role Manager Getter
	UIP1RoleManager* GetRoleManager() const;
};
