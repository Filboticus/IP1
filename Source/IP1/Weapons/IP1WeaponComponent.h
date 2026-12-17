// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "IP1/Character/Movement/IP1MovementTypes.h"
#include "IP1ADSDepthOfField.h"
#include "IP1WeaponHandling.h"
#include "IP1WeaponTypes.h"
#include "IP1WeaponComponent.generated.h"

class UCameraComponent;
class AIP1Character;
class AIP1PlayerController;
class APlayerController;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
struct FInputActionInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIP1AmmoChanged, int32, PreviousAmmo, int32, NewAmmo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1ReloadStateChanged, bool, bIsReloading);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1AimModeChanged, EIP1AimMode, AimMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1BreathChanged, EIP1BreathState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIP1CycleStateChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1ShotDirectionConfirmed, FVector, FinalDirection);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1ShotResolutionConfirmed, FIP1ShotResolution, Resolution);

/**
	*  Weapon Component Class
	*/
UCLASS(Blueprintable, BlueprintType, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class IP1_API UIP1WeaponComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon|Breath")
	FIP1BreathSettings BreathSettings;
	UPROPERTY(BlueprintAssignable, Category="Weapon|Breath")
	FIP1BreathChanged OnBreathChanged;
	UFUNCTION(BlueprintPure, Category="Weapon|Breath")
	FIP1BreathSettings GetBreathSettings() const;
	UFUNCTION(BlueprintPure, Category="Weapon|Breath")
	EIP1BreathState GetBreathState() const;
	UFUNCTION(BlueprintPure, Category="Weapon|Breath")
	float GetRemainingHoldTime() const;
	UFUNCTION(BlueprintPure, Category="Weapon|Breath")
	float GetRemainingRecoveryTime() const;
	UFUNCTION(BlueprintPure, Category="Weapon|Breath")
	float GetBreathProgress() const;
	UFUNCTION(BlueprintPure, Category="Weapon|Breath")
	bool IsSteadyAimAvailable() const;
	FTransform GetBreathTransform() const;
private:
	UPROPERTY(ReplicatedUsing=OnRep_BreathPhase) 
	FIP1BreathPhase BreathPhase; 
	FIP1BreathPhase PredictedBreath;
	bool bPredictingBreath = false;
	uint32 LatestServerBreathRequest = 0;
	double CosmeticHoldStart = -1;
	double LastAudibleExhaleHoldEnd = -1;
	void PlayFullHoldExhaleOnce(double HoldEnd);
	UFUNCTION()
	void OnRep_BreathPhase();
	const FIP1BreathPhase& GetBreathPhase() const;
	double BreathTime() const;
	float BreathSway(const FIP1BreathPhase& Phase, double Now) const;
	float BreathPose(const FIP1BreathPhase& Phase, double Now) const;
	void TransitionBreath(FIP1BreathPhase& Phase, bool bHolding);
	void UpdateBreath();
public:
	/** Sets default values for this component's properties */
	UIP1WeaponComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Handling")
	FIP1WeaponHandlingSettings Handling;

	UFUNCTION(BlueprintPure, Category = "Weapon|Handling")
	FIP1WeaponHandlingSettings GetHandlingSettings() const { return Handling; }

	/** Degrees. True authority on the server, a local estimate on the owner, and zero on other clients. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Handling")
	float GetCurrentSpreadHalfAngle() const;

	/** Current pitch and yaw in degrees. Uses local presentation on the owning client. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Handling")
	FRotator GetCurrentSwayOffset() const;

	/** Most recent server-resolved geometry on authority; local instances are estimates only. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Firing")
	FIP1ShotResolution GetLastShotResolution() const { return LastShotResolution; }

	/** Accepted trace direction on authority and in the automatic-fire acknowledgment on the owner. */
	UPROPERTY(BlueprintAssignable, Category = "Weapon|Firing")
	FIP1ShotDirectionConfirmed OnShotDirectionConfirmed;

	/** Server-confirmed geometry on authority and for the owner on automatic-shot acknowledgments. */
	UPROPERTY(BlueprintAssignable, Category = "Weapon|Firing")
	FIP1ShotResolutionConfirmed OnShotResolutionConfirmed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Recoil")
	FIP1WeaponRecoilSettings Recoil;

	/** Remaining local recoil in degrees (X is yaw, Y is pitch). */
	UFUNCTION(BlueprintPure, Category = "Weapon|Recoil")
	FVector2D GetAimRecoilOffset() const { return AimRecoilOffset; }

	/** Render offset in the weapon's local space. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Recoil")
	FTransform GetVisualRecoilTransform() const;

	virtual FMatrix GetRenderMatrix() const override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Ammo", meta = (ClampMin = "1"))
	int32 MaxAmmo = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Ammo", meta = (ClampMin = "0"))
	int32 StartingReserveAmmo = 24;

	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	int32 GetCurrentAmmo() const { return CurrentAmmo; }

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Ammo")
	FIP1AmmoChanged OnAmmoChanged;

	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	int32 GetReserveAmmo() const { return ReserveAmmo; }

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Ammo")
	FIP1AmmoChanged OnReserveAmmoChanged;
	
	/** Sound to play each time we fire */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=Gameplay)
	USoundBase* FireSound;

	/** Sound to play when there is no ammo & trying fire */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=Gameplay)
	USoundBase* DryFireSound;

	/** Sound to play when reloading */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=Gameplay)
	USoundBase* ReloadSound;

	/** MappingContext */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	class UInputMappingContext* WeaponMappingContext;

	/** AimDownSights Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta=(AllowPrivateAccess = "true"))
	class UInputAction* AimDownSightsAction;

	/** Legacy chorded action. Its mappings are filtered locally because the character routes the shared key. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta=(AllowPrivateAccess = "true"))
	class UInputAction* SteadyAimAction;

	/** Fire Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta=(AllowPrivateAccess = "true"))
	class UInputAction* FireAction;

	/** Reload Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta=(AllowPrivateAccess = "true"))
	class UInputAction* ReloadAction;
	
	/** Attaches the actor to a FirstPersonCharacter */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool EquipWeapon(AIP1Character* TargetCharacter);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	void UnequipWeapon();

	/** Fire the Weapon */
	// Called by the locally controlled character.
	// Calculates the intended shot on the client.
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void Fire();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StartFire();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StopFire();
	
	/** Reload the Weapon */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void Reload();

	void CancelWeaponActions();
	void RemoveWeaponInput();
	void RefreshWeaponRestrictions();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firing")
	EIP1FireMode FireMode = EIP1FireMode::Semiautomatic;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Cycling")
	bool bRequiresCycleAfterShot = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Cycling", meta = (ClampMin = "0.01", EditCondition = "bRequiresCycleAfterShot"))
	float CycleDuration = 0.6f;

	UFUNCTION(BlueprintPure, Category = "Weapon|Cycling")
	bool NeedsCycle() const { return CycleEndServerTime != 0.0; }

	UFUNCTION(BlueprintPure, Category = "Weapon|Cycling")
	bool IsCycling() const { return CycleEndServerTime > 0.0; }

	/** Compare against GameState's synchronized server world time. Returns zero when inactive. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Cycling")
	double GetCycleEndServerTime() const { return IsCycling() ? CycleEndServerTime : 0.0; }

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Cycling")
	FIP1CycleStateChanged OnCycleStateChanged;

	UFUNCTION(BlueprintPure, Category = "Weapon|State")
	EIP1WeaponState GetWeaponState() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|State")
	bool IsReloading() const { return bIsReloading; }

	UPROPERTY(BlueprintAssignable, Category = "Weapon|State")
	FIP1ReloadStateChanged OnReloadStateChanged;

	/** Compatibility entry point for existing Enhanced Input Blueprint calls. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void AimDownSights(const FInputActionInstance& Instance);

	/** Compatibility entry point for existing Enhanced Input Blueprint calls. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void SteadyAim(const FInputActionInstance& Instance);

	UFUNCTION(BlueprintCallable, Category = "Weapon|Aiming")
	void StartAimingDownSights();

	UFUNCTION(BlueprintCallable, Category = "Weapon|Aiming")
	void StopAimingDownSights();

	UFUNCTION(BlueprintCallable, Category = "Weapon|Aiming")
	void StartSteadyAim();

	UFUNCTION(BlueprintCallable, Category = "Weapon|Aiming")
	void StopSteadyAim();

	/** Predicted and reconciled on the owning player. Uses replicated state on other instances. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Aiming")
	bool IsAimingDownSights() const;

	/** Predicted and reconciled on the owning player. Uses replicated state on other instances. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Aiming")
	bool IsSteadyAiming() const;

	UPROPERTY(EditAnywhere, Category = "Weapon|Aiming|Presentation")
	FIP1WeaponADSSettings ADSSettings;

	UFUNCTION(BlueprintPure, Category = "Weapon|Aiming|Presentation")
	FIP1WeaponADSSettings GetADSSettings() const;

	/** Owning player's presentation blend, from hip fire (0) to ADS or steady aim (1). */
	UFUNCTION(BlueprintPure, Category = "Weapon|Aiming|Presentation")
	float GetADSAlpha() const { return ADSAlpha; }

	/** Local look scale relative to hip, blended alongside the current ADS and steady-aim presentation. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Aiming")
	float GetEffectiveLookSensitivityMultiplier() const;

	/** Whether the local weapon and first-person rig can produce a full ADS correction. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Aiming")
	bool HasValidADSSightReference() const;

	/**
	 * Full-ADS rigid delta in FirstPersonSwayPivot local space, from the evaluated sight and grip at hip.
	 * Compose ArmsBaselineRelative * OutCorrection to get the full-ADS arms-relative target.
	 * Available for the locally equipped weapon. Failure returns identity.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Aiming")
	bool TryGetADSAlignmentTransform(FTransform& OutCorrection) const;

	/** Server-accepted aim mode, replicated to relevant clients. */
	UFUNCTION(BlueprintPure, Category = "Weapon|Aiming")
	EIP1AimMode GetAuthoritativeAimMode() const { return AuthoritativeAimMode; }

	/** Owning player's presentation state, including prediction and correction. */
	UPROPERTY(BlueprintAssignable, Category = "Weapon|Aiming")
	FIP1AimModeChanged OnLocalAimChanged;

	/** Server-accepted transitions on authority and when observed through replication. */
	UPROPERTY(BlueprintAssignable, Category = "Weapon|Aiming")
	FIP1AimModeChanged OnAuthoritativeAimChanged;

	UFUNCTION(BlueprintCallable, Category = "Weapon|Aiming", meta = (DeprecatedFunction, DeprecationMessage = "Use StartAimingDownSights or StartSteadyAim. FOV is configured by aim mode."))
	void StartZoom(float ZoomedFOV);

	UFUNCTION(BlueprintCallable, Category = "Weapon|Aiming", meta = (DeprecatedFunction, DeprecationMessage = "Use StopAimingDownSights or StopSteadyAim."))
	void EndZoom();

	

protected:
	/** Begins gameplay for this component. */
	UFUNCTION()
	virtual void BeginPlay() override;

	/** Ends gameplay for this component. */
	UFUNCTION()
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnAttachmentChanged() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Executed by the server, not the client.
	UFUNCTION(Server, Reliable, Category = "Combat")
	void ServerFire(FVector_NetQuantize ClientViewLocation, FVector_NetQuantizeNormal ClientShotDirection);
	
	// Server-side weapon settings.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	float WeaponDamage = 25.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	float WeaponRange = 10000.0f;

	/** Server-valid socket on this weapon mesh. Missing sockets use FallbackMuzzleOffset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firing|Muzzle")
	FName MuzzleSocketName = TEXT("Muzzle");

	/** Fallback relative to authoritative gameplay view frame (X forward, Y right, Z up). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firing|Muzzle")
	FVector FallbackMuzzleOffset = FVector(35.0f, 10.0f, -10.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firing|Collision")
	TEnumAsByte<ECollisionChannel> WeaponTraceChannel = ECC_Visibility;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firing|Collision", meta = (ClampMin = "0", Units = "cm"))
	float MuzzleClearanceRadius = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firing|Debug")
	bool bDrawShotDebug = false;

	/** Draw camera and evaluated sight axes for the local player in development builds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Aiming|Debug")
	bool bDrawADSAlignmentDebug = false;

	/** Log local camera, sight, ADS pivot and visibility values twice per second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Aiming|Debug")
	bool bLogADSAlignmentDebug = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.01"))
	float FireInterval = 0.30f;

	// Reject shot origins too far from the server's viewpoint.
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Validation")
	float MaxViewOriginError = 120.0f;

	// Reject shot directions too far from server-known aim.
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Validation")
	float MinAimDirectionDot = 0.70f;

	/**
	 * Core State Variables
	 */
	// Compatibility mirrors for the original Blueprint properties. Use the aiming getters in new graphs.
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bIsAiming = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bIsSteadyAiming = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bCanSteadyAim = false;

	// The boolean tracking if reload is possible
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bCanReload= false;

	UPROPERTY(BlueprintReadWrite, Category = "Combat")
	bool bCanFire = true;

	// Kept for existing Blueprint references. FireInterval now controls shot cadence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat", meta = (DeprecatedProperty, DeprecationMessage = "Use FireInterval instead."))
	float FireDuration = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat", meta = (ClampMin = "0.01"))
	float ReloadDuration = 8.0f; // X amount of time

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat | Aiming", meta = (ClampMin = "1", ClampMax = "170"))
	float DefaultFOV = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat | Aiming", meta = (ClampMin = "1", ClampMax = "170"))
	float SAZoomedFOV = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat | Aiming", meta = (ClampMin = "1", ClampMax = "170"))
	float ADSZoomedFOV = 80.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Aiming|Depth of Field")
	FIP1ADSDepthOfFieldSettings ADSDepthOfFieldSettings;

	// Steady-aim zoom completes a full blend in 3 / ZoomInterSpeed seconds.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat | Aiming", meta = (ClampMin = "0.01", ToolTip = "Steady-aim zoom speed. A full blend takes 3 / speed seconds. Hip-to-ADS timing comes from ADS Settings."))
	float ZoomInterSpeed = 12.0f;
	
	FTimerHandle FireTimerHandle;
	
	UFUNCTION()
	void ResetFireDelay();

private:
	friend class AIP1Character;
	friend class UIP1ADSDepthOfField;
	friend class UIP1CharacterMovementComponent;
#if WITH_DEV_AUTOMATION_TESTS
	friend class FIP1WeaponFireModesTest;
	friend class FIP1WeaponRecoilTest;
	friend class FIP1WeaponHandlingTest;
	friend class FIP1WeaponADSPresentationTest;
	friend class FIP1WeaponADSFlowTest;
	friend class FIP1BreathTest;
	friend class FIP1ADSDepthOfFieldCameraTest;
	friend class FIP1ADSReferenceTest;
#endif

	void UpdateHandlingTargets();
	void ResetHandling();
	FRotator SampleHandlingSway() const;

	UFUNCTION()
	void HandleHandlingMovement(float DeltaSeconds, FVector OldLocation, FVector OldVelocity);

	UFUNCTION()
	void HandleHandlingStance(EIP1Stance PreviousStance, EIP1Stance NewStance);

	IP1WeaponHandling::FTransition SpreadTransition;
	IP1WeaponHandling::FTransition SwayTransition;
	double LastHandlingSpeedSquared = 0.0;
	bool bHandlingInitialized = false;

	void ApplyShotRecoil();
	void UpdateRecoil();
	void AdvanceVisualRecoil(double Now);
	void ClearRecoil();
	void MarkVisualRecoilTransformDirty();
	void ObserveRecoilLook(const FRotator& CurrentView);
	APlayerController* GetLocalRecoilController() const;
	FRotator GetCameraShakeOffset() const;
	FVector2D ApplyAimRecoilDelta(APlayerController& Controller, const FVector2D& Delta);

	FVector2D AimRecoilOffset = FVector2D::ZeroVector;
	FIP1ShotResolution LastShotResolution;
	FRotator LastRecoilView = FRotator::ZeroRotator;
	FVector VisualTranslationTarget = FVector::ZeroVector;
	FVector VisualRotationTarget = FVector::ZeroVector;
	FVector VisualTranslationOffset = FVector::ZeroVector;
	FVector VisualRotationOffset = FVector::ZeroVector;
	TWeakObjectPtr<APlayerController> RecoilController;
	FTimerHandle RecoilUpdateHandle;
	double LastRecoilUpdateTime = 0.0;
	double LastVisualRecoilUpdateTime = 0.0;
	double AimRecoveryStartTime = 0.0;
	FRotator ActiveCameraShakeAmplitude = FRotator::ZeroRotator;
	double CameraShakeStartTime = 0.0;
	double CameraShakeEndTime = 0.0;

	bool ReadLocalShot(FVector& ViewLocation, FVector& ShotDirection, bool bPlayDryFire);
	void PlayShotFeedback(float Cooldown);
	bool TryServerShot(FVector ClientViewLocation, FVector ClientShotDirection, FVector& FinalDirection);
	bool CanAttemptServerShot() const;
	double GetServerShotDelay(double ServerTime) const;

	void TryAutomaticShot();
	void StopAutomaticFire();
	void InvalidateAutomaticFire();

	UFUNCTION(Server, Reliable)
	void ServerFireAutomatic(FVector_NetQuantize ViewLocation, FVector_NetQuantizeNormal ShotDirection,
		uint32 PressId, uint32 InterruptionGeneration);

	UFUNCTION(Client, Reliable)
	void ClientConfirmAutomaticShot(uint32 PressId, uint32 InterruptionGeneration, bool bAccepted, float NextShotDelay,
		FVector_NetQuantizeNormal FinalDirection, FIP1ShotResolution Resolution);

	void ResolveAutomaticShot(uint32 PressId, uint32 InterruptionGeneration, bool bAccepted, float NextShotDelay,
		FVector FinalDirection, const FIP1ShotResolution& Resolution);

	UPROPERTY(ReplicatedUsing = OnRep_FireInterruptionGeneration)
	uint32 FireInterruptionGeneration = 0;

	UFUNCTION()
	void OnRep_FireInterruptionGeneration();

	UFUNCTION()
	void HandlePaceChanged(EIP1Pace PreviousPace, EIP1Pace NewPace);

	bool bTriggerHeld = false;
	bool bAutomaticFireActive = false;
	bool bAutomaticShotInFlight = false;
	bool bFirstAutomaticAttempt = false;
	bool bPredictedAutomaticShot = false;
	bool bFireWasRestricted = false;
	uint32 TriggerPressId = 0;
	uint32 InFlightPressId = 0;
	uint32 InFlightInterruptionGeneration = 0;
	double AutomaticShotSentTime = 0.0;
	FTimerHandle AutomaticFireTimerHandle;

	// Zero is ready, a negative value is a canceled action still owed, and a positive value is the active deadline.
	UPROPERTY(ReplicatedUsing = OnRep_CycleEndServerTime)
	double CycleEndServerTime = 0.0;

	UFUNCTION()
	void OnRep_CycleEndServerTime();

	bool CanRunServerCycle() const;
	void BeginServerCycle();
	void CompleteServerCycle();
	void CancelServerCycle();
	void SetCycleEndServerTime(double NewEndTime);
	FTimerHandle ServerCycleTimerHandle;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentAmmo, Category = "Weapon|Ammo", meta = (AllowPrivateAccess = "true"))
	int32 CurrentAmmo = 0;

	UFUNCTION()
	void OnRep_CurrentAmmo(int32 PreviousAmmo);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_ReserveAmmo, Category = "Weapon|Ammo", meta = (AllowPrivateAccess = "true"))
	int32 ReserveAmmo = 0;

	UFUNCTION()
	void OnRep_ReserveAmmo(int32 PreviousAmmo);

	void SetServerAmmo(int32 NewAmmo, int32 NewReserveAmmo);
	void RefreshInputAvailability();

	UPROPERTY(ReplicatedUsing = OnRep_IsEquipped)
	bool bIsEquipped = false;

	UFUNCTION()
	void OnRep_IsEquipped();

	UPROPERTY(ReplicatedUsing = OnRep_IsReloading)
	bool bIsReloading = false;

	UFUNCTION()
	void OnRep_IsReloading();

	UFUNCTION(Server, Reliable)
	void ServerRequestReload();

	EIP1WeaponState GetServerWeaponState(double ServerTime) const;
	void SetServerReloading(bool bNewIsReloading);
	void CompleteServerReload();
	void FinishServerReload();

	// Server cadence survives cancellation of local handling timers and reloads.
	double LastServerFireTime = -TNumericLimits<double>::Max();
	FTimerHandle ServerReloadTimerHandle;

	TWeakObjectPtr<UEnhancedInputComponent> BoundInputComponent;
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> BoundInputSubsystem;
	TArray<uint32> InputBindingHandles;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> ActiveWeaponMappingContext;

	/** The Character holding this weapon*/
	UPROPERTY()
	AIP1Character* Character;

	UPROPERTY(ReplicatedUsing = OnRep_AuthoritativeAimMode)
	EIP1AimMode AuthoritativeAimMode = EIP1AimMode::None;

	UFUNCTION()
	void OnRep_AuthoritativeAimMode();

	UFUNCTION(Server, Reliable)
	void ServerRequestAim(EIP1AimMode RequestedMode, bool bRequireActiveADS, uint32 RequestId, uint32 InterruptionGeneration);

	UFUNCTION(Client, Reliable)
	void ClientConfirmAim(EIP1AimMode AcceptedMode, uint32 RequestId, uint32 InterruptionGeneration, FIP1BreathPhase Phase);

	UFUNCTION(Client, Reliable)
	void ClientInterruptAim(uint32 InterruptionGeneration);

	bool CanAim(bool bValidate) const;
	EIP1AimMode GetPresentationAimMode() const;
	UCameraComponent* GetLocalAimCamera() const;
	bool IsLocalAimOwner() const;
	void RequestAim(EIP1AimMode RequestedMode, bool bRequireActiveADS = false);
	void SetAuthoritativeAimMode(EIP1AimMode NewMode);
	void SetLocalAimMode(EIP1AimMode NewMode);
	void RefreshAimBlueprintProperties(EIP1AimMode Mode);
	void InterruptAiming();
	void ResetAimInput();
	void RefreshAimUpdateTimer();
	void UpdateAiming();
	bool HasLocalADSPresentation() const;
#if ENABLE_DRAW_DEBUG
	void DebugADSAlignment() const;
	mutable double NextADSAlignmentLogTime = 0.0;
#endif
	void RetargetADSPresentation(EIP1AimMode Mode, double Now);
	void AdvanceADSPresentation(double Now);
	void ApplyLocalADSPresentation();
	void ApplyADSPresentation(UCameraComponent* Camera);
	void UpdateADSDepthOfField(UCameraComponent* Camera);
	TWeakObjectPtr<UIP1ADSDepthOfField> DepthOfFieldModifier;
	void ResetADSPresentation();

	UPROPERTY(Transient)
	float ADSAlpha = 0.0f;

	struct FPresentationBlend
	{
		void Retarget(float NewTarget, double Now, double FullDuration);
		float Sample(double Now) const;

		float Start = 0.0f;
		float Target = 0.0f;
		double StartTime = 0.0;
		double Duration = 0.0;
	};

	void AdvanceADSSpring(double Now);
	double SpringTime = 0;
	double SpringPosition = 0;
	double SpringVelocity = 0;
	double SpringFrequency = 0;
	double SpringDamping = 0.72;
	float SpringRoll = 0;
	double RollCarry = 0;
	double IdleSettleStart = 0;
	double GripRollStrength = 0;
	double GripRollCarry = 0;
	double GripRoll = 0;
	double PullbackDistance = 0;
	double PullbackCarry = 0;
	double IdlePullback = 0;
	float SpringPitch = 0;
	float SpringDistance = 0;
	float ADSRoll = 0;
	float ADSPitch = 0;
	float FollowThroughOffset = 0;
	FPresentationBlend ADSBlend;
	FPresentationBlend SteadyAimBlend;
	float SteadyAimAlpha = 0.0f;
	// Only the weapon that applied local FOV may restore it after possession changes.
	TWeakObjectPtr<UCameraComponent> PresentationCamera;

	EIP1AimMode LocalAimMode = EIP1AimMode::None;
	uint32 LatestAimRequest = 0;
	// Bumped by authority on interruption so in-flight requests cannot restore interrupted aim.
	uint32 AimInterruptionGeneration = 0;
	bool bADSInputHeld = false;
	bool bSteadyAimInputHeld = false;
	bool bRequiresAimAttachment = false;
	FTimerHandle AimUpdateTimer;
};
