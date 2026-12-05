// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "IP1DeploymentWidget.h"
#include "TimerManager.h"
#include "UIP1DeploymentQueueWidget.generated.h"

/**
 * 
 */
UCLASS()
class IP1_API UIP1DeploymentQueueWidget : public UIP1DeploymentWidget
{
	GENERATED_BODY()
	
protected:

	// Widget lifecycle.

	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;

	// Deployment status handlers.

	UFUNCTION()
	void HandleDeploymentStatusChanged(EIP1DeploymentStatus NewStatus);

	// Blueprint events.

	UFUNCTION(BlueprintImplementableEvent,Category = "Deployment")
	void BP_ApplyDeploymentStatus(EIP1DeploymentStatus NewStatus);
	
	// Spawn wave countdown.

	void StartSpawnWaveCountdown();

	void StopSpawnWaveCountdown();

	void RefreshSpawnWaveTimer();
	
	// Spawn wave delegate handlers.

	UFUNCTION()
	void HandleSpawnWaveTimeChanged();
	
	UFUNCTION(BlueprintImplementableEvent, Category = "Deployment")
	void BP_UpdateSpawnWaveTimer(const FText& TimerText);
	
private:
	FTimerHandle SpawnWaveCountdownTimerHandle;

	int32 CachedSpawnWaveSeconds = INDEX_NONE;

	bool bHasInitializedSpawnWaveCountdown = false;
};
