// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1Character.h"
#include "IP1FirstPersonArmsComponent.h"
#include "Animation/IP1ProceduralAnimationComponent.h"

#include "EnhancedInputComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "IP1/Weapons/IP1ADSAlignment.h"
#include "IP1/Weapons/IP1WeaponComponent.h"
#include "IP1/Character/IP1HealthComponent.h"
#include "IP1/GameModes/IP1GameMode.h"
#include "IP1/Player/IP1PlayerState.h"
#include "IP1/UI/IP1TeamMarkerWidget.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "IP1/Spawn/IP1DeploymentTypes.h"


DEFINE_LOG_CATEGORY(LogTemplateCharacter);

// Sets default values
AIP1Character::AIP1Character( const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UIP1CharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Tell the engine this actor should replicate data
	bReplicates = true;

	// Tell the engine to replicate the movement (Transform, Velocity)
	SetReplicateMovement(true);

	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	// Initialize Collision Capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// ==========================================
	// FIRST PERSON CAMERA HIERARCHY
	// ==========================================
	
	// Create Stance Camera Root
	StanceCameraRoot = CreateDefaultSubobject<USceneComponent>(TEXT("StanceCameraRoot"));
	StanceCameraRoot->SetupAttachment(GetCapsuleComponent());
	StanceCameraRoot->SetRelativeLocation(FVector(-10.f, 0.f, 60.f));
	
	// Create Lean Offset Root
	LeanOffsetRoot =CreateDefaultSubobject<USceneComponent>(TEXT("LeanOffsetRoot"));
	LeanOffsetRoot->SetupAttachment(StanceCameraRoot);
	LeanOffsetRoot->SetRelativeLocation(FVector::ZeroVector);
	LeanOffsetRoot->SetRelativeRotation(FRotator::ZeroRotator);
	
	// Create First Person Camera
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCameraComponent->SetupAttachment(LeanOffsetRoot);
	FirstPersonCameraComponent->SetRelativeLocation(FVector::ZeroVector);
	FirstPersonCameraComponent-> bUsePawnControlRotation = true;

	FirstPersonSwayPivot = CreateDefaultSubobject<USceneComponent>(TEXT("FirstPersonSwayPivot"));
	FirstPersonSwayPivot->SetupAttachment(FirstPersonCameraComponent);

	FirstPersonADSPivot = CreateDefaultSubobject<USceneComponent>(TEXT("FirstPersonADSPivot"));
	FirstPersonADSPivot->SetupAttachment(FirstPersonSwayPivot);

	// ==========================================
	// FIRST PERSON MESH
	// ==========================================
	
	// Create a mesh component that will be used when being viewed from a '1st person' view (when controlling this pawn)
	Mesh1P = CreateDefaultSubobject<UIP1FirstPersonArmsComponent>(TEXT("CharacterMesh1P"));
	Mesh1P->SetOnlyOwnerSee(true);
	Mesh1P->SetVisibility(false);
	Mesh1P->SetupAttachment(FirstPersonADSPivot);
	ProceduralAnimationComponent = CreateDefaultSubobject<UIP1ProceduralAnimationComponent>(TEXT("ProceduralAnimationComponent"));
	Mesh1P->bCastDynamicShadow = false;
	Mesh1P->CastShadow = false;
	Mesh1P->SetRelativeLocation(FVector(-30.f, 0.f, -150.f));

	// ==========================================
	// GAMEPLAY COMPONENTS
	// ==========================================
	
	// Create Health Component
	HealthComponent = CreateDefaultSubobject<UIP1HealthComponent>(TEXT("HealthComponent"));
	
	// Create Weapon Component
	WeaponComponent = CreateDefaultSubobject<UIP1WeaponComponent>(TEXT("WeaponComponent"));
	//WeaponComponent->SetupAttachment(FirstPersonCameraComponent);

	// ==========================================
	// TEAM MARKER WIDGET
	// ==========================================
	
	// UI Widget - TeamMaker
	TeamMarkerWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("TeamMarkerWidget"));

	TeamMarkerWidget->SetupAttachment(GetRootComponent());

	TeamMarkerWidget->SetWidgetSpace(EWidgetSpace::Screen);
	TeamMarkerWidget->SetDrawSize(FVector2D(32.0f, 32.0f));
	TeamMarkerWidget->SetDrawAtDesiredSize(false);
	TeamMarkerWidget->SetRelativeLocation(FVector(0.0f, 0.0f, 110.0f));

	TeamMarkerWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AIP1Character::OnRep_IsDead()
{
	const AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>();
	SetFirstPersonVisibility(!bIsDead && CurrentPlayerState && CurrentPlayerState->IsAlive());

	if (bIsDead)
	{
		HandleDeath();
	}
	else
	{
		HandleRespawn();
	}
}

bool AIP1Character::IsDead() const
{
	return bIsDead;
}

EIP1ActionRestriction AIP1Character::GetLifecycleRestriction() const
{
	const AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>();
	if (IsDead() || (CurrentPlayerState && CurrentPlayerState->IsDead()))
	{
		return EIP1ActionRestriction::Dead;
	}

	if (bDownedRestrictionsApplied || (CurrentPlayerState && CurrentPlayerState->IsDowned()))
	{
		return EIP1ActionRestriction::Downed;
	}

	if (!GetController() || !CurrentPlayerState ||
		CurrentPlayerState->GetDeploymentState() != EIP1DeploymentState::Deployed)
	{
		return EIP1ActionRestriction::NotDeployed;
	}

	return EIP1ActionRestriction::None;
}

bool AIP1Character::IsInfantryGameplayEnabled() const
{
	return GetLifecycleRestriction() == EIP1ActionRestriction::None;
}

EIP1ActionRestriction AIP1Character::GetActionRestriction(EIP1InfantryAction Action) const
{
	const EIP1ActionRestriction LifecycleRestriction = GetLifecycleRestriction();
	if (LifecycleRestriction != EIP1ActionRestriction::None)
	{
		return LifecycleRestriction;
	}

	const UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement();
	if (!IsValid(Movement))
	{
		return EIP1ActionRestriction::InvalidMovementComponent;
	}

	return Movement->GetMovementActionRestriction(Action);
}

bool AIP1Character::CanPerformAction(EIP1InfantryAction Action) const
{
	return GetActionRestriction(Action) == EIP1ActionRestriction::None;
}

bool AIP1Character::ValidateAction(EIP1InfantryAction Action) const
{
	const EIP1ActionRestriction Restriction = GetActionRestriction(Action);
	if (Restriction == EIP1ActionRestriction::None)
	{
		return true;
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[%s][Character] Action rejected. Character=%s, Action=%s, Reason=%s"),
		HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
		*GetName(),
		*UEnum::GetValueAsString(Action),
		*UEnum::GetValueAsString(Restriction));

	return false;
}

bool AIP1Character::CanPerformGameplayActions() const
{
	const AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>();
	return !IsDead() && !bDownedRestrictionsApplied && !(CurrentPlayerState && CurrentPlayerState->IsDowned());
}

void AIP1Character::HandleLifeStateChanged(EIP1PlayerLifeState NewLifeState)
{
	if (NewLifeState != EIP1PlayerLifeState::Alive)
	{
		ResetLocomotionPresentation();
	}
	SetFirstPersonVisibility(NewLifeState == EIP1PlayerLifeState::Alive && !IsDead());

	if (NewLifeState == EIP1PlayerLifeState::Dead && !IsDead())
	{
		CancelWeaponActions();
	}

	// Keep downed restrictions in place until the existing death path takes over.
	if (NewLifeState == EIP1PlayerLifeState::Dead || IsDead())
	{
		return;
	}

	const bool bIsDowned = NewLifeState == EIP1PlayerLifeState::Downed;
	if (bDownedRestrictionsApplied == bIsDowned)
	{
		return;
	}

	bDownedRestrictionsApplied = bIsDowned;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bIsDowned)
	{
		bInputEnabledBeforeDowned = InputEnabled();
		DisableInput(nullptr);
		ResetInfantryMovementInput();
		if (UIP1CharacterMovementComponent* IP1Movement = GetIP1CharacterMovement())
		{
			IP1Movement->ResetLeanState();
			UpdateLeanCamera();
		}

		Movement->StopMovementImmediately();
		Movement->DisableMovement();

		USkeletalMeshComponent* BodyMesh = GetMesh();
		if (BodyMesh && BodyMesh->GetPhysicsAsset() && !BodyMesh->IsSimulatingPhysics())
		{
			MeshTransformBeforeDowned = BodyMesh->GetRelativeTransform();
			MeshCollisionProfileBeforeDowned = BodyMesh->GetCollisionProfileName();
			CapsuleCollisionBeforeDowned = GetCapsuleComponent()->GetCollisionEnabled();
			bDownedRagdollActive = true;

			GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			EnableRagdoll();
		}

		CancelWeaponActions();
		return;
	}

	RestoreFromDownedRagdoll();
	Movement->SetDefaultMovementMode();
	if (bInputEnabledBeforeDowned)
	{
		EnableInput(nullptr);
	}
	RefreshWeaponRestrictions();
}

void AIP1Character::Die()
{
	if (!HasAuthority() || bIsDead)
	{
		return;
	}

	AIP1PlayerState* PS = GetPlayerState<AIP1PlayerState>();

	if (PS)
	{
		PS->AddDeath();
	}

	SetDeathState(true);

	AIP1GameMode* GM = GetWorld()->GetAuthGameMode<AIP1GameMode>();

	if (GM)
	{
		GM->ScheduleRespawn(GetController());
	}
}

void AIP1Character::HandleDeath()
{
	ResetLocomotionPresentation();
	CancelWeaponActions();
	ResetInfantryMovementInput();
	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->ResetLeanState();
		UpdateLeanCamera();
	}

	// Stop the character from moving.
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

	// Stop the capsule from blocking movement and weapon traces.
	GetCapsuleComponent()->SetCollisionEnabled(
		ECollisionEnabled::NoCollision);
	GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);

	// Stop actor-based gameplay input on the owning player.
	DisableInput(nullptr);

	EnableRagdoll();
}

void AIP1Character::CancelWeaponActions(bool bResetADSPresentation)
{
	TInlineComponentArray<UIP1WeaponComponent*> Weapons(this);
	for (UIP1WeaponComponent* Weapon : Weapons)
	{
		Weapon->CancelWeaponActions();
		if (bResetADSPresentation)
		{
			Weapon->ResetADSPresentation();
		}
	}
}

void AIP1Character::RefreshWeaponRestrictions()
{
	TInlineComponentArray<UIP1WeaponComponent*> Weapons(this);
	for (UIP1WeaponComponent* Weapon : Weapons)
	{
		Weapon->RefreshWeaponRestrictions();
	}
}

void AIP1Character::HandleDeploymentStateChanged(EIP1DeploymentState NewDeploymentState)
{
	if (NewDeploymentState != EIP1DeploymentState::Deployed)
	{
		ResetLocomotionPresentation();
	}
	RefreshWeaponRestrictions();
}

void AIP1Character::EnableRagdoll()
{
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (!BodyMesh || !BodyMesh->GetPhysicsAsset() || BodyMesh->IsSimulatingPhysics())
	{
		return;
	}

	// Configure skeletal mesh collision.
	BodyMesh->SetCollisionProfileName(TEXT("Ragdoll"));
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	// Enable ragdoll physics.
	BodyMesh->SetSimulatePhysics(true);
	BodyMesh->SetAllBodiesPhysicsBlendWeight(1.0f);
	BodyMesh->WakeAllRigidBodies();
	GetWorldTimerManager().SetTimer(
		RagdollSleepTimerHandle, this, &AIP1Character::SleepRagdoll, 5.0f, false);
}

void AIP1Character::SleepRagdoll()
{
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (IsValid(BodyMesh) && BodyMesh->IsSimulatingPhysics())
	{
		BodyMesh->PutAllRigidBodiesToSleep();
	}
}

void AIP1Character::RestoreFromDownedRagdoll()
{
	if (!bDownedRagdollActive)
	{
		return;
	}

	bDownedRagdollActive = false;
	GetWorldTimerManager().ClearTimer(RagdollSleepTimerHandle);
	USkeletalMeshComponent* BodyMesh = GetMesh();
	BodyMesh->SetAllBodiesSimulatePhysics(false);
	BodyMesh->SetSimulatePhysics(false);
	BodyMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	BodyMesh->SetRelativeTransform(MeshTransformBeforeDowned, false, nullptr, ETeleportType::TeleportPhysics);
	BodyMesh->SetCollisionProfileName(MeshCollisionProfileBeforeDowned);
	GetCapsuleComponent()->SetCollisionEnabled(CapsuleCollisionBeforeDowned);
}

void AIP1Character::HandleRespawn()
{
	if (!HasAuthority())
	{
		return;
	}

	ResetLocomotionPresentation();
	// Restore movement.
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	//Restore capsule collision.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	RefreshWeaponRestrictions();

	// ToDo: Reset health to maximum.
	// ToDo: Restore weapon state and ammunition if required.
}

void AIP1Character::SetDeathState(bool bNewIsDead)
{
	if (!HasAuthority())
	{
		return;
	}

	bIsDead = bNewIsDead;

	// Apply behavior immediately on the server.
	OnRep_IsDead();

	// Ensure client receives the updated state promptly.
	ForceNetUpdate();
}

void AIP1Character::SetFirstPersonVisibility(bool bVisible)
{
	// First-person arms.
	if (IsValid(Mesh1P))
	{
		Mesh1P->SetVisibility(bVisible, true);
	}
}

UIP1CharacterMovementComponent* AIP1Character::GetIP1CharacterMovement() const
{
	return Cast<UIP1CharacterMovementComponent>(GetCharacterMovement());
}

void AIP1Character::StartWalking()
{
	bWalkInputHeld = true;

	RefreshDesiredMovementPace();
}

void AIP1Character::StopWalking()
{
	bWalkInputHeld = false;

	RefreshDesiredMovementPace();
}

void AIP1Character::StartSprinting()
{
	if (UIP1CharacterMovementComponent::IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][Character] StartSprinting() called. Owner=%s"),
			HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
			*GetName());
	}
	
	bSprintToggled = true;

	RefreshDesiredMovementPace();
}

void AIP1Character::StopSprinting()
{
	if (UIP1CharacterMovementComponent::IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][Character] StopSprinting() called. Owner=%s"),
			HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
			*GetName());
	}
	
	bSprintToggled = false;

	RefreshDesiredMovementPace();
}

void AIP1Character::HandleSprintInputStarted()
{
	if (UIP1WeaponComponent* Weapon = GetAimWeapon(); IsValid(Weapon) && Weapon->IsAimingDownSights())
	{
		Weapon->StartSteadyAim();
	}
	else if (bSprintToggled)
	{
		StopSprinting();
	}
	else
	{
		StartSprinting();
	}
}

void AIP1Character::HandleSprintInputEnded()
{
	if (UIP1WeaponComponent* Weapon = GetAimWeapon(); IsValid(Weapon))
	{
		Weapon->StopSteadyAim();
	}
}

void AIP1Character::ResetMovementPaceInput()
{
	bWalkInputHeld = false;
	bSprintToggled = false;

	RefreshDesiredMovementPace();
}

void AIP1Character::StartLeanLeft()
{
	bLeanLeftInputHeld = true;

	RefreshDesiredLean();
}

void AIP1Character::StopLeanLeft()
{
	bLeanLeftInputHeld = false;

	RefreshDesiredLean();
}

void AIP1Character::StartLeanRight()
{
	bLeanRightInputHeld = true;

	RefreshDesiredLean();
}

void AIP1Character::StopLeanRight()
{
	bLeanRightInputHeld = false;

	RefreshDesiredLean();
}

void AIP1Character::UpdateStanceCamera(float DeltaSeconds)
{
	if (!IsLocallyControlled() || !StanceCameraRoot || !GetCapsuleComponent())
	{
		return;
	}

	StanceCameraOffsetZ = FMath::FInterpTo(StanceCameraOffsetZ, 0.0f, DeltaSeconds, StanceCameraInterpSpeed);

	if (FMath::IsNearlyZero(StanceCameraOffsetZ, 0.01f))
	{
		StanceCameraOffsetZ = 0.0f;
	}

	// Keep local presentation aligned with the same stance-height model used by authority.
	// The owning camera still interpolates; the server resolves directly from movement state.
	FVector RelativeLocation = StanceCameraRoot->GetRelativeLocation();
	const float DesiredHeight = GetTargetCameraHeight() - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	RelativeLocation.Z = FMath::FInterpTo(RelativeLocation.Z, DesiredHeight, DeltaSeconds,
		FMath::Max(0.1f, StanceCameraInterpSpeed));
	StanceCameraRoot->SetRelativeLocation(RelativeLocation);
}

float AIP1Character::GetTargetCameraHeight() const
{
	const UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement();

	if (!Movement)
	{
		return StandingCameraHeight;
	}

	switch (Movement->GetCurrentStance())
	{
	case EIP1Stance::Prone:
		return ProneCameraHeight;

	case EIP1Stance::Crouching:
		return CrouchingCameraHeight;

	case EIP1Stance::Standing:
	default:
		return StandingCameraHeight;
	}
}

FVector AIP1Character::GetAuthoritativeWeaponViewOrigin() const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Capsule)
	{
		return GetActorLocation();
	}

	// Camera heights are authored above the capsule base. Server stance and lean values
	// come from movement state; this deliberately does not depend on local camera smoothing
	// or first-person skeletal animation evaluation.
	const float CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	FVector Origin = GetActorLocation() + FVector(0.0f, 0.0f, GetTargetCameraHeight() - CapsuleHalfHeight);
	if (StanceCameraRoot)
	{
		Origin += GetActorForwardVector() * StanceCameraRoot->GetRelativeLocation().X;
	}
	if (const UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		const FIP1MovementSettings Settings = Movement->GetMovementSettings();
		const float ActualLean = FMath::Clamp(Movement->GetCurrentLeanAlpha(), -1.0f, 1.0f);
		Origin += GetActorRightVector() * (ActualLean * FMath::Max(0.0f, Settings.MaxLeanDistance));
	}
	return Origin;
}

void AIP1Character::UpdateLeanCamera()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	const UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement();

	if (!Movement || !LeanOffsetRoot)
	{
		return;
	}

	const FIP1MovementSettings Settings = Movement->GetMovementSettings();

	const float LeanAlpha = Movement->GetCurrentLeanAlpha();

	const float LeanOffset = LeanAlpha * Settings.MaxLeanDistance;

	LeanOffsetRoot->SetRelativeLocation(FVector(0.0f, LeanOffset, ProceduralAnimationComponent->GetCameraDip()));
}

void AIP1Character::ResetLocomotionPresentation()
{
	ProceduralAnimationComponent->ResetProceduralAnimation();
	if (auto* Movement = GetIP1CharacterMovement())
	{
		Movement->ClearCoyoteTime();
	}
	if (LeanOffsetRoot)
	{
		FVector Offset = LeanOffsetRoot->GetRelativeLocation();
		Offset.Z = 0;
		LeanOffsetRoot->SetRelativeLocation(Offset);
	}
}

bool AIP1Character::CanJumpWhileFalling() const
{
	const auto* Movement = GetIP1CharacterMovement();
	return Movement && Movement->HasCoyoteTime();
}

void AIP1Character::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	GetIP1CharacterMovement()->ClearCoyoteTime();
	if (!bClientUpdating && IsLocallyControlled())
	{
		ProceduralAnimationComponent->HandleJumped();
	}
}

void AIP1Character::Landed(const FHitResult& Hit)
{
	const float ImpactVelocity = FMath::Min(0.0, GetVelocity().Z);
	GetIP1CharacterMovement()->ClearCoyoteTime();
	Super::Landed(Hit);
	if (!bClientUpdating && IsLocallyControlled())
	{
		ProceduralAnimationComponent->HandleLanded(ImpactVelocity);
	}
}

void AIP1Character::HandleJumpInput()
{
	if (ValidateAction(EIP1InfantryAction::Jump))
	{
		Jump();
	}
}

bool AIP1Character::CanJumpInternal_Implementation() const
{
	if (!CanPerformAction(EIP1InfantryAction::Jump))
	{
		return false;
	}

	return Super::CanJumpInternal_Implementation();
}

// Called when the game starts or when spawned
void AIP1Character::BeginPlay()
{
	UE_LOG(LogTemp,
	Warning,
	TEXT("CHARACTER BEGIN PLAY | %s | Authority: %s | Dead: %s"),
	*GetName(),
	HasAuthority() ? TEXT("TRUE") : TEXT("FALSE"),
	bIsDead ? TEXT("TRUE") : TEXT("FALSE"));

	Super::BeginPlay();
	Mesh1P->AddTickPrerequisiteActor(this);

	RefreshTeamMarkerBinding();

	UIP1HealthComponent* HC = FindComponentByClass<UIP1HealthComponent>();
	
	if (HC && HasAuthority())
	{
		HC->ResetHealth();
		
		HC->OnDeath.AddDynamic(this, &AIP1Character::Die);
	}
}

void AIP1Character::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller != nullptr && CanPerformGameplayActions())
	{
		// add movement
		AddMovementInput(GetActorForwardVector(), MovementVector.Y);
		AddMovementInput(GetActorRightVector(), MovementVector.X);
	}
}

void AIP1Character::Look(const FInputActionValue& Value)
{
	if (IsLocallyControlled() && CanPerformGameplayActions())
	{
		const UIP1WeaponComponent* Weapon = GetAimWeapon();
		const float Sensitivity = IsValid(Weapon) ? Weapon->GetEffectiveLookSensitivityMultiplier() : 1.0f;
		const FVector2D LookAxisVector = Value.Get<FVector2D>() * Sensitivity;
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

// Called to bind functionality to input
void AIP1Character::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Setup action bindings
	if(UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AIP1Character::HandleJumpInput);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AIP1Character::Move);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AIP1Character::Look);
		
		// Walking
		EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Started, this, &AIP1Character::StartWalking);
		EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Completed,this, &AIP1Character::StopWalking);
		EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Canceled,this, &AIP1Character::StopWalking);
		
		if (SprintAction)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AIP1Character::HandleSprintInputStarted);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AIP1Character::HandleSprintInputEnded);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AIP1Character::HandleSprintInputEnded);
		}
		
		if (CrouchAction)
		{
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this, &AIP1Character::ToggleCrouching);
		}
		
		if (ProneAction)
		{
			EnhancedInputComponent->BindAction(ProneAction, ETriggerEvent::Started, this, &AIP1Character::ToggleProne);
		}
		
		if (LeanLeftAction)
		{
			EnhancedInputComponent->BindAction(LeanLeftAction, ETriggerEvent::Started, this, &AIP1Character::StartLeanLeft);
			EnhancedInputComponent->BindAction(LeanLeftAction, ETriggerEvent::Completed, this, &AIP1Character::StopLeanLeft);
			EnhancedInputComponent->BindAction(LeanLeftAction, ETriggerEvent::Canceled, this, &AIP1Character::StopLeanLeft);
		}

		if (LeanRightAction)
		{
			EnhancedInputComponent->BindAction(LeanRightAction, ETriggerEvent::Started,this, &AIP1Character::StartLeanRight);
			EnhancedInputComponent->BindAction(LeanRightAction, ETriggerEvent::Completed,this, &AIP1Character::StopLeanRight);
			EnhancedInputComponent->BindAction(LeanRightAction, ETriggerEvent::Canceled, this, &AIP1Character::StopLeanRight);
		}
	}
	else
	{
		UE_LOG(LogTemplateCharacter, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}

	// Equip Weapon Component * Backup initialization for clients
	if (WeaponComponent && GetController())
	{
		WeaponComponent->EquipWeapon(this);
	}
	
}

UIP1HealthComponent* AIP1Character::GetHealthComponent() const
{
	return HealthComponent;
}

void AIP1Character::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AIP1Character, bIsDead);
}

void AIP1Character::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	UE_LOG(LogTemp, Warning,
		TEXT("ON REP PLAYER STATE | Character: %s | PlayerState: %s"),
		*GetName(),
		*GetNameSafe(GetPlayerState()));
}

void AIP1Character::OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState)
{
	Super::OnPlayerStateChanged(NewPlayerState, OldPlayerState);
	RefreshTeamMarkerBinding();
}

void AIP1Character::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetLocalHandlingWeapon(nullptr);
	ResetLocomotionPresentation();
	GetWorldTimerManager().ClearTimer(RagdollSleepTimerHandle);

	if (IsValid(BoundPlayerState))
	{
		BoundPlayerState->OnTeamChanged.RemoveDynamic(this, &AIP1Character::UpdateTeamMarker);
		BoundPlayerState->OnLifeStateChanged.RemoveDynamic(this, &AIP1Character::HandleLifeStateChanged);
		BoundPlayerState->OnDeploymentStateChanged.RemoveDynamic(this, &AIP1Character::HandleDeploymentStateChanged);
		
		BoundPlayerState = nullptr;
	}
	
	Super::EndPlay(EndPlayReason);
}

void AIP1Character::UnPossessed()
{
	// Restore the camera while this pawn still has its owning controller.
	ResetInfantryMovementInput();
	CancelWeaponActions(true);
	Super::UnPossessed();
}

void AIP1Character::NotifyControllerChanged()
{
	ResetLocomotionPresentation();
	// Replicated possession loss on the owning client does not call UnPossessed.
	if (!HasAuthority() && InputComponent && !IsLocallyControlled())
	{
		DestroyPlayerInputComponent();
	}
	Super::NotifyControllerChanged();
	RefreshWeaponRestrictions();
}

void AIP1Character::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
	RefreshWeaponRestrictions();
}

void AIP1Character::DestroyPlayerInputComponent()
{
	ResetInfantryMovementInput();
	TInlineComponentArray<UIP1WeaponComponent*> Weapons(this);
	for (UIP1WeaponComponent* Weapon : Weapons)
	{
		Weapon->RemoveWeaponInput();
	}
	Super::DestroyPlayerInputComponent();
}

void AIP1Character::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	
	if (IsLocallyControlled())
	{
		StanceCameraOffsetZ += ScaledHalfHeightAdjust;
	}
	
	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->SynchronizeMovementStance();
	}
	
	if (UIP1CharacterMovementComponent::IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][Character] OnStartCrouch: HalfHeightAdjust=%.1f"),
			HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
			HalfHeightAdjust);
	}
}

void AIP1Character::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	
	if (IsLocallyControlled())
	{
		StanceCameraOffsetZ -= ScaledHalfHeightAdjust;
	}
	
	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->SynchronizeMovementStance();
	}
	
	if (UIP1CharacterMovementComponent::IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][Character] OnEndCrouch: HalfHeightAdjust=%.1f"),
			HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
			HalfHeightAdjust);
	}
}

void AIP1Character::RefreshDesiredMovementPace()
{
	UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement();

	if (!Movement)
	{
		return;
	}

	if (bSprintToggled)
	{
		Movement->SetDesiredPace(EIP1Pace::Sprinting);
	}
	else if (bWalkInputHeld)
	{
		Movement->SetDesiredPace(EIP1Pace::Walking);
	}
	else
	{
		Movement->SetDesiredPace(EIP1Pace::Running);
	}
}

void AIP1Character::ResetInfantryMovementInput()
{
	ResetMovementPaceInput();

	bLeanLeftInputHeld = false;
	bLeanRightInputHeld = false;
	RefreshDesiredLean();

	StopJumping();
	ConsumeMovementInputVector();

	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->ResetStanceRequest();
	}
}

void AIP1Character::RefreshDesiredLean()
{
	UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement();

	if (!Movement)
	{
		return;
	}

	EIP1Lean RequestedLean = EIP1Lean::None;

	if (bLeanLeftInputHeld && !bLeanRightInputHeld)
	{
		RequestedLean = EIP1Lean::Left;
	}
	else if (bLeanRightInputHeld && !bLeanLeftInputHeld)
	{
		RequestedLean = EIP1Lean::Right;
	}

	Movement->SetDesiredLean(RequestedLean);
}

void AIP1Character::ToggleCrouching()
{
	UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement();

	if (!Movement)
	{
		return;
	}

	if (UIP1CharacterMovementComponent::IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][Character] ToggleCrouching() called. DesiredStance=%s, CurrentStance=%s"),
			HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
			*UEnum::GetValueAsString(
				Movement->GetDesiredStance()),
			*UEnum::GetValueAsString(
				Movement->GetCurrentStance()));
	}

	if (Movement->GetDesiredStance() == EIP1Stance::Crouching)
	{
		StopCrouching();
	}
	else
	{
		StartCrouching();
	}
}

void AIP1Character::StartCrouching()
{
	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->SetDesiredStance(EIP1Stance::Crouching);
	}
}

void AIP1Character::StopCrouching()
{
	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->SetDesiredStance(EIP1Stance::Standing);
	}
}

void AIP1Character::ToggleProne()
{
	UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement();

	if (!Movement)
	{
		return;
	}

	if (UIP1CharacterMovementComponent::IsMovementDebugEnabled())
	{
		UE_LOG(LogIP1Movement, Verbose,
			TEXT("[%s][Character] ToggleProne() called. DesiredStance=%s, CurrentStance=%s"),
			HasAuthority() ? TEXT("AUTHORITY") : TEXT("CLIENT"),
			*UEnum::GetValueAsString(
				Movement->GetDesiredStance()),
			*UEnum::GetValueAsString(
				Movement->GetCurrentStance()));
	}

	if (Movement->GetDesiredStance() == EIP1Stance::Prone)
	{
		StopProne();
	}
	else
	{
		StartProne();
	}
}

void AIP1Character::StartProne()
{
	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->SetDesiredStance(EIP1Stance::Prone);
	}
}

void AIP1Character::StopProne()
{
	if (UIP1CharacterMovementComponent* Movement = GetIP1CharacterMovement())
	{
		Movement->SetDesiredStance(EIP1Stance::Standing);
	}
}

void AIP1Character::RefreshTeamMarkerBinding()
{
	AIP1PlayerState* NewPlayerState = GetPlayerState<AIP1PlayerState>();
	
	// Unbind from the previous PlayerState.
	if (IsValid(BoundPlayerState))
	{
		BoundPlayerState->OnTeamChanged.RemoveDynamic(this, &AIP1Character::UpdateTeamMarker);
		BoundPlayerState->OnLifeStateChanged.RemoveDynamic(this, &AIP1Character::HandleLifeStateChanged);
		BoundPlayerState->OnDeploymentStateChanged.RemoveDynamic(this, &AIP1Character::HandleDeploymentStateChanged);
	}
	
	BoundPlayerState = NewPlayerState;

	// Bind to the current PlayerState.
	if (IsValid(BoundPlayerState))
	{
		BoundPlayerState->OnTeamChanged.AddUniqueDynamic(
			this,
			&AIP1Character::UpdateTeamMarker
		);

		BoundPlayerState->OnLifeStateChanged.AddUniqueDynamic(this, &AIP1Character::HandleLifeStateChanged);
		BoundPlayerState->OnDeploymentStateChanged.AddUniqueDynamic(this, &AIP1Character::HandleDeploymentStateChanged);
		HandleLifeStateChanged(BoundPlayerState->GetLifeState());
		UpdateTeamMarker(BoundPlayerState->GetTeam());
	}
	else
	{
		HandleLifeStateChanged(EIP1PlayerLifeState::AwaitingDeployment);
		UpdateTeamMarker(EIP1Team::None);
	}
	RefreshWeaponRestrictions();
}

void AIP1Character::UpdateTeamMarker(EIP1Team NewTeam)
{
	UE_LOG(LogTemp, Warning,
	TEXT("TEAM MARKER UPDATE | Character: %s | Team: %d | Widget: %s"),
	*GetName(),
	static_cast<int32>(NewTeam),
	*GetNameSafe(TeamMarkerWidget->GetUserWidgetObject()));

	if (!TeamMarkerWidget)
	{
		return;
	}

	UIP1TeamMarkerWidget* Marker = Cast<UIP1TeamMarkerWidget>(TeamMarkerWidget->GetUserWidgetObject());

	if (Marker)
	{
		Marker->SetTeam(NewTeam);
	}
}

void AIP1Character::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	
	if (IsLocallyControlled() && GetNetMode() != NM_DedicatedServer)
	{
		ProceduralAnimationComponent->UpdateProceduralAnimation(DeltaSeconds);
	}
	UpdateStanceCamera(DeltaSeconds);
	
	UpdateLeanCamera();

#if ENABLE_DRAW_DEBUG
	if (const UIP1WeaponComponent* Weapon = LocalHandlingWeapon.Get(); Weapon &&
		(Weapon->bDrawADSAlignmentDebug || Weapon->bLogADSAlignmentDebug))
	{
		Weapon->DebugADSAlignment();
	}
#endif
}

UIP1WeaponComponent* AIP1Character::GetAimWeapon() const
{
	// The built-in weapon is equipped on authority even without local input setup.
	return EquippedAimWeapon.IsExplicitlyNull() ? WeaponComponent : EquippedAimWeapon.Get();
}

void AIP1Character::SetAimWeapon(UIP1WeaponComponent* Weapon)
{
	UIP1WeaponComponent* Previous = GetAimWeapon();
	EquippedAimWeapon = Weapon;
	if (IsValid(Previous) && Previous != Weapon)
	{
		Previous->ResetAimInput();
		Previous->InterruptAiming();
	}
}

void AIP1Character::SetLocalHandlingWeapon(UIP1WeaponComponent* Weapon)
{
	if (LocalHandlingWeapon.Get() != Weapon)
	{
		if (UIP1WeaponComponent* PreviousWeapon = LocalHandlingWeapon.Get())
		{
			PreviousWeapon->ResetADSPresentation();
		}
		FirstPersonSwayPivot->SetRelativeTransform(FTransform::Identity);
		SmoothedBreathTransform = FTransform::Identity;
		SetFirstPersonADSRelativeTransform(FTransform::Identity);
		LocalHandlingWeapon = Weapon;
		Mesh1P->MarkRenderTransformDirty();
	}
}

void AIP1Character::UpdateFirstPersonADS(const UIP1WeaponComponent& Weapon)
{
	if (LocalHandlingWeapon.Get() != &Weapon)
	{
		return;
	}

	// The layer's neutral transform is identity directly under the solver's sway frame.
	const double Pose = Weapon.SpringPosition;
	const float Alpha = FMath::Clamp(Pose, 0.0, 1.0);
	FTransform Correction;
	FTransform Relative = FTransform::Identity;
	if ((Pose != 0.0 || Weapon.SpringVelocity != 0.0) && Weapon.TryGetADSAlignmentTransform(Correction))
	{
		Relative = IP1ADSAlignment::BlendCorrection(Correction, Alpha);
		// Limit travel past the eye line to protect the rear aperture during overshoot.
		const double Side = FMath::Clamp(Correction.GetLocation().Y * FMath::Max(Pose - 1.0, 0.0), -0.08, 0.08);
		// Continue along the lowering path past hip, keeping the authored idle rotation.
		if (Pose < 0.0)
		{
			const FVector Travel = Correction.GetTranslation() * Pose;
			Relative.AddToTranslation(Travel.GetClampedToMaxSize(Weapon.SpringDistance));
		}
		Relative.AddToTranslation(FVector(Weapon.FollowThroughOffset, Side, 0));
		Relative = Relative * FTransform(FRotator(Weapon.ADSPitch, 0, Weapon.ADSRoll));
		if (Weapon.GripRoll != 0.0 && IsValid(Mesh1P))
		{
			static const FName TriggerHand(TEXT("hand_r"));
			if (Mesh1P->DoesSocketExist(TriggerHand))
			{
				// Bank toward camera +/-Y around the moving grip, independent of last frame's ADS transform.
				const FVector Hand = Mesh1P->GetSocketTransform(TriggerHand, RTS_Component).GetLocation();
				const FVector Pivot = Relative.TransformPosition(Mesh1P->GetRelativeTransform().TransformPosition(Hand));
				const FQuat Bank = FRotator(0, 0, Weapon.GripRoll).Quaternion();
				Relative = Relative * FTransform(Bank, Pivot - Bank.RotateVector(Pivot));
			}
		}
	}
	SetFirstPersonADSRelativeTransform(Relative);
}

void AIP1Character::SetFirstPersonADSRelativeTransform(const FTransform& Relative)
{
	// A plain scene node has no physics to move. Write in parent space so the hip
	// endpoint is exact even when the rotated sway parent makes a world round-trip lossy.
	if (IsValid(FirstPersonADSPivot) && !FirstPersonADSPivot->GetRelativeTransform().Equals(Relative, 0.0))
	{
		FirstPersonADSPivot->SetRelativeTransform_Direct(Relative);
		FirstPersonADSPivot->UpdateComponentToWorld();
	}
}

void AIP1Character::ClearLocalHandlingSway(const UIP1WeaponComponent* Weapon)
{
	if ((!Weapon || LocalHandlingWeapon.Get() == Weapon) && !FirstPersonSwayPivot->GetRelativeTransform().Equals(FTransform::Identity))
	{
		FirstPersonSwayPivot->SetRelativeTransform(FTransform::Identity);
		SmoothedBreathTransform = FTransform::Identity;
	}
}

void AIP1Character::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	if (bFindCameraComponentWhenViewTarget && FirstPersonCameraComponent->IsActive())
	{
		const UIP1CharacterMovementComponent* Movement = IsLocallyControlled() ? GetIP1CharacterMovement() : nullptr;
		const float LeanAlpha = Movement ? FMath::Clamp(Movement->GetCurrentLeanAlpha(), -1.0f, 1.0f) : 0.0f;
		float ViewRoll = 0.0f;
		float WeaponRoll = 0.0f;
		if (!FMath::IsNearlyZero(LeanAlpha))
		{
			const FIP1MovementSettings Settings = Movement->GetMovementSettings();
			const float MaxViewRoll = FMath::IsFinite(Settings.MaxLeanAngle) ? Settings.MaxLeanAngle : 0.0f;
			const float MaxWeaponRoll = FMath::IsFinite(Settings.MaxLeanWeaponRoll) ? Settings.MaxLeanWeaponRoll : 0.0f;
			ViewRoll = LeanAlpha * FMath::Clamp(MaxViewRoll, 0.0f, 45.0f);
			WeaponRoll = LeanAlpha * FMath::Clamp(MaxWeaponRoll, 0.0f, 45.0f);
		}

		UIP1WeaponComponent* Weapon = LocalHandlingWeapon.Get();
		const bool bLocalWeapon = Weapon && Weapon->GetLocalRecoilController();
		if (bLocalWeapon && Weapon->HasLocalADSPresentation())
		{
			// Sample zoom/pose at the camera frame time rather than displaying 60 Hz timer steps.
			Weapon->AdvanceADSPresentation(GetWorld()->GetTimeSeconds());
			Weapon->ApplyLocalADSPresentation();
		}
		const FRotator Sway = bLocalWeapon ? Weapon->GetCurrentSwayOffset() : FRotator::ZeroRotator;
		const FTransform BreathTarget = bLocalWeapon ? Weapon->GetBreathTransform() : FTransform::Identity;
		SmoothedBreathTransform.Blend(SmoothedBreathTransform, BreathTarget, 1.0f - FMath::Exp(-20.0f * FMath::Max(0.0f, DeltaTime)));
		const FTransform Breath = SmoothedBreathTransform;
		FirstPersonSwayPivot->SetRelativeLocation(Breath.GetTranslation());
		const FRotator Shake = bLocalWeapon ? Weapon->GetCameraShakeOffset() : FRotator::ZeroRotator;
		if (Breath.Equals(FTransform::Identity) && Sway.IsZero() && Shake.IsZero() && ViewRoll == 0.0f && WeaponRoll == 0.0f)
		{
			ClearLocalHandlingSway(nullptr);
			Super::CalcCamera(DeltaTime, OutResult);
			return;
		}

		// Match AActor's first-active-camera selection. Apply first-person effects after
		// GetCameraView resolves the controller rotation.
		TInlineComponentArray<UCameraComponent*> Cameras(this);
		for (UCameraComponent* Camera : Cameras)
		{
			if (!Camera->IsActive())
			{
				continue;
			}
			if (Camera == FirstPersonCameraComponent)
			{
				Camera->GetCameraView(DeltaTime, OutResult);
				const FQuat BaseView = OutResult.Rotation.Quaternion();
				const FQuat SwayedView = IP1WeaponHandling::ComposeSway(BaseView, Sway);
				const FQuat RolledView = SwayedView * FRotator(0.0, 0.0, ViewRoll).Quaternion();
				// Bank the rig about the view axis so ADS stays centered.
				const FQuat RolledRig = RolledView * FRotator(0.0, 0.0, WeaponRoll).Quaternion();
				const FQuat CameraToWorld = Camera->GetComponentQuat();
				const FQuat WorldOffset = RolledRig * BaseView.Inverse();
				FirstPersonSwayPivot->SetRelativeRotation(CameraToWorld.Inverse() * WorldOffset * CameraToWorld * Breath.GetRotation());
				OutResult.Rotation = (RolledView * Shake.Quaternion()).Rotator();
				return;
			}
			break;
		}
	}
	ClearLocalHandlingSway(nullptr);
	Super::CalcCamera(DeltaTime, OutResult);
}


void AIP1Character::PlaySteadyAimInhale()
{
	if (IsLocallyControlled() && IsValid(SteadyAimInhaleSound) &&
		(!IsValid(ActiveSteadyAimInhale) || !ActiveSteadyAimInhale->IsPlaying()))
	{
		ActiveSteadyAimInhale = UGameplayStatics::SpawnSound2D(this, SteadyAimInhaleSound);
	}
}

void AIP1Character::PlaySteadyAimExhale()
{
	if (IsLocallyControlled() && IsValid(SteadyAimExhaleSound))
	{
		UGameplayStatics::PlaySound2D(this, SteadyAimExhaleSound);
	}
}
