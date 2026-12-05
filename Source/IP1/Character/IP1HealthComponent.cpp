// Fill out your copyright notice in the Description page of Project Settings.


#include "IP1HealthComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "IP1/Player/IP1PlayerState.h"
#include "Net/UnrealNetwork.h"


// Sets default values
UIP1HealthComponent::UIP1HealthComponent()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryComponentTick.bCanEverTick = false;

	// Allow this component to replicate with its owner.
	SetIsReplicatedByDefault(true);
}

// Called when the game starts or when spawned
void UIP1HealthComponent::BeginPlay()
{
	Super::BeginPlay();

	// Only the server initializes authoritative health.
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		CurrentHealth = MaxHealth;
	}
}

void UIP1HealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ExitDownedState();
	Super::EndPlay(EndPlayReason);
}

void UIP1HealthComponent::ApplyDamage(float DamageAmount)
{
	// Never allow a client to modify authoritative health.
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (DamageAmount <= 0.0f || CurrentHealth <= 0.0f || IsDead())
	{
		return;
	}

	CurrentHealth = FMath::Clamp(CurrentHealth - DamageAmount, 0.0f, MaxHealth);

	UE_LOG(LogTemp, Log,
	   TEXT("%s took %.1f damage. Health: %.1f / %.1f"),
	   *GetOwner()->GetName(),
	   DamageAmount,
	   CurrentHealth,
	   MaxHealth);

	if (CurrentHealth <= 0.0f)
	{
		EnterDownedState();
	}
}

void UIP1HealthComponent::EnterDownedState()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		FinalizeDeath();
		return;
	}

	const float Duration = FMath::Max(0.0f, DownedDuration);
	FTimerManager& TimerManager = World->GetTimerManager();
	if (Duration > 0.0f)
	{
		TimerManager.SetTimer(
			DownedTimerHandle, this, &UIP1HealthComponent::HandleDownedTimerExpired, Duration, false);
	}
	else
	{
		DownedTimerHandle = TimerManager.SetTimerForNextTick(this, &UIP1HealthComponent::HandleDownedTimerExpired);
	}

	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (AIP1PlayerState* PlayerState = Pawn ? Pawn->GetPlayerState<AIP1PlayerState>() : nullptr)
	{
		const AGameStateBase* GameState = World->GetGameState();
		const double ServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
		PlayerState->SetLifeState(EIP1PlayerLifeState::Downed, static_cast<float>(ServerTime + Duration));
	}
}

void UIP1HealthComponent::ExitDownedState()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DownedTimerHandle);
	}
}

void UIP1HealthComponent::HandleDownedTimerExpired()
{
	FinalizeDeath();
}

void UIP1HealthComponent::FinalizeDeath()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || bDeathFinalized || CurrentHealth > 0.0f)
	{
		return;
	}

	ExitDownedState();
	bDeathFinalized = true;

	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (AIP1PlayerState* PlayerState = Pawn ? Pawn->GetPlayerState<AIP1PlayerState>() : nullptr)
	{
		PlayerState->SetLifeState(EIP1PlayerLifeState::Dead);
	}

	OnDeath.Broadcast();
}

void UIP1HealthComponent::Heal(float HealAmount)
{
	// Only the server can restore health.
	if(!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (HealAmount <= 0.0f || CurrentHealth <= 0.0f || IsDead())
	{
		return;
	}

	CurrentHealth = FMath::Clamp(CurrentHealth + HealAmount, 0.0f, MaxHealth);
}

bool UIP1HealthComponent::IsDead() const
{
	return bDeathFinalized;
}

void UIP1HealthComponent::ResetHealth()
{
	// Only the server can reset authoritative health.
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	const bool bWasDowned = DownedTimerHandle.IsValid();
	ExitDownedState();
	bDeathFinalized = false;
	CurrentHealth = MaxHealth;

	if (bWasDowned)
	{
		const APawn* Pawn = Cast<APawn>(GetOwner());
		if (AIP1PlayerState* PlayerState = Pawn ? Pawn->GetPlayerState<AIP1PlayerState>() : nullptr)
		{
			PlayerState->SetLifeState(EIP1PlayerLifeState::Alive);
		}
	}
}

float UIP1HealthComponent::GetCurrentHealth() const
{
	return CurrentHealth;
}

float UIP1HealthComponent::GetMaxHealth() const
{
	return MaxHealth;
}

void UIP1HealthComponent::OnRep_CurrentHealth()
{
	// Client-side response to a replicated health chnage.
	UE_LOG(LogTemp, Log, TEXT("%s health updated: %.1f / %.1f"), GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"), CurrentHealth, MaxHealth);

	// Later, notify the HUD or player a damage indicator here.
}

void UIP1HealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UIP1HealthComponent, CurrentHealth);
	DOREPLIFETIME(UIP1HealthComponent, bDeathFinalized);
}

