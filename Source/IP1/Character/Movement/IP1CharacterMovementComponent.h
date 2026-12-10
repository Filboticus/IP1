// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IP1/Character/IP1InfantryActionTypes.h"
#include "IP1MovementTypes.h"
#include "IP1CharacterMovementComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogIP1Movement, Log, All);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIP1OnPaceChanged, EIP1Pace, PreviousPace, EIP1Pace, NewPace);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIP1OnStanceChanged, EIP1Stance, PreviousStance, EIP1Stance, NewStance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIP1OnLeanChanged, EIP1Lean, PreviousLean, EIP1Lean, NewLean);

struct FIP1CharacterNetworkMoveData  : public FCharacterNetworkMoveData
{
	using Super = FCharacterNetworkMoveData;

	EIP1Lean DesiredLean = EIP1Lean::None;

	virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, 
		ENetworkMoveType MoveType) override;

	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, 
		UPackageMap* PackageMap, ENetworkMoveType MoveType) override;
};

struct FIP1CharacterNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
	FIP1CharacterNetworkMoveDataContainer()
	{
		NewMoveData = &MoveData[0];
		PendingMoveData = &MoveData[1];
		OldMoveData = &MoveData[2];
	}

private:

	FIP1CharacterNetworkMoveData MoveData[3];
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class IP1_API UIP1CharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UIP1CharacterMovementComponent();

	UFUNCTION(BlueprintPure, Category = "Infantry Movement|Debug")
	FString GetMovementDebugString() const;

	void LogMovementState(const TCHAR* Context) const;
	static bool IsMovementDebugEnabled();

	UFUNCTION(BlueprintPure, Category = "Infantry Movement|Restrictions")
	bool CanPerformMovementAction(EIP1InfantryAction Action) const;

	UFUNCTION(BlueprintPure, Category = "Infantry Movement|Restrictions")
	EIP1ActionRestriction GetMovementActionRestriction(EIP1InfantryAction Action) const;
	
	void SynchronizeMovementStance();
	
	void SynchronizeReplicatedStanceCollision();
	
	virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;
	
	// ========================================================
	// Movement Overrides
	// ========================================================

	virtual float GetMaxSpeed() const override;
	
	// ========================================================
	// Movement State Getters
	// ========================================================
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	EIP1Stance GetCurrentStance() const
	{
		return CurrentStance;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	EIP1Pace GetCurrentPace() const
	{
		return CurrentPace;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	EIP1Stance GetDesiredStance() const
	{
		if (bWantsToProne)
		{
			return EIP1Stance::Prone;
		}

		if (bWantsToCrouch)
		{
			return EIP1Stance::Crouching;
		}

		return EIP1Stance::Standing;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	EIP1Pace GetDesiredPace() const
	{
		return DesiredPace;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	FIP1MovementSettings GetMovementSettings() const
	{
		return MovementSettings;
	}
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool WantsToProne() const
	{
		return bWantsToProne;
	}
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool IsCrouchingStance() const
	{
		return CurrentStance == EIP1Stance::Crouching;
	}
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	EIP1Lean GetDesiredLean() const
	{
		return DesiredLean;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	EIP1Lean GetCurrentLean() const
	{
		return CurrentLean;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	float GetCurrentLeanAlpha() const
	{
		return CurrentLeanAlpha;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool IsLeaning() const
	{
		return !FMath::IsNearlyZero(CurrentLeanAlpha, 0.01f);
	}
	
	// ========================================================
	// Movement State Queries
	// ========================================================
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool IsStanding() const
	{
		return CurrentStance == EIP1Stance::Standing;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool IsProne() const
	{
		return bIsProne;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool IsWalkingPace() const
	{
		return CurrentPace == EIP1Pace::Walking;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool IsRunning() const
	{
		return CurrentPace == EIP1Pace::Running;
	}

	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool IsSprinting() const
	{
		return CurrentPace == EIP1Pace::Sprinting;
	}
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool CanSprint() const;
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool CanProne() const;
	
	UFUNCTION(BlueprintPure, Category = "Infantry Movement")
	bool CanLean() const;

	// ============================================================
	// Movement State Requests
	// ============================================================

	UFUNCTION(BlueprintCallable, Category = "Infantry Movement")
	void SetDesiredPace(EIP1Pace NewPace);
	
	UFUNCTION(BlueprintCallable, Category = "Infantry Movement")
	void SetDesiredStance(EIP1Stance NewStance);
	
	UFUNCTION(BlueprintCallable, Category = "Infantry Movement")
	void SetDesiredLean(EIP1Lean NewLean);

	void ResetLeanState();

	void ResetStanceRequest();
	
	void SetProneRequest(bool bNewWantsToProne);
	
	// ============================================================
	// Movement Delegates
	// ============================================================
	
	UPROPERTY(BlueprintAssignable, Category = "Infantry Movement")
	FIP1OnPaceChanged OnPaceChanged;
	
	UPROPERTY(BlueprintAssignable, Category = "Infantry Movement")
	FIP1OnStanceChanged OnStanceChanged;
	
	UPROPERTY(BlueprintAssignable, Category = "Infantry Movement")
	FIP1OnLeanChanged OnLeanChanged;
	
	// ============================================================
	// Network Prediction Overrides
	// ============================================================

	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	
	// ============================================================
	// Replication Declarations
	// ============================================================
	
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const override;

protected:
	
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	
	// ========================================================
	// Component Lifecycle
	// ========================================================
	
	// Called when the game starts
	virtual void BeginPlay() override;
	
	// ========================================================
	// Movement Initialization
	// ========================================================
	
	// Movement Initialization
	void InitializeMovementSettings();
	
	// ========================================================
	// Movement Configuration
	// ========================================================
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Infantry Movement|Settings")
	FIP1MovementSettings MovementSettings;
	
	// ========================================================
	// Current Movement State
	// ========================================================
	
	UPROPERTY(ReplicatedUsing = OnRep_CurrentStance, VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Stance CurrentStance = EIP1Stance::Standing;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentPace, VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Pace CurrentPace = EIP1Pace::Running;
	
	bool IsMovingForward() const;
	
	// --------------------------------------------------------
	// Prone State
	// --------------------------------------------------------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly,
		Category = "Infantry Movement|State")
	bool bWantsToProne = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly,
		Category = "Infantry Movement|State")
	bool bIsProne = false;
	
	bool EnterProne();

	bool ExitProne(EIP1Stance TargetStance);

	bool ResizeLoweredCapsule(float TargetHalfHeight);

	bool HasCapsuleHalfHeight(float TargetHalfHeight) const;
	
	// ============================================================
	// Lean State
	// ============================================================

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|Leaning")
	EIP1Lean DesiredLean = EIP1Lean::None;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentLean, VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|Leaning")
	EIP1Lean CurrentLean = EIP1Lean::None;

	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|Leaning")
	float CurrentLeanAlpha = 0.0f;
	
	// ------------------------------------------------------------
	// Lean Collision
	// ------------------------------------------------------------
	
	FVector GetLeanProbeOrigin() const;

	float CalculateAllowedLeanAlpha(float RequestedAlpha) const;
	
	// ========================================================
	// Desired Movement State
	// ========================================================
	
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Stance DesiredStance = EIP1Stance::Standing;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Pace DesiredPace = EIP1Pace::Running;
	
	// ============================================================
	// Movement State Requests
	// ============================================================
	
	void SetCurrentPace(EIP1Pace NewPace);

	void ResolveMovementPace();

	bool CanUsePace(EIP1Pace RequestedPace) const;

	bool CanUseStance(EIP1Stance RequestedStance) const;
	
	void SetCurrentStance(EIP1Stance NewStance);

	void ResolveMovementStance();
	
	virtual bool CanCrouchInCurrentState() const override;
	
	void ResolveProneState();
	
	void SetCurrentLean(EIP1Lean NewLean);

	void ResolveMovementLean(float DeltaSeconds);
	
	// ============================================================
	// Replication Declarations
	// ============================================================
	
	UFUNCTION()
	void OnRep_CurrentPace(EIP1Pace PreviousPace);
	
	UFUNCTION()
	void OnRep_CurrentStance(EIP1Stance PreviousStance);
	
	UFUNCTION()
	void OnRep_CurrentLean(EIP1Lean PreviousLean);

private: 
	// Network Prediction
	FIP1CharacterNetworkMoveDataContainer IP1NetworkMoveDataContainer;
	
	
public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
};

// ============================================================
// Saved Move
// ============================================================

class FSavedMove_IP1 : public FSavedMove_Character
{
public:

	using Super = FSavedMove_Character;

	uint8 bSavedWantsToWalk : 1;
	
	uint8 bSavedWantsToSprint : 1;
	
	uint8 bSavedWantsToProne : 1;
	
	EIP1Lean SavedDesiredLean = EIP1Lean::None;
	
	virtual void Clear() override;

	virtual uint8 GetCompressedFlags() const override;

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;

	virtual void SetMoveFor(ACharacter* InCharacter, float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;

	virtual void PrepMoveFor(ACharacter* InCharacter) override;
};




// ============================================================
// Client Movement Prediction
// ============================================================

class FNetworkPredictionData_Client_IP1 : public FNetworkPredictionData_Client_Character
{
public:

	using Super = FNetworkPredictionData_Client_Character;

	explicit FNetworkPredictionData_Client_IP1(const UCharacterMovementComponent& ClientMovement);

	virtual FSavedMovePtr AllocateNewMove() override;
};
