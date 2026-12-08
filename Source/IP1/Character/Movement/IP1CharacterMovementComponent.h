// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IP1MovementTypes.h"
#include "IP1CharacterMovementComponent.generated.h"


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class IP1_API UIP1CharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UIP1CharacterMovementComponent();
	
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
		return DesiredStance;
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
		return CurrentStance == EIP1Stance::Prone;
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
	

protected:
	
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
	
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Stance CurrentStance = EIP1Stance::Standing;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Pace CurrentPace = EIP1Pace::Running;
	
	// ========================================================
	// Desired Movement State
	// ========================================================
	
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Stance DesiredStance = EIP1Stance::Standing;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Infantry Movement|State")
	EIP1Pace DesiredPace = EIP1Pace::Running;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
};
