#pragma once

#include "CoreMinimal.h"
#include "IP1PlayerStart.h"
#include "IP1SpawnPointData.generated.h"

USTRUCT()
struct FIP1SpawnPointData
{
	GENERATED_BODY()
	
	// Unique identifier for this spawn point. 
	UPROPERTY()
	int32 SpawnPointID = INDEX_NONE;
	
	// Reference to the registered PlayerStart actor. 
	UPROPERTY()
	TObjectPtr<AIP1PlayerStart> PlayerStart = nullptr;
	
	// Validate the requested spawn point.
	bool IsValidSpawnPoint() const
	{
		return IsValid(PlayerStart.Get()) && SpawnPointID != INDEX_NONE;
	}
};