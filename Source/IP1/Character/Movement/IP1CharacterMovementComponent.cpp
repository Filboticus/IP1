// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1CharacterMovementComponent.h"

// ============================================================
// Constructor
// ============================================================

// Sets default values for this component's properties
UIP1CharacterMovementComponent::UIP1CharacterMovementComponent()
{
	// Enable native crouching support.
	GetNavAgentPropertiesRef().bCanCrouch = true;
}

// ============================================================
// Component Lifecycle
// ============================================================

// Called when the game starts
void UIP1CharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	// Unlike our server-authoritative gameplay managers, movement settings need to be initialized on both the server and clients.
	// Do not need authority check here. 
	InitializeMovementSettings();
}

// ============================================================
// Movement Initialization
// ============================================================

void UIP1CharacterMovementComponent::InitializeMovementSettings()
{
	// Movement Speeds

	MaxWalkSpeed = MovementSettings.RunSpeed;
	MaxWalkSpeedCrouched = MovementSettings.CrouchSpeed;

	// Movement Dynamics

	MaxAcceleration = MovementSettings.MaxAcceleration;

	BrakingDecelerationWalking = MovementSettings.BrakingDeceleration;

	GroundFriction = MovementSettings.GroundFriction;

	// Crouching Configuration

	CrouchedHalfHeight = MovementSettings.CrouchingCapsuleHalfHeight;
	
	const AActor* Owner = GetOwner();
	
	UE_LOG(LogTemp, Log,
		TEXT("[%s][MovementComponent] Initialized. ")
		TEXT("Owner=%s, Stance=%s, Pace=%s, MaxSpeed=%.1f"),
		Owner && Owner->HasAuthority()
			? TEXT("SERVER")
			: TEXT("CLIENT"),
		*GetNameSafe(Owner),
		*UEnum::GetValueAsString(CurrentStance),
		*UEnum::GetValueAsString(CurrentPace),
		GetMaxSpeed());
}

// ============================================================
// Movement Overrides
// ============================================================

float UIP1CharacterMovementComponent::GetMaxSpeed() const
{
	// Preserve Unreal's native behavior for other
	// movement modes, such as falling and swimming.
	
	if (!IsMovingOnGround())
	{
		return Super::GetMaxSpeed();
	}

	// Respect Unreal's native crouching state.
	
	if (IsCrouching())
	{
		return MovementSettings.CrouchSpeed;
	}
	
	// Resolve speed based on infantry stance.

	switch (CurrentStance)
	{
	case EIP1Stance::Prone:
		return MovementSettings.ProneSpeed;

	case EIP1Stance::Crouching:
		return MovementSettings.CrouchSpeed;

	case EIP1Stance::Standing:
	default:
		break;
	}

	// Resolve standing movement speed based on pace.

	switch (CurrentPace)
	{
	case EIP1Pace::Walking:
		return MovementSettings.WalkSpeed;

	case EIP1Pace::Running:
		return MovementSettings.RunSpeed;

	case EIP1Pace::Sprinting:
		return MovementSettings.SprintSpeed;

	default:
		return MovementSettings.RunSpeed;
	}
}



// Called every frame
void UIP1CharacterMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                   FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

