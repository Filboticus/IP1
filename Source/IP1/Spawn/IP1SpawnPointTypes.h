#pragma once

#include "CoreMinimal.h"
#include "IP1SpawnPointTypes.generated.h"

UENUM(BlueprintType)
enum class EIP1SpawnPointType : uint8
{
	None				UMETA(DisplayName = "None"),
	HeadQuarters		UMETA(DisplayName = "Head Quarters"),
	Garrison			UMETA(DisplayName = "Garrison"),
	Outpost				UMETA(DisplayName = "Outpost")
};