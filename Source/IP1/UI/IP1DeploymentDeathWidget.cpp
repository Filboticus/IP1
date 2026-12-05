// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1DeploymentDeathWidget.h"
#include "Engine/World.h"
#include "IP1/GameModes/IP1GameState.h"
#include "IP1/Player/IP1PlayerState.h"

void UIP1DeploymentDeathWidget::NativeConstruct()
{
	Super::NativeConstruct();
	
	// Bind life state delegate.
	if (AIP1PlayerState* PlayerState = GetCachedPlayerState())
	{
		PlayerState->OnLifeStateChanged.AddUniqueDynamic(this, &UIP1DeploymentDeathWidget::HandleLifeStateChanged);

		// Initialize life state.
		HandleLifeStateChanged(PlayerState->GetLifeState());
	}

	// Start local countdown.
	StartRedeploymentCountdown();
}

void UIP1DeploymentDeathWidget::NativeDestruct()
{
	// Stop local countdown.
	StopRedeploymentCountdown();

	// Unbind life state delegate.
	if (AIP1PlayerState* PlayerState = GetCachedPlayerState())
	{
		PlayerState->OnLifeStateChanged.RemoveDynamic(this, &UIP1DeploymentDeathWidget::HandleLifeStateChanged);
	}
	
	// Clean up countdown timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(
			RedeploymentCountdownTimerHandle);
	}
	
	Super::NativeDestruct();
}

void UIP1DeploymentDeathWidget::HandleLifeStateChanged(EIP1PlayerLifeState NewLifeState)
{
	UE_LOG(LogTemp, Log,
		TEXT("[UI][DeathScreen] Life state changed: %s"),
		*UEnum::GetValueAsString(NewLifeState)
	);

	BP_ApplyLifeState(NewLifeState);

	RefreshRedeploymentTimer();
}

void UIP1DeploymentDeathWidget::StartRedeploymentCountdown()
{
	UWorld* World = GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	CachedRedeploymentSeconds = INDEX_NONE;

	bHasInitializedRedeploymentCountdown = false;

	// Initialize countdown immediately.
	RefreshRedeploymentTimer();

	// Start local UI countdown timer.
	World->GetTimerManager().SetTimer(
		RedeploymentCountdownTimerHandle,
		this,
		&UIP1DeploymentDeathWidget::RefreshRedeploymentTimer,
		0.1f,
		true
	);
}

void UIP1DeploymentDeathWidget::StopRedeploymentCountdown()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(
			RedeploymentCountdownTimerHandle
		);
	}

	CachedRedeploymentSeconds = INDEX_NONE;

	bHasInitializedRedeploymentCountdown = false;
}

void UIP1DeploymentDeathWidget::RefreshRedeploymentTimer()
{
	const AIP1PlayerState* PlayerState =
		GetCachedPlayerState();

	int32 RemainingSeconds = INDEX_NONE;

	// Check if the player is downed.
	if (IsValid(PlayerState) &&
		PlayerState->IsDowned())
	{
		RemainingSeconds = FMath::CeilToInt(
			FMath::Max(
				0.0f,
				PlayerState->GetRemainingDownedTime()
			)
		);
	}

	// Avoid unnecessary UI updates.
	if (bHasInitializedRedeploymentCountdown &&
		CachedRedeploymentSeconds == RemainingSeconds)
	{
		return;
	}

	CachedRedeploymentSeconds = RemainingSeconds;

	bHasInitializedRedeploymentCountdown = true;

	// Display inactive countdown.
	if (RemainingSeconds == INDEX_NONE)
	{
		BP_UpdateRedeploymentTimer(
			FText::FromString(TEXT("--:--"))
		);

		return;
	}

	// Convert to minutes and seconds.
	const int32 Minutes = RemainingSeconds / 60;
	const int32 Seconds = RemainingSeconds % 60;

	// Format as MM:SS.
	const FString FormattedTime = FString::Printf(
		TEXT("%02d:%02d"),
		Minutes,
		Seconds
	);

	BP_UpdateRedeploymentTimer(
		FText::FromString(FormattedTime)
	);
}
