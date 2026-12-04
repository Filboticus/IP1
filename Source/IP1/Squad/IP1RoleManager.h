// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IP1Role.h"
#include "IP1RoleManager.generated.h"

class AIP1GameState;
class AIP1PlayerState;
class UIP1SquadManager;

/**
 *  Role Manager!
 */
UCLASS()
class IP1_API UIP1RoleManager : public UObject
{
	GENERATED_BODY()
	
public: 
	
	// Initialization
	void Initialize(AIP1GameState* InGameState);
	
	/**
	* Attempts to assign a role to a player.
	*
	* Server-authoritative.
	*
	* @param PlayerState Player requesting the role.
	* @param RequestedRole Role to assign.
	* @return True if the assignment succeeded.
	*/
	bool AssignPlayerToRole(AIP1PlayerState* PlayerState, EIP1Role RequestedRole);
	
	// Removes a player from Role
	bool RemovePlayerFromRole(AIP1PlayerState* Player);
	
	// Validation
	bool CanSelectRole(int32 SquadID, EIP1Role RequestedRole, AIP1PlayerState* RequestingPlayer) const;
	
	bool IsRoleAvailable(int32 SquadID, AIP1PlayerState* PlayerState, EIP1Role RequestedRole, const AIP1PlayerState* ExcludedPlayer = nullptr) const;
	
	bool IsPlayerRoleValid(AIP1PlayerState* PlayerState) const;
	
	// Role limits and counts
	int32 GetRoleLimit(EIP1Role Role) const;
	
	int32 CountPlayersWithRole(int32 SquadID, AIP1PlayerState* PlayerState, EIP1Role RequestedRole, const AIP1PlayerState* ExcludedPlayer = nullptr) const;

	// UI
	UFUNCTION(BlueprintCallable, Category = "Roles")
	static FText GetRoleNameText(EIP1Role Role);
	
	UFUNCTION(BlueprintPure, Category = "Roles")
	TArray<EIP1Role> GetAllRoles() const;
	
private:
	UPROPERTY(Transient)
	TObjectPtr<AIP1GameState> OwningGameState = nullptr;
	
	// Authoritative role data, maintained by this manager.
	//UPROPERTY()
	//TArray<EIP1Role> Roles;
	
	UIP1SquadManager* GetSquadManager() const;
	
};
