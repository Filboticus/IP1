#pragma once

#include "CoreMinimal.h"
#include "IP1/GameModes/IP1TeamTypes.h"
#include "IP1SpawnPointTypes.h"
#include "IP1SpawnPointSummary.generated.h"

USTRUCT(BlueprintType)
struct FIP1SpawnPointSummary
{
    GENERATED_BODY()
    
    // Unique identifier for this spawn point.
    UPROPERTY(BlueprintReadOnly, Category = "Spawn")
    int32 SpawnPointID = INDEX_NONE;
    
    // Team that owns this spawn point.
    UPROPERTY(BlueprintReadOnly, Category = "Spawn")
    EIP1Team Team = EIP1Team::None;
    
    // Type of spawn point.
    UPROPERTY(BlueprintReadOnly, Category = "Spawn")
    EIP1SpawnPointType SpawnPointType = EIP1SpawnPointType::None;
    
    // World location used for deployment map markers.
    UPROPERTY(BlueprintReadOnly, Category = "Spawn")
    FVector WorldLocation = FVector::ZeroVector;
    
    // Wether players can currently use this spawn.
    UPROPERTY(BlueprintReadOnly, Category = "Spawn")
    bool bIsSpawnEnabled = false;
};