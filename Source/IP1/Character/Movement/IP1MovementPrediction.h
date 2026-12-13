// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "IP1MovementTypes.h"

class FSavedMove_IP1 : public FSavedMove_Character
{
public:

	using Super = FSavedMove_Character;

	static constexpr uint8 ADSMovementFlag = FLAG_Custom_3;

	uint8 bSavedWantsToWalk : 1;

	uint8 bSavedWantsToSprint : 1;

	uint8 bSavedWantsToProne : 1;

	bool bSavedADSMovement = false;
	float SavedCoyoteRemaining = 0;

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

struct FIP1CharacterNetworkMoveData : public FCharacterNetworkMoveData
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
