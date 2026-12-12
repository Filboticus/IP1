#include "IP1ADSAlignment.h"

namespace IP1ADSAlignment
{
	FTransform MakeDesiredSightInCamera(const FIP1WeaponADSSettings& Settings)
	{
		return FTransform(Settings.SightRotationOffset.Quaternion(),
			FVector(Settings.EyeDistance, 0.0, 0.0) + Settings.SightLocationOffset);
	}

	bool IsRigidTransform(const FTransform& Transform)
	{
		return Transform.IsValid() && Transform.GetScale3D().Equals(FVector::OneVector, UE_KINDA_SMALL_NUMBER);
	}

	FTransform BlendCorrection(const FTransform& Correction, float Alpha)
	{
		if (Alpha <= 0.0f)
		{
			return FTransform::Identity;
		}
		if (Alpha >= 1.0f)
		{
			return Correction;
		}

		return FTransform(FQuat::Slerp(FQuat::Identity, Correction.GetRotation(), Alpha),
			FMath::Lerp(FVector::ZeroVector, Correction.GetTranslation(), Alpha));
	}

	bool TrySolve(const FTransform& Sight, const FTransform& DesiredSight, const FTransform& PresentationFrame,
		FTransform& OutCorrection)
	{
		OutCorrection = FTransform::Identity;
		if (!IsRigidTransform(Sight) || !IsRigidTransform(DesiredSight) || !IsRigidTransform(PresentationFrame))
		{
			return false;
		}

		const FTransform ToFrame = PresentationFrame.Inverse();
	FTransform SightInFrame = Sight * ToFrame;
	FTransform DesiredInFrame = DesiredSight * ToFrame;
		if (!IsRigidTransform(SightInFrame) || !IsRigidTransform(DesiredInFrame))
		{
			return false;
		}

	// Treat accepted near-unit scale as roundoff when solving the rigid delta.
	SightInFrame.SetScale3D(FVector::OneVector);
	DesiredInFrame.SetScale3D(FVector::OneVector);
	FTransform Correction = SightInFrame.Inverse() * DesiredInFrame;
		if (!IsRigidTransform(Correction))
		{
			return false;
		}

		Correction.NormalizeRotation();
		Correction.SetScale3D(FVector::OneVector);
		OutCorrection = Correction;
		return true;
	}
}
