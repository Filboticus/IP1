// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerStart.h"
#include "IP1/GameModes/IP1TeamTypes.h"
#include "IP1SpawnPointTypes.h"
#include "IP1PlayerStart.generated.h"

UCLASS()
class IP1_API AIP1PlayerStart : public APlayerStart
{
	GENERATED_BODY()

public:
	// Declare constructor taking FObjectInitializer
	AIP1PlayerStart(const FObjectInitializer& ObjectInitializer);
	
	// Spawn point getters.
	UFUNCTION(BlueprintPure, Category = "Spawn")
	int32 GetSpawnPointID() const;
	
	UFUNCTION(BlueprintPure, Category = "Spawn")
	FText GetSpawnPointName() const;
	
	UFUNCTION(BlueprintPure, Category = "Spawn")
	EIP1Team GetTeam() const;
	
	UFUNCTION(BlueprintPure, Category = "Spawn")
	EIP1SpawnPointType GetSpawnPointType() const;
	
	UFUNCTION(BlueprintPure, Category = "Spawn")
	bool IsSpawnEnabled() const;

protected:
	// Unique identifier for the spawn point. s
	UPROPERTY(EditInstanceOnly, Category = "Spawn")
	int32 SpawnPointID = INDEX_NONE;
	
	// Name displayed in the deployment UI.
	UPROPERTY(EditInstanceOnly, Category = "Spawn")
	FText SpawnPointName;
	
	// Type of spawn point
	UPROPERTY(EditInstanceOnly, Category = "Spawn")
	EIP1SpawnPointType SpawnPointType = EIP1SpawnPointType::None;
	
	// Team permitted to use this spawn point. 
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn")
	EIP1Team Team = EIP1Team::None;
	
	// Whether the spawn point is available.
	UPROPERTY(EditInstanceOnly, Category = "Spawn")
	bool bIsSpawnEnabled = true;
	
	
};
