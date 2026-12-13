#pragma once

#include "Components/ActorComponent.h"
#include "IP1ProceduralAnimationTypes.h"
#include "IP1ProceduralAnimationComponent.generated.h"

enum class EIP1Stance : uint8;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIP1OnProceduralFootstep, bool, bLeftFoot);

UCLASS()
class IP1_API UIP1ProceduralAnimationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIP1ProceduralAnimationComponent();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Procedural Animation")
	FIP1ProceduralAnimationSettings Settings;

	UPROPERTY(BlueprintAssignable, Category = "Procedural Animation")
	FIP1OnProceduralFootstep OnProceduralFootstep;

	UFUNCTION(BlueprintPure, Category = "Procedural Animation")
	FIP1ProceduralAnimationState GetProceduralAnimationState() const { return State; }

	void UpdateProceduralAnimation(float DeltaTime);
	
	void HandleJumped();
	
	void HandleLanded(float ImpactVelocity);
	
	void ResetProceduralAnimation();
	
	float GetCameraDip() const;

private:
	friend class FIP1ProceduralTest;
	bool ShouldUpdateProceduralAnimation() const;
	
	void UpdateCrouchAnimation(float DeltaTime, bool bCrouching);
	void UpdateStanceDip(float DeltaTime, EIP1Stance Stance, const FTransform& MeshToRig);
	
	void UpdateWalkingAnimation(float DeltaTime, float SpeedAlpha);
	void UpdateSprintAnimation(const FTransform& MeshToRig);
	
	void UpdateLocationLag(float DeltaTime, FVector LocalVelocity, float JumpSpeed);
	
	void UpdateDipAnimation(float DeltaTime);
	
	void PlayDip(float Speed, float Strength);
	
	float Attenuate(float Multiplier) const;

	FIP1ProceduralAnimationState State;
	
	FVector Lag = FVector::ZeroVector;
	
	float ADS = 0;
	float CrouchTime = 0;
	float CrouchElapsed = 0;
	TOptional<EIP1Stance> PreviousStance;
	bool bLoweringDip = false;
	float StanceDipTime = 1;
	FRotator StanceDipStart = FRotator::ZeroRotator;
	FRotator StanceDip = FRotator::ZeroRotator;
	double Phase = 0;
	float SprintProgress = 0;
	float DipTime = 1;
	float DipRate = 0;
	float DipStrength = 0;
	float DipStart = 0;
	float RawDip = 0;
};
