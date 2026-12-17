#include "IP1ProceduralAnimationComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "IP1/Weapons/IP1WeaponComponent.h"

namespace
{
	float SafeValue(float Value, float Default, float Max = 1.f, float Min = 0.f)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Default;
	}

	float Sample(const UCurveFloat* Curve, float Time, float Fallback)
	{
		return IsValid(Curve) && Curve->FloatCurve.GetNumKeys() > 0
			? SafeValue(Curve->GetFloatValue(Time), Fallback) : Fallback;
	}

	float ReferenceSpeed(const FIP1ProceduralAnimationSettings& Settings)
	{
		return Settings.WalkReferenceSpeed >= 1.f ? SafeValue(Settings.WalkReferenceSpeed, 380, 2000) : 380.f;
	}

	float LandingIntensity(float Velocity, float JumpSpeed)
	{
		return FMath::IsFinite(JumpSpeed) && JumpSpeed > UE_SMALL_NUMBER
			? SafeValue(FMath::Abs(Velocity) / JumpSpeed, 0) : 0.f;
	}

	int32 ContactIndex(double UnwrappedPhase)
	{
		// Contacts at half and full cycles. Treat small frame integration errors as exact hits.
		return FMath::FloorToInt(UnwrappedPhase * 2 + 1.e-6);
	}
}

UIP1ProceduralAnimationComponent::UIP1ProceduralAnimationComponent()
{
	// Driven by the owning character between movement and Mesh1P evaluation.
	PrimaryComponentTick.bCanEverTick = false;
}

bool UIP1ProceduralAnimationComponent::ShouldUpdateProceduralAnimation() const
{
	const AIP1Character* Character = Cast<AIP1Character>(GetOwner());
	return Settings.bEnableProceduralAnimation && IsValid(Character) && Character->IsLocallyControlled()
		&& Character->IsPlayerControlled() && Character->GetNetMode() != NM_DedicatedServer
		&& Character->IsInfantryGameplayEnabled() && IsValid(Character->GetIP1CharacterMovement());
}

void UIP1ProceduralAnimationComponent::ResetProceduralAnimation()
{
	State = {};
	Lag = FVector::ZeroVector;
	Phase = 0;
	SprintProgress = 0;
	PreviousStance.Reset();
	StanceDipTime = 1;
	StanceDipStart = StanceDip = FRotator::ZeroRotator;
	ADS = CrouchTime = CrouchElapsed = DipRate = DipStrength = DipStart = RawDip = 0;
	DipTime = 1;
}

float UIP1ProceduralAnimationComponent::Attenuate(float Multiplier) const
{
	return FMath::Lerp(1.f, SafeValue(Multiplier, 0), ADS);
}

void UIP1ProceduralAnimationComponent::UpdateProceduralAnimation(float DeltaTime)
{
	if (!ShouldUpdateProceduralAnimation() || !FMath::IsFinite(DeltaTime) || DeltaTime < 0)
	{
		ResetProceduralAnimation();
		return;
	}

	const AIP1Character* Character = CastChecked<AIP1Character>(GetOwner());
	const auto* Movement = Character->GetIP1CharacterMovement();
	const auto* Weapon = Character->GetAimWeapon();
	ADS = IsValid(Weapon) ? SafeValue(Weapon->GetADSAlpha(), 0) : 0;
	const FVector Velocity = Character->GetVelocity();
	const FVector Local = Velocity.ContainsNaN() ? FVector::ZeroVector : Character->GetActorQuat().UnrotateVector(Velocity);
	const float Speed = Movement->IsMovingOnGround() ? SafeValue(Local.Size2D() / ReferenceSpeed(Settings), 0) : 0;
	UpdateCrouchAnimation(DeltaTime, Movement->IsCrouchingStance());
	UpdateLocationLag(DeltaTime, Local, Movement->JumpZVelocity);
	const bool bSprint = Movement->IsSprinting() && Speed > 0 && Local.X > 0 && IsValid(Character->Mesh1P);
	const float Duration = bSprint ? SafeValue(Settings.SprintEnterDuration, .32f, 2, .05f)
		: SafeValue(Settings.SprintExitDuration, .24f, 2, .05f);
	SprintProgress = FMath::FInterpConstantTo(SprintProgress, bSprint ? 1.f : 0.f, DeltaTime, 1.f / Duration);
	State.SprintAlpha = FMath::SmoothStep(0.f, 1.f, SprintProgress) * (1.f - ADS);
	UpdateWalkingAnimation(DeltaTime, Speed);
	if (IsValid(Character->Mesh1P))
	{
		const FTransform MeshToRig = Character->Mesh1P->GetRelativeTransform();
		UpdateSprintAnimation(MeshToRig);
		// The root sits below the camera. P - R(P) keeps the chosen pivot stationary.
		// Idle frames already decay the compensated walking transform toward identity.
		if (Speed > 0)
		{
			const FVector Pivot = Settings.WalkPivot.ContainsNaN() ? FVector(50, 0, -10)
				: Settings.WalkPivot.GetClampedToMaxSize(150);
			const FVector WalkPivot = MeshToRig.InverseTransformPosition(Pivot);
			State.WalkAnimPos += WalkPivot - State.WalkAnimRot.RotateVector(WalkPivot);
		}
		const FVector CameraPivot = MeshToRig.InverseTransformPosition(FVector::ZeroVector);
		State.DirectionalTranslation += CameraPivot - State.DirectionalRotation.RotateVector(CameraPivot);
		UpdateStanceDip(DeltaTime, Movement->GetCurrentStance(), MeshToRig);
	}
	UpdateDipAnimation(DeltaTime);
}

void UIP1ProceduralAnimationComponent::UpdateCrouchAnimation(float DeltaTime, bool bCrouching)
{
	// Fade the additive pose back to neutral over the remainder of the lowering dip.
	const float Duration = SafeValue(Settings.CrouchDipDuration, .54f, 2, .05f);
	const float Attack = SafeValue(Settings.CrouchTransitionDuration, .2f, Duration * .5f, .001f);
	if (bCrouching)
	{
		CrouchElapsed = FMath::Min(Duration, CrouchElapsed + DeltaTime);
		const float Release = (Duration - CrouchElapsed) / (Duration - Attack);
		CrouchTime = FMath::Min(CrouchTime + DeltaTime / Attack, FMath::Min(1.f, Release));
	}
	else
	{
		CrouchElapsed = 0;
		CrouchTime = FMath::Max(0.f, CrouchTime - DeltaTime / Attack);
	}
	State.CrouchAlpha = CrouchTime == 0 ? 0.f : Sample(Settings.CrouchCurve, CrouchTime, FMath::SmoothStep(0.f, 1.f, CrouchTime))
		* Attenuate(Settings.CrouchADSMultiplier);
}

void UIP1ProceduralAnimationComponent::UpdateStanceDip(float DeltaTime, EIP1Stance Stance, const FTransform& MeshToRig)
{
	// Trigger on a physical transition. A queued stand under a ceiling has no impulse.
	if (PreviousStance.IsSet() && PreviousStance.GetValue() != Stance
		&& Stance != EIP1Stance::Prone && PreviousStance.GetValue() != EIP1Stance::Prone)
	{
		bLoweringDip = Stance == EIP1Stance::Crouching;
		StanceDipStart = StanceDip;
		StanceDipTime = 0;
	}
	PreviousStance = Stance;
	if (StanceDipTime >= 1)
	{
		StanceDip = FRotator::ZeroRotator;
		return;
	}

	const float Duration = bLoweringDip ? SafeValue(Settings.CrouchDipDuration, .54f, 2, .05f)
		: SafeValue(Settings.StandDipDuration, .42f, 2, .05f);
	StanceDipTime = FMath::Min(1.f, StanceDipTime + DeltaTime / Duration);
	const float PeakTime = bLoweringDip ? .32f : .28f;
	const FRotator Target = bLoweringDip ? Settings.CrouchDipRotation : Settings.StandDipRotation;
	const FRotator Peak = Target.ContainsNaN() ? FRotator::ZeroRotator :
		FRotator(FMath::Clamp(Target.Pitch, -20., 20.), FMath::Clamp(Target.Yaw, -20., 20.),
			FMath::Clamp(Target.Roll, -20., 20.));
	StanceDip = StanceDipTime < PeakTime
		? FMath::Lerp(StanceDipStart, Peak, FMath::SmoothStep(0.f, PeakTime, StanceDipTime))
		: Peak * (1.f - FMath::SmoothStep(PeakTime, 1.f, StanceDipTime));

	// Rotate the shared arms and grip around a point forward of the camera. Compensate
	// for the low mesh origin before passing the offset to the existing additive control.
	const FVector Pivot = Settings.StanceDipPivot.ContainsNaN() ? FVector(58, 0, -6)
		: Settings.StanceDipPivot.GetClampedToMaxSize(150);
	const FVector LocalPivot = MeshToRig.InverseTransformPosition(Pivot);
	const FQuat Rotation = (StanceDip * Attenuate(Settings.CrouchADSMultiplier)).Quaternion();
	State.DirectionalTranslation += LocalPivot - Rotation.RotateVector(LocalPivot);
	State.DirectionalRotation = (Rotation * State.DirectionalRotation.Quaternion()).Rotator();
}

void UIP1ProceduralAnimationComponent::UpdateSprintAnimation(const FTransform& MeshToRig)
{
	State.SprintTranslation = FVector::ZeroVector;
	State.SprintRotation = FRotator::ZeroRotator;
	if (State.SprintAlpha <= 0)
	{
		return;
	}

	// One cross-body sweep and two vertical beats per stride. Blend before pivot
	// compensation so even partial rotations keep both hands on the same arc.
	const double Angle = UE_TWO_PI * Phase;
	const double Side = -FMath::Cos(Angle);
	// The rear hand reverses first. Lift at the ends of the sweep and dip through center.
	const double HandSide = -FMath::Cos(Angle + UE_TWO_PI * SafeValue(Settings.SprintSwingLead, .125f, .25f));
	const double Bob = FMath::Cos(2 * Angle);
	const double Roll = FMath::Sin(Angle);
	const FVector Offset = Settings.SprintOffset + Settings.SprintSwing * FVector(Roll, HandSide, Bob);
	const FRotator& Swing = Settings.SprintSwingRotation;
	const FRotator Pose = Settings.SprintPose + FRotator(Swing.Pitch * Bob, Swing.Yaw * Side, Swing.Roll * Roll);
	if (Offset.ContainsNaN() || Pose.ContainsNaN() || Settings.SprintPivot.ContainsNaN())
	{
		return;
	}
	const FVector Pivot = MeshToRig.InverseTransformPosition(Settings.SprintPivot.GetClampedToMaxSize(100));
	State.SprintRotation = Pose.GetNormalized() * State.SprintAlpha;
	State.SprintTranslation = Offset.GetClampedToMaxSize(40) * State.SprintAlpha
		+ Pivot - State.SprintRotation.RotateVector(Pivot);
}

void UIP1ProceduralAnimationComponent::UpdateWalkingAnimation(float DeltaTime, float SpeedAlpha)
{
	// Blend the weight once, in the skeletal control. Cadence always uses raw speed.
	State.WalkAnimAlpha = SpeedAlpha * (1.f - State.SprintAlpha);
	if (SpeedAlpha == 0)
	{
		// Settle the held pose while the AnimGraph fades its influence. Freeze the clock
		// so a stop or airborne frame cannot advance a foot contact.
		const float Blend = SafeValue(Settings.WalkBlendSpeed, 5, 100);
		const float Retain = Blend > 0 ? FMath::Exp(-DeltaTime * Blend) : 0;
		State.WalkAnimPos *= Retain;
		State.WalkAnimRot *= Retain;
		return;
	}
	const float Rate = FMath::Lerp(SafeValue(Settings.WalkMaximumPlayRate, 1.06f, 10),
		SafeValue(Settings.SprintPlayRate, 1.55f, 5), State.SprintAlpha);
	const double End = Phase + double(DeltaTime) * FMath::Sqrt(SpeedAlpha) * Rate;
	// Bound delegate work on pathological time jumps without losing the current phase.
	const int32 First = ContactIndex(Phase) + 1;
	const int32 Last = ContactIndex(FMath::Min(End, Phase + 100.0));
	Phase = End - FMath::FloorToDouble(End);

	const float Lateral = 2 * Sample(Settings.WalkLeftRightCurve, Phase, .5f - .5f * FMath::Cos(UE_TWO_PI * Phase)) - 1;
	const float Z = Sample(Settings.WalkUpDownCurve, Phase, .5f - .5f * FMath::Cos(2 * UE_TWO_PI * Phase));
	const float R = Sample(Settings.WalkRollCurve, Phase, .5f - .5f * FMath::Cos(UE_TWO_PI * (Phase - .15)));
	const float Low = SafeValue(Settings.WalkVerticalMinimum, -.55f, 10, -10);
	const float High = SafeValue(Settings.WalkVerticalMaximum, .4f, 10, -10);
	State.WalkAnimPos = FVector(0, Lateral * SafeValue(Settings.WalkHorizontalAmplitude, .65f, 10),
		FMath::Lerp(Low, High, Z)) * Attenuate(Settings.WalkingADSMultiplier);
	State.WalkAnimRot = FRotator(0, -Lateral * SafeValue(Settings.WalkYawAmplitude, 1.2f, 10),
		(1 - 2 * R) * SafeValue(Settings.WalkRotationAmplitude, .75f, 30)) * Attenuate(Settings.RotationADSMultiplier);

	for (int32 Marker = First; Marker <= Last && ShouldUpdateProceduralAnimation(); ++Marker)
	{
		OnProceduralFootstep.Broadcast((Marker & 1) != 0);
	}
}

void UIP1ProceduralAnimationComponent::UpdateLocationLag(float DeltaTime, FVector LocalVelocity, float JumpSpeed)
{
	const float Speed = ReferenceSpeed(Settings);
	FVector Target(-LocalVelocity.X / Speed, LocalVelocity.Y / Speed, 0);
	if (FMath::IsFinite(JumpSpeed) && JumpSpeed > UE_SMALL_NUMBER)
	{
		Target.Z = -LocalVelocity.Z / JumpSpeed;
	}
	const float Limit = SafeValue(Settings.LocationLagMaxDistance, 4, 50);
	Target *= SafeValue(Settings.LocationLagStrength, 2, 20);
	Target = Target.ContainsNaN() ? FVector::ZeroVector : Target.GetClampedToMaxSize(Limit);
	Lag = FMath::VInterpTo(Lag, Target, DeltaTime, SafeValue(Settings.LocationLagInterpSpeed, 10, 100)).GetClampedToMaxSize(Limit);
	State.LocationLagPos = Lag * Attenuate(Settings.LocationLagADSMultiplier);
	State.DirectionalTranslation = FVector(0, 0, State.LocationLagPos.X * SafeValue(Settings.DirectionalLagTranslationMultiplier, .5f, 10, -10));
	State.LocationLagPos.X *= SafeValue(Settings.ForwardLagMultiplier, .15f);
	State.DirectionalRotation = FRotator(State.LocationLagPos.X * SafeValue(Settings.DirectionalLagRotationMultiplier, 2, 10, -10), 0, 0);
}

void UIP1ProceduralAnimationComponent::HandleJumped()
{
	if (ShouldUpdateProceduralAnimation())
	{
		PlayDip(Settings.JumpDipPlayRate, Settings.JumpDipStrength);
	}
}

void UIP1ProceduralAnimationComponent::HandleLanded(float ImpactVelocity)
{
	if (ShouldUpdateProceduralAnimation())
	{
		const auto* Movement = CastChecked<AIP1Character>(GetOwner())->GetIP1CharacterMovement();
		PlayDip(Settings.LandingDipPlayRate, LandingIntensity(ImpactVelocity, Movement->JumpZVelocity));
	}
}

void UIP1ProceduralAnimationComponent::PlayDip(float Speed, float Strength)
{
	DipStart = RawDip;
	DipTime = 0;
	DipRate = SafeValue(Speed, 3, 30, .01f);
	DipStrength = SafeValue(Strength, 0);
}

void UIP1ProceduralAnimationComponent::UpdateDipAnimation(float DeltaTime)
{
	DipTime = FMath::Min(1.f, DipTime + DeltaTime * DipRate);
	const float Fallback = DipTime < .2f ? FMath::SmoothStep(0.f, .2f, DipTime) : 1.f - FMath::SmoothStep(.2f, 1.f, DipTime);
	RawDip = DipTime >= 1 ? 0 : FMath::Max(DipStart * (1 - FMath::SmoothStep(0.f, .2f, DipTime)),
		DipStrength * Sample(Settings.DipCurve, DipTime, Fallback));
	State.DipAlpha = RawDip * Attenuate(Settings.DipADSMultiplier);
	State.DipTranslation = FVector(0, 0, -SafeValue(Settings.MaximumDipDistance, 10, 50));
}

float UIP1ProceduralAnimationComponent::GetCameraDip() const
{
	return Settings.bEnableCameraDip ? -State.DipAlpha * SafeValue(Settings.CameraDipStrength, 2, 20) : 0;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1ProceduralTest, "IP1.Animation.Procedural.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1ProceduralTest::RunTest(const FString&)
{
	auto* Component = NewObject<UIP1ProceduralAnimationComponent>();
	auto& C = *Component;
	C.Settings.WalkReferenceSpeed = 0;
	TestEqual(TEXT("Invalid reference"), ReferenceSpeed(C.Settings), 380.f);
	TestEqual(TEXT("Exact half step"), ContactIndex(.5) - ContactIndex(.49), 1);
	TestEqual(TEXT("Multi-cycle hitch"), ContactIndex(2.6) - ContactIndex(.8), 4);
	TestEqual(TEXT("Wrapped contact"), ContactIndex(1.1) - ContactIndex(.9), 1);
	for (int32 FPS : {30, 60, 120})
	{
		C.ResetProceduralAnimation();
		for (int32 Frame = 0; Frame < FPS; ++Frame)
		{
			C.UpdateWalkingAnimation(1.f / FPS, 1);
		}
		TestTrue(TEXT("Wrapped phase"), FMath::IsNearlyEqual(C.Phase, .06, .00001));
		const double Before = C.Phase;
		C.UpdateWalkingAnimation(1, 0);
		TestEqual(TEXT("Stationary phase"), C.Phase, Before);
		auto Step = [&](EIP1Stance Stance, float Delta)
		{
			C.UpdateLocationLag(Delta, FVector::ZeroVector, 400);
			C.UpdateStanceDip(Delta, Stance, FTransform::Identity);
		};
		Step(EIP1Stance::Standing, 0);
		for (int32 Frame = 0; Frame < FPS; ++Frame)
		{
			C.UpdateCrouchAnimation(1.f / FPS, true);
		}
		TestEqual(TEXT("Held crouch clears the pose offset"), C.State.CrouchAlpha, 0.f);
		C.UpdateCrouchAnimation(.1f, false);
		TestEqual(TEXT("Standing does not replay the lowering offset"), C.State.CrouchAlpha, 0.f);
		for (int32 Frame = 0; Frame < FPS / 6; ++Frame)
		{
			Step(EIP1Stance::Crouching, 1.f / FPS);
		}
		const FRotator Sweep = C.State.DirectionalRotation;
		TestTrue(TEXT("Right sweep near peak at 167 ms"), Sweep.Yaw < -7.8);
		Step(EIP1Stance::Standing, 0);
		TestTrue(TEXT("Reversal starts at current pose"), Sweep.Equals(C.State.DirectionalRotation, .001));
		Step(EIP1Stance::Standing, .12f);
		TestTrue(TEXT("Stand dip peaks sooner"), C.State.DirectionalRotation.Pitch > 4.9);
		C.ADS = 1;
		Step(EIP1Stance::Standing, .01f);
		TestTrue(TEXT("Full ADS suppresses stance dip"), C.State.DirectionalTranslation.IsNearlyZero()
			&& C.State.DirectionalRotation.IsNearlyZero());
		C.ADS = 0;
		Step(EIP1Stance::Standing, .31f);
		TestTrue(TEXT("Stand dip recovers"), C.State.DirectionalRotation.IsNearlyZero());
	}
	C.UpdateCrouchAnimation(.1f, true);
	TestEqual(TEXT("Half crouched"), C.State.CrouchAlpha, .5f);
	C.UpdateCrouchAnimation(.1f, false);
	TestEqual(TEXT("Reversed"), C.State.CrouchAlpha, 0.f);
	C.PlayDip(5, 1);
	C.UpdateDipAnimation(.04f);
	TestTrue(TEXT("Peak"), C.State.DipAlpha > .99f);
	C.PlayDip(3, .5f);
	C.UpdateDipAnimation(1);
	TestEqual(TEXT("Recovery"), C.State.DipAlpha, 0.f);
	TestEqual(TEXT("Light landing"), LandingIntensity(-200, 400), .5f);
	TestEqual(TEXT("Zero jump speed"), LandingIntensity(-200, 0), 0.f);
	C.UpdateLocationLag(1, FVector(5000, 5000, 0), 0);
	TestTrue(TEXT("Bounded lag"), C.State.LocationLagPos.Size() <= 4.0001);
	C.ADS = 1;
	C.UpdateLocationLag(1, FVector(380, 0, 0), 0);
	TestTrue(TEXT("ADS applied once"), FMath::IsNearlyEqual(C.State.LocationLagPos.X, -.06, .0001));
	C.ResetProceduralAnimation();
	TestTrue(TEXT("Reset"), C.State.LocationLagPos.IsZero() && C.Phase == 0);
	return true;
}
#endif
