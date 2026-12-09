// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1CharacterMovementComponent.h"

#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "Components/CapsuleComponent.h"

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

void UIP1CharacterMovementComponent::SynchronizeReplicatedStanceCollision()
{
	if (!IsValid(CharacterOwner))
	{
		return;
	}

	if (CharacterOwner->GetLocalRole() !=
		ROLE_SimulatedProxy)
	{
		return;
	}

	switch (CurrentStance)
	{
	case EIP1Stance::Standing:

		SetCrouchedHalfHeight(
			MovementSettings.CrouchingCapsuleHalfHeight);

		UnCrouch(true);
		break;

	case EIP1Stance::Crouching:

		SetCrouchedHalfHeight(
			MovementSettings.CrouchingCapsuleHalfHeight);

		Crouch(true);
		break;

	case EIP1Stance::Prone:

		SetCrouchedHalfHeight(
			MovementSettings.ProneCapsuleHalfHeight);

		Crouch(true);
		break;

	default:
		break;
	}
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

bool UIP1CharacterMovementComponent::CanProne() const
{
	if (!IsValid(CharacterOwner))
	{
		return false;
	}

	if (!HasValidData())
	{
		return false;
	}

	if (!IsMovingOnGround())
	{
		return false;
	}

	if (UpdatedComponent->IsSimulatingPhysics())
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

		bWantsToProne = false;
		
		CharacterOwner->UnCrouch();
		break;

	case EIP1Stance::Crouching:
		
		bWantsToProne = false;

		CharacterOwner->Crouch();
		break;

	case EIP1Stance::Prone:

		bWantsToProne = true;
		
		CharacterOwner->Crouch();
		return;

	default:
		return;
	}

	DesiredStance = GetDesiredStance();
	
	UE_LOG(LogTemp, Log,
	   TEXT("[%s][MovementComponent] DesiredStance=%s, CurrentStance=%s"),
	   CharacterOwner->HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
	   *UEnum::GetValueAsString(DesiredStance),
	   *UEnum::GetValueAsString(CurrentStance));
}

void UIP1CharacterMovementComponent::SetProneRequest(bool bNewWantsToProne)
{
	bWantsToProne = bNewWantsToProne;

	if (bWantsToProne)
	{
		bWantsToCrouch = true;
	}

	DesiredStance = GetDesiredStance();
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
	
	const bool bRequestedProne = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
	
	SetProneRequest(bRequestedProne);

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
	DOREPLIFETIME_CONDITION(UIP1CharacterMovementComponent, CurrentStance, COND_SimulatedOnly);
}

void UIP1CharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	if (bWantsToProne || bIsProne)
	{
		ResolveProneState();
	}

	if (!bIsProne)
	{
		SetCrouchedHalfHeight(MovementSettings.CrouchingCapsuleHalfHeight);

		// Process native crouch and uncrouch requests.
		Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
	}
	else
	{
		// Preserve the native lowered stance while prone.
		const bool bPreviousWantsToCrouch = bWantsToCrouch;

		bWantsToCrouch = true;

		Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

		bWantsToCrouch = bPreviousWantsToCrouch;
	}
	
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

	// Prone must be evaluated before native crouching.
	if (IsProne())
	{
		return MovementSettings.ProneSpeed;
	}
	
	// Respect Unreal's native crouching state.
	
	if (IsCrouching())
	{
		return MovementSettings.CrouchSpeed;
	}
	
	// Resolve standing movement speed.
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

bool UIP1CharacterMovementComponent::EnterProne()
{
	if (bIsProne)
	{
		return true;
	}

	if (!CanProne())
	{
		return false;
	}

	if (!ResizeLoweredCapsule(MovementSettings.ProneCapsuleHalfHeight))
	{
		return false;
	}

	bIsProne = true;

	UE_LOG(LogTemp, Log,
		TEXT("[%s][MovementComponent] EnterProne succeeded"),
		CharacterOwner->HasAuthority()
			? TEXT("AUTHORITY")
			: TEXT("CLIENT"));

	return true;
}

bool UIP1CharacterMovementComponent::ExitProne(EIP1Stance TargetStance)
{
	if (!bIsProne)
	{
		return true;
	}

	switch (TargetStance)
	{
	case EIP1Stance::Standing:
		{
			UnCrouch(false);

			// Native standing transition may be blocked.
			if (IsCrouching())
			{
				return false;
			}

			break;
		}

	case EIP1Stance::Crouching:
		{
			if (!ResizeLoweredCapsule(MovementSettings.CrouchingCapsuleHalfHeight))
			{
				return false;
			}

			break;
		}

	default:
		return false;
	}

	bIsProne = false;

	SetCrouchedHalfHeight(MovementSettings.CrouchingCapsuleHalfHeight);

	UE_LOG(LogTemp,Log,
		TEXT("[%s][MovementComponent] ExitProne succeeded. TargetStance=%s"),
		CharacterOwner->HasAuthority()
			? TEXT("AUTHORITY")
			: TEXT("CLIENT"),
		*UEnum::GetValueAsString(TargetStance));

	return true;
}

bool UIP1CharacterMovementComponent::ResizeLoweredCapsule(float TargetHalfHeight)
{
	if (!IsValid(CharacterOwner) || !HasValidData())
	{
		return false;
	}

	const UCapsuleComponent* Capsule =
		CharacterOwner->GetCapsuleComponent();

	if (!IsValid(Capsule))
	{
		return false;
	}

	TargetHalfHeight = FMath::Max(
		TargetHalfHeight,
		Capsule->GetUnscaledCapsuleRadius());

	SetCrouchedHalfHeight(TargetHalfHeight);

	// Call the movement component's immediate
	// capsule transition, not ACharacter::Crouch().
	Crouch(false);

	return IsCrouching() &&
		HasCapsuleHalfHeight(TargetHalfHeight);
}

bool UIP1CharacterMovementComponent::HasCapsuleHalfHeight(float TargetHalfHeight) const
{
	if (!IsValid(CharacterOwner))
	{
		return false;
	}

	const UCapsuleComponent* Capsule =
		CharacterOwner->GetCapsuleComponent();

	if (!IsValid(Capsule))
	{
		return false;
	}
	
	const float ActualHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();

	return FMath::IsNearlyEqual(ActualHalfHeight,TargetHalfHeight,0.1f);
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
	
	const UCapsuleComponent* Capsule = CharacterOwner
		? CharacterOwner->GetCapsuleComponent()
		: nullptr;

	UE_LOG(LogTemp, Log,
	TEXT("[%s][MovementComponent] Owner=%s, Stance=%s -> %s, DesiredStance=%s, IsProne=%d, WantsToProne=%d, CapsuleHalfHeight=%.1f, MaxSpeed=%.1f"),
	Owner && Owner->HasAuthority()
		? TEXT("AUTHORITY")
		: TEXT("CLIENT"),
	*GetNameSafe(Owner),
	*UEnum::GetValueAsString(PreviousStance),
	*UEnum::GetValueAsString(CurrentStance),
	*UEnum::GetValueAsString(GetDesiredStance()),
	bIsProne,
	bWantsToProne,
	Capsule
		? Capsule->GetUnscaledCapsuleHalfHeight()
		: 0.0f,
	GetMaxSpeed());
}

void UIP1CharacterMovementComponent::ResolveMovementStance()
{
	if (!IsValid(CharacterOwner))
	{
		return;
	}

	if (bIsProne && IsCrouching())
	{
		SetCurrentStance(EIP1Stance::Prone);
	}
	else if (IsCrouching())
	{
		SetCurrentStance(EIP1Stance::Crouching);
	}
	else
	{
		SetCurrentStance(EIP1Stance::Standing);
	}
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

void UIP1CharacterMovementComponent::ResolveProneState()
{
	if (bWantsToProne)
	{
		if (!bIsProne)
		{
			EnterProne();
		}

		return;
	}

	if (bIsProne)
	{
		ExitProne(GetDesiredStance());
	}
}

void UIP1CharacterMovementComponent::OnRep_CurrentPace(EIP1Pace PreviousPace)
{
	OnPaceChanged.Broadcast(PreviousPace, CurrentPace);
}

void UIP1CharacterMovementComponent::OnRep_CurrentStance(EIP1Stance PreviousStance)
{
	bIsProne = CurrentStance == EIP1Stance::Prone;

	SynchronizeReplicatedStanceCollision();

	OnStanceChanged.Broadcast(PreviousStance, CurrentStance);

	UE_LOG(LogTemp, Log,
		TEXT("[CLIENT][MovementComponent] Replicated Stance=%s -> %s"),
		*UEnum::GetValueAsString(PreviousStance),
		*UEnum::GetValueAsString(CurrentStance));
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
	bSavedWantsToProne = false;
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
	
	if (bSavedWantsToProne)
	{
		Result |= FLAG_Custom_2;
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
	
	if (bSavedWantsToProne != NewIP1Move->bSavedWantsToProne)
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
	
	bSavedWantsToProne = Movement && Movement->WantsToProne();
}

void FSavedMove_IP1::PrepMoveFor(ACharacter* InCharacter)
{
	Super::PrepMoveFor(InCharacter);
	
	UIP1CharacterMovementComponent* Movement = Cast<UIP1CharacterMovementComponent>(InCharacter->GetCharacterMovement());

	if (!Movement)
	{
		return;
	}
	
	Movement->SetProneRequest(bSavedWantsToProne);
	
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

