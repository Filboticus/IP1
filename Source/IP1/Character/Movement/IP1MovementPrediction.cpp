// Fill out your copyright notice in the Description page of Project Settings.

#include "IP1MovementPrediction.h"

#include "IP1/Character/IP1Character.h"
#include "IP1CharacterMovementComponent.h"

void FSavedMove_IP1::Clear()
{
	Super::Clear();

	bSavedWantsToWalk = false;
	bSavedWantsToSprint = false;
	bSavedWantsToProne = false;
	bSavedADSMovement = false;
	SavedCoyoteRemaining = 0;

	SavedDesiredLean = EIP1Lean::None;
}

uint8 FSavedMove_IP1::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();

	if (bSavedWantsToWalk)
	{
		Result |= FLAG_Custom_0;
	}

	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_1;
	}

	if (bSavedWantsToProne)
	{
		Result |= FLAG_Custom_2;
	}

	if (bSavedADSMovement)
	{
		Result |= ADSMovementFlag;
	}

	return Result;
}

bool FSavedMove_IP1::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_IP1* NewIP1Move = static_cast<const FSavedMove_IP1*>(NewMove.Get());

	if (SavedCoyoteRemaining > 0 || NewIP1Move->SavedCoyoteRemaining > 0)
	{
		return false;
	}

	if (bSavedADSMovement != NewIP1Move->bSavedADSMovement)
	{
		return false;
	}

	if (bSavedWantsToWalk != NewIP1Move->bSavedWantsToWalk)
	{
		return false;
	}

	if (bSavedWantsToSprint != NewIP1Move->bSavedWantsToSprint)
	{
		return false;
	}

	if (bSavedWantsToProne != NewIP1Move->bSavedWantsToProne)
	{
		return false;
	}

	if (SavedDesiredLean != NewIP1Move->SavedDesiredLean)
	{
		return false;
	}

	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_IP1::SetMoveFor(ACharacter* InCharacter, float InDeltaTime, const FVector& NewAccel,
	FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(InCharacter, InDeltaTime, NewAccel, ClientData);

	const UIP1CharacterMovementComponent* Movement = Cast<UIP1CharacterMovementComponent>(InCharacter->GetCharacterMovement());

	SavedCoyoteRemaining = Movement && Movement->HasCoyoteTime() ? Movement->CoyoteRemaining : 0;
	bSavedWantsToWalk = Movement && Movement->GetDesiredPace() == EIP1Pace::Walking;

	bSavedWantsToSprint = Movement && Movement->GetDesiredPace() == EIP1Pace::Sprinting;

	bSavedWantsToProne = Movement && Movement->WantsToProne();

	bSavedADSMovement = Movement && Movement->IsUsingADSMovementLimit();

	SavedDesiredLean = Movement ? Movement->GetDesiredLean() : EIP1Lean::None;
}

void FSavedMove_IP1::PrepMoveFor(ACharacter* InCharacter)
{
	Super::PrepMoveFor(InCharacter);

	// UE passes this move's compressed flags to MoveAutonomous immediately after prep.
	// ADS is restored there for the duration of the move.
	UIP1CharacterMovementComponent* Movement = Cast<UIP1CharacterMovementComponent>(InCharacter->GetCharacterMovement());
	const AIP1Character* IP1Character = Cast<AIP1Character>(InCharacter);

	if (!Movement || (IP1Character && !IP1Character->CanPerformGameplayActions()))
	{
		return;
	}

	if (Movement->bRestoreGraceOnReplay)
	{
		Movement->CoyoteRemaining = Movement->IsFalling() ? SavedCoyoteRemaining : 0;
		Movement->bRestoreGraceOnReplay = false;
	}
	Movement->SetProneRequest(bSavedWantsToProne);

	if (bSavedWantsToSprint)
	{
		Movement->SetDesiredPace(EIP1Pace::Sprinting);
	}
	else if (bSavedWantsToWalk)
	{
		Movement->SetDesiredPace(EIP1Pace::Walking);
	}
	else
	{
		Movement->SetDesiredPace(EIP1Pace::Running);
	}
}

void FIP1CharacterNetworkMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove,
	ENetworkMoveType MoveType)
{
	FCharacterNetworkMoveData::ClientFillNetworkMoveData(ClientMove, MoveType);

	Super::ClientFillNetworkMoveData(ClientMove, MoveType);

	const FSavedMove_IP1& IP1Move = static_cast<const FSavedMove_IP1&>(ClientMove);

	DesiredLean = IP1Move.SavedDesiredLean;
}

bool FIP1CharacterNetworkMoveData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar,
	UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
	const bool bParentSuccess = Super::Serialize(CharacterMovement, Ar, PackageMap, MoveType);

	uint8 LeanValue = static_cast<uint8>(DesiredLean);

	Ar.SerializeBits(&LeanValue, 2);

	if (Ar.IsLoading())
	{
		DesiredLean = LeanValue <= static_cast<uint8>(EIP1Lean::Right) ? static_cast<EIP1Lean>(LeanValue) : EIP1Lean::None;
	}

	return bParentSuccess && !Ar.IsError();
}

FNetworkPredictionData_Client_IP1::FNetworkPredictionData_Client_IP1(const UCharacterMovementComponent& ClientMovement)
	: Super(ClientMovement)
{
}

FSavedMovePtr FNetworkPredictionData_Client_IP1::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_IP1());
}
