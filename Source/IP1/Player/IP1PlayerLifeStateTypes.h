#pragma once

#include "CoreMinimal.h"
#include "IP1PlayerLifeStateTypes.generated.h"

UENUM(BlueprintType)
enum class EIP1PlayerLifeState : uint8
{
	AwaitingDeployment		UMETA(DisplayName = "Awaiting Deployment"),
	Alive					UMETA(DisplayName = "Alive"),
	Downed					UMETA(DisplayName = "Downed"),
	Dead					UMETA(DisplayName = "Dead"),
};