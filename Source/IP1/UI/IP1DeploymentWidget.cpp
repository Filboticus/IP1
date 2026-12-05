// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1DeploymentWidget.h"
#include "IP1/GameModes/IP1GameState.h"
#include "IP1/Player/IP1PlayerState.h"

EIP1Team UIP1DeploymentWidget::GetLocalPlayerTeam() const
{
	return IsValid(CachedPlayerState)
		? CachedPlayerState->GetTeam()
		: EIP1Team::None;
}

EIP1Role UIP1DeploymentWidget::GetLocalPlayerRole() const
{
	return IsValid(CachedPlayerState)
		? CachedPlayerState->GetSelectedRole()
		: EIP1Role::None;
}

EIP1DeploymentStatus UIP1DeploymentWidget::GetDeploymentStatus() const
{
	// Validate cached references.
	if (!IsValid(CachedGameState) ||
		!IsValid(CachedPlayerState))
	{
		return EIP1DeploymentStatus::Unavailable;
	}

	// Check whether deployment is permitted.
	if (!CachedGameState->IsDeploymentAllowed())
	{
		return EIP1DeploymentStatus::Unavailable;
	}

	// Check whether the player is being deployed.
	if (CachedPlayerState->IsDeploying())
	{
		return EIP1DeploymentStatus::Deploying;
	}

	// Check deployment queue membership.
	if (CachedPlayerState->IsQueuedForDeployment())
	{
		return EIP1DeploymentStatus::Queued;
	}

	// Check squad selection.
	if (CachedPlayerState->GetSquadId() == INDEX_NONE)
	{
		return EIP1DeploymentStatus::SelectSquad;
	}

	// Check role selection.
	if (CachedPlayerState->GetSelectedRole() ==
		EIP1Role::None)
	{
		return EIP1DeploymentStatus::SelectRole;
	}

	// Check spawn point selection.
	if (CachedPlayerState->GetSelectedSpawnPointID() ==
		INDEX_NONE)
	{
		return EIP1DeploymentStatus::SelectSpawnPoint;
	}

	// All deployment requirements are satisfied.
	return EIP1DeploymentStatus::Ready;
}

void UIP1DeploymentWidget::RefreshDeploymentUI()
{
	// Refresh the squad list
	BP_RefreshSquadList();
	
	// Refresh the role list
	BP_RefreshRoleList();
	
	// Refresh the spawn point list
	BP_RefreshSpawnPointList();

	// Refresh the deployment queue
	BP_RefreshDeploymentQueue();
}

AIP1GameState* UIP1DeploymentWidget::GetCachedGameState() const
{
	return CachedGameState.Get();
}

AIP1PlayerState* UIP1DeploymentWidget::GetCachedPlayerState() const
{
	return CachedPlayerState.Get();
}

void UIP1DeploymentWidget::NativeConstruct()
{
	Super::NativeConstruct();
	
	CachedPlayerState = GetOwningPlayerState<AIP1PlayerState>();
	
	CachedGameState = GetWorld()
		? GetWorld()->GetGameState<AIP1GameState>()
		: nullptr;

	if (IsValid(CachedGameState))
	{
		CachedGameState->OnSquadSummariesChanged
			.AddUniqueDynamic(
				this, &UIP1DeploymentWidget::HandleSquadSummariesChanged);
		CachedGameState->OnSpawnPointSummariesChanged.AddUniqueDynamic(this, &UIP1DeploymentWidget::HandleSpawnPointSummariesChanged);
	}

	if (IsValid(CachedPlayerState))
	{
		CachedPlayerState->OnTeamChanged.AddUniqueDynamic(this, &UIP1DeploymentWidget::HandleTeamChanged);
		CachedPlayerState->OnSelectedRoleChanged.AddUniqueDynamic(this, &UIP1DeploymentWidget::HandleSelectedRoleChanged);
		CachedPlayerState->OnSelectedSpawnPointChanged.AddUniqueDynamic(this, &UIP1DeploymentWidget::HandleSelectedSpawnPointChanged);
	}

	RefreshDeploymentUI();
}

void UIP1DeploymentWidget::NativeDestruct()
{
	if (IsValid(CachedGameState))
	{
		CachedGameState->OnSquadSummariesChanged
			.RemoveDynamic(this, &UIP1DeploymentWidget::HandleSquadSummariesChanged);
		CachedGameState->OnSpawnPointSummariesChanged.RemoveDynamic(this, &UIP1DeploymentWidget::HandleSpawnPointSummariesChanged);
	}

	if (IsValid(CachedPlayerState))
	{
		CachedPlayerState->OnTeamChanged.RemoveDynamic(this, &UIP1DeploymentWidget::HandleTeamChanged);
		CachedPlayerState->OnSelectedRoleChanged.RemoveDynamic(this, &UIP1DeploymentWidget::HandleSelectedRoleChanged);
		CachedPlayerState->OnSelectedSpawnPointChanged.RemoveDynamic(this, &UIP1DeploymentWidget::HandleSelectedSpawnPointChanged);
	}

	CachedGameState = nullptr;
	CachedPlayerState = nullptr;
	
	bHasInitializedDeploymentStatus = false;

	RefreshDeploymentStatus();

	Super::NativeDestruct();
}

void UIP1DeploymentWidget::HandleSquadSummariesChanged()
{
	RefreshDeploymentUI();
	
	RefreshDeploymentStatus();
}

void UIP1DeploymentWidget::HandleTeamChanged(EIP1Team NewTeam)
{
	RefreshDeploymentUI();
	
	RefreshDeploymentStatus();
}

void UIP1DeploymentWidget::HandleSelectedRoleChanged(EIP1Role NewRole)
{
	BP_RefreshRoleList();
	
	RefreshDeploymentStatus();
}

void UIP1DeploymentWidget::HandleSelectedSpawnPointChanged(int32 NewSpawnPointID)
{
	BP_RefreshSpawnPointList();
	
	RefreshDeploymentStatus();
}

void UIP1DeploymentWidget::HandleSpawnPointSummariesChanged()
{
	BP_RefreshSpawnPointList();
	
	RefreshDeploymentStatus();
}

void UIP1DeploymentWidget::RefreshDeploymentStatus()
{
	const EIP1DeploymentStatus NewStatus =
		GetDeploymentStatus();

	// Do not broadcast if the status has not changed.
	if (bHasInitializedDeploymentStatus &&
		CachedDeploymentStatus == NewStatus)
	{
		return;
	}

	// Update the cached deployment status.
	CachedDeploymentStatus = NewStatus;

	bHasInitializedDeploymentStatus = true;

	// Notify listeners.
	OnDeploymentStatusChanged.Broadcast(NewStatus);
}
