#pragma once

#include "Blueprint/UserWidget.h"
#include "TimerManager.h"
#include "IP1InfantryMovementDebugWidget.generated.h"

class UTextBlock;
class UProgressBar;

UCLASS(NotBlueprintable, meta = (DisableNativeTick))
class IP1_API UIP1InfantryMovementDebugWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void UpdateRefreshTimer(ESlateVisibility NewVisibility);
	void RefreshMovementText();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NetworkRoleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MovementModeText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DesiredStanceText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CurrentStanceText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DesiredPaceText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CurrentPaceText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DesiredLeanText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CurrentLeanText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GroundSpeedText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MaxSpeedText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> SpeedBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LeanAlphaText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GroundedText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NativeCrouchText;

	FTimerHandle RefreshTimer;
};
