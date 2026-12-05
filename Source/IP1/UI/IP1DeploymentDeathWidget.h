// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "IP1DeploymentWidget.h"
#include "TimerManager.h"
#include "IP1DeploymentDeathWidget.generated.h"

enum class EIP1PlayerLifeState : uint8;

/**
 * 
 */
UCLASS()
class IP1_API UIP1DeploymentDeathWidget : public UIP1DeploymentWidget
{
	GENERATED_BODY()
	
protected:

	// Widget lifecycle.
	
	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;
	
	// Life state handlers.
	
	UFUNCTION()
	void HandleLifeStateChanged(EIP1PlayerLifeState NewLifeState);
	
	// Blueprint events.
	
	UFUNCTION(BlueprintImplementableEvent, Category = "Death")
	void BP_ApplyLifeState(EIP1PlayerLifeState NewLifeState);
	
	// Redeployment countdown.

	void StartRedeploymentCountdown();

	void StopRedeploymentCountdown();

	void RefreshRedeploymentTimer();
	
	UFUNCTION(BlueprintImplementableEvent, Category = "Death")
	void BP_UpdateRedeploymentTimer(const FText& TimerText);
	
private:
	FTimerHandle RedeploymentCountdownTimerHandle;

	int32 CachedRedeploymentSeconds = INDEX_NONE;

	bool bHasInitializedRedeploymentCountdown = false;
};
