// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1RoleFunctionLibrary.h"

TArray<EIP1Role> UIP1RoleFunctionLibrary::GetAllRoleTypes()
{
	return {
		EIP1Role::SquadLeader,
		EIP1Role::Rifleman,
		EIP1Role::Assault,
		EIP1Role::AutomaticRifleman,
		EIP1Role::Medic,
		EIP1Role::Support,
		EIP1Role::MachineGunner,
		EIP1Role::AntiTank,
		EIP1Role::Engineer
	};
}

TArray<EIP1Role> UIP1RoleFunctionLibrary::GetInventoryRoleTypes()
{
	return {
		EIP1Role::SquadLeader,
		EIP1Role::Rifleman,
		EIP1Role::Assault,
		EIP1Role::AutomaticRifleman,
		EIP1Role::Medic,
		EIP1Role::Support,
		EIP1Role::MachineGunner,
		EIP1Role::AntiTank,
		EIP1Role::Engineer
	};
}
