// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1Character.h"

#include "EnhancedInputComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "IP1/Weapons/IP1WeaponComponent.h"
#include "IP1/Character/IP1HealthComponent.h"
#include "IP1/GameModes/IP1GameMode.h"
#include "IP1/Player/IP1PlayerState.h"
#include "IP1/UI/IP1TeamMarkerWidget.h"
#include "TimerManager.h"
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

	// ==========================================
	// FIRST PERSON MESH
	// ==========================================
	
	// Create a mesh component that will be used when being viewed from a '1st person' view (when controlling this pawn)
	Mesh1P = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh1P"));
	Mesh1P->SetOnlyOwnerSee(true);
	Mesh1P->SetVisibility(false);
	Mesh1P->SetupAttachment(FirstPersonCameraComponent);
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
	if (IsDead())
	{
		return EIP1ActionRestriction::Dead;
	}

	const AIP1PlayerState* CurrentPlayerState = GetPlayerState<AIP1PlayerState>();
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
	SetFirstPersonVisibility(NewLifeState == EIP1PlayerLifeState::Alive && !IsDead());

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

		TInlineComponentArray<UIP1WeaponComponent*> Weapons(this);
		for (UIP1WeaponComponent* Weapon : Weapons)
		{
			Weapon->CancelWeaponActions();
		}
		return;
	}

	RestoreFromDownedRagdoll();
	Movement->SetDefaultMovementMode();
	if (bInputEnabledBeforeDowned)
	{
		EnableInput(nullptr);
	}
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

	// Restore movement.
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	//Restore capsule collision.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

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
	
	bSprintInputHeld = true;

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
	
	bSprintInputHeld = false;

	RefreshDesiredMovementPace();
}

void AIP1Character::ResetMovementPaceInput()
{
	bWalkInputHeld = false;
	bSprintInputHeld = false;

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
	if (!IsLocallyControlled())
	{
		return;
	}

	StanceCameraOffsetZ = FMath::FInterpTo(StanceCameraOffsetZ,0.0f,DeltaSeconds, StanceCameraInterpSpeed);

	if (FMath::IsNearlyZero(StanceCameraOffsetZ, 0.01f))
	{
		StanceCameraOffsetZ = 0.0f;
	}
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

	const float LeanRoll = LeanAlpha * Settings.MaxLeanAngle;

	LeanOffsetRoot->SetRelativeLocation(FVector(0.0f, LeanOffset, 0.0f));

	LeanOffsetRoot->SetRelativeRotation(FRotator(0.0f, 0.0f, LeanRoll));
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
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller != nullptr && CanPerformGameplayActions())
	{
		// add yaw and pitch input to controller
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
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started,this, &AIP1Character::StartSprinting);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed,this, &AIP1Character::StopSprinting);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled,this, &AIP1Character::StopSprinting);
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
	GetWorldTimerManager().ClearTimer(RagdollSleepTimerHandle);

	if (IsValid(BoundPlayerState))
	{
		BoundPlayerState->OnTeamChanged.RemoveDynamic(this, &AIP1Character::UpdateTeamMarker);
		BoundPlayerState->OnLifeStateChanged.RemoveDynamic(this, &AIP1Character::HandleLifeStateChanged);
		
		BoundPlayerState = nullptr;
	}
	
	Super::EndPlay(EndPlayReason);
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

	if (bSprintInputHeld)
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
		HandleLifeStateChanged(BoundPlayerState->GetLifeState());
		UpdateTeamMarker(BoundPlayerState->GetTeam());
	}
	else
	{
		HandleLifeStateChanged(EIP1PlayerLifeState::AwaitingDeployment);
		UpdateTeamMarker(EIP1Team::None);
	}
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
	
	UpdateStanceCamera(DeltaSeconds);
	
	UpdateLeanCamera();
}

