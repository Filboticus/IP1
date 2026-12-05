#pragma once

#include "CoreMinimal.h"
#include "IP1DeploymentTypes.generated.h"

UENUM(BlueprintType)
enum class EIP1DeploymentValidationResult : uint8
{
	Success
		UMETA(DisplayName = "Success"),
	
	InvalidPlayer
		UMETA(DisplayName = "Invalid Player"),
	
	NoTeam
		UMETA(DisplayName = "No Team Assigned"),

	NoSquad
		UMETA(DisplayName = "No Squad Assigned"),

	InvalidSquad
		UMETA(DisplayName = "Invalid Squad"),

	NoRole
		UMETA(DisplayName = "No Role Assigned"),

	InvalidRole
		UMETA(DisplayName = "Invalid Role"),

	NoSpawnPoint
		UMETA(DisplayName = "No Spawn Point Selected"),

	InvalidSpawnPoint
		UMETA(DisplayName = "Invalid Spawn Point"),

	SpawnPointUnavailable
		UMETA(DisplayName = "Spawn Point Unavailable"),

	PlayerAlreadyAlive
		UMETA(DisplayName = "Player Already Alive"),

	MatchNotReady
		UMETA(DisplayName = "Match Not Ready"),

	InternalError
		UMETA(DisplayName = "Internal Error")
};

UENUM(BlueprintType)
enum class EIP1DeploymentState : uint8
{
	Configuring
		UMETA(DisplayName = "Configuring Deployment"),
	
	Queued
		UMETA(DisplayName = "Queued for Deployment"),
	
	Deploying
		UMETA(DisplayName = "Deploying"),
	
	Deployed
		UMETA(DisplayName = "Deployed"),
};

UENUM(BlueprintType)
enum class EIP1DeploymentStatus : uint8
{
	Unavailable
		UMETA(DisplayName = "Unavailable"),

	SelectSquad
		UMETA(DisplayName = "Select Squad"),

	SelectRole
		UMETA(DisplayName = "Select Role"),

	SelectSpawnPoint
		UMETA(DisplayName = "Select Spawn Point"),

	Ready
		UMETA(DisplayName = "Ready"),

	Queued
		UMETA(DisplayName = "Queued"),

	Deploying
		UMETA(DisplayName = "Deploying")
};