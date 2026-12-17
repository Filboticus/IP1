#pragma once

#include "CoreMinimal.h"
#include "IP1ProceduralAnimationTypes.generated.h"

class UCurveFloat;

USTRUCT(BlueprintType)
struct IP1_API FIP1ProceduralAnimationState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	float CrouchAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	float DipAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	float WalkAnimAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FVector WalkAnimPos = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FRotator WalkAnimRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	float SprintAlpha = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FVector SprintTranslation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FRotator SprintRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FVector LocationLagPos = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FVector DirectionalTranslation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FRotator DirectionalRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Procedural Animation")
	FVector DipTranslation = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct IP1_API FIP1ProceduralAnimationSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crouch", meta = (ClampMin = "0", ClampMax = "2", UIMin = "0", UIMax = "2"))
	float CrouchTransitionDuration = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crouch")
	TObjectPtr<UCurveFloat> CrouchCurve = nullptr;

	/** Pitch drops the rear of the rig. Negative yaw sweeps it to the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crouch")
	FRotator CrouchDipRotation = FRotator(3, -8, 0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crouch")
	FRotator StandDipRotation = FRotator(3.5, -1.5, 0); 

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crouch", meta = (ClampMin = "0.05", ClampMax = "2", Units = "s"))
	float CrouchDipDuration = .54f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crouch", meta = (ClampMin = "0.05", ClampMax = "2", Units = "s"))
	float StandDipDuration = .42f;

	/** Pivot in camera-relative centimeters at the authored hip pose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crouch")
	FVector StanceDipPivot = FVector(58, 0, -6);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking")
	TObjectPtr<UCurveFloat> WalkLeftRightCurve = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking")
	TObjectPtr<UCurveFloat> WalkUpDownCurve = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking")
	TObjectPtr<UCurveFloat> WalkRollCurve = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "0", ClampMax = "10", UIMin = "0", UIMax = "10"))
	float WalkHorizontalAmplitude = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "-10", ClampMax = "10", UIMin = "-10", UIMax = "10"))
	float WalkVerticalMinimum = -0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "-10", ClampMax = "10", UIMin = "-10", UIMax = "10"))
	float WalkVerticalMaximum = 0.40f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "0", ClampMax = "30", UIMin = "0", UIMax = "30"))
	float WalkRotationAmplitude = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "0", ClampMax = "10"))
	float WalkYawAmplitude = 1.20f;

	/** Rotation center in the camera-relative hip frame, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking")
	FVector WalkPivot = FVector(50, 0, -10);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "0", ClampMax = "10", UIMin = "0", UIMax = "10"))
	float WalkMaximumPlayRate = 1.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "1", ClampMax = "2000", UIMin = "1", UIMax = "2000"))
	float WalkReferenceSpeed = 380.00f;

	/** Camera-relative point near the rear hand, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint")
	FVector SprintPivot = FVector(18, 8, -12);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint")
	FVector SprintOffset = FVector(6.25, 1, -3);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint")
	FRotator SprintPose = FRotator(-3, -45, -10);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint")
	FVector SprintSwing = FVector(0, 4.5, 1.6);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint")
	FRotator SprintSwingRotation = FRotator(1.5, 8, 4);

	/** Fraction of a stride by which the rear hand leads the turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0", ClampMax = "0.25"))
	float SprintSwingLead = .125f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0.05", ClampMax = "2"))
	float SprintEnterDuration = .32f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0.05", ClampMax = "2"))
	float SprintExitDuration = .24f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0", ClampMax = "5"))
	float SprintPlayRate = 1.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Walking", meta = (ClampMin = "0", ClampMax = "100", UIMin = "0", UIMax = "100"))
	float WalkBlendSpeed = 5.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag", meta = (ClampMin = "0", ClampMax = "20", UIMin = "0", UIMax = "20"))
	float LocationLagStrength = 2.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag", meta = (ClampMin = "0", ClampMax = "1"))
	float ForwardLagMultiplier = .15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag", meta = (ClampMin = "0", ClampMax = "50", UIMin = "0", UIMax = "50"))
	float LocationLagMaxDistance = 4.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag", meta = (ClampMin = "0", ClampMax = "100", UIMin = "0", UIMax = "100"))
	float LocationLagInterpSpeed = 10.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag", meta = (ClampMin = "-10", ClampMax = "10", UIMin = "-10", UIMax = "10"))
	float DirectionalLagTranslationMultiplier = 0.50f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag", meta = (ClampMin = "-10", ClampMax = "10", UIMin = "-10", UIMax = "10"))
	float DirectionalLagRotationMultiplier = 2.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dip")
	TObjectPtr<UCurveFloat> DipCurve = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dip", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float JumpDipStrength = 1.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dip", meta = (ClampMin = ".01", ClampMax = "30", UIMin = ".01", UIMax = "30"))
	float JumpDipPlayRate = 5.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dip", meta = (ClampMin = ".01", ClampMax = "30", UIMin = ".01", UIMax = "30"))
	float LandingDipPlayRate = 3.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dip", meta = (ClampMin = "0", ClampMax = "50", UIMin = "0", UIMax = "50"))
	float MaximumDipDistance = 10.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dip")
	bool bEnableCameraDip = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dip", meta = (ClampMin = "0", ClampMax = "20", UIMin = "0", UIMax = "20"))
	float CameraDipStrength = 2.00f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	bool bEnableProceduralAnimation = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float WalkingADSMultiplier = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float RotationADSMultiplier = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float LocationLagADSMultiplier = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float DipADSMultiplier = 0.40f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float CrouchADSMultiplier = 0.00f;
};
