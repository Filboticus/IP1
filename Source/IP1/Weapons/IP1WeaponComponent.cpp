// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1WeaponComponent.h"
#include "IP1ADSAlignment.h"
#include "Camera/PlayerCameraManager.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Player/IP1PlayerController.h"
#include "IP1/Character/IP1HealthComponent.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "DrawDebugHelpers.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

#if ENABLE_DRAW_DEBUG
DEFINE_LOG_CATEGORY_STATIC(LogIP1ADSAlignment, Log, All);
#endif

namespace
{
	constexpr float MinWeaponTimerDelay = 0.01f;

	float SafeWeaponDuration(float Duration, float DefaultDuration)
	{
		return FMath::IsFinite(Duration) ? FMath::Max(MinWeaponTimerDelay, Duration) : DefaultDuration;
	}

	template <typename T>
	T SafeADSValue(T Value, T Min, T Max, T Default)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Default;
	}

	const FName GripSocket(TEXT("GripPoint"));

	bool TryGetEvaluatedSocket(const USkeletalMeshComponent& Component, FName SocketName, FTransform& OutSocket)
	{
		FTransform SocketInBone;
		int32 BoneIndex = INDEX_NONE;
		const TArray<FTransform>& Pose = Component.GetComponentSpaceTransforms();
		if (SocketName.IsNone() || !Component.GetSocketInfoByName(SocketName, SocketInBone, BoneIndex) ||
			!Pose.IsValidIndex(BoneIndex) || !IP1ADSAlignment::IsRigidTransform(SocketInBone) ||
			!IP1ADSAlignment::IsRigidTransform(Pose[BoneIndex]))
		{
			return false;
		}

		// Keep the live socket in mesh space, independent of the ADS pivot and render recoil.
		OutSocket = SocketInBone * Pose[BoneIndex];
		return IP1ADSAlignment::IsRigidTransform(OutSocket);
	}

	bool HasRigidRelativeTransform(const USceneComponent& Component)
	{
		return !Component.IsUsingAbsoluteLocation() && !Component.IsUsingAbsoluteRotation() &&
			!Component.IsUsingAbsoluteScale() && IP1ADSAlignment::IsRigidTransform(Component.GetRelativeTransform());
	}

	constexpr double RecoilTolerance = 0.001;
	constexpr float RecoilUpdateInterval = 0.001f;

	double RecoilValue(double Value, double Min, double Max, double Default)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Default;
	}

	double CompensateAxis(double Offset, double LookDelta)
	{
		return Offset > 0.0 ? FMath::Max(0.0, Offset + FMath::Min(0.0, LookDelta))
			: FMath::Min(0.0, Offset + FMath::Max(0.0, LookDelta));
	}

	void UpdateVisualOffset(FVector& Offset, FVector& Target, double DeltaSeconds, double KickSpeed, double RecoverySpeed)
	{
		const double KickDecay = FMath::Exp(-KickSpeed * DeltaSeconds);
		const double TargetDecay = FMath::Exp(-RecoverySpeed * DeltaSeconds);
		// Integrate the moving target and its follower together so the pulse is independent of frame size.
		const double TargetWeight = FMath::IsNearlyEqual(KickSpeed, RecoverySpeed)
			? KickSpeed * DeltaSeconds * KickDecay
			: KickSpeed * (TargetDecay - KickDecay) / (KickSpeed - RecoverySpeed);
		Offset = Offset * KickDecay + Target * TargetWeight;
		Target *= TargetDecay;
	}

	bool IsVisualRecoilSettled(const FVector& Offset, const FVector& Target)
	{
		return Offset.IsNearlyZero(RecoilTolerance) && Target.IsNearlyZero(RecoilTolerance);
	}
}

// Sets default values for this component's properties
UIP1WeaponComponent::UIP1WeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Needed for component networking and Server RPC support.
	SetIsReplicatedByDefault(true);
}

bool UIP1WeaponComponent::EquipWeapon(AIP1Character* TargetCharacter)
{
	// Components can only be equipped by their owning character.
	if (!IsValid(TargetCharacter) || GetOwner() != TargetCharacter)
	{
		return false;
	}

	Character = TargetCharacter;

	if (Character->HasAuthority() && !bIsEquipped)
	{
		bIsEquipped = true;
		Character->ForceNetUpdate();
	}
	RefreshInputAvailability();
	RefreshWeaponRestrictions();

	// Re-equipping must not accumulate input bindings.
	RemoveWeaponInput();

	if (GetAttachParent() != Character->GetMesh1P() || GetAttachSocketName() != GripSocket)
	{
		FAttachmentTransformRules AttachmentRules(EAttachmentRule::SnapToTarget, true);
		AttachToComponent(Character->GetMesh1P(), AttachmentRules, GripSocket);
	}
	bRequiresAimAttachment = true;
	Character->SetAimWeapon(this);

	// Add the weapon as an instance component to the character
	if (!Character->GetInstanceComponents().Contains(this))
	{
		Character->AddInstanceComponent(this);
	}

	// Set up action bindings
	if (APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
		PlayerController && PlayerController->IsLocalController())
	{
		if (!IsNetMode(NM_DedicatedServer))
		{
			Character->SetLocalHandlingWeapon(this);
			ApplyLocalADSPresentation();
		}
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			// Set the priority of the mapping to 1, so that it overrides the Jump action with the Fire action when using touch input
			if (WeaponMappingContext)
			{
				ActiveWeaponMappingContext = WeaponMappingContext;
				if (SteadyAimAction)
				{
					// The saved steady-aim chord would block IA_Sprint while ADS is held.
					// Keep the shared key on IA_Sprint in both contexts.
					ActiveWeaponMappingContext = DuplicateObject<UInputMappingContext>(WeaponMappingContext, this,
						MakeUniqueObjectName(this, WeaponMappingContext->GetClass(), WeaponMappingContext->GetFName()));
					ActiveWeaponMappingContext->SetFlags(RF_Transient);
					ActiveWeaponMappingContext->UnmapAllKeysFromAction(SteadyAimAction);
				}
				FModifyContextOptions Options;
				Options.bIgnoreAllPressedKeysUntilRelease = true;
				Subsystem->AddMappingContext(ActiveWeaponMappingContext, 1, Options);
				BoundInputSubsystem = Subsystem;
			}
		}

		if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerController->InputComponent))
		{
			BoundInputComponent = EnhancedInputComponent;

			// Fire Input Action Binding
			if (FireAction)
			{
				InputBindingHandles.Add(EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &UIP1WeaponComponent::StartFire).GetHandle());
				InputBindingHandles.Add(EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &UIP1WeaponComponent::StopFire).GetHandle());
				InputBindingHandles.Add(EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Canceled, this, &UIP1WeaponComponent::StopFire).GetHandle());
			}

			// Reload Input Action Binding
			if (ReloadAction) InputBindingHandles.Add(EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &UIP1WeaponComponent::Reload).GetHandle());

			if (AimDownSightsAction)
			{
				InputBindingHandles.Add(EnhancedInputComponent->BindAction(AimDownSightsAction, ETriggerEvent::Started, this, &UIP1WeaponComponent::StartAimingDownSights).GetHandle());
				InputBindingHandles.Add(EnhancedInputComponent->BindAction(AimDownSightsAction, ETriggerEvent::Completed, this, &UIP1WeaponComponent::StopAimingDownSights).GetHandle());
				InputBindingHandles.Add(EnhancedInputComponent->BindAction(AimDownSightsAction, ETriggerEvent::Canceled, this, &UIP1WeaponComponent::StopAimingDownSights).GetHandle());
			}
		}
	}

	UpdateHandlingTargets();
	return true;
}

void UIP1WeaponComponent::UnequipWeapon()
{
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority() && bIsEquipped)
	{
		bIsEquipped = false;
		Owner->ForceNetUpdate();
		OnRep_IsEquipped();
	}
}

void UIP1WeaponComponent::OnRep_IsEquipped()
{
	if (!bIsEquipped)
	{
		ResetADSPresentation();
		CancelWeaponActions();
		RemoveWeaponInput();
		DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	}
	else if (AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner()); OwnerCharacter && OwnerCharacter->IsLocallyControlled())
	{
		EquipWeapon(OwnerCharacter);
	}
	else
	{
		RefreshInputAvailability();
	}
}

void UIP1WeaponComponent::Fire()
{
	FVector ViewLocation;
	FVector ShotDirection;
	if (GetWeaponState() == EIP1WeaponState::Ready && bCanFire && ReadLocalShot(ViewLocation, ShotDirection, true))
	{
		PlayShotFeedback(FireInterval);
		if (GetOwner()->HasAuthority())
		{
			FVector FinalDirection;
			if (TryServerShot(ViewLocation, ShotDirection, FinalDirection))
			{
				ApplyShotRecoil();
			}
		}
		else
		{
			ApplyShotRecoil();
			ServerFire(ViewLocation, ShotDirection);
		}
	}
}

void UIP1WeaponComponent::StartFire()
{
	if (bTriggerHeld || !IsLocalAimOwner())
	{
		return;
	}
	bTriggerHeld = true;
	if (FireMode == EIP1FireMode::Semiautomatic)
	{
		Fire();
		return;
	}

	const AIP1Character* OwnerCharacter = CastChecked<AIP1Character>(GetOwner());
	if (!bIsEquipped || bIsReloading || !OwnerCharacter->CanPerformAction(EIP1InfantryAction::FireWeapon))
	{
		return;
	}

	++TriggerPressId;
	bAutomaticFireActive = true;
	bFirstAutomaticAttempt = true;
	TryAutomaticShot();
}

void UIP1WeaponComponent::StopFire()
{
	bTriggerHeld = false;
	StopAutomaticFire();
}

void UIP1WeaponComponent::StopAutomaticFire()
{
	bAutomaticFireActive = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutomaticFireTimerHandle);
	}
}

void UIP1WeaponComponent::InvalidateAutomaticFire()
{
	StopAutomaticFire();
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
	{
		++FireInterruptionGeneration;
		Owner->ForceNetUpdate();
	}
}

void UIP1WeaponComponent::OnRep_FireInterruptionGeneration()
{
	StopAutomaticFire();
}

bool UIP1WeaponComponent::ReadLocalShot(FVector& ViewLocation, FVector& ShotDirection, bool bPlayDryFire)
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	const APlayerController* Controller = OwnerCharacter ? Cast<APlayerController>(OwnerCharacter->GetController()) : nullptr;
	if (!GetWorld() || !Controller || !Controller->IsLocalController() || !bIsEquipped || bIsReloading ||
		!OwnerCharacter->ValidateAction(EIP1InfantryAction::FireWeapon))
	{
		return false;
	}
	if (CurrentAmmo <= 0)
	{
		if (bPlayDryFire && DryFireSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DryFireSound, OwnerCharacter->GetActorLocation());
		}
		return false;
	}

	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	// Keep the existing origin. The cached view may include presentation sway.
	ViewRotation = Controller->GetControlRotation();
	// The camera-manager cache can predate a shot or recovery from this frame.
	if (UCameraComponent* Camera = OwnerCharacter->GetFirstPersonCameraComponent();
		Camera && Camera->IsActive() && Controller->GetViewTarget() == OwnerCharacter)
	{
		FMinimalViewInfo CurrentView;
		Camera->GetCameraView(0.0f, CurrentView);
		ViewRotation = CurrentView.Rotation; // CalcCamera adds presentation effects after this raw camera snapshot.
	}
	ShotDirection = ViewRotation.Vector();
	return !ViewLocation.ContainsNaN() && !ShotDirection.ContainsNaN() && !ShotDirection.IsNearlyZero();
}

void UIP1WeaponComponent::PlayShotFeedback(float Cooldown)
{
	if (Cooldown > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(FireTimerHandle, this, &UIP1WeaponComponent::ResetFireDelay,
			FMath::Max(MinWeaponTimerDelay, Cooldown), false);
		RefreshInputAvailability();
	}
	if (FireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FireSound, GetOwner()->GetActorLocation());
	}
}

void UIP1WeaponComponent::TryAutomaticShot()
{
	if (!bAutomaticFireActive || bAutomaticShotInFlight)
	{
		return;
	}

	FVector ViewLocation;
	FVector ShotDirection;
	if (!ReadLocalShot(ViewLocation, ShotDirection, bFirstAutomaticAttempt))
	{
		StopAutomaticFire();
		return;
	}

	// One request in flight, then a one-shot timer. Neither latency nor a hitch can queue shots.
	bAutomaticShotInFlight = true;
	InFlightPressId = TriggerPressId;
	InFlightInterruptionGeneration = FireInterruptionGeneration;
	AutomaticShotSentTime = GetWorld()->GetTimeSeconds();
	const EIP1WeaponState LocalState = GetWeaponState();
	// The follow-up timer and local cooldown can expire on the same frame.
	const bool bLocallyReady = LocalState == EIP1WeaponState::Ready ||
		(LocalState == EIP1WeaponState::FireCooldown && GetWorld()->GetTimerManager().GetTimerRemaining(FireTimerHandle) <= MinWeaponTimerDelay * 0.1f);
	bPredictedAutomaticShot = bFirstAutomaticAttempt && bCanFire && GetWeaponState() == EIP1WeaponState::Ready;
	bFirstAutomaticAttempt = false;
	if (bPredictedAutomaticShot)
	{
		PlayShotFeedback(FireInterval);
	}
	if (bLocallyReady && !GetOwner()->HasAuthority())
	{
		ApplyShotRecoil();
	}
	ServerFireAutomatic(ViewLocation, ShotDirection, InFlightPressId, InFlightInterruptionGeneration);
}

void UIP1WeaponComponent::ServerFireAutomatic_Implementation(FVector_NetQuantize ViewLocation,
	FVector_NetQuantizeNormal ShotDirection, uint32 PressId, uint32 InterruptionGeneration)
{
	bool bAccepted = false;
	FVector FinalDirection = FVector::ZeroVector;
	float NextShotDelay = -1.0f;
	if (FireMode == EIP1FireMode::Automatic && InterruptionGeneration == FireInterruptionGeneration &&
		CanAttemptServerShot() && (!NeedsCycle() || IsCycling()))
	{
		const double Now = GetWorld()->GetTimeSeconds();
		const double ShotDelay = GetServerShotDelay(Now);
		if (ShotDelay > 0.0)
		{
			// Retry only a transient cooldown or active cycle, and always sample aim again.
			NextShotDelay = static_cast<float>(ShotDelay);
		}
		else if (TryServerShot(ViewLocation, ShotDirection, FinalDirection))
		{
			bAccepted = true;
			if (CanAttemptServerShot() && InterruptionGeneration == FireInterruptionGeneration)
			{
				NextShotDelay = static_cast<float>(GetServerShotDelay(Now));
			}
		}
	}

	if (IsLocalAimOwner())
	{
		ResolveAutomaticShot(PressId, InterruptionGeneration, bAccepted, NextShotDelay, FinalDirection, LastShotResolution);
	}
	else
	{
		ClientConfirmAutomaticShot(PressId, InterruptionGeneration, bAccepted, NextShotDelay, FinalDirection, LastShotResolution);
	}
}

void UIP1WeaponComponent::ClientConfirmAutomaticShot_Implementation(uint32 PressId, uint32 InterruptionGeneration,
	bool bAccepted, float NextShotDelay, FVector_NetQuantizeNormal FinalDirection, FIP1ShotResolution Resolution)
{
	ResolveAutomaticShot(PressId, InterruptionGeneration, bAccepted, NextShotDelay, FinalDirection, Resolution);
}

void UIP1WeaponComponent::ResolveAutomaticShot(uint32 PressId, uint32 InterruptionGeneration,
	bool bAccepted, float NextShotDelay, FVector FinalDirection, const FIP1ShotResolution& Resolution)
{
	UWorld* World = GetWorld();
	if (!bAutomaticShotInFlight || PressId != InFlightPressId ||
		InterruptionGeneration != InFlightInterruptionGeneration || !World)
	{
		return;
	}
	bAutomaticShotInFlight = false;
	if (bAccepted)
	{
		LastShotResolution = Resolution;
	}
	const double Elapsed = World->GetTimeSeconds() - AutomaticShotSentTime;
	if (bAccepted && GetOwner()->HasAuthority() && InterruptionGeneration == FireInterruptionGeneration)
	{
		ApplyShotRecoil();
	}
	if (bAccepted && !GetOwner()->HasAuthority() && InterruptionGeneration == FireInterruptionGeneration)
	{
		OnShotDirectionConfirmed.Broadcast(FinalDirection);
		OnShotResolutionConfirmed.Broadcast(Resolution);
	}
	if (bAccepted && !bPredictedAutomaticShot && IsLocalAimOwner())
	{
		PlayShotFeedback(static_cast<float>(FMath::Max(0.0, FireInterval - Elapsed)));
	}
	if (!bAutomaticFireActive)
	{
		return;
	}
	if (PressId == TriggerPressId && NextShotDelay < 0.0f)
	{
		StopAutomaticFire();
		return;
	}

	// A newer press may be waiting for the released press's last reply. Give it one fresh attempt.
	const double Delay = PressId != TriggerPressId ? 0.0 : NextShotDelay - (bAccepted ? Elapsed : 0.0);
	World->GetTimerManager().SetTimer(AutomaticFireTimerHandle, this, &UIP1WeaponComponent::TryAutomaticShot,
		static_cast<float>(FMath::Max<double>(MinWeaponTimerDelay, Delay)), false);
}

bool UIP1WeaponComponent::CanAttemptServerShot() const
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	return IsValid(OwnerCharacter) && OwnerCharacter->HasAuthority() && GetWorld() && bIsEquipped &&
		!bIsReloading && CurrentAmmo > 0 && OwnerCharacter->CanPerformAction(EIP1InfantryAction::FireWeapon);
}

void UIP1WeaponComponent::UpdateHandlingTargets()
{
	using namespace IP1WeaponHandling;
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	const UWorld* World = GetWorld();
	if (!World || !bIsEquipped || !IsValid(OwnerCharacter) || !OwnerCharacter->IsInfantryGameplayEnabled() ||
		(!OwnerCharacter->HasAuthority() && !IsLocalAimOwner()))
	{
		return;
	}

	const UIP1CharacterMovementComponent* Movement = OwnerCharacter->GetIP1CharacterMovement();
	const EIP1Stance Stance = Movement ? Movement->GetCurrentStance() : EIP1Stance::Standing;
	const FIP1MovementSettings MovementSettings = Movement ? Movement->GetMovementSettings() : FIP1MovementSettings();
	LastHandlingSpeedSquared = Movement && Movement->IsMovingOnGround() ? Movement->Velocity.SizeSquared2D() : 0.0;
	const double Speed = FMath::Sqrt(LastHandlingSpeedSquared);
	const EIP1AimMode AimMode = OwnerCharacter->HasAuthority() ? AuthoritativeAimMode : LocalAimMode;
	const bool bADS = AimMode != EIP1AimMode::None && CanAim(false);
	const double SpreadTarget = FMath::Min(MaxSpread, Bounded(bADS ? Handling.ADSSpreadHalfAngle : Handling.HipSpreadHalfAngle, MaxSpread)
		* StanceMultiplier(Stance, Handling.StandingSpreadMultiplier, Handling.CrouchingSpreadMultiplier, Handling.ProneSpreadMultiplier)
		* MovementMultiplier(Stance, MovementSettings, Speed, Handling.WalkingSpreadMultiplier, Handling.RunningSpreadMultiplier));
	const double SwayTarget = bADS
		? SwayTargetScale(Handling,
			StanceMultiplier(Stance, Handling.StandingSwayMultiplier, Handling.CrouchingSwayMultiplier, Handling.ProneSwayMultiplier)
				* MovementMultiplier(Stance, MovementSettings, Speed, Handling.WalkingSwayMultiplier, Handling.RunningSwayMultiplier),
			false)
		: 0.0;
	const double Now = World->GetTimeSeconds();
	if (!bHandlingInitialized)
	{
		SpreadTransition = {SpreadTarget, SpreadTarget, Now};
		bHandlingInitialized = true;
	}
	SpreadTransition.Retarget(SpreadTarget, Now, Bounded(Handling.SpreadInterpolationSpeed, 120.0));
	SwayTransition.Retarget(SwayTarget, Now, Bounded(Handling.SwayTransitionSpeed, 120.0));
}

void UIP1WeaponComponent::HandleHandlingMovement(float DeltaSeconds, FVector OldLocation, FVector OldVelocity)
{
	if (!bHandlingInitialized)
	{
		return;
	}
	const UIP1CharacterMovementComponent* Movement = Character ? Character->GetIP1CharacterMovement() : nullptr;
	const double SpeedSquared = Movement && Movement->IsMovingOnGround() ? Movement->Velocity.SizeSquared2D() : 0.0;
	if (!FMath::IsNearlyEqual(LastHandlingSpeedSquared, SpeedSquared))
	{
		UpdateHandlingTargets();
	}
}

void UIP1WeaponComponent::HandleHandlingStance(EIP1Stance PreviousStance, EIP1Stance NewStance)
{
	UpdateHandlingTargets();
}

void UIP1WeaponComponent::ResetHandling()
{
	bHandlingInitialized = false;
	SpreadTransition = {};
	SwayTransition = {};
	if (AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner()); OwnerCharacter && !IsNetMode(NM_DedicatedServer))
	{
		OwnerCharacter->ClearLocalHandlingSway(this);
	}
}

float UIP1WeaponComponent::GetCurrentSpreadHalfAngle() const
{
	const UWorld* World = GetWorld();
	const AActor* Owner = GetOwner();
	return World && Owner && bHandlingInitialized && bIsEquipped && (Owner->HasAuthority() || IsLocalAimOwner())
		? static_cast<float>(SpreadTransition.Get(World->GetTimeSeconds(),
			IP1WeaponHandling::Bounded(Handling.SpreadInterpolationSpeed, 120.0))) : 0.0f;
}

FRotator UIP1WeaponComponent::SampleHandlingSway() const
{
	const UWorld* World = GetWorld();
	if (!World || !bHandlingInitialized)
	{
		return FRotator::ZeroRotator;
	}
	const double Now = World->GetTimeSeconds();
	const double Scale = SwayTransition.Get(Now, IP1WeaponHandling::Bounded(Handling.SwayTransitionSpeed, 120.0));
	if (Scale < UE_DOUBLE_SMALL_NUMBER)
	{
		return FRotator::ZeroRotator;
	}
	// Clients predict the envelope, but share the server clock for phase. Authority samples on receipt.
	const AGameStateBase* GameState = World->GetGameState();
	const double PhaseTime = GetOwner()->HasAuthority() || !GameState ? Now : GameState->GetServerWorldTimeSeconds();
	return IP1WeaponHandling::SampleSway(Handling, Scale * BreathSway(GetBreathPhase(), PhaseTime), PhaseTime);
}

FRotator UIP1WeaponComponent::GetCurrentSwayOffset() const
{
	return GetOwner() && (GetOwner()->HasAuthority() || GetLocalRecoilController())
		? SampleHandlingSway() : FRotator::ZeroRotator;
}

void UIP1WeaponComponent::ServerFire_Implementation(FVector_NetQuantize ClientViewLocation, FVector_NetQuantizeNormal ClientShotDirection)
{
	FVector FinalDirection;
	TryServerShot(ClientViewLocation, ClientShotDirection, FinalDirection);
}

bool UIP1WeaponComponent::TryServerShot(FVector ClientViewLocation, FVector ClientShotDirection, FVector& FinalDirection)
{
	UpdateBreath();
	if (!CanAttemptServerShot())
	{
		return false;
	}

	AIP1Character* OwnerCharacter = CastChecked<AIP1Character>(GetOwner());
	UWorld* World = GetWorld();
	const AController* Controller = OwnerCharacter->GetController();
	const double ServerTime = World->GetTimeSeconds();
	if (!Controller || GetServerWeaponState(ServerTime) != EIP1WeaponState::Ready ||
		ClientViewLocation.ContainsNaN() || ClientShotDirection.ContainsNaN() || !FMath::IsFinite(WeaponRange))
	{
		return false;
	}

	const FVector ServerEyeLocation = OwnerCharacter->GetAuthoritativeWeaponViewOrigin();
	if (ServerEyeLocation.ContainsNaN() || FVector::Dist(ClientViewLocation, ServerEyeLocation) > FMath::Max(0.0f, MaxViewOriginError))
	{
		return false;
	}

	const FVector BaseDirection = ClientShotDirection.GetSafeNormal();
	const FVector ServerAimDirection = Controller->GetControlRotation().Vector();
	if (BaseDirection.IsNearlyZero() || BaseDirection.ContainsNaN() || ServerAimDirection.ContainsNaN() ||
		FVector::DotProduct(BaseDirection, ServerAimDirection) < MinAimDirectionDot)
	{
		return false;
	}

	UpdateHandlingTargets();
	const FRotator Sway = SampleHandlingSway();
	const FVector PreSpreadDirection = Sway.IsZero() ? BaseDirection
		: IP1WeaponHandling::ComposeSway(BaseDirection.Rotation().Quaternion(), Sway).GetForwardVector();
	const double Spread = GetCurrentSpreadHalfAngle();
	FinalDirection = Spread > 0.0 ? IP1WeaponHandling::SampleCone(PreSpreadDirection, Spread, FMath::FRand(), FMath::FRand())
		: PreSpreadDirection;
	const float SafeRange = FMath::IsFinite(WeaponRange) ? FMath::Max(0.0f, WeaponRange) : 0.0f;
	if (SafeRange <= KINDA_SMALL_NUMBER || FinalDirection.ContainsNaN() || FinalDirection.IsNearlyZero())
	{
		return false;
	}
	const FVector AimTraceEnd = ServerEyeLocation + FinalDirection * SafeRange;
	FCollisionQueryParams AimParams(SCENE_QUERY_STAT(IP1WeaponAim), false, OwnerCharacter);
	FHitResult AimHit;
	const bool bAimBlocked = World->LineTraceSingleByChannel(AimHit, ServerEyeLocation, AimTraceEnd,
		WeaponTraceChannel, AimParams);
	const FVector AimPoint = bAimBlocked ? AimHit.ImpactPoint : AimTraceEnd;

	// Prefer an evaluated weapon socket when the server has one. The fallback is derived
	// from the authoritative view frame and therefore works without dedicated-server anim ticks.
	FVector MuzzleLocation = ServerEyeLocation;
	FRotator AimFrameRotation = Controller->GetControlRotation();
	FVector SafeFallback = FallbackMuzzleOffset.ContainsNaN() ? FVector(35.0f, 10.0f, -10.0f) : FallbackMuzzleOffset;
	SafeFallback.X = FMath::Clamp(SafeFallback.X, -100.0f, 200.0f);
	SafeFallback.Y = FMath::Clamp(SafeFallback.Y, -100.0f, 100.0f);
	SafeFallback.Z = FMath::Clamp(SafeFallback.Z, -100.0f, 100.0f);
	MuzzleLocation += AimFrameRotation.RotateVector(SafeFallback);
	if (!MuzzleSocketName.IsNone() && DoesSocketExist(MuzzleSocketName))
	{
		FVector SocketLocation = GetSocketLocation(MuzzleSocketName);
		const USceneComponent* ADSLayer = OwnerCharacter->FirstPersonADSPivot;
		const USceneComponent* Arms = OwnerCharacter->GetMesh1P();
		if (IsValid(ADSLayer) && IsValid(Arms) && GetAttachParent() == Arms && Arms->GetAttachParent() == ADSLayer &&
			IsValid(ADSLayer->GetAttachParent()) && !ADSLayer->GetRelativeTransform().Equals(FTransform::Identity, 0.0))
		{
			// A listen host shares the first-person rig with authority. Remove only the local
			// ADS layer, retaining the evaluated pose, sway and pre-existing muzzle fallback.
			const FVector MuzzleInLayer = ADSLayer->GetComponentTransform().InverseTransformPosition(SocketLocation);
			SocketLocation = ADSLayer->GetAttachParent()->GetComponentTransform().TransformPosition(MuzzleInLayer);
		}
		// Remove cosmetic breathing from the listen host's shared rig as well.
		const USceneComponent* SwayLayer = OwnerCharacter->FirstPersonSwayPivot;
		if (IsLocalAimOwner() && IsValid(SwayLayer) && IsValid(SwayLayer->GetAttachParent()) &&
			IsValid(Arms) && GetAttachParent() == Arms && Arms->GetAttachParent() == ADSLayer)
		{
			const FVector LocalMuzzle = SwayLayer->GetComponentTransform().InverseTransformPosition(SocketLocation);
			FTransform GameplayLayer = SwayLayer->GetRelativeTransform();
			GameplayLayer.SetRotation(GameplayLayer.GetRotation() * OwnerCharacter->SmoothedBreathTransform.GetRotation().Inverse());
			GameplayLayer.SetTranslation(GameplayLayer.GetTranslation() - OwnerCharacter->SmoothedBreathTransform.GetTranslation());
			SocketLocation = (GameplayLayer * SwayLayer->GetAttachParent()->GetComponentTransform()).TransformPosition(LocalMuzzle);
		}
		if (!SocketLocation.ContainsNaN())
		{
			MuzzleLocation = SocketLocation;
		}
	}

	FIP1ShotResolution ShotResult;
	ShotResult.ShotStart = MuzzleLocation;
	ShotResult.Endpoint = MuzzleLocation;
	ShotResult.bBlockingHit = false;
	ShotResult.bMuzzleObstructed = false;

	// Acceptance consumes a round and starts the cooldown regardless of the trace result.
	LastServerFireTime = ServerTime;
	SetServerAmmo(CurrentAmmo - 1, ReserveAmmo);
	if (bRequiresCycleAfterShot)
	{
		BeginServerCycle();
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(IP1WeaponDamage), false, OwnerCharacter);
	FHitResult ClearanceHit;
	const FCollisionShape ClearanceShape = FCollisionShape::MakeSphere(FMath::Max(0.0f, MuzzleClearanceRadius));
	const bool bBlockedBeforeMuzzle = World->SweepSingleByChannel(ClearanceHit, ServerEyeLocation, MuzzleLocation,
		FQuat::Identity, WeaponTraceChannel, ClearanceShape, QueryParams);
	FHitResult Hit;
	bool bHasResolvedHit = false;
	if (bBlockedBeforeMuzzle)
	{
		ShotResult.bMuzzleObstructed = true;
		ShotResult.bBlockingHit = true;
		ShotResult.Endpoint = ClearanceHit.bStartPenetrating ? ClearanceHit.Location : ClearanceHit.ImpactPoint;
		ShotResult.ImpactNormal = ClearanceHit.ImpactNormal;
		Hit = ClearanceHit;
		bHasResolvedHit = !ClearanceHit.bStartPenetrating;
	}
	else
	{
		FVector DamageDirection = AimPoint - MuzzleLocation;
		const double MuzzleToAimDot = FVector::DotProduct(DamageDirection, FinalDirection);
		if (DamageDirection.IsNearlyZero() || MuzzleToAimDot <= 0.0)
		{
			// A camera-visible point can be behind a muzzle at extreme close range.
			// Do not turn that into a forward shot through or past the intended point.
			ShotResult.Endpoint = MuzzleLocation;
		}
		else
		{
			DamageDirection = DamageDirection.GetSafeNormal();
			// Give the muzzle trace room to cross the surface found by the view trace.
			// Ending exactly on that surface can miss due to query precision.
			constexpr double AimSurfaceTolerance = 0.5; // cm
			const double DistanceToAim = FVector::Distance(MuzzleLocation, AimPoint);
			const double DamageTraceLength = FMath::Min(static_cast<double>(SafeRange),
				DistanceToAim + (bAimBlocked ? AimSurfaceTolerance : 0.0));
			const FVector DamageTraceEnd = MuzzleLocation + DamageDirection * DamageTraceLength;
			if (World->LineTraceSingleByChannel(Hit, MuzzleLocation, DamageTraceEnd, WeaponTraceChannel, QueryParams))
			{
				ShotResult.bBlockingHit = true;
				ShotResult.Endpoint = Hit.ImpactPoint;
				ShotResult.ImpactNormal = Hit.ImpactNormal;
				bHasResolvedHit = true;
			}
			else
			{
				ShotResult.Endpoint = DamageTraceEnd;
			}
		}
	}
	LastShotResolution = ShotResult;

	if (bHasResolvedHit)
	{
		if (AActor* HitActor = Hit.GetActor())
		{
			if (UIP1HealthComponent* TargetHealthComponent = HitActor->FindComponentByClass<UIP1HealthComponent>())
			{
				TargetHealthComponent->ApplyDamage(WeaponDamage);
			}
		}
	}

	if (bDrawShotDebug && World->IsGameWorld())
	{
		DrawDebugLine(World, ServerEyeLocation, AimPoint, FColor::Cyan, false, 1.5f, 0, 1.0f);
		DrawDebugSphere(World, MuzzleLocation, 5.0f, 8, FColor::Yellow, false, 1.5f);
		DrawDebugLine(World, ServerEyeLocation, MuzzleLocation, bBlockedBeforeMuzzle ? FColor::Red : FColor::Green, false, 1.5f, 0, 2.0f);
		DrawDebugLine(World, MuzzleLocation, ShotResult.Endpoint, ShotResult.bBlockingHit ? FColor::Red : FColor::Green, false, 1.5f, 0, 1.5f);
		if (ShotResult.bBlockingHit)
		{
			DrawDebugPoint(World, ShotResult.Endpoint, 10.0f, FColor::Magenta, false, 1.5f);
		}
	}
	OnShotDirectionConfirmed.Broadcast(FinalDirection);
	OnShotResolutionConfirmed.Broadcast(LastShotResolution);
	return true;
}

void UIP1WeaponComponent::Reload()
{
	Character = Cast<AIP1Character>(GetOwner());
	if (!IsValid(Character) || !Character->IsLocallyControlled() || !bIsEquipped ||
		GetWeaponState() != EIP1WeaponState::Ready || CurrentAmmo >= MaxAmmo || ReserveAmmo <= 0 ||
		!Character->ValidateAction(EIP1InfantryAction::Reload))
	{
		return;
	}

	ServerRequestReload();
}

void UIP1WeaponComponent::ServerRequestReload_Implementation()
{
	Character = Cast<AIP1Character>(GetOwner());
	if (!IsValid(Character) || !Character->HasAuthority())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !bIsEquipped || CurrentAmmo >= MaxAmmo || ReserveAmmo <= 0 ||
		GetServerWeaponState(World->GetTimeSeconds()) != EIP1WeaponState::Ready ||
		!Character->ValidateAction(EIP1InfantryAction::Reload))
	{
		return;
	}

	World->GetTimerManager().SetTimer(ServerReloadTimerHandle, this, &UIP1WeaponComponent::CompleteServerReload,
		SafeWeaponDuration(ReloadDuration, 8.0f), false);
	SetServerReloading(true);
}

void UIP1WeaponComponent::CancelWeaponActions()
{
	ClearRecoil();
	bTriggerHeld = false;
	InvalidateAutomaticFire();
	CancelServerCycle();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FireTimerHandle);
	}

	ResetAimInput();
	InterruptAiming();
	ResetHandling();
	FinishServerReload();
	RefreshInputAvailability();
}

void UIP1WeaponComponent::RefreshWeaponRestrictions()
{
	AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	if (RecoilUpdateHandle.IsValid() && RecoilController.Get() != GetLocalRecoilController())
	{
		ClearRecoil();
	}
	if (!IsLocalAimOwner())
	{
		if (LocalAimMode != EIP1AimMode::None)
		{
			ResetAimInput();
			SetLocalAimMode(EIP1AimMode::None);
		}
		ResetADSPresentation();
		if (IsValid(OwnerCharacter) && !IsNetMode(NM_DedicatedServer))
		{
			OwnerCharacter->ClearLocalHandlingSway(this);
		}
		bTriggerHeld = false;
		bAutomaticShotInFlight = false;
		StopAutomaticFire();
	}
	if (!IsValid(OwnerCharacter) || !OwnerCharacter->IsInfantryGameplayEnabled() ||
		(!OwnerCharacter->HasAuthority() && !IsLocalAimOwner()))
	{
		ResetHandling();
	}
	else
	{
		UpdateHandlingTargets();
	}
	const bool bRestricted = !IsValid(OwnerCharacter) || !OwnerCharacter->CanPerformAction(EIP1InfantryAction::FireWeapon);
	if (bRestricted && !bFireWasRestricted)
	{
		InvalidateAutomaticFire();
	}
	bFireWasRestricted = bRestricted;

	if (NeedsCycle())
	{
		if (CanRunServerCycle())
		{
			if (!IsCycling())
			{
				BeginServerCycle();
			}
		}
		else
		{
			CancelServerCycle();
		}
	}
}

void UIP1WeaponComponent::HandlePaceChanged(EIP1Pace PreviousPace, EIP1Pace NewPace)
{
	// Historical sprint edges must not interrupt the live weapon or its presentation.
	if (const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
		!OwnerCharacter || !OwnerCharacter->bClientUpdating)
	{
		RefreshWeaponRestrictions();
	}
}

bool UIP1WeaponComponent::CanRunServerCycle() const
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	return IsValid(OwnerCharacter) && OwnerCharacter->HasAuthority() && GetWorld() &&
		bIsEquipped && OwnerCharacter->IsInfantryGameplayEnabled();
}

void UIP1WeaponComponent::BeginServerCycle()
{
	if (CanRunServerCycle())
	{
		GetWorld()->GetTimerManager().SetTimer(ServerCycleTimerHandle, this, &UIP1WeaponComponent::CompleteServerCycle,
			CycleDuration, false);
		SetCycleEndServerTime(GetWorld()->GetTimeSeconds() + static_cast<double>(CycleDuration));
	}
	else
	{
		SetCycleEndServerTime(-1.0);
	}
}

void UIP1WeaponComponent::CompleteServerCycle()
{
	if (!IsCycling())
	{
		return;
	}
	if (!CanRunServerCycle())
	{
		CancelServerCycle();
		return;
	}

	const double Remaining = CycleEndServerTime - GetWorld()->GetTimeSeconds();
	if (Remaining > 0.0)
	{
		// Timer and world clocks can differ within a frame. Keep the authoritative deadline.
		GetWorld()->GetTimerManager().SetTimer(ServerCycleTimerHandle, this, &UIP1WeaponComponent::CompleteServerCycle,
			static_cast<float>(FMath::Max<double>(MinWeaponTimerDelay, Remaining)), false);
		return;
	}
	ServerCycleTimerHandle.Invalidate();
	SetCycleEndServerTime(0.0);
}

void UIP1WeaponComponent::CancelServerCycle()
{
	if (GetOwner() && GetOwner()->HasAuthority() && IsCycling())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(ServerCycleTimerHandle);
		}
		SetCycleEndServerTime(-1.0);
	}
}

void UIP1WeaponComponent::SetCycleEndServerTime(double NewEndTime)
{
	if (CycleEndServerTime != NewEndTime)
	{
		CycleEndServerTime = NewEndTime;
		GetOwner()->ForceNetUpdate();
		OnRep_CycleEndServerTime();
	}
}

void UIP1WeaponComponent::OnRep_CycleEndServerTime()
{
	RefreshInputAvailability();
	OnCycleStateChanged.Broadcast();
}

void UIP1WeaponComponent::AimDownSights(const FInputActionInstance& Instance)
{
	const ETriggerEvent Event = Instance.GetTriggerEvent();
	if (Event == ETriggerEvent::Started || Event == ETriggerEvent::Triggered)
	{
		StartAimingDownSights();
	}
	else if (Event == ETriggerEvent::Completed || Event == ETriggerEvent::Canceled)
	{
		StopAimingDownSights();
	}
}

void UIP1WeaponComponent::SteadyAim(const FInputActionInstance& Instance)
{
	const ETriggerEvent Event = Instance.GetTriggerEvent();
	if (Event == ETriggerEvent::Started || Event == ETriggerEvent::Triggered)
	{
		StartSteadyAim();
	}
	else if (Event == ETriggerEvent::Completed || Event == ETriggerEvent::Canceled)
	{
		StopSteadyAim();
	}
}

void UIP1WeaponComponent::StartAimingDownSights()
{
	if (!IsLocalAimOwner() || bADSInputHeld)
	{
		return;
	}

	bADSInputHeld = true;
	if (CanAim(true))
	{
		// Discard any earlier Shift press that requested sprint without entering it.
		CastChecked<AIP1Character>(GetOwner())->StopSprinting();
		RequestAim(EIP1AimMode::ADS);
	}
}

void UIP1WeaponComponent::StopAimingDownSights()
{
	bADSInputHeld = false;
	if (IsLocalAimOwner() && LocalAimMode != EIP1AimMode::None)
	{
		RequestAim(EIP1AimMode::None);
	}
}

void UIP1WeaponComponent::StartSteadyAim()
{
	if (!IsLocalAimOwner() || bSteadyAimInputHeld)
	{
		return;
	}

	// Resolve elapsed recovery before consuming this fresh press, independent of timer order.
	UpdateBreath();
	bSteadyAimInputHeld = true;
	if (LocalAimMode == EIP1AimMode::ADS && CanAim(true) && IsSteadyAimAvailable())
	{
		RequestAim(EIP1AimMode::SteadyAim);
	}
}

void UIP1WeaponComponent::StopSteadyAim()
{
	bSteadyAimInputHeld = false;
	if (IsLocalAimOwner() && LocalAimMode == EIP1AimMode::SteadyAim)
	{
		if (CanAim(false))
		{
			RequestAim(EIP1AimMode::ADS, true);
		}
		else
		{
			InterruptAiming();
		}
	}
}

void UIP1WeaponComponent::StartZoom(float ZoomedFOV)
{
	if (IsAimingDownSights() && FMath::IsNearlyEqual(ZoomedFOV, SAZoomedFOV))
	{
		StartSteadyAim();
	}
	else
	{
		StartAimingDownSights();
	}
}

void UIP1WeaponComponent::EndZoom()
{
	ResetAimInput();
	StopAimingDownSights();
}

bool UIP1WeaponComponent::IsAimingDownSights() const
{
	return GetPresentationAimMode() != EIP1AimMode::None;
}

bool UIP1WeaponComponent::IsSteadyAiming() const
{
	return GetPresentationAimMode() == EIP1AimMode::SteadyAim;
}

EIP1AimMode UIP1WeaponComponent::GetPresentationAimMode() const
{
	return IsLocalAimOwner() ? LocalAimMode : AuthoritativeAimMode;
}

bool UIP1WeaponComponent::IsLocalAimOwner() const
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	const APlayerController* Controller = OwnerCharacter ? Cast<APlayerController>(OwnerCharacter->GetController()) : nullptr;
	return Controller && Controller->IsLocalController();
}

UCameraComponent* UIP1WeaponComponent::GetLocalAimCamera() const
{
	return IsLocalAimOwner() ? CastChecked<AIP1Character>(GetOwner())->GetFirstPersonCameraComponent() : nullptr;
}

bool UIP1WeaponComponent::CanAim(bool bValidate) const
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	return bIsEquipped && !bIsReloading && IsValid(OwnerCharacter) && OwnerCharacter->GetAimWeapon() == this &&
		(!bRequiresAimAttachment || (GetAttachParent() == OwnerCharacter->GetMesh1P() && GetAttachSocketName() == GripSocket)) &&
		(bValidate ? OwnerCharacter->ValidateAction(EIP1InfantryAction::AimDownSights)
			: OwnerCharacter->CanPerformAction(EIP1InfantryAction::AimDownSights));
}

void UIP1WeaponComponent::RequestAim(EIP1AimMode RequestedMode, bool bRequireActiveADS)
{
	// The listen-server player goes through the authority path once.
	if (!GetOwner()->HasAuthority())
	{
		ServerRequestAim(RequestedMode, bRequireActiveADS, ++LatestAimRequest, AimInterruptionGeneration);
		if (RequestedMode == EIP1AimMode::SteadyAim || GetBreathState() == EIP1BreathState::Holding)
		{
			PredictedBreath = GetBreathPhase();
			bPredictingBreath = true;
			TransitionBreath(PredictedBreath, RequestedMode == EIP1AimMode::SteadyAim);
		}
		SetLocalAimMode(RequestedMode);
	}
	else
	{
		ServerRequestAim_Implementation(RequestedMode, bRequireActiveADS, 0, AimInterruptionGeneration);
	}
}

void UIP1WeaponComponent::ServerRequestAim_Implementation(EIP1AimMode RequestedMode, bool bRequireActiveADS, uint32 RequestId, uint32 InterruptionGeneration)
{
	UpdateBreath();
	LatestServerBreathRequest = RequestId;
	if (InterruptionGeneration == AimInterruptionGeneration)
	{
		if (RequestedMode == EIP1AimMode::None)
		{
			SetAuthoritativeAimMode(EIP1AimMode::None);
		}
		else if (!CanAim(true))
		{
			if (AuthoritativeAimMode != EIP1AimMode::None)
			{
				InterruptAiming();
			}
		}
		else if (RequestedMode == EIP1AimMode::ADS || RequestedMode == EIP1AimMode::SteadyAim)
		{
			// Releasing steady aim must never recreate an ADS press the server rejected.
			if ((!bRequireActiveADS && RequestedMode == EIP1AimMode::ADS) || AuthoritativeAimMode != EIP1AimMode::None)
			{
				if (RequestedMode != EIP1AimMode::SteadyAim || AuthoritativeAimMode == EIP1AimMode::SteadyAim || IsSteadyAimAvailable())
				{
					SetAuthoritativeAimMode(RequestedMode);
				}
			}
		}
	}

	if (!IsLocalAimOwner())
	{
		// A rejected request still needs a reply when replication has no property change to send.
		ClientConfirmAim(AuthoritativeAimMode, RequestId, AimInterruptionGeneration, BreathPhase);
	}
}

void UIP1WeaponComponent::ClientConfirmAim_Implementation(EIP1AimMode AcceptedMode, uint32 RequestId, uint32 InterruptionGeneration, FIP1BreathPhase Phase)
{
	if (IsLocalAimOwner() && RequestId == LatestAimRequest && static_cast<int32>(InterruptionGeneration - AimInterruptionGeneration) >= 0)
	{
		const bool bCurrentGeneration = InterruptionGeneration == AimInterruptionGeneration;
		if (bCurrentGeneration)
		{
			const EIP1BreathState PreviousBreathState = GetBreathState();
			if (PreviousBreathState == EIP1BreathState::Holding && Phase.State == EIP1BreathState::Recovering)
				PlayFullHoldExhaleOnce(Phase.Start);
			BreathPhase = Phase;
			bPredictingBreath = false;
			OnRep_BreathPhase();
			if (AcceptedMode == EIP1AimMode::SteadyAim && BreathTime() >= Phase.End)
				AcceptedMode = EIP1AimMode::ADS;
		}
		AimInterruptionGeneration = InterruptionGeneration;
		if (bCurrentGeneration && AcceptedMode != EIP1AimMode::None && !CanAim(false))
		{
			RequestAim(EIP1AimMode::None);
			return;
		}
		SetLocalAimMode(bCurrentGeneration ? AcceptedMode : EIP1AimMode::None);
	}
}

void UIP1WeaponComponent::ClientInterruptAim_Implementation(uint32 InterruptionGeneration)
{
	if (static_cast<int32>(InterruptionGeneration - AimInterruptionGeneration) < 0) return;
	AimInterruptionGeneration = InterruptionGeneration;
	PredictedBreath = GetBreathPhase(); bPredictingBreath = true;
	TransitionBreath(PredictedBreath, false);
	SetLocalAimMode(EIP1AimMode::None);
}

void UIP1WeaponComponent::SetAuthoritativeAimMode(EIP1AimMode NewMode)
{
	if (AuthoritativeAimMode == NewMode)
	{
		return;
	}

	if (NewMode == EIP1AimMode::SteadyAim || BreathPhase.State == EIP1BreathState::Holding)
	{
		TransitionBreath(BreathPhase, NewMode == EIP1AimMode::SteadyAim);
		if (BreathPhase.State == EIP1BreathState::Recovering)
			if (AIP1Character* Pawn = Cast<AIP1Character>(GetOwner())) Pawn->BreathRecoveryDeadline = BreathPhase.End;
		OnRep_BreathPhase();
	}
	AuthoritativeAimMode = NewMode;
	UpdateHandlingTargets();
	GetOwner()->ForceNetUpdate();
	if (IsLocalAimOwner())
	{
		SetLocalAimMode(NewMode);
	}
	OnRep_AuthoritativeAimMode();
	RefreshAimUpdateTimer();
}

void UIP1WeaponComponent::OnRep_AuthoritativeAimMode()
{
	RefreshAimBlueprintProperties(GetPresentationAimMode());
	OnAuthoritativeAimChanged.Broadcast(AuthoritativeAimMode);
}

void UIP1WeaponComponent::SetLocalAimMode(EIP1AimMode NewMode)
{
	if (LocalAimMode != NewMode)
	{
		LocalAimMode = NewMode;
		if (GetOwner() && !GetOwner()->HasAuthority())
		{
			UpdateHandlingTargets();
		}
		if (IsLocalAimOwner())
		{
			RefreshAimBlueprintProperties(NewMode);
			if (const UWorld* World = GetWorld(); World && HasLocalADSPresentation())
			{
				RetargetADSPresentation(NewMode, World->GetTimeSeconds());
				ApplyLocalADSPresentation();
			}
			OnLocalAimChanged.Broadcast(NewMode);
		}
	}
	RefreshAimUpdateTimer();
}

void UIP1WeaponComponent::RefreshAimBlueprintProperties(EIP1AimMode Mode)
{
	bIsAiming = Mode != EIP1AimMode::None;
	bIsSteadyAiming = Mode == EIP1AimMode::SteadyAim;
	bCanSteadyAim = bIsAiming && IsSteadyAimAvailable();
}

void UIP1WeaponComponent::ResetAimInput()
{
	bADSInputHeld = false;
	bSteadyAimInputHeld = false;
}

void UIP1WeaponComponent::InterruptAiming()
{
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
	{
		++AimInterruptionGeneration;
		if (Owner->GetNetConnection())
		{
			ClientInterruptAim(AimInterruptionGeneration);
		}
		SetAuthoritativeAimMode(EIP1AimMode::None);
	}
	else if (IsLocalAimOwner() && LocalAimMode != EIP1AimMode::None)
	{
		RequestAim(EIP1AimMode::None);
	}
	else
	{
		SetLocalAimMode(EIP1AimMode::None);
	}

	RefreshAimUpdateTimer();
}

void UIP1WeaponComponent::BeginPlay()
{
	Character = Cast<AIP1Character>(GetOwner());
	// The character's built-in weapon is available on dedicated servers without local input setup.
	if (Character && Character->HasAuthority() && Character->WeaponComponent == this)
	{
		bIsEquipped = true;
	}
	Super::BeginPlay();

	MaxAmmo = FMath::Max(1, MaxAmmo);
	FireInterval = SafeWeaponDuration(FireInterval, 0.30f);
	CycleDuration = SafeWeaponDuration(CycleDuration, 0.6f);
	ReloadDuration = SafeWeaponDuration(ReloadDuration, 8.0f);
	ADSSettings = GetADSSettings();
	if (UIP1CharacterMovementComponent* Movement = Character ? Character->GetIP1CharacterMovement() : nullptr)
	{
		Movement->OnPaceChanged.AddUniqueDynamic(this, &UIP1WeaponComponent::HandlePaceChanged);
		Movement->OnStanceChanged.AddUniqueDynamic(this, &UIP1WeaponComponent::HandleHandlingStance);
		Character->OnCharacterMovementUpdated.AddUniqueDynamic(this, &UIP1WeaponComponent::HandleHandlingMovement);
	}
	UpdateHandlingTargets();
	RefreshInputAvailability();
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		SetServerAmmo(MaxAmmo, StartingReserveAmmo);
	}
}

void UIP1WeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UIP1CharacterMovementComponent* Movement = Character ? Character->GetIP1CharacterMovement() : nullptr)
	{
		Movement->OnPaceChanged.RemoveDynamic(this, &UIP1WeaponComponent::HandlePaceChanged);
		Movement->OnStanceChanged.RemoveDynamic(this, &UIP1WeaponComponent::HandleHandlingStance);
		Character->OnCharacterMovementUpdated.RemoveDynamic(this, &UIP1WeaponComponent::HandleHandlingMovement);
	}
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		bIsEquipped = false;
	}
	ResetADSPresentation();
	CancelWeaponActions();
	RemoveWeaponInput();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	Super::EndPlay(EndPlayReason);
}

void UIP1WeaponComponent::OnAttachmentChanged()
{
	Super::OnAttachmentChanged();
	if (VisualTranslationOffset != FVector::ZeroVector || VisualRotationOffset != FVector::ZeroVector)
	{
		MarkVisualRecoilTransformDirty();
	}
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	if (!OwnerCharacter || GetAttachParent() != OwnerCharacter->GetMesh1P() || GetAttachSocketName() != GripSocket)
	{
		if (LocalAimMode != EIP1AimMode::None || AuthoritativeAimMode != EIP1AimMode::None)
		{
			ResetAimInput();
			InterruptAiming();
		}
		ResetADSPresentation();
	}
}

void UIP1WeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UIP1WeaponComponent, CurrentAmmo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIP1WeaponComponent, ReserveAmmo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIP1WeaponComponent, bIsEquipped, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIP1WeaponComponent, FireInterruptionGeneration, COND_OwnerOnly);
	DOREPLIFETIME(UIP1WeaponComponent, CycleEndServerTime);
	DOREPLIFETIME(UIP1WeaponComponent, bIsReloading);
	DOREPLIFETIME(UIP1WeaponComponent, AuthoritativeAimMode);
	DOREPLIFETIME(UIP1WeaponComponent, BreathPhase);
}

void UIP1WeaponComponent::SetServerAmmo(int32 NewAmmo, int32 NewReserveAmmo)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	const int32 PreviousAmmo = CurrentAmmo;
	const int32 PreviousReserveAmmo = ReserveAmmo;
	CurrentAmmo = FMath::Clamp(NewAmmo, 0, MaxAmmo);
	ReserveAmmo = FMath::Max(0, NewReserveAmmo);

	// Commit both counts before notifying listeners on the authority.
	if (CurrentAmmo != PreviousAmmo)
	{
		OnRep_CurrentAmmo(PreviousAmmo);
	}
	if (ReserveAmmo != PreviousReserveAmmo)
	{
		OnRep_ReserveAmmo(PreviousReserveAmmo);
	}
}

void UIP1WeaponComponent::OnRep_CurrentAmmo(int32 PreviousAmmo)
{
	if (CurrentAmmo <= 0)
	{
		StopAutomaticFire();
	}
	bCanReload = bCanFire && CurrentAmmo < MaxAmmo && ReserveAmmo > 0;
	OnAmmoChanged.Broadcast(PreviousAmmo, CurrentAmmo);
}

void UIP1WeaponComponent::OnRep_ReserveAmmo(int32 PreviousAmmo)
{
	bCanReload = bCanFire && CurrentAmmo < MaxAmmo && ReserveAmmo > 0;
	OnReserveAmmoChanged.Broadcast(PreviousAmmo, ReserveAmmo);
}

EIP1WeaponState UIP1WeaponComponent::GetWeaponState() const
{
	if (bIsReloading)
	{
		return EIP1WeaponState::Reloading;
	}
	if (NeedsCycle())
	{
		return EIP1WeaponState::Cycling;
	}

	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	if (OwnerCharacter && OwnerCharacter->HasAuthority())
	{
		if (const UWorld* World = GetWorld())
		{
			return GetServerWeaponState(World->GetTimeSeconds());
		}
	}
	return FireTimerHandle.IsValid() ? EIP1WeaponState::FireCooldown : EIP1WeaponState::Ready;
}

EIP1WeaponState UIP1WeaponComponent::GetServerWeaponState(double ServerTime) const
{
	if (bIsReloading)
	{
		return EIP1WeaponState::Reloading;
	}
	if (NeedsCycle())
	{
		return EIP1WeaponState::Cycling;
	}
	return GetServerShotDelay(ServerTime) > 0.0
		? EIP1WeaponState::FireCooldown
		: EIP1WeaponState::Ready;
}

double UIP1WeaponComponent::GetServerShotDelay(double ServerTime) const
{
	const double Cooldown = LastServerFireTime + static_cast<double>(FireInterval) - ServerTime;
	const double CycleDelay = IsCycling() ? FMath::Max<double>(MinWeaponTimerDelay, CycleEndServerTime - ServerTime) : 0.0;
	return FMath::Max(Cooldown, CycleDelay);
}

void UIP1WeaponComponent::ResetFireDelay()
{
	FireTimerHandle.Invalidate();
	RefreshInputAvailability();
}

FIP1WeaponADSSettings UIP1WeaponComponent::GetADSSettings() const
{
	const FIP1WeaponADSSettings Defaults;
	FIP1WeaponADSSettings Settings = ADSSettings;
	Settings.EyeDistance = SafeADSValue(Settings.EyeDistance, 0.0f, 100.0f, Defaults.EyeDistance);
	Settings.AimInDuration = SafeADSValue(Settings.AimInDuration, 0.0f, 5.0f, Defaults.AimInDuration);
	Settings.AimOutDuration = SafeADSValue(Settings.AimOutDuration, 0.0f, 5.0f, Defaults.AimOutDuration);
	Settings.ADSLookSensitivityMultiplier = SafeADSValue(Settings.ADSLookSensitivityMultiplier, 0.05f, 4.0f,
		Defaults.ADSLookSensitivityMultiplier);
	Settings.SteadyAimLookSensitivityMultiplier = SafeADSValue(Settings.SteadyAimLookSensitivityMultiplier, 0.05f, 4.0f,
		Defaults.SteadyAimLookSensitivityMultiplier);
	Settings.SightLocationOffset.X = SafeADSValue(Settings.SightLocationOffset.X, -50.0, 50.0, 0.0);
	Settings.SightLocationOffset.Y = SafeADSValue(Settings.SightLocationOffset.Y, -50.0, 50.0, 0.0);
	Settings.SightLocationOffset.Z = SafeADSValue(Settings.SightLocationOffset.Z, -50.0, 50.0, 0.0);
	Settings.SightRotationOffset.Pitch = SafeADSValue(Settings.SightRotationOffset.Pitch, -180.0, 180.0, 0.0);
	Settings.SightRotationOffset.Yaw = SafeADSValue(Settings.SightRotationOffset.Yaw, -180.0, 180.0, 0.0);
	Settings.SightRotationOffset.Roll = SafeADSValue(Settings.SightRotationOffset.Roll, -180.0, 180.0, 0.0);
	return Settings;
}

float UIP1WeaponComponent::GetEffectiveLookSensitivityMultiplier() const
{
	if (ADSAlpha == 0.0f || !HasLocalADSPresentation() ||
		CastChecked<AIP1Character>(GetOwner())->GetAimWeapon() != this)
	{
		return 1.0f;
	}

	const FIP1WeaponADSSettings Settings = GetADSSettings();
	const float AimedSensitivity = FMath::LerpStable(Settings.ADSLookSensitivityMultiplier,
		Settings.SteadyAimLookSensitivityMultiplier, SteadyAimAlpha);
	return FMath::LerpStable(1.0f, AimedSensitivity, ADSAlpha);
}

bool UIP1WeaponComponent::HasLocalADSPresentation() const
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	return bIsEquipped && IsValid(OwnerCharacter) && OwnerCharacter->LocalHandlingWeapon.Get() == this &&
		GetAttachParent() == OwnerCharacter->GetMesh1P() && GetAttachSocketName() == GripSocket &&
		!IsNetMode(NM_DedicatedServer) && IsLocalAimOwner();
}

bool UIP1WeaponComponent::HasValidADSSightReference() const
{
	FTransform Correction;
	return TryGetADSAlignmentTransform(Correction);
}

bool UIP1WeaponComponent::TryGetADSAlignmentTransform(FTransform& OutCorrection) const
{
	OutCorrection = FTransform::Identity;
	if (!HasBegunPlay() || !IsRegistered() || !HasLocalADSPresentation())
	{
		return false;
	}

	const AIP1Character* OwnerCharacter = CastChecked<AIP1Character>(GetOwner());
	const UCameraComponent* Camera = OwnerCharacter->GetFirstPersonCameraComponent();
	const USkeletalMeshComponent* Arms = OwnerCharacter->GetMesh1P();
	const USceneComponent* Frame = OwnerCharacter->FirstPersonSwayPivot;
	const USceneComponent* ADSLayer = OwnerCharacter->FirstPersonADSPivot;
	if (!IsValid(Camera) || !Camera->IsRegistered() || !Camera->IsActive() ||
		!IsValid(Arms) || !Arms->IsRegistered() || !IsValid(Frame) || !Frame->IsRegistered() ||
		!IsValid(ADSLayer) || !ADSLayer->IsRegistered() ||
		Frame->GetAttachParent() != Camera || ADSLayer->GetAttachParent() != Frame || Arms->GetAttachParent() != ADSLayer ||
		!Frame->GetAttachSocketName().IsNone() || !Arms->GetAttachSocketName().IsNone() ||
		!ADSLayer->GetAttachSocketName().IsNone() ||
		!IP1ADSAlignment::IsRigidTransform(Camera->GetComponentTransform()) ||
		!HasRigidRelativeTransform(*Frame) || !HasRigidRelativeTransform(*ADSLayer) ||
		!HasRigidRelativeTransform(*Arms) || !HasRigidRelativeTransform(*this))
	{
		return false;
	}

	const FIP1WeaponADSSettings Settings = GetADSSettings();
	FTransform SightInWeapon;
	FTransform GripInArms;
	if (Settings.SightSocketName == GripSocket || Settings.SightSocketName == MuzzleSocketName ||
		!TryGetEvaluatedSocket(*this, Settings.SightSocketName, SightInWeapon) ||
		!TryGetEvaluatedSocket(*Arms, GripSocket, GripInArms))
	{
		return false;
	}

	// Rebuild the hip sight from the evaluated socket chain with the ADS layer at identity.
	const FTransform SightAtHipInFrame = SightInWeapon * GetRelativeTransform() * GripInArms * Arms->GetRelativeTransform();
	const FTransform TargetInCamera = IP1ADSAlignment::MakeDesiredSightInCamera(Settings);
	// CalcCamera applies matching sway to the view and the pivot. Solve in the unswayed rig.
	const FTransform NeutralFrameInCamera(Frame->GetRelativeLocation() - OwnerCharacter->SmoothedBreathTransform.GetTranslation());
	return IP1ADSAlignment::TrySolve(SightAtHipInFrame * NeutralFrameInCamera,
		TargetInCamera, NeutralFrameInCamera, OutCorrection);
}

#if ENABLE_DRAW_DEBUG
void UIP1WeaponComponent::DebugADSAlignment() const
{
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || !HasLocalADSPresentation())
	{
		return;
	}

	const AIP1Character* OwnerCharacter = CastChecked<AIP1Character>(GetOwner());
	const UCameraComponent* Camera = OwnerCharacter->GetFirstPersonCameraComponent();
	const USkeletalMeshComponent* Arms = OwnerCharacter->GetMesh1P();
	const USceneComponent* ADSLayer = OwnerCharacter->FirstPersonADSPivot;
	if (!IsValid(Camera) || !IsValid(Arms) || !IsValid(ADSLayer))
	{
		return;
	}

	const FTransform& CameraInWorld = Camera->GetComponentTransform();
	const FVector CameraForward = CameraInWorld.GetUnitAxis(EAxis::X);
	const FName SightName = ADSSettings.SightSocketName;
	FTransform SightInWeapon;
	const bool bHasSight = TryGetEvaluatedSocket(*this, SightName, SightInWeapon);
	const FTransform SightInWorld = bHasSight ? SightInWeapon * GetComponentTransform() : FTransform::Identity;
	if (bDrawADSAlignmentDebug)
	{
		DrawDebugCoordinateSystem(World, CameraInWorld.GetLocation(), CameraInWorld.Rotator(), 10.0f);
		if (bHasSight)
		{
			DrawDebugCoordinateSystem(World, SightInWorld.GetLocation(), SightInWorld.Rotator(), 6.0f);
		}
	}

	if (bLogADSAlignmentDebug && World->GetTimeSeconds() >= NextADSAlignmentLogTime)
	{
		NextADSAlignmentLogTime = World->GetTimeSeconds() + 0.5;
		FTransform Target;
		const bool bHasTarget = TryGetADSAlignmentTransform(Target);
		UE_LOG(LogIP1ADSAlignment, Display,
			TEXT("%s | Camera world [%s] forward [%s] FOV %.2f | Sight %s world [%s] | ADS pivot relative to sway: hip [%s] target [%s] current [%s] alpha %.3f | Arms hip relative [%s] | Visible arms=%d weapon=%d"),
			*GetNameSafe(OwnerCharacter), *CameraInWorld.ToHumanReadableString(), *CameraForward.ToCompactString(),
			Camera->FieldOfView, *SightName.ToString(),
			bHasSight ? *SightInWorld.ToHumanReadableString() : TEXT("unavailable"),
			*FTransform::Identity.ToHumanReadableString(), bHasTarget ? *Target.ToHumanReadableString() : TEXT("unavailable"),
			*ADSLayer->GetRelativeTransform().ToHumanReadableString(), ADSAlpha,
			*Arms->GetRelativeTransform().ToHumanReadableString(), Arms->IsVisible(), IsVisible());
	}
}
#endif

void UIP1WeaponComponent::FPresentationBlend::Retarget(float NewTarget, double Now, double FullDuration)
{
	if (NewTarget == Target)
	{
		return;
	}

	// Sample the old transition at the input time so a reversal between timer updates stays continuous.
	Start = Sample(Now);
	Target = NewTarget;
	StartTime = Now;
	Duration = FullDuration * FMath::Abs(static_cast<double>(Target) - Start);
}

float UIP1WeaponComponent::FPresentationBlend::Sample(double Now) const
{
	if (Duration == 0.0 || Now >= StartTime + Duration)
	{
		return Target;
	}

	const double Progress = FMath::Clamp((Now - StartTime) / Duration, 0.0, 1.0);
	return FMath::Lerp(Start, Target, Progress);
}

void UIP1WeaponComponent::AdvanceADSSpring(double Now)
{
	const double Dt = FMath::Max(0.0, Now - SpringTime);
	SpringTime = Now;
	if (SpringFrequency <= 0.0)
	{
		SpringPosition = ADSBlend.Target;
		SpringVelocity = 0.0;
	}
	else if (Dt > 0.0)
	{
		// Exact underdamped solution for a constant target between input changes.
		const double Decay = SpringDamping * SpringFrequency;
		const double Rate = SpringFrequency * FMath::Sqrt(1.0 - SpringDamping * SpringDamping);
		const double Envelope = FMath::Exp(-Decay * Dt);
		const double Cosine = FMath::Cos(Rate * Dt);
		const double Sine = FMath::Sin(Rate * Dt) / Rate;
		const double Error = SpringPosition - ADSBlend.Target;
		SpringPosition = ADSBlend.Target + Envelope * (Error * Cosine + (SpringVelocity + Decay * Error) * Sine);
		SpringVelocity = Envelope * (SpringVelocity * Cosine -
			(Decay * SpringVelocity + SpringFrequency * SpringFrequency * Error) * Sine);
		if (FMath::Abs(SpringPosition - ADSBlend.Target) < 0.0002 && FMath::Abs(SpringVelocity) < 0.003)
		{
			SpringPosition = ADSBlend.Target;
			SpringVelocity = 0.0;
			SpringFrequency = 0.0;
		}
	}

	const double Motion = FMath::Clamp(SpringVelocity / 8.0, -1.0, 1.0);
	// Fade any bank carried through a reversal without driving a new bank on exit.
	RollCarry = SpringFrequency > 0.0 ? RollCarry * FMath::Exp(-2.0 * SpringFrequency * Dt) : 0.0;
	ADSRoll = SpringRoll * Motion + RollCarry;

	// Use spring time so inertia and aim-out duration scale both the grip oscillation and the inward pull.
	GripRoll = IdlePullback = 0.0;
	if (SpringFrequency > 0.0 && (GripRollStrength != 0.0 || GripRollCarry != 0.0 ||
		PullbackDistance != 0.0 || PullbackCarry != 0.0))
	{
		const double Phase = (Now - IdleSettleStart) * SpringFrequency / 4.0;
		const double Carry = FMath::Exp(-8.0 * Phase);
		GripRoll = GripRollCarry * Carry;
		// Peak near the first idle overshoot, then ease forward without a second kick.
		const double PullWeight = FMath::SmoothStep(0.35, 1.05, Phase) * (1.0 - FMath::SmoothStep(1.05, 1.85, Phase));
		IdlePullback = PullbackCarry * Carry + PullbackDistance * PullWeight;
		// Start late in the descent. Ease both ends to avoid a kick at onset or rest.
		const double T = Phase - 0.6;
		if (T > 0.0 && T < 1.8)
		{
			const double Weight = FMath::SmoothStep(0.0, 0.22, T) * (1.0 - FMath::SmoothStep(1.35, 1.8, T));
			GripRoll -= GripRollStrength * Weight * FMath::Exp(-2.35 * (T - 0.22)) * FMath::Sin(5.2 * T);
		}
	}
	ADSPitch = -SpringPitch * Motion;
	FollowThroughOffset = -SpringDistance * Motion - IdlePullback;
}

void UIP1WeaponComponent::RetargetADSPresentation(EIP1AimMode Mode, double Now)
{
	const FIP1WeaponADSSettings Settings = GetADSSettings();
	const bool bAiming = Mode != EIP1AimMode::None;
	if (ADSBlend.Target != (bAiming ? 1.f : 0.f))
	{
		AdvanceADSSpring(Now);
		IdleSettleStart = Now;
		GripRollCarry = GripRoll;
		PullbackCarry = IdlePullback;
		const double LoweringAmount = bAiming ? 0.0 : FMath::Clamp(SpringPosition, 0.0, 1.0);
		GripRollStrength = LoweringAmount * SafeADSValue(Settings.IdleSettleRoll, 0.f, 15.f, 6.f);
		PullbackDistance = LoweringAmount * SafeADSValue(Settings.IdleSettlePullback, 0.f, 3.f, 1.25f);
		const double Duration = bAiming ? Settings.AimInDuration : Settings.AimOutDuration;
		const double Inertia = SafeADSValue(Settings.ADSInertia, 0.5f, 2.f, 1.15f);
		SpringFrequency = Duration > 0.0 ? 4.0 / (FMath::Max(Duration, 0.05) * Inertia) : 0.0;
		SpringDamping = SafeADSValue(Settings.ADSSpringDampingRatio, 0.5f, 0.95f, 0.72f);
		SpringRoll = bAiming ? SafeADSValue(Settings.FollowThroughRoll, 0.f, 35.f, 18.f) : 0.f;
		RollCarry = ADSRoll - SpringRoll * FMath::Clamp(SpringVelocity / 8.0, -1.0, 1.0);
		SpringPitch = SafeADSValue(Settings.FollowThroughPitch, 0.f, 5.f, 1.2f);
		SpringDistance = SafeADSValue(Settings.FollowThroughDistance, 0.f, 3.f, 0.8f);
	}
	ADSBlend.Retarget(bAiming ? 1.0f : 0.0f, Now, bAiming ? Settings.AimInDuration : Settings.AimOutDuration);

	const float Speed = FMath::IsFinite(ZoomInterSpeed) && ZoomInterSpeed > 0.0f
		? FMath::Max(ZoomInterSpeed, 0.01f) : 12.0f;
	SteadyAimBlend.Retarget(Mode == EIP1AimMode::SteadyAim ? 1.0f : 0.0f, Now, 3.0 / Speed);
	AdvanceADSPresentation(Now);
}

void UIP1WeaponComponent::AdvanceADSPresentation(double Now)
{
	AdvanceADSSpring(Now);
	ADSAlpha = ADSBlend.Sample(Now);
	SteadyAimAlpha = SteadyAimBlend.Sample(Now);
}

void UIP1WeaponComponent::ApplyLocalADSPresentation()
{
	PresentationCamera = GetLocalAimCamera();
	ApplyADSPresentation(PresentationCamera.Get());
}

void UIP1WeaponComponent::ApplyADSPresentation(UCameraComponent* Camera)
{
	UpdateADSDepthOfField(Camera);
	if (AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner()); IsValid(OwnerCharacter))
	{
		OwnerCharacter->UpdateFirstPersonADS(*this);
	}
	if (IsValid(Camera))
	{
		const float SafeDefault = FMath::Clamp(FMath::IsFinite(DefaultFOV) ? DefaultFOV : 90.0f, 1.0f, 170.0f);
		const float SafeADS = FMath::Clamp(FMath::IsFinite(ADSZoomedFOV) ? ADSZoomedFOV : 80.0f, 1.0f, SafeDefault);
		const float SafeSteady = FMath::Clamp(FMath::IsFinite(SAZoomedFOV) ? SAZoomedFOV : 40.0f, 1.0f, SafeADS);
		const float AimedFOV = FMath::LerpStable(SafeADS, SafeSteady, SteadyAimAlpha);
		Camera->SetFieldOfView(FMath::LerpStable(SafeDefault, AimedFOV, ADSAlpha));
	}
}

void UIP1WeaponComponent::UpdateADSDepthOfField(UCameraComponent* Camera)
{
	APlayerController* PC = IsValid(Camera) && ADSDepthOfFieldSettings.CalculateAlpha(ADSAlpha) > 0.f
		? GetLocalRecoilController() : nullptr;
	APlayerCameraManager* Manager = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (UIP1ADSDepthOfField* Previous = DepthOfFieldModifier.Get())
	{
		if (Manager && Previous->GetOuter() == Manager && Previous->SourceWeapon.Get() == this)
		{
			return;
		}
		if (Previous->SourceWeapon.Get() == this)
		{
			Previous->SourceWeapon.Reset();
			Previous->DisableModifier(true);
		}
		DepthOfFieldModifier.Reset();
	}
	if (IsValid(Manager))
	{
		const auto Type = UIP1ADSDepthOfField::StaticClass();
		UCameraModifier* Modifier = Manager->FindCameraModifierByClass(Type);
		if (UIP1ADSDepthOfField* Layer = Cast<UIP1ADSDepthOfField>(Modifier ? Modifier : Manager->AddNewCameraModifier(Type)))
		{
			Layer->SourceWeapon = this;
			Layer->EnableModifier();
			DepthOfFieldModifier = Layer;
		}
	}
}

void UIP1WeaponComponent::ResetADSPresentation()
{
	SpringPosition = SpringVelocity = SpringFrequency = SpringTime = 0.0;
	RollCarry = 0.0;
	IdleSettleStart = GripRollStrength = GripRollCarry = GripRoll = 0.0;
	PullbackDistance = PullbackCarry = IdlePullback = 0.0;
	ADSRoll = ADSPitch = FollowThroughOffset = 0.f;
	ADSBlend = {};
	SteadyAimBlend = {};
	ADSAlpha = 0.0f;
	SteadyAimAlpha = 0.0f;
	ApplyADSPresentation(PresentationCamera.Get());
	PresentationCamera.Reset();
	RefreshAimUpdateTimer();
}

void UIP1WeaponComponent::RefreshAimUpdateTimer()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const bool bCheckingServerAim = GetOwner() && GetOwner()->HasAuthority() && AuthoritativeAimMode != EIP1AimMode::None;
	const bool bCheckingLocalAim = IsLocalAimOwner() && LocalAimMode != EIP1AimMode::None;
	const bool bBlending = HasLocalADSPresentation() &&
		(ADSAlpha != ADSBlend.Target || SteadyAimAlpha != SteadyAimBlend.Target || SpringFrequency > 0.0);
	FTimerManager& Timers = World->GetTimerManager();
	if (bCheckingServerAim || bCheckingLocalAim || bBlending || GetBreathState() != EIP1BreathState::Ready)
	{
		if (!Timers.TimerExists(AimUpdateTimer))
		{
			FTimerManagerTimerParameters Params;
			Params.bLoop = true;
			Params.bMaxOncePerFrame = true;
			Timers.SetTimer(AimUpdateTimer, this, &UIP1WeaponComponent::UpdateAiming, 1.0f / 60.0f, Params);
		}
	}
	else
	{
		Timers.ClearTimer(AimUpdateTimer);
	}
}

void UIP1WeaponComponent::UpdateAiming()
{
	UpdateBreath();
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (LocalAimMode != EIP1AimMode::None && !IsLocalAimOwner())
	{
		ResetAimInput();
		SetLocalAimMode(EIP1AimMode::None);
	}
	if ((LocalAimMode != EIP1AimMode::None ||
		(GetOwner() && GetOwner()->HasAuthority() && AuthoritativeAimMode != EIP1AimMode::None)) && !CanAim(false))
	{
		InterruptAiming();
	}

	if (HasLocalADSPresentation())
	{
		AdvanceADSPresentation(World->GetTimeSeconds());
		ApplyLocalADSPresentation();
	}
	else if (PresentationCamera.IsValid())
	{
		ResetADSPresentation();
	}
	RefreshAimUpdateTimer();
}

void UIP1WeaponComponent::RefreshInputAvailability()
{
	bCanFire = bIsEquipped && !bIsReloading && !NeedsCycle() && !FireTimerHandle.IsValid();
	bCanReload = bCanFire && CurrentAmmo < MaxAmmo && ReserveAmmo > 0;
}

void UIP1WeaponComponent::SetServerReloading(bool bNewIsReloading)
{
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority() && bIsReloading != bNewIsReloading)
	{
		bIsReloading = bNewIsReloading;
		if (bIsReloading)
		{
			InvalidateAutomaticFire();
			InterruptAiming();
		}
		Owner->ForceNetUpdate();
		OnRep_IsReloading();
	}
}

void UIP1WeaponComponent::OnRep_IsReloading()
{
	if (bIsReloading)
	{
		StopAutomaticFire();
		if (RecoilUpdateHandle.IsValid())
		{
			AdvanceVisualRecoil(GetWorld()->GetTimeSeconds());
		}
		VisualTranslationTarget = FVector::ZeroVector;
		VisualRotationTarget = FVector::ZeroVector;
	}
	RefreshInputAvailability();
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	if (bIsReloading && OwnerCharacter && !OwnerCharacter->HasAuthority() && IsLocalAimOwner())
	{
		InterruptAiming();
	}
	if (bIsReloading && ReloadSound && IsValid(OwnerCharacter) && OwnerCharacter->IsLocallyControlled())
	{
		UGameplayStatics::PlaySoundAtLocation(this, ReloadSound, OwnerCharacter->GetActorLocation());
	}
	OnReloadStateChanged.Broadcast(bIsReloading);
}

void UIP1WeaponComponent::CompleteServerReload()
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	if (!bIsReloading || !IsValid(OwnerCharacter) || !OwnerCharacter->HasAuthority())
	{
		return;
	}

	if (bIsEquipped && OwnerCharacter->CanPerformAction(EIP1InfantryAction::Reload))
	{
		const int32 RoundsNeeded = FMath::Max(0, MaxAmmo - CurrentAmmo);
		const int32 RoundsTransferred = FMath::Min(RoundsNeeded, ReserveAmmo);
		SetServerAmmo(CurrentAmmo + RoundsTransferred, ReserveAmmo - RoundsTransferred);
	}
	FinishServerReload();
}

void UIP1WeaponComponent::FinishServerReload()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ServerReloadTimerHandle);
	}
	SetServerReloading(false);
}

void UIP1WeaponComponent::RemoveWeaponInput()
{
	ClearRecoil();
	StopFire();
	ResetAimInput();
	if (LocalAimMode != EIP1AimMode::None)
	{
		InterruptAiming();
	}
	ResetADSPresentation();
	ResetHandling();
	if (UEnhancedInputComponent* Input = BoundInputComponent.Get())
	{
		for (uint32 Handle : InputBindingHandles)
		{
			Input->RemoveBindingByHandle(Handle);
		}
	}
	InputBindingHandles.Reset();
	BoundInputComponent.Reset();
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = BoundInputSubsystem.Get())
	{
		if (ActiveWeaponMappingContext)
		{
			FModifyContextOptions Options;
			Options.bIgnoreAllPressedKeysUntilRelease = true;
			Subsystem->RemoveMappingContext(ActiveWeaponMappingContext, Options);
		}
	}
	BoundInputSubsystem.Reset();
	ActiveWeaponMappingContext = nullptr;
}

APlayerController* UIP1WeaponComponent::GetLocalRecoilController() const
{
	const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
	APlayerController* Controller = OwnerCharacter ? Cast<APlayerController>(OwnerCharacter->GetController()) : nullptr;
	return bIsEquipped && Controller && Controller->IsLocalPlayerController() && Controller->GetPawn() == OwnerCharacter &&
		OwnerCharacter->IsInfantryGameplayEnabled() && !IsNetMode(NM_DedicatedServer) ? Controller : nullptr;
}

void UIP1WeaponComponent::ObserveRecoilLook(const FRotator& CurrentView)
{
	const FRotator LookDelta = (CurrentView - LastRecoilView).GetNormalized();
	AimRecoilOffset.X = CompensateAxis(AimRecoilOffset.X, LookDelta.Yaw);
	AimRecoilOffset.Y = CompensateAxis(AimRecoilOffset.Y, LookDelta.Pitch);
	LastRecoilView = CurrentView;
}

FVector2D UIP1WeaponComponent::ApplyAimRecoilDelta(APlayerController& Controller, const FVector2D& Delta)
{
	const FRotator Before = Controller.GetControlRotation();
	FRotator After = Before;
	const APlayerCameraManager* Camera = Controller.PlayerCameraManager;
	if (Delta.Y != 0.0)
	{
		After.Pitch = FMath::ClampAngle<double>(Before.Pitch + Delta.Y, Camera ? Camera->ViewPitchMin : -89.9,
			Camera ? Camera->ViewPitchMax : 89.9);
	}
	if (Delta.X != 0.0)
	{
		After.Yaw = FRotator::NormalizeAxis(Before.Yaw + Delta.X);
		if (Camera)
		{
			After.Yaw = FMath::ClampAngle<double>(After.Yaw, Camera->ViewYawMin, Camera->ViewYawMax);
		}
	}
	Controller.SetControlRotation(After);
	LastRecoilView = Controller.GetControlRotation();
	const FRotator Applied = (LastRecoilView - Before).GetNormalized();
	return FVector2D(Applied.Yaw, Applied.Pitch);
}

void UIP1WeaponComponent::ApplyShotRecoil()
{
	APlayerController* Controller = GetLocalRecoilController();
	UWorld* World = GetWorld();
	if (!Controller || !World || bIsReloading)
	{
		return;
	}
	if (RecoilController.Get() != Controller)
	{
		ClearRecoil();
		RecoilController = Controller;
		LastRecoilView = Controller->GetControlRotation();
	}
	const double Now = World->GetTimeSeconds();
	if (!RecoilUpdateHandle.IsValid())
	{
		LastRecoilUpdateTime = LastVisualRecoilUpdateTime = Now;
	}
	AdvanceVisualRecoil(Now);
	ObserveRecoilLook(Controller->GetControlRotation());
	const FIP1WeaponRecoilSettings Defaults;
	const double Scale = IsAimingDownSights() ? RecoilValue(Recoil.ADSMultiplier, 0.0, 4.0, Defaults.ADSMultiplier) : 1.0;
	const double YawA = RecoilValue(Recoil.YawPerShot.X, -45.0, 45.0, Defaults.YawPerShot.X);
	const double YawB = RecoilValue(Recoil.YawPerShot.Y, -45.0, 45.0, Defaults.YawPerShot.Y);
	const double Yaw = FMath::FRandRange(FMath::Min(YawA, YawB), FMath::Max(YawA, YawB));
	const double Pitch = RecoilValue(Recoil.PitchPerShot, 0.0, 45.0, Defaults.PitchPerShot);
	const double MaxAim = RecoilValue(Recoil.MaxAimOffset, 0.0, 45.0, Defaults.MaxAimOffset);
	const FVector2D Target = (AimRecoilOffset + FVector2D(Yaw, Pitch) * Scale).GetClampedToMaxSize(MaxAim);
	const FVector2D AppliedKick = ApplyAimRecoilDelta(*Controller, Target - AimRecoilOffset);
	const double RetainedFraction = RecoilValue(Recoil.RetainedCameraKickFraction, 0.0, 1.0,
		Defaults.RetainedCameraKickFraction);
	// Only the recoverable portion is tracked. The retained portion remains in
	// control rotation, so the camera and next authoritative shot share the offset.
	AimRecoilOffset += AppliedKick * (1.0 - RetainedFraction);
	AimRecoveryStartTime = Now + RecoilValue(Recoil.AimRecoveryDelay, 0.0, 5.0, Defaults.AimRecoveryDelay);

	if (const UCameraComponent* Camera = GetLocalAimCamera(); Camera && IsAttachedTo(Camera))
	{
		const FVector Translation = Recoil.VisualTranslationPerShot.ContainsNaN() ? Defaults.VisualTranslationPerShot : Recoil.VisualTranslationPerShot;
		const FRotator Rotation = Recoil.VisualRotationPerShot.ContainsNaN() ? Defaults.VisualRotationPerShot : Recoil.VisualRotationPerShot;
		const double MaxTranslation = RecoilValue(Recoil.MaxVisualTranslation, 0.0, 100.0, Defaults.MaxVisualTranslation);
		const double MaxRotation = RecoilValue(Recoil.MaxVisualRotation, 0.0, 45.0, Defaults.MaxVisualRotation);
		VisualTranslationTarget = (VisualTranslationTarget + Translation.GetClampedToMaxSize(100.0) * Scale).GetClampedToMaxSize(MaxTranslation);
		VisualRotationTarget = (VisualRotationTarget + FVector(Rotation.Roll, Rotation.Pitch, Rotation.Yaw).GetClampedToMaxSize(45.0) * Scale)
			.GetClampedToMaxSize(MaxRotation);

		const FRotator Shake = Recoil.CameraShakeAmplitude.ContainsNaN() ? Defaults.CameraShakeAmplitude : Recoil.CameraShakeAmplitude;
		ActiveCameraShakeAmplitude = FRotator(FMath::Clamp(Shake.Pitch, -5.0, 5.0),
			FMath::Clamp(Shake.Yaw, -5.0, 5.0), FMath::Clamp(Shake.Roll, -5.0, 5.0)) * Scale;
		CameraShakeStartTime = Now;
		CameraShakeEndTime = Now + (ActiveCameraShakeAmplitude.IsZero() ? 0.0 :
			RecoilValue(Recoil.CameraShakeDuration, 0.0, 1.0, Defaults.CameraShakeDuration));
	}
	if (!RecoilUpdateHandle.IsValid())
	{
		World->GetTimerManager().SetTimer(RecoilUpdateHandle, this, &UIP1WeaponComponent::UpdateRecoil, RecoilUpdateInterval, false);
	}
}

void UIP1WeaponComponent::UpdateRecoil()
{
	UWorld* World = GetWorld();
	APlayerController* Controller = GetLocalRecoilController();
	if (!World || !Controller || RecoilController.Get() != Controller)
	{
		ClearRecoil();
		return;
	}

	const double Now = World->GetTimeSeconds();
	const double AimDeltaSeconds = FMath::Max(0.0, Now - FMath::Max(LastRecoilUpdateTime, AimRecoveryStartTime));
	LastRecoilUpdateTime = Now;
	ObserveRecoilLook(Controller->GetControlRotation());
	const FIP1WeaponRecoilSettings Defaults;
	if (AimDeltaSeconds > 0.0 && AimRecoilOffset != FVector2D::ZeroVector)
	{
		const double AimSpeed = RecoilValue(Recoil.AimRecoverySpeed, 0.1, 120.0, Defaults.AimRecoverySpeed);
		FVector2D Remaining = AimRecoilOffset * FMath::Exp(-AimSpeed * AimDeltaSeconds);
		if (Remaining.IsNearlyZero(RecoilTolerance))
		{
			Remaining = FVector2D::ZeroVector;
		}
		ApplyAimRecoilDelta(*Controller, Remaining - AimRecoilOffset);
		// Retire any part of the recovery step clipped by the current view limits.
		AimRecoilOffset = Remaining;
	}

	AdvanceVisualRecoil(Now);
	if (AimRecoilOffset == FVector2D::ZeroVector && VisualTranslationOffset == FVector::ZeroVector && VisualRotationOffset == FVector::ZeroVector &&
		VisualTranslationTarget == FVector::ZeroVector && VisualRotationTarget == FVector::ZeroVector && Now >= CameraShakeEndTime)
	{
		ClearRecoil();
		return;
	}
	World->GetTimerManager().SetTimer(RecoilUpdateHandle, this, &UIP1WeaponComponent::UpdateRecoil, RecoilUpdateInterval, false);
}

void UIP1WeaponComponent::AdvanceVisualRecoil(double Now)
{
	const double DeltaSeconds = FMath::Max(0.0, Now - LastVisualRecoilUpdateTime);
	LastVisualRecoilUpdateTime = Now;
	const FIP1WeaponRecoilSettings Defaults;
	const double KickSpeed = RecoilValue(Recoil.VisualKickSpeed, 0.1, 120.0, Defaults.VisualKickSpeed);
	const double RecoverySpeed = RecoilValue(Recoil.VisualRecoverySpeed, 0.1, 120.0, Defaults.VisualRecoverySpeed);
	const FVector OldTranslation = VisualTranslationOffset;
	const FVector OldRotation = VisualRotationOffset;
	UpdateVisualOffset(VisualTranslationOffset, VisualTranslationTarget, DeltaSeconds, KickSpeed, RecoverySpeed);
	UpdateVisualOffset(VisualRotationOffset, VisualRotationTarget, DeltaSeconds, KickSpeed, RecoverySpeed);
	if (IsVisualRecoilSettled(VisualTranslationOffset, VisualTranslationTarget))
	{
		VisualTranslationOffset = VisualTranslationTarget = FVector::ZeroVector;
	}
	if (IsVisualRecoilSettled(VisualRotationOffset, VisualRotationTarget))
	{
		VisualRotationOffset = VisualRotationTarget = FVector::ZeroVector;
	}
	if (VisualTranslationOffset != OldTranslation || VisualRotationOffset != OldRotation)
	{
		MarkVisualRecoilTransformDirty();
	}
}

void UIP1WeaponComponent::ClearRecoil()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RecoilUpdateHandle);
	}
	RecoilController.Reset();
	AimRecoilOffset = FVector2D::ZeroVector;
	CameraShakeStartTime = CameraShakeEndTime = 0.0;
	VisualTranslationTarget = VisualRotationTarget = FVector::ZeroVector;
	const bool bWasVisuallyOffset = VisualTranslationOffset != FVector::ZeroVector || VisualRotationOffset != FVector::ZeroVector;
	VisualTranslationOffset = VisualRotationOffset = FVector::ZeroVector;
	if (bWasVisuallyOffset)
	{
		MarkVisualRecoilTransformDirty();
	}
}

FRotator UIP1WeaponComponent::GetCameraShakeOffset() const
{
	const UWorld* World = GetWorld();
	if (!World || CameraShakeEndTime <= CameraShakeStartTime)
	{
		return FRotator::ZeroRotator;
	}

	const double Now = World->GetTimeSeconds();
	if (Now < CameraShakeStartTime || Now >= CameraShakeEndTime)
	{
		return FRotator::ZeroRotator;
	}

	const double Alpha = (Now - CameraShakeStartTime) / (CameraShakeEndTime - CameraShakeStartTime);
	const double Wave = FMath::Sin(3.0 * UE_DOUBLE_PI * Alpha) * FMath::Square(1.0 - Alpha);
	return ActiveCameraShakeAmplitude * Wave;
}

void UIP1WeaponComponent::MarkVisualRecoilTransformDirty()
{
	MarkRenderTransformDirty();
	if (const AIP1Character* OwnerCharacter = Cast<AIP1Character>(GetOwner());
		OwnerCharacter && OwnerCharacter->LocalHandlingWeapon.Get() == this)
	{
		OwnerCharacter->GetMesh1P()->MarkRenderTransformDirty();
	}
}

FTransform UIP1WeaponComponent::GetVisualRecoilTransform() const
{
	if (VisualTranslationOffset.IsZero() && VisualRotationOffset.IsZero())
	{
		return FTransform::Identity;
	}

	const FQuat KickRotation = FRotator(VisualRotationOffset.Y, VisualRotationOffset.Z, VisualRotationOffset.X).Quaternion();
	FTransform SightInMesh;
	if (TryGetEvaluatedSocket(*this, ADSSettings.SightSocketName, SightInMesh))
	{
		// Use the sight axes while keeping the pivot at the weapon's mesh origin.
		const FQuat& SightRotation = SightInMesh.GetRotation();
		return FTransform(SightRotation * KickRotation * SightRotation.Inverse(), SightRotation.RotateVector(VisualTranslationOffset));
	}

	return FTransform(KickRotation, VisualTranslationOffset);
}

FMatrix UIP1WeaponComponent::GetRenderMatrix() const
{
	return GetVisualRecoilTransform().ToMatrixNoScale() * Super::GetRenderMatrix();
}

FBoxSphereBounds UIP1WeaponComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	const FBoxSphereBounds BaseBounds = Super::CalcBounds(LocalToWorld);
	if (VisualTranslationOffset == FVector::ZeroVector && VisualRotationOffset == FVector::ZeroVector)
	{
		return BaseBounds;
	}
	const FMatrix WorldRecoil = LocalToWorld.ToInverseMatrixWithScale() * GetVisualRecoilTransform().ToMatrixNoScale() * LocalToWorld.ToMatrixWithScale();
	return BaseBounds + BaseBounds.TransformBy(WorldRecoil);
}

FIP1BreathSettings UIP1WeaponComponent::GetBreathSettings() const
{
	FIP1BreathSettings S = BreathSettings;
	auto Safe = [](float V, float Default, float Min, float Max) { return FMath::IsFinite(V) ? FMath::Clamp(V, Min, Max) : Default; };
	S.HoldDuration = Safe(S.HoldDuration, 10, 0.1f, 60);
	S.SettleDuration = Safe(S.SettleDuration, 0.4f, 0.01f, S.HoldDuration);
	S.RecoveryDuration = Safe(S.RecoveryDuration, 3, 0.1f, 30);
	S.HoldSwayMultiplier = Safe(S.HoldSwayMultiplier, 0.0575f, 0, 1);
	S.RecoverySwayMultiplier = Safe(S.RecoverySwayMultiplier, 2, 1, 5);
	auto Vector = [](FVector V) { return V.ContainsNaN() ? FVector::ZeroVector : V.GetClampedToMaxSize(5); };
	auto Rotation = [](FRotator V) { return V.ContainsNaN() ? FRotator::ZeroRotator : FRotator(FMath::Clamp(V.Pitch, -5.0, 5.0), FMath::Clamp(V.Yaw, -5.0, 5.0), FMath::Clamp(V.Roll, -5.0, 5.0)); };
	S.InhaleTranslation = Vector(S.InhaleTranslation); S.ExhaleTranslation = Vector(S.ExhaleTranslation);
	S.InhaleRotation = Rotation(S.InhaleRotation); S.ExhaleRotation = Rotation(S.ExhaleRotation);
	return S;
}

double UIP1WeaponComponent::BreathTime() const
{
	const UWorld* World = GetWorld();
	if (!World) return 0;
	const AGameStateBase* GS = World->GetGameState();
	return GetOwner() && !GetOwner()->HasAuthority() && GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

const FIP1BreathPhase& UIP1WeaponComponent::GetBreathPhase() const
{
	return bPredictingBreath && IsLocalAimOwner() && !GetOwner()->HasAuthority() ? PredictedBreath : BreathPhase;
}
EIP1BreathState UIP1WeaponComponent::GetBreathState() const { return GetBreathPhase().State; }
float UIP1WeaponComponent::GetRemainingHoldTime() const { return GetBreathState() == EIP1BreathState::Holding ? FMath::Max(0.0, GetBreathPhase().End - BreathTime()) : 0; }
float UIP1WeaponComponent::GetRemainingRecoveryTime() const { return GetBreathState() == EIP1BreathState::Recovering ? FMath::Max(0.0, GetBreathPhase().End - BreathTime()) : 0; }
float UIP1WeaponComponent::GetBreathProgress() const
{
	const auto& P = GetBreathPhase();
	return P.State == EIP1BreathState::Ready ? 0 : FMath::Clamp((BreathTime() - P.Start) / FMath::Max(0.01, P.End - P.Start), 0.0, 1.0);
}
bool UIP1WeaponComponent::IsSteadyAimAvailable() const
{
	const AIP1Character* Pawn = Cast<AIP1Character>(GetOwner());
	return GetBreathState() == EIP1BreathState::Ready && Pawn &&
		(!Pawn->HasAuthority() || BreathTime() >= Pawn->BreathRecoveryDeadline) && CanAim(false);
}

static float BreathSmooth(double T)
{
	const float X = FMath::Clamp(T, 0.0, 1.0);
	return X * X * (3 - 2 * X);
}
float UIP1WeaponComponent::BreathPose(const FIP1BreathPhase& P, double Now) const
{
	if (P.State != EIP1BreathState::Holding) return 0;
	const float T = FMath::Clamp((Now - P.Start) / GetBreathSettings().SettleDuration, 0.0, 1.0);
	return FMath::Sin(PI * T) + 0.08f * BreathSmooth(T);
}
float UIP1WeaponComponent::BreathSway(const FIP1BreathPhase& P, double Now) const
{
	const auto S = GetBreathSettings();
	if (P.State == EIP1BreathState::Holding)
		return FMath::Lerp(P.InitialSway, S.HoldSwayMultiplier, BreathSmooth((Now - P.Start) / S.SettleDuration));
	if (P.State == EIP1BreathState::Recovering)
	{
		const double T = FMath::Clamp((Now - P.Start) / FMath::Max(0.01, P.End - P.Start), 0.0, 1.0);
		return FMath::Lerp(P.InitialSway, 1.0f, BreathSmooth(T * 5)) +
			(S.RecoverySwayMultiplier - 1) * P.Intensity * FMath::Square(FMath::Sin(PI * T));
	}
	// Early release has a nonblocking return to ordinary sway. Its deadline is
	// presentation/handling only; Ready remains immediately eligible for a new hold.
	return P.End > P.Start ? FMath::Lerp(P.InitialSway, 1.0f,
		BreathSmooth((Now - P.Start) / (P.End - P.Start))) : 1.0f;
}
void UIP1WeaponComponent::TransitionBreath(FIP1BreathPhase& P, bool bHolding)
{
	const double Now = BreathTime();
	const auto S = GetBreathSettings();
	if (bHolding && P.State == EIP1BreathState::Ready)
	{
		const float CurrentSway = BreathSway(P, Now);
		CosmeticHoldStart = Now;
		if (&P == &(GetOwner()->HasAuthority() ? BreathPhase : PredictedBreath) && IsLocalAimOwner())
			CastChecked<AIP1Character>(GetOwner())->PlaySteadyAimInhale();
		P = {}; P.State = EIP1BreathState::Holding; P.Start = Now; P.End = Now + S.HoldDuration;
		P.InitialSway = CurrentSway;
	}
	else if (!bHolding && P.State == EIP1BreathState::Holding)
	{
		if (Now < P.End)
		{
			const float CurrentSway = BreathSway(P, Now);
			P = {}; P.Start = Now; P.End = Now + S.SettleDuration; P.InitialSway = CurrentSway;
			return;
		}
		const double End = P.End;
		if (&P == &(GetOwner()->HasAuthority() ? BreathPhase : PredictedBreath) && IsLocalAimOwner())
			PlayFullHoldExhaleOnce(End);
		P.Intensity = FMath::Clamp((End - P.Start) / FMath::Max(0.01, P.End - P.Start), 0.0, 1.0);
		P.InitialSway = BreathSway(P, End); P.InitialPose = 0;
		P.State = EIP1BreathState::Recovering; P.Start = End; P.End = End + S.RecoveryDuration;
	}
}
void UIP1WeaponComponent::PlayFullHoldExhaleOnce(double HoldEnd)
{
	if (IsLocalAimOwner() && HoldEnd > LastAudibleExhaleHoldEnd)
	{
		LastAudibleExhaleHoldEnd = HoldEnd;
		CastChecked<AIP1Character>(GetOwner())->PlaySteadyAimExhale();
	}
}
void UIP1WeaponComponent::OnRep_BreathPhase()
{
	// Aim confirmations reconcile prediction; property replication must not override a newer input.
	OnBreathChanged.Broadcast(GetBreathState());
	RefreshAimBlueprintProperties(GetPresentationAimMode());
	RefreshAimUpdateTimer();
}
void UIP1WeaponComponent::UpdateBreath()
{
	if (!GetOwner()) return;
	if (const AIP1Character* Pawn = Cast<AIP1Character>(GetOwner()); Pawn && !Pawn->CanPerformGameplayActions())
	{
		if (GetOwner()->HasAuthority())
		{
			if (BreathPhase.State == EIP1BreathState::Holding) SetAuthoritativeAimMode(EIP1AimMode::None);
			if (BreathPhase.State != EIP1BreathState::Ready) { BreathPhase = {}; OnRep_BreathPhase(); GetOwner()->ForceNetUpdate(); }
		}
		PredictedBreath = {}; bPredictingBreath = false;
		return;
	}
	const double Now = BreathTime();
	if (GetOwner()->HasAuthority())
	{
		if (BreathPhase.State == EIP1BreathState::Holding && Now >= BreathPhase.End)
		{
			SetAuthoritativeAimMode(CanAim(false) ? EIP1AimMode::ADS : EIP1AimMode::None);
			if (!IsLocalAimOwner()) ClientConfirmAim(AuthoritativeAimMode, LatestServerBreathRequest, AimInterruptionGeneration, BreathPhase);
		}
		if (BreathPhase.State == EIP1BreathState::Recovering && Now >= BreathPhase.End)
		{
			BreathPhase = {}; OnRep_BreathPhase(); GetOwner()->ForceNetUpdate();
		}
	}
	else if (IsLocalAimOwner())
	{
		if (GetBreathState() == EIP1BreathState::Holding && Now >= GetBreathPhase().End)
		{
			PredictedBreath = GetBreathPhase(); bPredictingBreath = true;
			TransitionBreath(PredictedBreath, false);
			SetLocalAimMode(CanAim(false) ? EIP1AimMode::ADS : EIP1AimMode::None);
		}
		if (GetBreathState() == EIP1BreathState::Recovering && Now >= GetBreathPhase().End)
		{
			PredictedBreath = {}; bPredictingBreath = true;
			OnBreathChanged.Broadcast(EIP1BreathState::Ready);
		}
	}
}
FTransform UIP1WeaponComponent::GetBreathTransform() const
{
	if (!IsLocalAimOwner() || !CanAim(false)) return FTransform::Identity;
	const auto S = GetBreathSettings(); const auto& P = GetBreathPhase(); const double Now = BreathTime();
	FIP1BreathPhase VisualPhase = P;
	if (P.State == EIP1BreathState::Holding && CosmeticHoldStart >= 0) VisualPhase.Start = CosmeticHoldStart;
	// Holding must preserve the iron-sight eye line. The old additive inhale
	// translated/tilted the rifle away from the fixed camera and occluded the post.
	float Inhale = 0, Exhale = 0;
	if (P.State == EIP1BreathState::Recovering)
	{
		const double T = FMath::Clamp((Now - P.Start) / FMath::Max(0.01, P.End - P.Start), 0.0, 1.0);
		Inhale = P.InitialPose * (1 - BreathSmooth(T * 5));
		Exhale = P.Intensity * FMath::Square(FMath::Sin(PI * T));
	}
	return FTransform((S.InhaleRotation * Inhale + S.ExhaleRotation * Exhale).Quaternion(),
		S.InhaleTranslation * Inhale + S.ExhaleTranslation * Exhale);
}
