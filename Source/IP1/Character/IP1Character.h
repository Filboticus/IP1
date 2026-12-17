// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Character.h"
#include "IP1InfantryActionTypes.h"
#include "IP1Character.generated.h"

class AIP1PlayerState;
class UInputAction;
class UCameraComponent;
class USoundBase;
class UAudioComponent;
class USceneComponent;
class UIP1CharacterMovementComponent;
class UIP1HealthComponent;
class UIP1ProceduralAnimationComponent;
class UIP1WeaponComponent;
class UWidgetComponent;
enum class EIP1Team : uint8;
enum class EIP1PlayerLifeState : uint8;
enum class EIP1DeploymentState : uint8;
struct FInputActionValue;


DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

UCLASS()
class IP1_API AIP1Character : public ACharacter
{
	GENERATED_BODY()

public:	
	
	// Sets default values for this character's properties
	AIP1Character(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	
	/** Pawn mesh: 1st person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* Mesh1P;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Procedural Animation")
	TObjectPtr<UIP1ProceduralAnimationComponent> ProceduralAnimationComponent;

	UFUNCTION(BlueprintPure, Category = "Procedural Animation")
	UIP1ProceduralAnimationComponent* GetProceduralAnimationComponent() const { return ProceduralAnimationComponent; }

	/** First Person Camera */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	UInputAction* MoveAction;

	/** Weapon Component */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	UIP1WeaponComponent* WeaponComponent;

	UIP1WeaponComponent* GetAimWeapon() const;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Breath")
	TObjectPtr<USoundBase> SteadyAimInhaleSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Breath")
	TObjectPtr<USoundBase> SteadyAimExhaleSound;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveSteadyAimInhale;
	void PlaySteadyAimInhale();
	void PlaySteadyAimExhale();
	// Authority-only recovery lock survives weapon replacement within this pawn.
	double BreathRecoveryDeadline = 0;
	FTransform SmoothedBreathTransform = FTransform::Identity;
	
	/*
	 ***** Death State *****
	Function		Responsibility
	IsDead()		Lets other classes query whether the character is dead.
	Die()			Server-side entry point for death.
	HandleDeath()	Disables gameplay and applies death behavior.
	OnRep_IsDead()	Updates client-side behavior when the replicated state changes.
	HandleRespawn()	Restores the character after respawn.
	SetDeathState()	Updates the death flag on the server.

	* We will use ReplicatedUsing because changing a replicated variable does not
	* automatically invoke gameplay behavior on clients unless you explicitly
	* arrange for it.
	*/
	
	UPROPERTY(ReplicatedUsing = OnRep_IsDead, VisibleAnywhere, BlueprintReadOnly, Category = "Death")
	bool bIsDead = false;

	UFUNCTION()
	void OnRep_IsDead();

	UFUNCTION(BlueprintCallable, Category = "Death")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "Player|Life State")
	bool CanPerformGameplayActions() const;

	UFUNCTION()
	void Die();

	UFUNCTION()
	void HandleDeath();

	UFUNCTION()
	void HandleRespawn();

	UFUNCTION()
	void SetDeathState(bool bNewIsDead);
	
	UFUNCTION(BlueprintCallable, Category = "Character|Visuals")
	void SetFirstPersonVisibility(bool bVisible);
	
	// Component Getters
	
	UFUNCTION(BlueprintPure, Category = "Character|Components")
	UIP1CharacterMovementComponent* GetIP1CharacterMovement() const;
	
	// ============================================================
	// Infantry Movement Input
	// ============================================================

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Actions")
	TObjectPtr<UInputAction> WalkAction;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Actions")
	TObjectPtr<UInputAction> SprintAction;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Actions")
	TObjectPtr<UInputAction> CrouchAction;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Actions")
	TObjectPtr<UInputAction> ProneAction;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Actions")
	TObjectPtr<UInputAction> LeanLeftAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Actions")
	TObjectPtr<UInputAction> LeanRightAction;
	
	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StartWalking();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StopWalking();
	
	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StartSprinting();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StopSprinting();
	
	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void ResetMovementPaceInput();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void ResetInfantryMovementInput();
	
	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StartLeanLeft();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StopLeanLeft();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StartLeanRight();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StopLeanRight();
	
	/** Returns Mesh1P suboject */
	USkeletalMeshComponent* GetMesh1P() const { return Mesh1P; }

	/** Returns FirstPersonCameraComponent subobject*/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	/** Health Component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	TObjectPtr<UIP1HealthComponent> HealthComponent;

	UFUNCTION(BlueprintPure, Category = "Health")
	UIP1HealthComponent* GetHealthComponent() const;
	
	/** Look Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	class UInputAction* LookAction;
	
	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
	// Camera transition properties
	
	// Stance Camera Root
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> StanceCameraRoot;
	
	// Lean Offset Root
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Camera")
	TObjectPtr<USceneComponent> LeanOffsetRoot;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Stance", meta = (ClampMin = "0.1"))
	float StanceCameraInterpSpeed = 15.0f;

	float StanceCameraOffsetZ = 0.0f;
	
	void UpdateStanceCamera(float DeltaSeconds);
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Stance")
	float StandingCameraHeight = 160.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Stance")
	float CrouchingCameraHeight = 105.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Stance")
	float ProneCameraHeight = 40.0f;
	
	float GetTargetCameraHeight() const;

	/** Server-stable weapon view origin from capsule base, resolved stance height, and collision-limited lean. */
	FVector GetAuthoritativeWeaponViewOrigin() const;
	
	void UpdateLeanCamera();
		
	UFUNCTION(BlueprintPure, Category = "Character|Gameplay")
	bool IsInfantryGameplayEnabled() const;

	UFUNCTION(BlueprintPure, Category = "Character|Gameplay")
	EIP1ActionRestriction GetLifecycleRestriction() const;

	UFUNCTION(BlueprintPure, Category = "Character|Gameplay")
	bool CanPerformAction(EIP1InfantryAction Action) const;

	UFUNCTION(BlueprintPure, Category = "Character|Gameplay")
	EIP1ActionRestriction GetActionRestriction(EIP1InfantryAction Action) const;

	UFUNCTION(BlueprintCallable, Category = "Character|Gameplay")
	bool ValidateAction(EIP1InfantryAction Action) const;

protected:
	virtual bool CanJumpInternal_Implementation() const override;
	virtual bool CanJumpWhileFalling() const override;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;
	void ResetLocomotionPresentation();

	void HandleJumpInput();

	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	/** Called for movement input */
	void Move(const FInputActionValue& Value);
	
	/** Called for looking input */
	void Look(const FInputActionValue& Value);
	
	virtual void OnRep_PlayerState() override;
	
	virtual void OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState) override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UnPossessed() override;
	virtual void NotifyControllerChanged() override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode) override;
	virtual void DestroyPlayerInputComponent() override;
	
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI")
	TObjectPtr<UWidgetComponent> TeamMarkerWidget;
	
	void RefreshDesiredMovementPace();
	
	void RefreshDesiredLean();
	
	// ============================================================
	// Movement Input State
	// ============================================================

	bool bWalkInputHeld = false;

	bool bSprintToggled = false;
	
	bool bLeanLeftInputHeld = false;

	bool bLeanRightInputHeld = false;
	
	// ============================================================
	// Stance Input
	// ============================================================

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void ToggleCrouching();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StartCrouching();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StopCrouching();
	
	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void ToggleProne();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StartProne();

	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void StopProne();
	

private:
	void CancelWeaponActions(bool bResetADSPresentation = false);
	void RefreshWeaponRestrictions();
	UFUNCTION()
	void HandleDeploymentStateChanged(EIP1DeploymentState NewDeploymentState);
	void HandleSprintInputStarted();
	void HandleSprintInputEnded();
	void RefreshTeamMarkerBinding();

	UFUNCTION()
	void HandleLifeStateChanged(EIP1PlayerLifeState NewLifeState);

	void EnableRagdoll();
	
	void SleepRagdoll();
	
	void RestoreFromDownedRagdoll();
	
	FTimerHandle RagdollSleepTimerHandle;

	FTransform MeshTransformBeforeDowned;
	
	FName MeshCollisionProfileBeforeDowned;
	
	ECollisionEnabled::Type CapsuleCollisionBeforeDowned = ECollisionEnabled::NoCollision;
	
	bool bDownedRagdollActive = false;

	bool bDownedRestrictionsApplied = false;
	
	bool bInputEnabledBeforeDowned = false;

	UFUNCTION()
	void UpdateTeamMarker(EIP1Team NewTeam);

	UPROPERTY()
	TObjectPtr<AIP1PlayerState> BoundPlayerState = nullptr;
	
	virtual void Tick( float DeltaSeconds ) override;

	friend class UIP1WeaponComponent;
	friend class UIP1FirstPersonArmsComponent;
	void SetAimWeapon(UIP1WeaponComponent* Weapon);
	void SetLocalHandlingWeapon(UIP1WeaponComponent* Weapon);
	void ClearLocalHandlingSway(const UIP1WeaponComponent* Weapon);
	void UpdateFirstPersonADS(const UIP1WeaponComponent& Weapon);
	void SetFirstPersonADSRelativeTransform(const FTransform& Relative);

	UPROPERTY(VisibleDefaultsOnly, Category = "Camera")
	TObjectPtr<USceneComponent> FirstPersonSwayPivot;

	UPROPERTY(VisibleDefaultsOnly, Category = "Camera")
	TObjectPtr<USceneComponent> FirstPersonADSPivot;

	TWeakObjectPtr<UIP1WeaponComponent> LocalHandlingWeapon;
	TWeakObjectPtr<UIP1WeaponComponent> EquippedAimWeapon;
};
