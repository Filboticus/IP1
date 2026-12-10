// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "IP1/GameModes/IP1TeamTypes.h"
#include "IP1PlayerLifeStateTypes.h"
#include "IP1PlayerController.generated.h"

class UInputMappingContext;
class UIP1DeploymentWidget;
class UIP1InfantryMovementDebugWidget;
class AIP1PlayerState;

/**
 * 
 */
UCLASS()
class IP1_API AIP1PlayerController : public APlayerController
{
	GENERATED_BODY()

	AIP1PlayerController();

	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	TSubclassOf<UUserWidget> HUDWidgetClass;
	
	UPROPERTY(EditDefaultsOnly, Category = "UI|Team Selection")
	TSubclassOf<UUserWidget> TeamSelectionWidgetClass;
	
	UPROPERTY()
	TObjectPtr<UUserWidget> HUDWidget;
	
	UPROPERTY()
	TObjectPtr<UUserWidget> TeamSelectionWidget;
	
	

protected:
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* InputMappingContext;

public:
	UFUNCTION(Exec)
	void ToggleInfantryMovementDebug();

	
	// Called by the server to display team selection.
	UFUNCTION(Client, Reliable)
	void Client_ShowTeamSelection();
	
	UFUNCTION(Client, Reliable)
	void Client_TeamSelectionComplete();
	
	UFUNCTION(Client, Reliable)
	void Client_ShowDeploymentScreen();
	
	UFUNCTION(Client, Reliable)
	void Client_DeploymentScreenComplete();
	
	// Called by the UI when a player chooses a team.
	UFUNCTION(Server, Reliable)
	void Server_RequestTeamSelection(EIP1Team TeamID);
	
	UFUNCTION(BlueprintCallable, Category = "Team Selection")
	void SelectAllies();
	
	UFUNCTION(BlueprintCallable, Category = "Team Selection")
	void SelectAxis();
	
	// Squad
	UFUNCTION(BlueprintCallable, Category = "Squad")
	void RequestJoinSquad(int32 SquadID);
	
	UFUNCTION(Server, Reliable)
	void ServerRequestJoinSquad(int32 SquadID);
	
	UFUNCTION(BlueprintCallable, Category = "Squad")
	void RequestCreateSquad();
	
	UFUNCTION(Server, Reliable)
	void ServerRequestCreateSquad();
	
	// Combat role
	UFUNCTION(BlueprintCallable, Category = "Player|Role")
	void RequestRoleSelection(EIP1Role RequestedRole);

	UFUNCTION(Server, Reliable)
	void ServerRequestRoleSelection(EIP1Role RequestedRole);

	UFUNCTION(Client, Reliable)
	void ClientRoleSelectionRejected();
	
	// ----------------------------------------
	// Spawn Point Selection RPCs
	// ----------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Player|Spawn")
	void RequestSpawnPointSelection(int32 RequestedSpawnPointID);
	
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Spawn")
	void ServerRequestSpawnPointSelection(int32 RequestedSpawnPointID);
	
	UFUNCTION(Client, Reliable)
	void ClientSpawnPointSelectionRejected();
	
	UFUNCTION(BlueprintImplementableEvent, Category = "Spawn")
	void BP_OnSpawnPointSelectionRejected();
	
	// ----------------------------------------
	// Deployment Client Notifications
	// ----------------------------------------

	UFUNCTION(Client, Reliable)
	void ClientDeploymentSucceeded();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnRep_PlayerState() override;
	virtual void OnPossess(APawn* InPawn) override;
	
	UFUNCTION(BlueprintCallable, Category = "Team Selection")
	void ShowTeamSelection();
	
	UFUNCTION(BlueprintCallable, Category = "Team Selection")
	void HideTeamSelection();
	
	/*
	 *** Deployment ***
	 */
	
	UFUNCTION(BlueprintCallable, Category = "Deployment")
	void ShowDeploymentScreen();
	
	UFUNCTION(BlueprintCallable, Category = "Deployment")
	void HideDeploymentScreen();
	
public:
	UFUNCTION(BlueprintPure, Category = "Deployment")
	bool IsDeploymentScreenOpen() const;
	
protected:
	UPROPERTY(EditDefaultsOnly, Category = "UI|Deployment")
	TSubclassOf<UIP1DeploymentWidget> DeploymentWidgetClass;
	
	UPROPERTY(Transient)
	TObjectPtr<UIP1DeploymentWidget> DeploymentWidget;

private:
	UPROPERTY(Transient)
	TObjectPtr<UIP1InfantryMovementDebugWidget> InfantryMovementDebugWidget;

	void RefreshLifeStateBinding();
	void ShowDeathScreen();
	void HideDeathScreen();

	UFUNCTION()
	void HandleLifeStateChanged(EIP1PlayerLifeState NewLifeState);

	UPROPERTY(EditDefaultsOnly, Category = "UI|Death")
	TSubclassOf<UUserWidget> DeathScreenWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> DeathScreenWidget;

	TWeakObjectPtr<AIP1PlayerState> BoundLifeStatePlayerState;
};
