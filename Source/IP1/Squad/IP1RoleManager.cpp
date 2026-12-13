// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1RoleManager.h"
#include "IP1SquadManager.h"
#include "UObject/UnrealType.h"
#include "IP1/Player/IP1PlayerState.h"
#include "IP1/GameModes/IP1GameState.h"

void UIP1RoleManager::Initialize(AIP1GameState* InGameState)
{
	if (!IsValid(InGameState))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("RoleManager: Invalid GameState!")
		);

		return;
	}

	if (!InGameState->HasAuthority())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("RoleManager: Cannot initialize on client!")
		);

		return;
	}
	
	OwningGameState = InGameState;
	
	UE_LOG(
		LogTemp,
		Log,
		TEXT("RoleManager: Initialized successfully.")
	);
	
}

bool UIP1RoleManager::AssignPlayerToRole(AIP1PlayerState* PlayerState, EIP1Role RequestedRole)
{
	// 1. Validate PlayerState
	if (!IsValid(PlayerState))
	{
		return false;
	}

	// 2. Server authority only
	if (!PlayerState->HasAuthority())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("RoleManager: Role assignment rejected. Not authority."));

		return false;
	}

	// 3. Validate requested role
	if (RequestedRole == EIP1Role::None) // || RequestedRole == EIP1PlayerRole::MAX (Is this for MAX count reached?
	{
		return false;
	}

	// 4. Validate squad manager
	UIP1SquadManager* SquadManager = GetSquadManager();

	if (!IsValid(SquadManager))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("RoleManager: SquadManager is invalid."));

		return false;
	}

	// 5. Get player's squad
	const int32 SquadID = PlayerState->GetSquadId();

	if (!SquadID)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("RoleManager: Player is not in a valid squad."));

		return false;
	}

	// 6. Already assigned this role
	if (PlayerState->GetSelectedRole() == RequestedRole)
	{
		return true;
	}

	// 7. Check role availability
	if (!IsRoleAvailable(
		SquadID,
		PlayerState,
		RequestedRole))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("RoleManager: Requested role is unavailable."));

		return false;
	}

	// 8. Assign role
	PlayerState->SetSelectedRole(RequestedRole);

	UE_LOG(LogTemp, Log,
		TEXT("RoleManager: Assigned role %d to player %s"),
		static_cast<int32>(RequestedRole),
		*PlayerState->GetPlayerName());

	return true;
}

bool UIP1RoleManager::RemovePlayerFromRole(AIP1PlayerState* Player)
{
	// Only the server can modify player roles.
	if (!IsValid(OwningGameState) ||
		!OwningGameState->HasAuthority() ||
		!IsValid(Player))
	{
		return false;
	}

	// Player already has no role assigned.
	if (Player->GetSelectedRole() == EIP1Role::None)
	{
		return true;
	}
	
	// Clear the player's assigned role.
	Player->SetSelectedRole(EIP1Role::None);
	
	UE_LOG(LogTemp, 
		Log,
		TEXT("RoleManager: Removed role %d from player %s"),
		static_cast<int32>(Player->GetSelectedRole()),
		*Player->GetPlayerName());
	
	return true;
}

bool UIP1RoleManager::CanSelectRole(int32 SquadID, EIP1Role RequestedRole, AIP1PlayerState* RequestingPlayer) const
{
	if (!IsValid(RequestingPlayer))
	{
		return false;
	}
	
	if (RequestedRole == EIP1Role::None)
	{
		return false;
	}
	
	if (RequestingPlayer->GetSquadId() != SquadID)
	{
		return false;
	}
	
	const UIP1SquadManager* SquadManager = GetSquadManager();
	
	if (!IsValid(SquadManager))
	{
		return false;
	}
	
	const FIP1SquadData* Squad = SquadManager->FindSquadById(SquadID);
	
	if (!Squad)
	{
		return false;
	}
	
	// Verify the player actually belongs to a Team
	if (RequestingPlayer->GetTeam() != Squad->TeamId)
	{
		return false;
	}
	
	// Verify the player actually belongs to this Squad.
	if (!Squad->Members.Contains(RequestingPlayer))
	{
		return false;
	}
	
	// Selecting the currently assigned role is allowed.
	if (RequestingPlayer->GetSelectedRole() == RequestedRole)
	{
		return true;
	}
	
	// Squad Leader is reserver for the actual leader
	if (RequestedRole == EIP1Role::SquadLeader && Squad->SquadLeader != RequestingPlayer)
	{
		return false;
	}
	
	// Keep the leader in the leader role.
	if (Squad->SquadLeader == RequestingPlayer && RequestedRole != EIP1Role::SquadLeader)
	{
		return false;
	}
	
	return IsRoleAvailable(SquadID, RequestingPlayer, RequestedRole, RequestingPlayer);
}

bool UIP1RoleManager::IsRoleAvailable(int32 SquadID, AIP1PlayerState* PlayerState, EIP1Role RequestedRole,
	const AIP1PlayerState* ExcludedPlayer) const
{
	const UIP1SquadManager* SquadManager =
		GetSquadManager();

	if (!IsValid(SquadManager) ||
		!SquadManager->FindSquadById(SquadID))
	{
		return false;
	}

	const int32 MaxPlayers = GetRoleLimit(RequestedRole);

	if (MaxPlayers <= 0)
	{
		return false;
	}

	return CountPlayersWithRole(SquadID, PlayerState, RequestedRole, ExcludedPlayer) < MaxPlayers;
}

bool UIP1RoleManager::IsPlayerRoleValid(AIP1PlayerState* PlayerState) const
{
	if (!IsValid(OwningGameState) ||
	!OwningGameState->HasAuthority() ||
	!IsValid(PlayerState))
	{
		return false;
	}

	const EIP1Role SelectedRole =
		PlayerState->GetSelectedRole();

	if (SelectedRole == EIP1Role::None)
	{
		return false;
	}

	const UIP1SquadManager* SquadManager =
		GetSquadManager();

	if (!IsValid(SquadManager))
	{
		return false;
	}

	if (!SquadManager->IsPlayerInValidSquad(PlayerState))
	{
		return false;
	}

	const int32 MaxPlayers =
		GetRoleLimit(SelectedRole);

	if (MaxPlayers <= 0)
	{
		return false;
	}

	const int32 OtherPlayersWithRole =
		CountPlayersWithRole(
			PlayerState->GetSquadId(),
			PlayerState,
			SelectedRole,
			PlayerState);

	return OtherPlayersWithRole < MaxPlayers;
}

int32 UIP1RoleManager::GetRoleLimit(EIP1Role Role) const
{
	switch (Role)
	{
	case EIP1Role::SquadLeader:
		return 1;
		
	case EIP1Role::Rifleman:
		return 6;
		
	case EIP1Role::Assault:
		return 1; 
		
	case EIP1Role::AutomaticRifleman:
		return 1;

	case EIP1Role::Medic:
		return 1;

	case EIP1Role::Support:
		return 1;
		
	case EIP1Role::MachineGunner:
		return 1;
		
	case EIP1Role::AntiTank:
		return 1;
		
	case EIP1Role::Engineer:
		return 1;
		
	case EIP1Role::None:
	default:
		return 0;
	}
}

int32 UIP1RoleManager::CountPlayersWithRole(int32 SquadID, AIP1PlayerState* PlayerState, EIP1Role RequestedRole,
	const AIP1PlayerState* ExcludedPlayer) const
{
	// Get the Squad Manager
	const UIP1SquadManager* SquadManager = GetSquadManager();
	
	if (!IsValid(SquadManager))
	{
		return 0;
	}
	
	// Find the squad matching the requested ID.
	const FIP1SquadData* Squad = SquadManager->FindSquadById(SquadID);
	
	// Squad does not exist.
	if (!Squad)
	{
		return 0;
	}
	
	int32 Count = 0;
	
	// Iterate only through this squad's members.
	for (const TObjectPtr<AIP1PlayerState>& Member : Squad->Members)
	{
		// Skip invalid members.
		if (!IsValid(Member.Get()))
		{
			continue;
		}
		
		// Don't count the requesting player.
		if (Member.Get() == ExcludedPlayer)
		{
			continue;
		}
		
		// Check the member's selected role.
		if (Member->GetSelectedRole() == RequestedRole)
		{
			++Count;
		}
	}
	
	UE_LOG(
		LogTemp,
		Log,
		TEXT("RoleManager | IPSquad %d | Role %d | Count %d"),
		SquadID,
		static_cast<int32>(RequestedRole),
		Count
		);
	
	return Count;
}

FText UIP1RoleManager::GetRoleNameText(EIP1Role Role)
{
	const UEnum* RoleNameEnum = StaticEnum<EIP1Role>();
	
	if (!IsValid(RoleNameEnum))
	{
		return FText::GetEmpty();
	}
	
	return RoleNameEnum->GetDisplayNameTextByValue(static_cast<int64>(Role));
}

TArray<EIP1Role> UIP1RoleManager::GetAllRoles() const
{
	TArray<EIP1Role> Roles;

	const UEnum* RoleEnum = StaticEnum<EIP1Role>();

	if (!RoleEnum)
	{
		return Roles;
	}

	// The final entry is Unreal's generated MAX sentinel.
	const int32 NumRoles = RoleEnum->NumEnums() - 1;

	for (int32 Index = 0; Index < NumRoles; ++Index)
	{
#if WITH_METADATA
		if (RoleEnum->HasMetaData(TEXT("Hidden"), Index))
		{
			continue;
		}
#endif

		const int64 Value = RoleEnum->GetValueByIndex(Index);

		if (Value == INDEX_NONE)
		{
			continue;
		}

		const EIP1Role Role =
			static_cast<EIP1Role>(Value);

		// Skip the None role.
		if (Role == EIP1Role::None)
		{
			continue;
		}

		Roles.Add(Role);
	}

	return Roles;
}

UIP1SquadManager* UIP1RoleManager::GetSquadManager() const
{
	if (!IsValid(OwningGameState))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("RoleManager::GetSquadManager - GameState is invalid."));

		return nullptr;
	}

	UIP1SquadManager* SquadManager = OwningGameState->GetSquadManager();

	if (!IsValid(SquadManager))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("RoleManager::GetSquadManager - SquadManager is invalid."));

		return nullptr;
	}

	return SquadManager;
}

