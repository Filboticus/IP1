#pragma once

#include "CoreMinimal.h"
#include "IP1MovementTypes.generated.h"

// ============================================================
// Infantry Stance
// ============================================================

// Infantry character posture.

UENUM(BlueprintType)
enum class EIP1Stance : uint8
{
	Standing    UMETA(DisplayName = "Standing"),
	Crouching   UMETA(DisplayName = "Crouching"),
	Prone       UMETA(DisplayName = "Prone")
};

// ============================================================
// Infantry Pace
// ============================================================

// Infantry character movement pace.

UENUM(BlueprintType)
enum class EIP1Pace : uint8
{
	Walking     UMETA(DisplayName = "Walking"),
	Running     UMETA(DisplayName = "Running"),
	Sprinting   UMETA(DisplayName = "Sprinting")
};

// ============================================================
// Infantry Lean
// ============================================================

UENUM(BlueprintType)
enum class EIP1Lean : uint8
{
	None    UMETA(DisplayName = "None"),
	Left    UMETA(DisplayName = "Left"),
	Right   UMETA(DisplayName = "Right")
};


// ============================================================
// Infantry Movement Settings
// ============================================================

// Infantry movement speeds

USTRUCT(BlueprintType)
struct FIP1MovementSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Jump")
	bool bEnableCoyoteTime = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Jump", meta = (ClampMin = "0", ClampMax = "0.35"))
	float CoyoteTimeDuration = .1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Jump", meta = (ClampMin = "0", ClampMax = "1"))
	float CoyoteTimeMinimumSpeedMultiplier = .25f;
	
	// --------------------------------------------------------
	// Movement Speeds
	// --------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float WalkSpeed = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float RunSpeed = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SprintSpeed = 550.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float CrouchSpeed = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float ProneSpeed = 85.0f;

	/** Maximum standing speed while aiming. Zero prevents movement input from adding speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float StandingADSSpeed = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float CrouchingADSSpeed = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Speed", meta = (ClampMin = "0.0", Units = "cm/s"))
	float ProneADSSpeed = 60.0f;
	
	// --------------------------------------------------------
	// Movement Dynamics
	// --------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Dynamics", meta = (ClampMin = "0.0"))
	float MaxAcceleration = 1000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Dynamics", meta = (ClampMin = "0.0"))
	float BrakingDeceleration = 1400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Dynamics", meta = (ClampMin = "0.0"))
	float GroundFriction = 8.0f;
	
	// --------------------------------------------------------
	// Stance Collision
	// --------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Stance", meta = (ClampMin = "0.0", Units = "cm"))
	float StandingCapsuleHalfHeight = 88.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Stance", meta = (ClampMin = "0.0", Units = "cm"))
	float CrouchingCapsuleHalfHeight = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Stance", meta = (ClampMin = "0.0", Units = "cm"))
	float ProneCapsuleHalfHeight = 42.0f;
	
	// --------------------------------------------------------
	// Sprinting Settings
	// --------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Sprinting", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SprintForwardDotThreshold = 0.5f;
	
	// ============================================================
	// Leaning
	// ============================================================

	/** First-person camera roll at full lean. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Leaning", meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "deg"))
	float MaxLeanAngle = 12.0f;

	/** Additional first-person arms and weapon roll relative to the view at full lean. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Leaning", meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "deg"))
	float MaxLeanWeaponRoll = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Leaning", meta = (ClampMin = "0.0"))
	float MaxLeanDistance = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Leaning", meta = (ClampMin = "0.1"))
	float LeanInterpSpeed = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Leaning", meta = (ClampMin = "0.1"))
	float LeanReturnInterpSpeed = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Leaning", meta = (ClampMin = "0.0"))
	float LeanMovementSpeed = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Leaning", meta = (ClampMin = "1.0"))
	float LeanCollisionRadius = 12.0f;
	
	
};




