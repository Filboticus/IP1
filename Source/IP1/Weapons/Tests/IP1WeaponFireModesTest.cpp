#if WITH_DEV_AUTOMATION_TESTS

#include "IP1/Weapons/IP1WeaponComponent.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Player/IP1PlayerState.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1WeaponFireModesTest, "IP1.Weapons.FireModesAndCycling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1WeaponFireModesTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AIP1Character* Character = World->SpawnActor<AIP1Character>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	Controller->SetAsLocalPlayerController();
	AIP1PlayerState* PlayerState = World->SpawnActor<AIP1PlayerState>();
	PlayerState->SetDeploymentState(EIP1DeploymentState::Deployed);
	PlayerState->SetLifeState(EIP1PlayerLifeState::Alive);
	Controller->SetPlayerState(PlayerState);
	Character->PossessedBy(Controller);
	Controller->SetPawn(Character);
	Controller->SetViewTarget(Character);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (!TestTrue(TEXT("Fixture permits firing"), Character->CanPerformAction(EIP1InfantryAction::FireWeapon)))
	{
		return false;
	}

	UIP1WeaponComponent* Weapon = Character->WeaponComponent;
	Weapon->EquipWeapon(Character);
	Weapon->SetServerAmmo(5, 10);
	if (!TestTrue(TEXT("Fixture has a local trigger owner"), Weapon->IsLocalAimOwner()))
	{
		return false;
	}
	const auto ExpireCooldown = [World, Weapon]()
	{
		World->GetTimerManager().ClearTimer(Weapon->FireTimerHandle);
		Weapon->ResetFireDelay();
		Weapon->LastServerFireTime = World->GetTimeSeconds() - 2.0 * Weapon->FireInterval;
	};

	TestEqual(TEXT("Fire mode defaults to semiautomatic"), Weapon->FireMode, EIP1FireMode::Semiautomatic);
	TestFalse(TEXT("A fresh weapon does not need a cycle"), Weapon->NeedsCycle());
	Weapon->StartFire();
	if (!TestEqual(TEXT("First press consumes one round"), Weapon->GetCurrentAmmo(), 4))
	{
		return false;
	}
	ExpireCooldown();
	Weapon->StartFire();
	TestEqual(TEXT("Holding semiautomatic past cooldown consumes no rounds"), Weapon->GetCurrentAmmo(), 4);
	Weapon->StopFire();
	Weapon->StartFire();
	TestEqual(TEXT("A new press can fire"), Weapon->GetCurrentAmmo(), 3);

	FVector EyeLocation;
	FRotator EyeRotation;
	Character->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	Weapon->ServerFire_Implementation(EyeLocation, Controller->GetControlRotation().Vector());
	TestEqual(TEXT("Authority rejects an attempt inside FireInterval"), Weapon->GetCurrentAmmo(), 3);
	Weapon->StopFire();
	ExpireCooldown();

	Weapon->FireMode = EIP1FireMode::Automatic;
	Weapon->StartFire();
	TestEqual(TEXT("Local authority accepts one automatic shot immediately"), Weapon->GetCurrentAmmo(), 2);
	TestTrue(TEXT("Follow-up is scheduled"), World->GetTimerManager().TimerExists(Weapon->AutomaticFireTimerHandle));
	ExpireCooldown();
	Weapon->TryAutomaticShot();
	TestEqual(TEXT("A held automatic trigger attempts another shot"), Weapon->GetCurrentAmmo(), 1);
	Weapon->StopFire();
	TestFalse(TEXT("Release clears follow-up timer"), World->GetTimerManager().TimerExists(Weapon->AutomaticFireTimerHandle));
	ExpireCooldown();
	Weapon->TryAutomaticShot();
	TestEqual(TEXT("Released automatic trigger cannot fire"), Weapon->GetCurrentAmmo(), 1);

	Weapon->bRequiresCycleAfterShot = true;
	Weapon->SetServerAmmo(2, 10);
	Weapon->StartFire();
	TestTrue(TEXT("Accepted shot starts the cycle"), Weapon->IsCycling());
	TestTrue(TEXT("Cycle is longer than cooldown in this fixture"),
		Weapon->GetServerShotDelay(World->GetTimeSeconds()) > Weapon->FireInterval);
	ExpireCooldown();
	Weapon->TryAutomaticShot();
	TestEqual(TEXT("An active cycle blocks the follow-up shot"), Weapon->GetCurrentAmmo(), 1);
	Weapon->ServerRequestReload_Implementation();
	TestFalse(TEXT("Authority rejects reload during the cycle"), Weapon->IsReloading());

	Weapon->UnequipWeapon();
	TestFalse(TEXT("Unequip clears the automatic timer"), World->GetTimerManager().TimerExists(Weapon->AutomaticFireTimerHandle));
	TestFalse(TEXT("Unequip clears the cycle timer"), World->GetTimerManager().TimerExists(Weapon->ServerCycleTimerHandle));
	TestFalse(TEXT("Canceled cycle is inactive"), Weapon->IsCycling());
	TestTrue(TEXT("Cancellation preserves the required cycle"), Weapon->NeedsCycle());
	Weapon->CompleteServerCycle();
	TestTrue(TEXT("Canceled callback cannot clear the pending cycle"), Weapon->NeedsCycle());
	Weapon->EquipWeapon(Character);
	TestTrue(TEXT("Re-equipping resumes the required cycle"), Weapon->IsCycling());
	Weapon->CompleteServerCycle();
	TestTrue(TEXT("Early callback cannot complete the restarted cycle"), Weapon->IsCycling());
	TestEqual(TEXT("Cycling spends no ammunition"), Weapon->GetCurrentAmmo(), 1);
	return true;
}

#endif
