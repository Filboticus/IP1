// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1CharacterMovementComponent.h"

#include "IP1/Character/IP1Character.h"
#include "IP1/Weapons/IP1WeaponComponent.h"
#include "Net/UnrealNetwork.h"
#include "Components/CapsuleComponent.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogIP1Movement);

static TAutoConsoleVariable<int32> CVarIP1DebugMovement(
	TEXT("ip1.Debug.Movement"),
	0,
	TEXT("Enables IP1 infantry movement debugging.\n")
	TEXT("0: Disabled\n")
	TEXT("1: State transitions\n")
	TEXT("2: State transitions and detailed movement snapshots"),
	ECVF_Default);

namespace
{
	template <typename StateType>
	void LogMovementTransition(const UIP1CharacterMovementComponent& Movement, const TCHAR* StateName,
		StateType PreviousState, StateType NewState, const TCHAR* Context)
	{
		if (!UIP1CharacterMovementComponent::IsMovementDebugEnabled() || PreviousState == NewState)
		{
			return;
		}

		const AActor* Owner = Movement.GetOwner();
		UE_LOG(LogIP1Movement, Log, TEXT("[%s][%s] %s=%s -> %s"),
			Owner && Owner->HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
			*GetNameSafe(Owner),
			StateName,
			*UEnum::GetValueAsString(PreviousState),
			*UEnum::GetValueAsString(NewState));

		Movement.LogMovementState(Context);
	}
}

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
	
	// Network Prediction
	SetNetworkMoveDataContainer(IP1NetworkMoveDataContainer);
}

bool UIP1CharacterMovementComponent::IsMovementDebugEnabled()
{
	return CVarIP1DebugMovement.GetValueOnGameThread() >= 1;
}

FString UIP1CharacterMovementComponent::GetMovementDebugString() const
{
	const AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return TEXT("Invalid movement owner.");
	}

	return FString::Printf(
		TEXT("Owner: %s\n")
		TEXT("Local Role: %s\n")
		TEXT("Remote Role: %s\n")
		TEXT("Movement Mode: %s\n")
		TEXT("Current Stance: %s\n")
		TEXT("Desired Stance: %s\n")
		TEXT("Current Pace: %s\n")
		TEXT("Desired Pace: %s\n")
		TEXT("Current Lean: %s\n")
		TEXT("Desired Lean: %s\n")
		TEXT("Lean Alpha: %.2f\n")
		TEXT("Ground Speed: %.1f cm/s\n")
		TEXT("Max Speed: %.1f cm/s\n")
		TEXT("Grounded: %s\n")
		TEXT("Native Crouch: %s"),
		*Owner->GetName(),
		*UEnum::GetValueAsString(Owner->GetLocalRole()),
		*UEnum::GetValueAsString(Owner->GetRemoteRole()),
		*UEnum::GetValueAsString(MovementMode),
		*UEnum::GetValueAsString(CurrentStance),
		*UEnum::GetValueAsString(GetDesiredStance()),
		*UEnum::GetValueAsString(CurrentPace),
		*UEnum::GetValueAsString(DesiredPace),
		*UEnum::GetValueAsString(CurrentLean),
		*UEnum::GetValueAsString(DesiredLean),
		CurrentLeanAlpha,
		Velocity.Size2D(),
		GetMaxSpeed(),
		IsMovingOnGround() ? TEXT("True") : TEXT("False"),
		IsCrouching() ? TEXT("True") : TEXT("False"));
}

void UIP1CharacterMovementComponent::LogMovementState(const TCHAR* Context) const
{
	if (CVarIP1DebugMovement.GetValueOnGameThread() < 2)
	{
		return;
	}

	UE_LOG(LogIP1Movement, Log, TEXT("[%s]\n%s"), Context, *GetMovementDebugString());
}

bool UIP1CharacterMovementComponent::CanPerformMovementAction(EIP1InfantryAction Action) const
{
	return GetMovementActionRestriction(Action) == EIP1ActionRestriction::None;
}

EIP1ActionRestriction UIP1CharacterMovementComponent::GetMovementActionRestriction(EIP1InfantryAction Action) const
{
	using ERestriction = EIP1ActionRestriction;
	using EAction = EIP1InfantryAction;

	if (!IsValid(CharacterOwner) || !HasValidData())
	{
		return ERestriction::InvalidCharacter;
	}

	if (MovementMode == MOVE_None)
	{
		return ERestriction::MovementDisabled;
	}

	if (UpdatedComponent->IsSimulatingPhysics())
	{
		return ERestriction::MovementDisabled;
	}

	switch (Action)
	{
	case EAction::Move:
		return ERestriction::None;

	case EAction::Walk:
	case EAction::Run:
	case EAction::Sprint:
	{
		if (!IsMovingOnGround())
		{
			return ERestriction::Airborne;
		}

		if (Action != EAction::Walk && CurrentStance != EIP1Stance::Standing)
		{
			return ERestriction::InvalidStance;
		}

		if (Action == EAction::Sprint && (IsUsingADSMovementLimit() || !IsMovingForward()))
		{
			return ERestriction::InvalidPace;
		}

		return ERestriction::None;
	}

	case EAction::Stand:
	case EAction::Crouch:
	case EAction::Prone:
		return IsMovingOnGround() ? ERestriction::None : ERestriction::Airborne;

	case EAction::Lean:
	{
		if (!IsMovingOnGround())
		{
			return ERestriction::Airborne;
		}

		if (IsProne())
		{
			return ERestriction::InvalidStance;
		}

		if (IsSprinting())
		{
			return ERestriction::Sprinting;
		}

		return ERestriction::None;
	}

	case EAction::Jump:
	{
		if (!IsMovingOnGround() && !HasCoyoteTime())
		{
			return ERestriction::Airborne;
		}

		if (CurrentStance != EIP1Stance::Standing || IsCrouching())
		{
			return ERestriction::InvalidStance;
		}

		if (IsLeaning())
		{
			return ERestriction::Leaning;
		}

		return ERestriction::None;
	}

	case EAction::AimDownSights:
	case EAction::FireWeapon:
	case EAction::Reload:
	case EAction::SwitchWeapon:
	case EAction::UseEquipment:
	case EAction::Interact:
	case EAction::UseMedicalItem:
	{
		if (!IsMovingOnGround())
		{
			return ERestriction::Airborne;
		}

		if (IsSprinting())
		{
			return ERestriction::Sprinting;
		}

		if (Action == EAction::UseMedicalItem && IsLeaning())
		{
			return ERestriction::Leaning;
		}

		return ERestriction::None;
	}

	case EAction::None:
	default:
		return ERestriction::InvalidAction;
	}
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

void UIP1CharacterMovementComponent::MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags,
	const FVector& NewAccel)
{
	const TGuardValue<TOptional<bool>> ADSIntentGuard(MoveADSIntent,
		TOptional<bool>((CompressedFlags & FSavedMove_IP1::ADSMovementFlag) != 0));

	if (const FCharacterNetworkMoveData* MoveData = GetCurrentNetworkMoveData())
	{
		const FIP1CharacterNetworkMoveData* IP1MoveData = static_cast<const FIP1CharacterNetworkMoveData*>(MoveData);
		const AIP1Character* IP1Character = Cast<AIP1Character>(CharacterOwner);

		SetDesiredLean(IP1Character && !IP1Character->CanPerformGameplayActions()
			? EIP1Lean::None
			: IP1MoveData->DesiredLean);
	}
	
	Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
}

// ============================================================
// Component Lifecycle
// ============================================================

bool UIP1CharacterMovementComponent::CanSprint() const
{
	return CanPerformMovementAction(EIP1InfantryAction::Sprint);
}

bool UIP1CharacterMovementComponent::CanProne() const
{
	return CanUseStance(EIP1Stance::Prone);
}

bool UIP1CharacterMovementComponent::CanLean() const
{
	return CanPerformMovementAction(EIP1InfantryAction::Lean);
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
	
	if (IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][MovementComponent] DesiredStance=%s, CurrentStance=%s"),
			CharacterOwner->HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
			*UEnum::GetValueAsString(DesiredStance),
			*UEnum::GetValueAsString(CurrentStance));
	}
}

void UIP1CharacterMovementComponent::SetDesiredLean(EIP1Lean NewLean)
{
	if (DesiredLean == NewLean)
	{
		return;
	}

	DesiredLean = NewLean;

	if (IsMovementDebugEnabled())
	{
		const AActor* Owner = GetOwner();
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][MovementComponent] DesiredLean=%s"),
			Owner && Owner->HasAuthority()
				? TEXT("AUTHORITY")
				: TEXT("CLIENT"),
			*UEnum::GetValueAsString(DesiredLean));
	}
}

void UIP1CharacterMovementComponent::ResetLeanState()
{
	SetDesiredLean(EIP1Lean::None);
	CurrentLeanAlpha = 0.0f;
	SetCurrentLean(EIP1Lean::None);
}

void UIP1CharacterMovementComponent::ResetStanceRequest()
{
	// Discard any queued transition and retain the physical capsule state.
	bWantsToCrouch = IsCrouching();
	SetProneRequest(IsProne());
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
	const AIP1Character* IP1Character = Cast<AIP1Character>(CharacterOwner);
	if (IP1Character && !IP1Character->CanPerformGameplayActions())
	{
		// In-flight moves can carry inputs sampled before the lifecycle transition.
		Super::UpdateFromCompressedFlags(0);
		ResetStanceRequest();
		SetDesiredPace(EIP1Pace::Running);
		return;
	}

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
	DOREPLIFETIME_CONDITION(UIP1CharacterMovementComponent, CurrentLean, COND_SimulatedOnly);
	DOREPLIFETIME_CONDITION(UIP1CharacterMovementComponent, CurrentLeanAlpha, COND_SimulatedOnly);
}

bool UIP1CharacterMovementComponent::CanStand() const
{
	if (!HasValidData() || !CanUseStance(EIP1Stance::Standing))
	{
		return false;
	}

	// Match the class default capsule used by native UnCrouch. The actual transition
	// remains native so floor adjustment and retry semantics are preserved.
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const auto* Defaults = CharacterOwner->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent();
	const float Height = Defaults->GetUnscaledCapsuleHalfHeight() * Capsule->GetShapeScale();
	const float Lift = bCrouchMaintainsBaseLocation ? Height - Capsule->GetScaledCapsuleHalfHeight() : 0;
	const FVector Center = Capsule->GetComponentLocation() - GetGravityDirection() * Lift;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(IP1Standing), false, CharacterOwner);
	FCollisionResponseParams Response;
	InitCollisionParams(Query, Response);
	return !GetWorld()->OverlapBlockingTestByChannel(Center, Capsule->GetComponentQuat(),
		Capsule->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Height),
		Query, Response);
}

bool UIP1CharacterMovementComponent::HasCoyoteTime() const
{
	return MovementSettings.bEnableCoyoteTime && IsFalling() && CoyoteRemaining > 0;
}

void UIP1CharacterMovementComponent::HandleWalkingOffLedge(const FVector& ImpactNormal, const FVector& ContactNormal,
	const FVector& PreviousLocation, float TimeDelta)
{
	const auto& S = MovementSettings;
	if (S.bEnableCoyoteTime && IsMovingOnGround() && CanPerformMovementAction(EIP1InfantryAction::Jump)
		&& FMath::IsFinite(S.CoyoteTimeDuration) && FMath::IsFinite(S.CoyoteTimeMinimumSpeedMultiplier)
		&& FMath::IsFinite(S.RunSpeed) && S.RunSpeed > 0 && !Velocity.ContainsNaN())
	{
		const float Minimum = FMath::Clamp(S.CoyoteTimeMinimumSpeedMultiplier, 0.f, 1.f);
		CoyoteRemaining = FMath::Clamp(S.CoyoteTimeDuration, 0.f, .35f)
			* FMath::Clamp(float(Velocity.Size2D() / S.RunSpeed), Minimum, 1.f);
	}
	Super::HandleWalkingOffLedge(ImpactNormal, ContactNormal, PreviousLocation, TimeDelta);
}

void UIP1CharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMode, uint8 PreviousCustomMode)
{
	if (!IsFalling() || (PreviousMode != MOVE_Walking && PreviousMode != MOVE_NavWalking))
	{
		ClearCoyoteTime();
	}
	Super::OnMovementModeChanged(PreviousMode, PreviousCustomMode);
}

bool UIP1CharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
	// Seed only the first replayed move. Later moves must follow the corrected simulation.
	TGuardValue<bool> Restore(bRestoreGraceOnReplay, MovementSettings.bEnableCoyoteTime);
	return Super::ClientUpdatePositionAfterServerUpdate();
}

void UIP1CharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	// Jump input is processed before this point. Age grace in movement time only.
	if (CoyoteRemaining > 0)
	{
		CoyoteRemaining = HasCoyoteTime() ? FMath::Max(0.f, CoyoteRemaining - DeltaSeconds) : 0.f;
	}
	const AIP1Character* IP1Character = Cast<AIP1Character>(CharacterOwner);
	if (IP1Character && !IP1Character->IsInfantryGameplayEnabled())
	{
		// Suspend stance transitions and clear the resolved pace and lean, keeping the requests queued.
		SetCurrentPace(EIP1Pace::Walking);
		SetCurrentLean(EIP1Lean::None);
		CurrentLeanAlpha = 0.0f;
		return;
	}

	if (bWantsToProne || bIsProne)
	{
		ResolveProneState();
	}

	if (!bIsProne)
	{
		SetCrouchedHalfHeight(MovementSettings.CrouchingCapsuleHalfHeight);

		// Process native crouch and uncrouch requests.
		if (!bWantsToCrouch && IsCrouching() && !CanUseStance(EIP1Stance::Standing))
		{
			// Keep the capsule lowered until the queued standing request is eligible.
			bWantsToCrouch = true;
			Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
			bWantsToCrouch = false;
		}
		else
		{
			Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
		}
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
	
	// Resolve Lean after crouch & prone handling
	ResolveMovementLean(DeltaSeconds);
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
	
	if (IsMovementDebugEnabled())
	{
		const AActor* Owner = GetOwner();
		UE_LOG(LogIP1Movement, Verbose,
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
}

// ============================================================
// Movement Overrides
// ============================================================

bool UIP1CharacterMovementComponent::IsUsingADSMovementLimit() const
{
	const AIP1Character* IP1Character = Cast<AIP1Character>(CharacterOwner);
	if (!IsValid(IP1Character) || !IP1Character->IsInfantryGameplayEnabled() || !HasValidData() ||
		!IsMovingOnGround() || UpdatedComponent->IsSimulatingPhysics())
	{
		return false;
	}

	if (MoveADSIntent.IsSet() && IP1Character->bClientUpdating)
	{
		return MoveADSIntent.GetValue();
	}

	const UIP1WeaponComponent* Weapon = IP1Character->GetAimWeapon();
	if (!IsValid(Weapon))
	{
		return false;
	}

	// A received flag may predict a restriction before the aim RPC. It cannot cancel
	// accepted ADS or change the weapon's authoritative aim mode.
	const bool bWeaponAiming = IP1Character->HasAuthority()
		? Weapon->GetAuthoritativeAimMode() != EIP1AimMode::None
		: Weapon->IsAimingDownSights();
	return (bWeaponAiming || MoveADSIntent.Get(false)) && Weapon->CanAim(false);
}

float UIP1CharacterMovementComponent::ApplyADSMovementLimit(float PermittedSpeed, float Cap, float DefaultCap) const
{
	if (!IsUsingADSMovementLimit())
	{
		return PermittedSpeed;
	}

	const float SafeCap = FMath::IsFinite(Cap) ? FMath::Max(Cap, 0.0f) : DefaultCap;
	return FMath::Min(PermittedSpeed, SafeCap);
}

float UIP1CharacterMovementComponent::GetMinAnalogSpeed() const
{
	const float AnalogSpeed = Super::GetMinAnalogSpeed();
	return IsUsingADSMovementLimit() ? FMath::Min(AnalogSpeed, GetMaxSpeed()) : AnalogSpeed;
}

float UIP1CharacterMovementComponent::GetMaxSpeed() const
{
	// Preserve Unreal's native behavior for other
	// movement modes, such as falling and swimming.
	
	if (!IsMovingOnGround())
	{
		return Super::GetMaxSpeed();
	}

	static const FIP1MovementSettings Defaults;
	if (IsProne())
	{
		return ApplyADSMovementLimit(MovementSettings.ProneSpeed, MovementSettings.ProneADSSpeed, Defaults.ProneADSSpeed);
	}

	if (IsCrouching())
	{
		return ApplyADSMovementLimit(MovementSettings.CrouchSpeed, MovementSettings.CrouchingADSSpeed, Defaults.CrouchingADSSpeed);
	}

	float MaxSpeed = MovementSettings.RunSpeed;

	switch (CurrentPace)
	{
	case EIP1Pace::Walking:
		MaxSpeed = MovementSettings.WalkSpeed;
		break;

	case EIP1Pace::Running:
		MaxSpeed = MovementSettings.RunSpeed;
		break;

	case EIP1Pace::Sprinting:
		MaxSpeed = MovementSettings.SprintSpeed;
		break;

	default:
		break;
	}

	if (CurrentPace != EIP1Pace::Sprinting && CurrentLean != EIP1Lean::None)
	{
		MaxSpeed = FMath::Min(MaxSpeed,MovementSettings.LeanMovementSpeed);
	}

	return ApplyADSMovementLimit(MaxSpeed, MovementSettings.StandingADSSpeed, Defaults.StandingADSSpeed);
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

	if (IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][MovementComponent] EnterProne succeeded"),
			CharacterOwner->HasAuthority()
				? TEXT("AUTHORITY")
				: TEXT("CLIENT"));
	}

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

	if (IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][MovementComponent] ExitProne succeeded. TargetStance=%s"),
			CharacterOwner->HasAuthority()
				? TEXT("AUTHORITY")
				: TEXT("CLIENT"),
			*UEnum::GetValueAsString(TargetStance));
	}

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

FVector UIP1CharacterMovementComponent::GetLeanProbeOrigin() const
{
	if (!IsValid(CharacterOwner))
	{
		return FVector::ZeroVector;
	}

	return CharacterOwner->GetActorLocation() + FVector(0.0f,0.0f,CharacterOwner->BaseEyeHeight);
}

float UIP1CharacterMovementComponent::CalculateAllowedLeanAlpha(float RequestedAlpha) const
{
	if (!IsValid(CharacterOwner) || !GetWorld())
	{
		return 0.0f;
	}

	RequestedAlpha = FMath::Clamp(RequestedAlpha,-1.0f,1.0f);

	if (FMath::IsNearlyZero(RequestedAlpha))
	{
		return 0.0f;
	}

	const FVector Start = GetLeanProbeOrigin();

	const FVector RightVector = CharacterOwner->GetActorRightVector();

	const FVector End = Start + RightVector * MovementSettings.MaxLeanDistance * RequestedAlpha;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(IP1Lean),false,CharacterOwner);

	const FCollisionShape CollisionShape = FCollisionShape::MakeSphere(MovementSettings.LeanCollisionRadius);

	FHitResult Hit;

	const bool bBlockingHit = GetWorld()->SweepSingleByChannel(Hit, Start, End,FQuat::Identity,ECC_Visibility, CollisionShape, QueryParams);
	
	// Debug Collision Sweeps
	/*
	DrawDebugLine(GetWorld(),Start, End, bBlockingHit ? FColor::Red : FColor::Green, false,0.05f, 0, 1.0f);
	DrawDebugSphere(GetWorld(), bBlockingHit ? Hit.Location : End, MovementSettings.LeanCollisionRadius, 12, bBlockingHit ? FColor::Red : FColor::Green,false,0.05f);
	*/

	if (!bBlockingHit)
	{
		return RequestedAlpha;
	}

	if (Hit.bStartPenetrating)
	{
		return 0.0f;
	}

	return RequestedAlpha * FMath::Clamp(Hit.Time, 0.0f, 1.0f);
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
	
	LogMovementTransition(*this, TEXT("Pace"), PreviousPace, NewPace, TEXT("Pace Changed"));
}

void UIP1CharacterMovementComponent::ResolveMovementPace()
{
	EIP1Pace ResolvedPace = DesiredPace;

	if (!IsMovingOnGround())
	{
		// Keep the stored walk/run fallback while ground pace changes are unavailable.
		ResolvedPace = DesiredPace != EIP1Pace::Walking && IsStanding() && !IsCrouching()
			? EIP1Pace::Running
			: EIP1Pace::Walking;
	}
	else if (!IsStanding() || IsCrouching())
	{
		// The capsule transition has already resolved this frame. Keep the requested pace queued.
		ResolvedPace = EIP1Pace::Walking;
	}
	else if (!CanUsePace(ResolvedPace))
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
		return CanPerformMovementAction(EIP1InfantryAction::Walk);

	case EIP1Pace::Running:
		return CanPerformMovementAction(EIP1InfantryAction::Run);

	case EIP1Pace::Sprinting:
		return CanSprint();

	default:
		return false;
	}
}

bool UIP1CharacterMovementComponent::CanUseStance(EIP1Stance RequestedStance) const
{
	switch (RequestedStance)
	{
	case EIP1Stance::Standing:
		return CanPerformMovementAction(EIP1InfantryAction::Stand);

	case EIP1Stance::Crouching:
		return CanPerformMovementAction(EIP1InfantryAction::Crouch);

	case EIP1Stance::Prone:
		return CanPerformMovementAction(EIP1InfantryAction::Prone);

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

	LogMovementTransition(*this, TEXT("Stance"), PreviousStance, NewStance, TEXT("Stance Changed"));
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

	// Preserve an existing crouch when falling.
	return IsCrouching() || CanUseStance(EIP1Stance::Crouching);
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

	if (bIsProne && CanUseStance(GetDesiredStance()))
	{
		ExitProne(GetDesiredStance());
	}
}

void UIP1CharacterMovementComponent::SetCurrentLean(EIP1Lean NewLean)
{
	if (CurrentLean == NewLean)
	{
		return;
	}

	const EIP1Lean PreviousLean = CurrentLean;

	CurrentLean = NewLean;

	OnLeanChanged.Broadcast(PreviousLean, CurrentLean);

	LogMovementTransition(*this, TEXT("Lean"), PreviousLean, NewLean, TEXT("Lean Changed"));
}

void UIP1CharacterMovementComponent::ResolveMovementLean(float DeltaSeconds)
{
	const EIP1Lean ResolvedLean = CanLean() ? DesiredLean : EIP1Lean::None;

	SetCurrentLean(ResolvedLean);

	float RequestedAlpha = 0.0f;

	switch (CurrentLean)
	{
	case EIP1Lean::Left:
		RequestedAlpha = -1.0f;
		break;

	case EIP1Lean::Right:
		RequestedAlpha = 1.0f;
		break;

	case EIP1Lean::None:
	default:
		break;
	}

	const float TargetAlpha = CalculateAllowedLeanAlpha(RequestedAlpha);

	const float InterpSpeed = CurrentLean == EIP1Lean::None ? MovementSettings.LeanReturnInterpSpeed : MovementSettings.LeanInterpSpeed;

	const float InterpolatedAlpha =
		FMath::FInterpTo(CurrentLeanAlpha, TargetAlpha, DeltaSeconds, InterpSpeed);

	// Validate the interpolated position as well.
	// Prevent smoothing from moving the camera into a wall.
	CurrentLeanAlpha = CalculateAllowedLeanAlpha(InterpolatedAlpha);

	if (FMath::IsNearlyZero(CurrentLeanAlpha, 0.001f))
	{
		CurrentLeanAlpha = 0.0f;
	}
}

void UIP1CharacterMovementComponent::OnRep_CurrentPace(EIP1Pace PreviousPace)
{
	const EIP1Pace ReplicatedPace = CurrentPace;
	OnPaceChanged.Broadcast(PreviousPace, CurrentPace);
	LogMovementTransition(*this, TEXT("Pace"), PreviousPace, ReplicatedPace, TEXT("Pace Replicated"));
}

void UIP1CharacterMovementComponent::OnRep_CurrentStance(EIP1Stance PreviousStance)
{
	bIsProne = CurrentStance == EIP1Stance::Prone;

	SynchronizeReplicatedStanceCollision();

	const EIP1Stance ReplicatedStance = CurrentStance;
	OnStanceChanged.Broadcast(PreviousStance, CurrentStance);
	LogMovementTransition(*this, TEXT("Stance"), PreviousStance, ReplicatedStance, TEXT("Stance Replicated"));
}

void UIP1CharacterMovementComponent::OnRep_CurrentLean(EIP1Lean PreviousLean)
{
	const EIP1Lean ReplicatedLean = CurrentLean;
	OnLeanChanged.Broadcast(PreviousLean, CurrentLean);
	LogMovementTransition(*this, TEXT("Lean"), PreviousLean, ReplicatedLean, TEXT("Lean Replicated"));
}

// Called every frame
void UIP1CharacterMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                   FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}
