#include "IP1FirstPersonArmsComponent.h"

#include "IP1Character.h"
#include "IP1/Weapons/IP1WeaponComponent.h"

bool UIP1FirstPersonArmsComponent::TryGetWorldRecoilMatrix(FMatrix& OutMatrix) const
{
	const AIP1Character* Character = Cast<AIP1Character>(GetOwner());
	const UIP1WeaponComponent* Weapon = Character ? Character->LocalHandlingWeapon.Get() : nullptr;
	if (!Weapon || Weapon->GetAttachParent() != this)
	{
		return false;
	}

	const FTransform Recoil = Weapon->GetVisualRecoilTransform();
	if (Recoil.Equals(FTransform::Identity, 0.0))
	{
		return false;
	}

	// Move the arms around the weapon's pivot, using the same mesh-space kick as the weapon.
	const FTransform& WeaponToWorld = Weapon->GetComponentTransform();
	OutMatrix = WeaponToWorld.ToInverseMatrixWithScale() * Recoil.ToMatrixNoScale() * WeaponToWorld.ToMatrixWithScale();
	return true;
}

FMatrix UIP1FirstPersonArmsComponent::GetRenderMatrix() const
{
	const FMatrix BaseMatrix = Super::GetRenderMatrix();
	FMatrix WorldRecoil;
	return TryGetWorldRecoilMatrix(WorldRecoil) ? BaseMatrix * WorldRecoil : BaseMatrix;
}

FBoxSphereBounds UIP1FirstPersonArmsComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	const FBoxSphereBounds BaseBounds = Super::CalcBounds(LocalToWorld);
	FMatrix WorldRecoil;
	return TryGetWorldRecoilMatrix(WorldRecoil) ? BaseBounds + BaseBounds.TransformBy(WorldRecoil) : BaseBounds;
}
