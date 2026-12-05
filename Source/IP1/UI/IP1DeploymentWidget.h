// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "IP1/GameModes/IP1TeamTypes.h"
#include "IP1/Squad/IP1Role.h"
#include "IP1/Spawn/IP1DeploymentTypes.h"
#include "IP1DeploymentWidget.generated.h"

class AIP1GameState;
class AIP1PlayerState;
/**
 * 
 */

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1OnDeploymentStatusChanged, EIP1DeploymentStatus, NewStatus);

UCLASS()
class IP1_API UIP1DeploymentWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
	
	UFUNCTION(BlueprintCallable, Category = "Deployment")
	void RefreshDeploymentUI();
	
	UFUNCTION(BlueprintPure, Category = "Deployment")
	AIP1GameState* GetCachedGameState() const;

	UFUNCTION(BlueprintPure, Category = "Deployment")
	AIP1PlayerState* GetCachedPlayerState() const;

	UFUNCTION(BlueprintPure, Category = "Deployment|Team")
	EIP1Team GetLocalPlayerTeam() const;
	
	UFUNCTION(BlueprintPure, Category = "Deployment|Role")
	EIP1Role GetLocalPlayerRole() const;
	
	UFUNCTION(BlueprintPure, Category = "Deployment|Queue")
	EIP1DeploymentStatus GetDeploymentStatus() const;
	
	UPROPERTY(BlueprintAssignable, Category = "Deployment")
	FIP1OnDeploymentStatusChanged OnDeploymentStatusChanged;

protected:
	
	virtual void NativeConstruct() override;
	
	virtual void NativeDestruct() override;
	
	UFUNCTION()
	void HandleSquadSummariesChanged();

	UFUNCTION()
	void HandleTeamChanged(EIP1Team NewTeam);

	UFUNCTION()
	void HandleSelectedRoleChanged(EIP1Role NewRole);

	UFUNCTION()
	void HandleSelectedSpawnPointChanged(int32 NewSpawnPointID);

	UFUNCTION()
	void HandleSpawnPointSummariesChanged();
	
	UFUNCTION(BlueprintImplementableEvent, Category = "Deployment|Squad")
	void BP_RefreshSquadList();
	
	UFUNCTION(BlueprintImplementableEvent, Category = "Deployment|Role")
	void BP_RefreshRoleList();
	
	UFUNCTION(BlueprintImplementableEvent, Category = "Deployment|Spawn")
	void BP_RefreshSpawnPointList();

	UFUNCTION(BlueprintImplementableEvent, Category = "Deployment|Queue")
	void BP_RefreshDeploymentQueue();
	
	UPROPERTY()
	TObjectPtr<AIP1GameState> CachedGameState = nullptr;

	UPROPERTY()
	TObjectPtr<AIP1PlayerState> CachedPlayerState = nullptr;
	
	UFUNCTION()
	void RefreshDeploymentStatus();

private: 
	UPROPERTY(Transient)EIP1DeploymentStatus CachedDeploymentStatus = EIP1DeploymentStatus::Unavailable;
	bool bHasInitializedDeploymentStatus = false;
};
