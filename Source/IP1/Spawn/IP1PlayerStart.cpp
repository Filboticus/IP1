// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1PlayerStart.h"

AIP1PlayerStart::AIP1PlayerStart(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	
	Team = EIP1Team::None; 
}

int32 AIP1PlayerStart::GetSpawnPointID() const
{
	return SpawnPointID;
}

FText AIP1PlayerStart::GetSpawnPointName() const
{
	return SpawnPointName;
}

EIP1Team AIP1PlayerStart::GetTeam() const
{
	return Team;
}

EIP1SpawnPointType AIP1PlayerStart::GetSpawnPointType() const
{
	return SpawnPointType;
}

bool AIP1PlayerStart::IsSpawnEnabled()
{
	return bIsSpawnEnabled = true;
}
