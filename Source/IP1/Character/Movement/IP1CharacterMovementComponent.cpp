// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1CharacterMovementComponent.h"

#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"

// ============================================================
// Constructor
// ============================================================

// Sets default values for this component's properties
UIP1CharacterMovementComponent::UIP1CharacterMovementComponent()
{
	// Enable component property replication.
	SetIsReplicatedByDefault(true);
	
	// Enable native crouching support.
	GetNavAgentPropertiesRef().bCanCrouch = true;
}

void UIP1CharacterMovementComponent::SynchronizeMovementStance()
{
	ResolveMovementStance();
}

// ============================================================
// Component Lifecycle
// ============================================================

bool UIP1CharacterMovementComponent::CanSprint() const
{
	if (!IsValid(CharacterOwner))
	{
		return false;
	}

	// Must be standing.
	if (CurrentStance != EIP1Stance::Standing)
	{
		return false;
	}

	// Respect native crouching state.
	if (IsCrouching())
	{
		return false;
	}

	// Must be grounded.
	if (!IsMovingOnGround())
	{
		return false;
	}

	// Must be requesting forward movement.
	if (!IsMovingForward())
	{
		return false;
	}

	return true;
}

void UIP1CharacterMovementComponent::SetDesiredPace(EIP1Pace NewPace)
{
	if (DesiredPace == NewPace)
	{
		return;
	}

	DesiredPace = NewPace;
}

void UIP1CharacterMovementComponent::SetDesiredStance(EIP1Stance NewStance)
{
	if (!IsValid(CharacterOwner))
	{
		return;
	}

	switch (NewStance)
	{
	case EIP1Stance::Standing:

		CharacterOwner->UnCrouch();
		break;

	case EIP1Stance::Crouching:

		CharacterOwner->Crouch();
		break;

	case EIP1Stance::Prone:

		// Implemented in Step 06.
		return;

	default:
		return;
	}

	DesiredStance = bWantsToCrouch
		? EIP1Stance::Crouching
		: EIP1Stance::Standing;
	
	const AActor* Owner = GetOwner();
	
	UE_LOG(LogTemp, Log,
	TEXT("[%s][MovementComponent] DesiredStance=%s, CurrentStance=%s, WantsToCrouch=%s"),
	Owner && Owner->HasAuthority()
		? TEXT("AUTHORITY")
		: TEXT("CLIENT"),
	*UEnum::GetValueAsString(DesiredStance),
	*UEnum::GetValueAsString(CurrentStance),
	bWantsToCrouch
		? TEXT("True")
		: TEXT("False"));
}

FNetworkPredictionData_Client* UIP1CharacterMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UIP1CharacterMovementComponent* MutableThis = const_cast<UIP1CharacterMovementComponent*>(this);

		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_IP1(*this);
	}

	return ClientPredictionData;
}

void UIP1CharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	
	// Synchronize our stance request with native crouching.
	DesiredStance = bWantsToCrouch ? EIP1Stance::Crouching : EIP1Stance::Standing;

	// Decode custom movement pace flags.
	const bool bWantsToWalk = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;

	const bool bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;

	if (bWantsToSprint)
	{
		SetDesiredPace(EIP1Pace::Sprinting);
	}
	else if (bWantsToWalk)
	{
		SetDesiredPace(EIP1Pace::Walking);
	}
	else
	{
		SetDesiredPace(EIP1Pace::Running);
	}
}

void UIP1CharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME_CONDITION(UIP1CharacterMovementComponent, CurrentPace, COND_SimulatedOnly); // Using COND_SimulatedOnly prevents the replicated pace from unnecessarily overwriting the owning client's predicted movement state.
}

void UIP1CharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	// Process native crouch and uncrouch requests.
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	// Synchronize desired stance with native movement input.
	DesiredStance = bWantsToCrouch
		? EIP1Stance::Crouching
		: EIP1Stance::Standing;

	// Resolve the actual physical stance.
	ResolveMovementStance();

	// Resolve movement pace after stance.
	ResolveMovementPace();
}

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

	SetCrouchedHalfHeight(MovementSettings.CrouchingCapsuleHalfHeight);
	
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

bool UIP1CharacterMovementComponent::IsMovingForward() const
{
	if (!CharacterOwner)
	{
		return false;
	}

	const FVector MovementDirection =
		GetCurrentAcceleration().GetSafeNormal2D();

	if (MovementDirection.IsNearlyZero())
	{
		return false;
	}

	const FVector ForwardDirection =
		CharacterOwner->GetActorForwardVector()
			.GetSafeNormal2D();

	const float ForwardDot = FVector::DotProduct(
		ForwardDirection,
		MovementDirection);

	return ForwardDot >=
		MovementSettings.SprintForwardDotThreshold;
}

void UIP1CharacterMovementComponent::SetCurrentPace(EIP1Pace NewPace)
{
	if (CurrentPace == NewPace)
	{
		return;
	}

	const EIP1Pace PreviousPace = CurrentPace;
	
	CurrentPace = NewPace;
	
	OnPaceChanged.Broadcast(PreviousPace, CurrentPace);
	
	const AActor* Owner = GetOwner();

	UE_LOG(LogTemp, Log,
		TEXT("[%s][MovementComponent] Owner=%s, Pace=%s -> %s"),
		Owner && Owner->HasAuthority()
			? TEXT("AUTHORITY")
			: TEXT("CLIENT"),
		*GetNameSafe(Owner),
		*UEnum::GetValueAsString(PreviousPace),
		*UEnum::GetValueAsString(CurrentPace));
}

void UIP1CharacterMovementComponent::ResolveMovementPace()
{
	EIP1Pace ResolvedPace = DesiredPace;

	if (!CanUsePace(ResolvedPace))
	{
		ResolvedPace = CanUsePace(EIP1Pace::Running)
			? EIP1Pace::Running
			: EIP1Pace::Walking;
	}

	SetCurrentPace(ResolvedPace);
}

bool UIP1CharacterMovementComponent::CanUsePace(EIP1Pace RequestedPace) const
{
	switch (RequestedPace)
	{
	case EIP1Pace::Walking:
		return true;

	case EIP1Pace::Running:
		return CurrentStance == EIP1Stance::Standing
			&& !IsCrouching();

	case EIP1Pace::Sprinting:
		return CanSprint();

	default:
		return false;
	}
}

void UIP1CharacterMovementComponent::SetCurrentStance(EIP1Stance NewStance)
{
	if (CurrentStance == NewStance)
	{
		return;
	}

	const EIP1Stance PreviousStance = CurrentStance;

	CurrentStance = NewStance;
	
	OnStanceChanged.Broadcast(PreviousStance, CurrentStance);

	const AActor* Owner = GetOwner();

	UE_LOG(LogTemp, Log,
		TEXT("[%s][MovementComponent] Owner=%s, Stance=%s -> %s, DesiredStance=%s, MaxSpeed=%.1f"),
		Owner && Owner->HasAuthority()
			? TEXT("AUTHORITY")
			: TEXT("CLIENT"),
		*GetNameSafe(Owner),
		*UEnum::GetValueAsString(PreviousStance),
		*UEnum::GetValueAsString(CurrentStance),
		*UEnum::GetValueAsString(DesiredStance),
		GetMaxSpeed());
}

void UIP1CharacterMovementComponent::ResolveMovementStance()
{
	if (!IsValid(CharacterOwner))
	{
		return;
	}

	const EIP1Stance ResolvedStance =
		IsCrouching()
			? EIP1Stance::Crouching
			: EIP1Stance::Standing;

	SetCurrentStance(ResolvedStance);
}

bool UIP1CharacterMovementComponent::CanCrouchInCurrentState() const
{
	if (!Super::CanCrouchInCurrentState())
	{
		return false;
	}

	if (!IsValid(CharacterOwner))
	{
		return false;
	}

	// Only permit entering crouch while grounded.
	// Preserve an existing crouch when falling.
	if (!IsMovingOnGround() && !IsCrouching())
	{
		return false;
	}

	return true;
}

void UIP1CharacterMovementComponent::OnRep_CurrentPace(EIP1Pace PreviousPace)
{
	OnPaceChanged.Broadcast(PreviousPace, CurrentPace);
}

// Called every frame
void UIP1CharacterMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                   FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void FSavedMove_IP1::Clear()
{
	Super::Clear();
	
	bSavedWantsToWalk = false;
	bSavedWantsToSprint = false;
}

uint8 FSavedMove_IP1::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();

	if (bSavedWantsToWalk)
	{
		Result |= FLAG_Custom_0;
	}
	
	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_1;
	}

	return Result;
}

bool FSavedMove_IP1::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_IP1* NewIP1Move = static_cast<const FSavedMove_IP1*>(NewMove.Get());

	if (bSavedWantsToWalk != NewIP1Move->bSavedWantsToWalk)
	{
		return false;
	}
	
	if (bSavedWantsToSprint != NewIP1Move->bSavedWantsToSprint)
	{
		return false;
	}

	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_IP1::SetMoveFor(ACharacter* InCharacter, float InDeltaTime, const FVector& NewAccel,
	FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(InCharacter, InDeltaTime, NewAccel, ClientData);

	const UIP1CharacterMovementComponent* Movement = Cast<UIP1CharacterMovementComponent>(InCharacter->GetCharacterMovement());

	bSavedWantsToWalk = Movement && Movement->GetDesiredPace() == EIP1Pace::Walking;
	
	bSavedWantsToSprint = Movement && Movement->GetDesiredPace() == EIP1Pace::Sprinting;
}

void FSavedMove_IP1::PrepMoveFor(ACharacter* InCharacter)
{
	Super::PrepMoveFor(InCharacter);
	
	UIP1CharacterMovementComponent* Movement = Cast<UIP1CharacterMovementComponent>(InCharacter->GetCharacterMovement());

	if (!Movement)
	{
		return;
	}
	
	if (bSavedWantsToSprint)
	{
		Movement->SetDesiredPace(EIP1Pace::Sprinting);
	}
	else if (bSavedWantsToWalk)
	{
		Movement->SetDesiredPace(EIP1Pace::Walking);
	}
	else
	{
		Movement->SetDesiredPace(EIP1Pace::Running);
	}
}

FNetworkPredictionData_Client_IP1::FNetworkPredictionData_Client_IP1(const UCharacterMovementComponent& ClientMovement): Super(ClientMovement)
{
	
}

FSavedMovePtr FNetworkPredictionData_Client_IP1::AllocateNewMove()
{
		return FSavedMovePtr(new FSavedMove_IP1());
}

