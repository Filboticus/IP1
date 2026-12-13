#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "Engine/BlendableInterface.h"
#include "IP1ADSDepthOfField.generated.h"

class UIP1WeaponComponent;

USTRUCT(BlueprintType)
struct IP1_API FIP1ADSDepthOfFieldSettings
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Depth of Field")
	bool bEnabled = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Depth of Field", meta=(ClampMin="1", Units="cm"))
	float FocalDistance = 1500.f; //1500.f

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Depth of Field", meta=(ClampMin="0.1", ClampMax="32"))
	float FStop = 32.f; //2.8f

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Depth of Field", meta=(ClampMin="0", ClampMax="0.99"))
	float BlendStartAlpha = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Depth of Field", meta=(ClampMin="0", ClampMax="1"))
	float Intensity = 1.0f; //1.f;

	float CalculateAlpha(float ADSAlpha) const;
	
	void BlendInto(FPostProcessSettings& Settings, float Weight) const;
};

// One per local camera manager. UE clears its post-process cache each camera update.
UCLASS(Transient)
class UIP1ADSDepthOfField : public UCameraModifier, public IBlendableInterface
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UIP1WeaponComponent> SourceWeapon;
	
	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
	
	virtual void OverrideBlendableSettings(FSceneView& View, float Weight) const override;

private:
	UPROPERTY(Transient)
	FPostProcessSettings PostProcessLayer;

	const UIP1WeaponComponent* GetActiveSource() const;
};
