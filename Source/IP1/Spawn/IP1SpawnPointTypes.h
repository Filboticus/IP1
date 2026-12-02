#pragma once

#include "CoreMinimal.h"
#include "IP1SpawnPointTypes.generated.h"

UENUM(BlueprintType)
enum class EIP1SpawnPointType : uint8
{
	None				UMETA(DisplayName = "None"),
	Headquarters		UMETA(DisplayName = "Headquarters"),
	Garrison			UMETA(DisplayName = "Garrison"),
	Outpost				UMETA(DisplayName = "Outpost")
};