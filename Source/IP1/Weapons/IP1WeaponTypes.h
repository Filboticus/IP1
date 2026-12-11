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
	float PitchPerShot = 0.9f;

	// Signed yaw range in degrees. Minimum and maximum may both be on the same side.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FVector2D YawPerShot = FVector2D(-0.25, 0.25);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "4"))
	float ADSMultiplier = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "5", Units = "s"))
	float AimRecoveryDelay = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0.1", ClampMax = "120"))
	float AimRecoverySpeed = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float MaxAimOffset = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (Units = "cm"))
	FVector VisualTranslationPerShot = FVector(-2.0, 0.0, 0.5);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FRotator VisualRotationPerShot = FRotator(3.0, 0.0, 0.4);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0.1", ClampMax = "120"))
	float VisualKickSpeed = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0.1", ClampMax = "120"))
	float VisualRecoverySpeed = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0", ClampMax = "100", Units = "cm"))
	float MaxVisualTranslation = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float MaxVisualRotation = 8.0f;
};
