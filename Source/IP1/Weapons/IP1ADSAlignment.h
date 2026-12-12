#pragma once

#include "IP1WeaponTypes.h"

namespace IP1ADSAlignment
{
	// The settings are sanitized by UIP1WeaponComponent::GetADSSettings().
	FTransform MakeDesiredSightInCamera(const FIP1WeaponADSSettings& Settings);

	bool IsRigidTransform(const FTransform& Transform);

	FTransform BlendCorrection(const FTransform& Correction, float Alpha);

	// All inputs map into the same space. Output is a full-ADS delta in PresentationFrame space.
	// AlignedSight = Sight * PresentationFrame.Inverse() * OutCorrection * PresentationFrame.
	bool TrySolve(const FTransform& Sight, const FTransform& DesiredSight, const FTransform& PresentationFrame,
		FTransform& OutCorrection);
}
