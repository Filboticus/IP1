// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "IP1/GameModes/IP1TeamTypes.h"
#include "IP1/Spawn//IP1DeploymentTypes.h"
#include "IP1/Squad/IP1Role.h"
#include "IP1PlayerLifeStateTypes.h"
#include "IP1PlayerState.generated.h"

/**
 * AIP1PlayerState
 *
 *	Base player state class used by this project.
 */

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1OnTeamChanged, EIP1Team, NewTeam);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1OnSelectedRoleChanged, EIP1Role, NewRole);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1OnSelectedSpawnPointChanged, int32, NewSpawnPointID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1OnDeploymentStateChanged, EIP1DeploymentState, NewDeploymentState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1OnLifeStateChanged, EIP1PlayerLifeState, NewLifeState);

UCLASS()
class IP1_API AIP1PlayerState : public APlayerState
{
	GENERATED_BODY()

public:

	AIP1PlayerState();
	
	// Team Identity
	UPROPERTY(ReplicatedUsing = OnRep_Team, BlueprintReadOnly, Category = "Player|Team")
	EIP1Team Team = EIP1Team::None;

	UFUNCTION(BlueprintCallable, Category = "Player|Team")
	void SetTeam(EIP1Team NewTeam);

	UFUNCTION(BlueprintCallable, Category = "Player|Team")
	EIP1Team GetTeam() const {return Team;}

	// ----------------------------------------
	// Role Selection
	// ----------------------------------------
	
	UFUNCTION(BlueprintPure, Category = "Player|Role")
	EIP1Role GetSelectedRole() const { return SelectedRole; }
	
	// Called only by authoritative server logic.
	void SetSelectedRole(EIP1Role NewSelectedRole);
	
	// ----------------------------------------
	// Spawn Point Selection
	// ----------------------------------------
	
	UFUNCTION(BlueprintPure, Category = "Player|Spawn")
	int32 GetSelectedSpawnPointID() const;
	
	void SetSelectedSpawnPointID(int32 NewSpawnPointID);
	
	UPROPERTY(BlueprintAssignable, Category = "Player|Spawn")
	FIP1OnSelectedSpawnPointChanged OnSelectedSpawnPointChanged;
	
	// ----------------------------------------
	// Deployment State
	// ----------------------------------------
	
	UFUNCTION(BlueprintPure, Category = "Deployment")
	EIP1DeploymentState GetDeploymentState() const;

	
	void SetDeploymentState(EIP1DeploymentState NewDeploymentState);

	UPROPERTY(BlueprintAssignable, Category = "Deployment")
	FIP1OnDeploymentStateChanged OnDeploymentStateChanged;
	
	UFUNCTION(BlueprintPure, Category = "Deployment")
	bool IsQueuedForDeployment() const;

	UFUNCTION(BlueprintPure, Category = "Deployment")
	bool IsDeploying() const;

	UFUNCTION(BlueprintPure, Category = "Player|Life State")
	EIP1PlayerLifeState GetLifeState() const;

	// Called by the server. The optional deadline uses synchronized server world time.
	void SetLifeState(EIP1PlayerLifeState NewLifeState, float NewDownedEndTime = 0.0f);

	UFUNCTION(BlueprintPure, Category = "Player|Life State")
	bool IsAlive() const;

	UFUNCTION(BlueprintPure, Category = "Player|Life State")
	bool IsDowned() const;

	UFUNCTION(BlueprintPure, Category = "Player|Life State")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "Player|Life State")
	float GetDownedEndTime() const;

	UFUNCTION(BlueprintPure, Category = "Player|Life State")
	float GetRemainingDownedTime() const;

	UPROPERTY(BlueprintAssignable, Category = "Player|Life State")
	FIP1OnLifeStateChanged OnLifeStateChanged;

private:
	UPROPERTY(ReplicatedUsing = OnRep_LifeState)
	EIP1PlayerLifeState LifeState = EIP1PlayerLifeState::AwaitingDeployment;

	UPROPERTY(Replicated)
	float DownedEndTime = 0.0f;

	UFUNCTION()
	void OnRep_LifeState();

	// ----------------------------------------
	// Replicated Role Selection
	// ----------------------------------------
	
	UPROPERTY(ReplicatedUsing = OnRep_SelectedRole, BlueprintReadOnly, Category = "Player|Role",  meta = (AllowPrivateAccess = "true"))
	EIP1Role SelectedRole = EIP1Role::None;
	
	UFUNCTION()
	void OnRep_SelectedRole();
	
	// ----------------------------------------
	// Replicated Spawn Point Selection
	// ----------------------------------------
	
	UPROPERTY(ReplicatedUsing = OnRep_SelectedSpawnPointID)
	int32 SelectedSpawnPointID = INDEX_NONE;
	
	UFUNCTION()
	void OnRep_SelectedSpawnPointID();
	
	// ----------------------------------------
	// Replicated Deployment State
	// ----------------------------------------

	UPROPERTY(ReplicatedUsing = OnRep_DeploymentState)
	EIP1DeploymentState DeploymentState = EIP1DeploymentState::Configuring;

	UFUNCTION()
	void OnRep_DeploymentState();

	// Squad membership

public:
	UPROPERTY(ReplicatedUsing = OnRep_SquadID, BlueprintReadOnly, Category = "Squad")
	int32 SquadId = INDEX_NONE;

	UFUNCTION(BlueprintPure, Category = "Squad")
	int32 GetSquadId() const;

	// Called by the authoritativbe squad manager. 
	UFUNCTION(BlueprintCallable, Category = "Squad")
	void SetSquadId(int32 NewSquadId);
	
	// Squad leadership
	UPROPERTY(ReplicatedUsing = OnRep_IsSquadLeader)
	bool bIsSquadLeader = false;
	
	UFUNCTION(BlueprintPure, Category = "Squad")
	bool IsSquadLeader() const;

	UFUNCTION(BlueprintCallable, Category = "Squad")
	void SetIsSquadLeader(bool bNewIsSquadLeader);
	
	// Combat statistics
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Player|Stats")
	int32 Kills = 0;
	
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Player|Stats")
	int32 Deaths = 0;

	UFUNCTION(BlueprintCallable, Category = "Player|Stats")
	void AddKill();

	UFUNCTION(BlueprintCallable, Category = "Player|Stats")
	void AddDeath();

	UPROPERTY(BlueprintAssignable, Category = "Player|Team")
	FIP1OnTeamChanged OnTeamChanged;
	
	UPROPERTY(BlueprintAssignable, Category = "Player|Roles")
	FIP1OnSelectedRoleChanged OnSelectedRoleChanged;

protected:
	
	virtual void BeginPlay() override;
	
	// Called on clients when Team is replicated.
	UFUNCTION()
	void OnRep_Team();

	// Called on clients when SquadID is replicated
	UFUNCTION()
	void OnRep_SquadId();

	// Called on clients when IsSquadLeader is replicated
	UFUNCTION()
	void OnRep_IsSquadLeader();

	// Use inherited APlayerState functions for:
	// Player name: SetPlayerName() / GetPlayerName()
	// Score:       SetScore() / GetScore()

public:
	
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
};
