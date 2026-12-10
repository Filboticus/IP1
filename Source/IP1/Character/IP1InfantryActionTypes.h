#pragma once

#include "CoreMinimal.h"
#include "IP1InfantryActionTypes.generated.h"

UENUM(BlueprintType)
enum class EIP1InfantryAction : uint8
{
	None,

	// Movement
	Move,
	Walk,
	Run,
	Sprint,
	Jump,

	// Stances
	Stand,
	Crouch,
	Prone,
	Lean,

	// Weapon Handling
	AimDownSights,
	FireWeapon,
	Reload,
	SwitchWeapon,

	// Equipment
	UseEquipment,
	Interact,

	// Medical
	UseMedicalItem
};

UENUM(BlueprintType)
enum class EIP1ActionRestriction : uint8
{
	None,

	// Invalid
	InvalidAction,
	InvalidCharacter,
	InvalidMovementComponent,

	// Deployment
	NotDeployed,
	Downed,
	Dead,

	// Movement
	MovementDisabled,
	Airborne,
	InvalidStance,
	InvalidPace,
	Sprinting,
	Leaning,
	Obstructed,

	// In Progress
	ActionInProgress
};