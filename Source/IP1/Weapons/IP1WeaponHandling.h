#pragma once

#include "IP1/Character/Movement/IP1MovementTypes.h"
#include "IP1WeaponTypes.h"

namespace IP1WeaponHandling
{
	inline constexpr double MaxSpread = 15.0;
	inline constexpr double MaxSway = 2.0;

	inline double Bounded(double Value, double Max)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.0, Max) : 0.0;
	}

	inline double StanceMultiplier(EIP1Stance Stance, double Standing, double Crouching, double Prone)
	{
		return Bounded(Stance == EIP1Stance::Prone ? Prone : Stance == EIP1Stance::Crouching ? Crouching : Standing, 4.0);
	}

	inline double MovementMultiplier(EIP1Stance Stance, const FIP1MovementSettings& Movement, double Speed,
		double Walking, double Running)
	{
		Walking = Bounded(Walking, 4.0);
		Running = Bounded(Running, 4.0);
		const double WalkSpeed = Stance == EIP1Stance::Prone ? Movement.ProneSpeed
			: Stance == EIP1Stance::Crouching ? Movement.CrouchSpeed : Movement.WalkSpeed;
		const auto Normalize = [](double Value, double Range)
		{
			return FMath::IsFinite(Range) && Range > 0.0 ? Bounded(Value / Range, 1.0) : 0.0;
		};
		// Use authored gait speeds, including the stance cap. Lean contributes only through actual speed.
		if (Stance == EIP1Stance::Standing && WalkSpeed > 0.0 && Speed > WalkSpeed && Movement.RunSpeed > WalkSpeed)
		{
			return FMath::Lerp(Walking, Running, Normalize(Speed - WalkSpeed, Movement.RunSpeed - WalkSpeed));
		}
		return FMath::Lerp(1.0, Walking, Normalize(Speed, WalkSpeed));
	}

	struct FTransition
	{
		double Start = 0.0;
		double Target = 0.0;
		double StartTime = 0.0;

		double Get(double Now, double Response) const
		{
			const double Exponent = Response * FMath::Max(0.0, Now - StartTime);
			return Start == Target || Response <= 0.0 || Exponent >= 24.0
				? Target : Target + (Start - Target) * FMath::Exp(-Exponent);
		}

		void Retarget(double NewTarget, double Now, double Response)
		{
			if (Target != NewTarget)
			{
				Start = Get(Now, Response);
				Target = NewTarget;
				StartTime = Now;
			}
		}
	};

	inline FVector2D SwayAmplitude(const FIP1WeaponHandlingSettings& Settings)
	{
		return FVector2D(Bounded(Settings.SwayPitchAmplitude, MaxSway), Bounded(Settings.SwayYawAmplitude, MaxSway));
	}

	inline double SwayTargetScale(const FIP1WeaponHandlingSettings& Settings, double MovementAndStance, bool bSteadyAim)
	{
		const double BaseAmplitude = SwayAmplitude(Settings).Size();
		const double Scale = BaseAmplitude > 0.0 ? FMath::Min(MovementAndStance, MaxSway / BaseAmplitude) : 0.0;
		return bSteadyAim ? Scale * Bounded(Settings.SteadyAimSwayMultiplier, 1.0) : Scale;
	}

	inline FRotator SampleSway(const FIP1WeaponHandlingSettings& Settings, double Scale, double ServerTime)
	{
		FVector2D Amplitude = SwayAmplitude(Settings) * Scale;
		const double Magnitude = Amplitude.Size();
		if (Magnitude > MaxSway)
		{
			Amplitude *= MaxSway / Magnitude;
		}
		const double Pitch = Amplitude.X * FMath::Sin(2.0 * UE_DOUBLE_PI * Bounded(Settings.SwayPitchFrequency, 3.0) * ServerTime);
		const double Yaw = Amplitude.Y * FMath::Sin(2.0 * UE_DOUBLE_PI * Bounded(Settings.SwayYawFrequency, 3.0) * ServerTime);
		return FRotator(Pitch, Yaw, 0.0);
	}

	inline FQuat ComposeSway(const FQuat& BaseAim, const FRotator& Sway)
	{
		if (Sway.IsZero())
		{
			return BaseAim;
		}
		const FVector Forward = BaseAim.GetForwardVector();
		// The fire RPC carries forward only. Use its roll-free basis and preserve authored camera roll.
		const FVector Swayed = (Forward.Rotation().Quaternion() * Sway.Quaternion()).GetForwardVector();
		return FQuat::FindBetweenNormals(Forward, Swayed) * BaseAim;
	}

	inline FVector SampleCone(const FVector& UnitAim, double HalfAngle, double SolidAngleSample, double AzimuthSample)
	{
		if (HalfAngle <= 0.0)
		{
			return UnitAim;
		}
		FVector Side, Up;
		UnitAim.FindBestAxisVectors(Side, Up);
		const double HalfChord = FMath::Sin(FMath::DegreesToRadians(HalfAngle) * 0.5);
		// Uniform cos(theta), expressed as 1 - cos(theta) to retain precision for narrow cones.
		const double Deficit = 2.0 * FMath::Square(HalfChord) * SolidAngleSample;
		const double Radial = FMath::Sqrt(Deficit * (2.0 - Deficit));
		const double Azimuth = 2.0 * UE_DOUBLE_PI * AzimuthSample;
		return UnitAim * (1.0 - Deficit) + Radial * (Side * FMath::Cos(Azimuth) + Up * FMath::Sin(Azimuth));
	}
}
