#pragma once

#include "CoreMinimal.h"
#include "IP1WeaponTypes.generated.h"

// Aiming is independent: a weapon may be aimed while recovering from a shot.
UENUM(BlueprintType)
enum class EIP1WeaponState : uint8
{
	Ready,
	FireCooldown,
	Reloading,
	Cycling
};

UENUM(BlueprintType)
enum class EIP1FireMode : uint8
{
	Semiautomatic,
	Automatic
};

UENUM(BlueprintType)
enum class EIP1AimMode : uint8
{
	None,
	ADS,
	SteadyAim
};

UENUM(BlueprintType)
enum class EIP1BreathState : uint8 { Ready, Holding, Recovering };

USTRUCT(BlueprintType)
struct FIP1BreathSettings
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	float HoldDuration = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	float SettleDuration = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	float RecoveryDuration = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	float HoldSwayMultiplier = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	float RecoverySwayMultiplier = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	FVector InhaleTranslation = FVector(-0.3, 0, 0.5);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	FRotator InhaleRotation = FRotator(0.2, 0, 0);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	FVector ExhaleTranslation = FVector(0, 0.3, -1.0);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Breath")
	FRotator ExhaleRotation = FRotator(-0.4, 0, 0.5);
};

USTRUCT()
struct FIP1BreathPhase
{
	GENERATED_BODY()
	UPROPERTY()
	EIP1BreathState State = EIP1BreathState::Ready;
	UPROPERTY()
	double Start = 0;
	UPROPERTY()
	double End = 0;
	UPROPERTY()
	float Intensity = 0;
	UPROPERTY()
	float InitialSway = 1;
	UPROPERTY()
	float InitialPose = 0;
};

/** Local ADS presentation and look sensitivity tuning. */
USTRUCT(BlueprintType)
struct FIP1WeaponADSSettings
{
	GENERATED_BODY()

	/** Weapon mesh socket near the rear sight, with +X along the sight line, +Y right, and +Z up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight Alignment")
	FName SightSocketName = TEXT("ADSSight");

	/** Distance from the camera eye to the target sight origin along camera-local +X, before offsets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight Alignment", meta = (ClampMin = "0", ClampMax = "100", Units = "cm"))
	float EyeDistance = 15.0f;

	/** Added to the target sight origin in camera-local axes (+X forward, +Y right, +Z up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight Alignment", meta = (ClampMin = "-50", ClampMax = "50", Units = "cm"))
	FVector SightLocationOffset = FVector::ZeroVector;

	/** Rotation of the target sight frame relative to the camera's orientation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight Alignment", meta = (ClampMin = "-180", ClampMax = "180", Units = "deg"))
	FRotator SightRotationOffset = FRotator::ZeroRotator;

	/** Time to travel the full range from hip fire to ADS. Zero snaps immediately. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0", ClampMax = "5", Units = "s"))
	float AimInDuration = 0.25f;

	/** Secondary travel along the sight line as the arms settle after ADS entry or exit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0", ClampMax = "3", Units = "cm"))
	float FollowThroughDistance = 0.8f;

	/** Strength of the damped bank around the first-person sight line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0", ClampMax = "35", Units = "deg"))
	float FollowThroughRoll = 18.f;

	/** Late left bank and smaller right rebound around the trigger hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0", ClampMax = "15", Units = "deg"))
	float IdleSettleRoll = 6.f;

	/** Extra travel toward the camera as the rifle reaches idle after ADS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0", ClampMax = "3", Units = "cm"))
	float IdleSettlePullback = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0.5", ClampMax = "0.95"))
	float ADSSpringDampingRatio = 0.72f;

	/** Higher values give heavier weapons a slower response. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0.5", ClampMax = "2"))
	float ADSInertia = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0", ClampMax = "5", Units = "deg"))
	float FollowThroughPitch = 1.2f;

	/** Time to travel the full range from ADS to hip fire. Zero snaps immediately. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ClampMin = "0", ClampMax = "5", Units = "s"))
	float AimOutDuration = 0.25f;

	/** Full ADS look scale relative to hip look sensitivity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sensitivity", meta = (ClampMin = "0.05", ClampMax = "4"))
	float ADSLookSensitivityMultiplier = 1.0f;

	/** Full steady-aim look scale relative to hip look sensitivity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sensitivity", meta = (ClampMin = "0.05", ClampMax = "4"))
	float SteadyAimLookSensitivityMultiplier = 1.0f;
};

/** Compact, server-resolved shot geometry for Blueprint feedback and debugging. */
USTRUCT(BlueprintType)
struct FIP1ShotResolution
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Weapon|Firing")
	FVector ShotStart = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Weapon|Firing")
	FVector Endpoint = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Weapon|Firing")
	FVector ImpactNormal = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Weapon|Firing")
	bool bBlockingHit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Weapon|Firing")
	bool bMuzzleObstructed = false;
};

USTRUCT(BlueprintType)
struct FIP1WeaponHandlingSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "15", Units = "deg"))
	float HipSpreadHalfAngle = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "15", Units = "deg"))
	float ADSSpreadHalfAngle = 0.15f;

	// Movement multipliers are reached at the configured gait speeds. At rest the multiplier is 1.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "4"))
	float WalkingSpreadMultiplier = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "4"))
	float RunningSpreadMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "4"))
	float StandingSpreadMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "4"))
	float CrouchingSpreadMultiplier = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "4"))
	float ProneSpreadMultiplier = 0.6f;

	// Exponential response rate in inverse seconds. Zero snaps to the target.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", ClampMax = "120"))
	float SpreadInterpolationSpeed = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "2", Units = "deg"))
	float SwayPitchAmplitude = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "2", Units = "deg"))
	float SwayYawAmplitude = 0.38f;

	// Frequencies are cycles per second. Zero disables oscillation on that axis.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "3", Units = "Hz"))
	float SwayPitchFrequency = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "3", Units = "Hz"))
	float SwayYawFrequency = 0.37f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "4"))
	float WalkingSwayMultiplier = 1.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "4"))
	float RunningSwayMultiplier = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "4"))
	float StandingSwayMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "4"))
	float CrouchingSwayMultiplier = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "4"))
	float ProneSwayMultiplier = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "1"))
	float SteadyAimSwayMultiplier = 0.3f;

	// Exponential amplitude response rate in inverse seconds. Zero snaps to the target.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sway", meta = (ClampMin = "0", ClampMax = "120"))
	float SwayTransitionSpeed = 10.0f;
};

USTRUCT(BlueprintType)
struct FIP1WeaponRecoilSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float PitchPerShot = 1.2f;

	// Signed yaw range in degrees. Minimum and maximum may both be on the same side.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FVector2D YawPerShot = FVector2D(-0.05, 0.05);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "4"))
	float ADSMultiplier = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "5", Units = "s"))
	float AimRecoveryDelay = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0.1", ClampMax = "120"))
	float AimRecoverySpeed = 15.0f;

	/** Fraction of the applied aim kick retained in control rotation after recovery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "1"))
	float RetainedCameraKickFraction = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float MaxAimOffset = 6.0f;

	/** Local sight axes (+X forward, +Y right, +Z up), or mesh axes if the sight is unavailable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (Units = "cm"))
	FVector VisualTranslationPerShot = FVector(-7.0, 1.75, 0.25);

	/** Rotation about the weapon origin, using the same axes as visual translation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FRotator VisualRotationPerShot = FRotator(7.0, 0.0, 0.75);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0.1", ClampMax = "120"))
	float VisualKickSpeed = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0.1", ClampMax = "120"))
	float VisualRecoverySpeed = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0", ClampMax = "100", Units = "cm"))
	float MaxVisualTranslation = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float MaxVisualRotation = 10.0f;

	/** Rotational shake in the first-person view. Set to zero to disable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake")
	FRotator CameraShakeAmplitude = FRotator(0.30, 0.10, 0.22);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake", meta = (ClampMin = "0", ClampMax = "1", Units = "s"))
	float CameraShakeDuration = 0.12f;
};
