// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IP1MovementTypes.h"
#include "IP1CharacterMovementComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIP1OnPaceChanged, EIP1Pace, PreviousPace, EIP1Pace, NewPace);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIP1OnStanceChanged, EIP1Stance, PreviousStance, EIP1Stance, NewStance);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class IP1_API UIP1CharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UIP1CharacterMovementComponent();
	
	void SynchronizeMovementStance();
	
	void SynchronizeReplicatedStanceCollision();
	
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
	
	// ============================================================
	// Movement State Requests
	// ============================================================

	UFUNCTION(BlueprintCallable, Category = "Infantry Movement")
	void SetDesiredPace(EIP1Pace NewPace);
	
	UFUNCTION(BlueprintCallable, Category = "Infantry Movement")
	void SetDesiredStance(EIP1Stance NewStance);
	
	void SetProneRequest(bool bNewWantsToProne);
	
	// ============================================================
	// Movement Delegates
	// ============================================================
	
	UPROPERTY(BlueprintAssignable, Category = "Infantry Movement")
	FIP1OnPaceChanged OnPaceChanged;
	
	UPROPERTY(BlueprintAssignable, Category = "Infantry Movement")
	FIP1OnStanceChanged OnStanceChanged;
	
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
	
	void SetCurrentStance(EIP1Stance NewStance);

	void ResolveMovementStance();
	
	virtual bool CanCrouchInCurrentState() const override;
	
	void ResolveProneState();
	
	// ============================================================
	// Replication Declarations
	// ============================================================
	
	UFUNCTION()
	void OnRep_CurrentPace(EIP1Pace PreviousPace);
	
	UFUNCTION()
	void OnRep_CurrentStance(EIP1Stance PreviousStance);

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