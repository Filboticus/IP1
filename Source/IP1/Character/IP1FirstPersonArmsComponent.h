#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "IP1FirstPersonArmsComponent.generated.h"

UCLASS()
class IP1_API UIP1FirstPersonArmsComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	virtual FMatrix GetRenderMatrix() const override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	bool TryGetWorldRecoilMatrix(FMatrix& OutMatrix) const;
};
