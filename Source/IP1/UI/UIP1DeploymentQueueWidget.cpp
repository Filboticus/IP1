// Fill out your copyright notice in the Description page of Project Settings.

#include "Engine/World.h"
#include "UIP1DeploymentQueueWidget.h"

#include "IP1/GameModes/IP1GameState.h"


void UIP1DeploymentQueueWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Bind deployment status delegate.
	OnDeploymentStatusChanged.AddUniqueDynamic(
		this,
		&UIP1DeploymentQueueWidget::HandleDeploymentStatusChanged
	);
	
	// Bind spawn wave delegate.
	if (AIP1GameState* GameState = GetCachedGameState())
	{
		GameState->OnSpawnWaveTimeChanged.AddUniqueDynamic(
			this,
			&UIP1DeploymentQueueWidget::HandleSpawnWaveTimeChanged
		);
	}

	// Initialize deployment status.
	HandleDeploymentStatusChanged(GetDeploymentStatus());
	
	// Start local countdown.
	StartSpawnWaveCountdown();
}

void UIP1DeploymentQueueWidget::NativeDestruct()
{
	// Stop local countdown.
	StopSpawnWaveCountdown();
	
	// Unbind spawn wave delegate.
	if (AIP1GameState* GameState = GetCachedGameState())
	{
		GameState->OnSpawnWaveTimeChanged.RemoveDynamic(
			this,
			&UIP1DeploymentQueueWidget::HandleSpawnWaveTimeChanged
		);
	}
	
	// Unbind deployment status delegate.
	OnDeploymentStatusChanged.RemoveDynamic(
		this,
		&UIP1DeploymentQueueWidget::HandleDeploymentStatusChanged
	);

	Super::NativeDestruct();
}

void UIP1DeploymentQueueWidget::HandleDeploymentStatusChanged(EIP1DeploymentStatus NewStatus)
{
	UE_LOG(LogTemp, Log,
		TEXT("[UI][DeploymentQueue] Status changed: %s"),
		*UEnum::GetValueAsString(NewStatus)
	);

	BP_ApplyDeploymentStatus(NewStatus);
}

void UIP1DeploymentQueueWidget::StartSpawnWaveCountdown()
{
	UWorld* World = GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	CachedSpawnWaveSeconds = INDEX_NONE;

	bHasInitializedSpawnWaveCountdown = false;

	// Initialize countdown immediately.
	RefreshSpawnWaveTimer();

	// Start local UI countdown timer.
	World->GetTimerManager().SetTimer(
		SpawnWaveCountdownTimerHandle,
		this,
		&UIP1DeploymentQueueWidget::RefreshSpawnWaveTimer,
		0.1f,
		true
	);
}

void UIP1DeploymentQueueWidget::StopSpawnWaveCountdown()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(
			SpawnWaveCountdownTimerHandle
		);
	}

	CachedSpawnWaveSeconds = INDEX_NONE;

	bHasInitializedSpawnWaveCountdown = false;
}

void UIP1DeploymentQueueWidget::RefreshSpawnWaveTimer()
{
	const AIP1GameState* GameState =
		GetCachedGameState();

	int32 RemainingSeconds = INDEX_NONE;

	// Check if the spawn wave is active.
	if (IsValid(GameState) &&
		GameState->IsSpawnWaveActive())
	{
		RemainingSeconds = FMath::CeilToInt(
			GameState->GetTimeUntilNextSpawnWave()
		);
	}

	// Avoid unnecessary UI updates.
	if (bHasInitializedSpawnWaveCountdown &&
		CachedSpawnWaveSeconds == RemainingSeconds)
	{
		return;
	}

	CachedSpawnWaveSeconds = RemainingSeconds;

	bHasInitializedSpawnWaveCountdown = true;

	// Display inactive countdown.
	if (RemainingSeconds == INDEX_NONE)
	{
		BP_UpdateSpawnWaveTimer(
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

	BP_UpdateSpawnWaveTimer(
		FText::FromString(FormattedTime)
	);
}

void UIP1DeploymentQueueWidget::HandleSpawnWaveTimeChanged()
{
	RefreshSpawnWaveTimer();
}


