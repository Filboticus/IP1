#include "IP1ADSDepthOfField.h"
#include "IP1WeaponComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "SceneView.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarIP1ADSDepthOfField(
	TEXT("ip1.ADS.DepthOfField"), 1,
	TEXT("Enable local ADS depth of field. 0 = off, 1 = use the weapon's Enabled setting."),
	ECVF_Default);

float FIP1ADSDepthOfFieldSettings::CalculateAlpha(float ADSAlpha) const
{
	if (!bEnabled || !FMath::IsFinite(ADSAlpha) || !FMath::IsFinite(BlendStartAlpha) ||
		!FMath::IsFinite(Intensity) || !FMath::IsFinite(FocalDistance) || !FMath::IsFinite(FStop) ||
		FocalDistance < 1.f || FStop < 0.1f)
	{
		return 0.f;
	}
	return FMath::SmoothStep(FMath::Clamp(BlendStartAlpha, 0.f, 0.99f), 1.f, ADSAlpha)
		* FMath::Clamp(Intensity, 0.f, 1.f);
}

void FIP1ADSDepthOfFieldSettings::BlendInto(FPostProcessSettings& Settings, float Weight) const
{
	if (!(Weight > 0.f) || !FMath::IsFinite(Weight) || CalculateAlpha(1.f) == 0.f)
	{
		return;
	}
	Weight = FMath::Min(Weight, 1.f);
	// UE treats zero focus distance as a switch. Fade aperture diameter from zero
	// in that case, or from the existing volume's aperture when already focused.
	const bool bFocused = Settings.DepthOfFieldEnabled && Settings.DepthOfFieldFocalDistance > 0.f &&
		Settings.DepthOfFieldFstop > 0.f;
	const float Base = bFocused ? 1.f / Settings.DepthOfFieldFstop : 0.f;
	Settings.DepthOfFieldEnabled = true;
	Settings.DepthOfFieldFocalDistance = bFocused
		? FMath::LerpStable(Settings.DepthOfFieldFocalDistance, FocalDistance, Weight) : FocalDistance;
	Settings.DepthOfFieldFstop = 1.f / FMath::Max(0.0001f,
		FMath::LerpStable(Base, 1.f / FMath::Min(FStop, 32.f), Weight));
}

const UIP1WeaponComponent* UIP1ADSDepthOfField::GetActiveSource() const
{
	if (CVarIP1ADSDepthOfField.GetValueOnGameThread() == 0)
	{
		return nullptr;
	}
	const UIP1WeaponComponent* Weapon = SourceWeapon.Get();
	const APlayerController* PC = Weapon ? Weapon->GetLocalRecoilController() : nullptr;
	const AIP1Character* Pawn = PC ? Cast<AIP1Character>(PC->GetPawn()) : nullptr;
	if (!Pawn || !Pawn->bFindCameraComponentWhenViewTarget || !CameraOwner ||
		PC->PlayerCameraManager != CameraOwner || CameraOwner->PendingViewTarget.Target ||
		CameraOwner->GetViewTarget() != Pawn ||
		Pawn->GetAimWeapon() != Weapon || !Weapon->PresentationCamera.IsValid() ||
		Weapon->PresentationCamera.Get() != Pawn->GetFirstPersonCameraComponent())
	{
		return nullptr;
	}
	TInlineComponentArray<UCameraComponent*> Cameras(Pawn);
	for (const UCameraComponent* Camera : Cameras)
	{
		if (Camera->IsActive())
		{
			return Camera == Weapon->PresentationCamera.Get() ? Weapon : nullptr;
		}
	}
	return nullptr;
}

bool UIP1ADSDepthOfField::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	if (const UIP1WeaponComponent* Weapon = GetActiveSource())
	{
		const float Weight = Weapon->ADSDepthOfFieldSettings.CalculateAlpha(Weapon->GetADSAlpha());
		if (Weight > 0.f)
		{
			if (PostProcessLayer.WeightedBlendables.Array.IsEmpty())
			{
				PostProcessLayer.AddBlendable(this, 1.f);
			}
			CameraOwner->AddCachedPPBlend(PostProcessLayer, Weight, VTBlendOrder_Override);
		}
	}
	return false;
}

void UIP1ADSDepthOfField::OverrideBlendableSettings(FSceneView& View, float Weight) const
{
	if (const UIP1WeaponComponent* Weapon = GetActiveSource())
	{
		Weapon->ADSDepthOfFieldSettings.BlendInto(View.FinalPostProcessSettings, Weight);
	}
}
