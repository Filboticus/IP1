#if WITH_DEV_AUTOMATION_TESTS

#include "IP1/Weapons/IP1WeaponComponent.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "IP1/Player/IP1PlayerState.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TimerManager.h"

#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1WeaponADSSettingsTest, "IP1.Weapons.ADS.Settings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1WeaponADSSettingsTest::RunTest(const FString& Parameters)
{
	UIP1WeaponComponent* Weapon = NewObject<UIP1WeaponComponent>();
	FIP1WeaponADSSettings& Settings = Weapon->ADSSettings;
	Settings.EyeDistance = -10.0f;
	Settings.AimInDuration = std::numeric_limits<float>::infinity();
	Settings.AimOutDuration = -1.0f;
	Settings.ADSLookSensitivityMultiplier = 0.0f;
	Settings.SteadyAimLookSensitivityMultiplier = 10.0f;
	Settings.SightLocationOffset.X = std::numeric_limits<double>::quiet_NaN();
	Settings.SightLocationOffset.Y = 75.0;
	Settings.SightRotationOffset.Pitch = -std::numeric_limits<double>::infinity();
	Settings.SightRotationOffset.Yaw = 270.0;

	const FIP1WeaponADSSettings Safe = Weapon->GetADSSettings();
	TestEqual(TEXT("Negative eye distance clamps to zero"), Safe.EyeDistance, 0.0f);
	TestEqual(TEXT("Non-finite duration uses the default"), Safe.AimInDuration, FIP1WeaponADSSettings().AimInDuration);
	TestEqual(TEXT("Negative duration clamps to zero"), Safe.AimOutDuration, 0.0f);
	TestEqual(TEXT("Sensitivity has a positive minimum"), Safe.ADSLookSensitivityMultiplier, 0.05f);
	TestEqual(TEXT("Sensitivity has a maximum"), Safe.SteadyAimLookSensitivityMultiplier, 4.0f);
	TestEqual(TEXT("Location offset components fall back or clamp"), Safe.SightLocationOffset, FVector(0.0, 50.0, 0.0));
	TestEqual(TEXT("Rotation offset components fall back or clamp"), Safe.SightRotationOffset, FRotator(0.0, 180.0, 0.0));
	Settings.EyeDistance = 200.0f;
	Settings.AimOutDuration = 10.0f;
	Settings.SteadyAimLookSensitivityMultiplier = std::numeric_limits<float>::quiet_NaN();
	const FIP1WeaponADSSettings SafeUpperBounds = Weapon->GetADSSettings();
	TestEqual(TEXT("Eye distance has a maximum"), SafeUpperBounds.EyeDistance, 100.0f);
	TestEqual(TEXT("Duration has a maximum"), SafeUpperBounds.AimOutDuration, 5.0f);
	TestEqual(TEXT("Non-finite sensitivity uses the neutral default"), SafeUpperBounds.SteadyAimLookSensitivityMultiplier, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1WeaponADSPresentationTest, "IP1.Weapons.ADS.Presentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1WeaponADSPresentationTest::RunTest(const FString& Parameters)
{
	UIP1WeaponComponent* Weapon = NewObject<UIP1WeaponComponent>();
	Weapon->ADSSettings.AimInDuration = 0.5f;
	Weapon->ADSSettings.AimOutDuration = 0.25f;

	for (const int32 FramesPerSecond : {30, 60, 120})
	{
		Weapon->ResetADSPresentation();
		Weapon->RetargetADSPresentation(EIP1AimMode::ADS, 0.0);
		for (int32 Frame = 1; Frame <= FramesPerSecond / 2; ++Frame)
		{
			const double Elapsed = static_cast<double>(Frame) / FramesPerSecond;
			Weapon->AdvanceADSPresentation(Elapsed);
			TestEqual(TEXT("Aim-in follows elapsed time"), Weapon->GetADSAlpha(), static_cast<float>(Elapsed * 2.0));
		}
		TestTrue(TEXT("Aim-in reaches exactly one"), Weapon->GetADSAlpha() == 1.0f);
	}

	Weapon->RetargetADSPresentation(EIP1AimMode::None, 0.5);
	Weapon->AdvanceADSPresentation(0.625);
	TestEqual(TEXT("Aim-out uses its own duration"), Weapon->GetADSAlpha(), 0.5f);
	Weapon->AdvanceADSPresentation(0.75);
	TestTrue(TEXT("Aim-out reaches exactly zero"), Weapon->GetADSAlpha() == 0.0f);

	Weapon->RetargetADSPresentation(EIP1AimMode::ADS, 1.0);
	Weapon->AdvanceADSPresentation(1.125);
	Weapon->RetargetADSPresentation(EIP1AimMode::SteadyAim, 1.1875);
	TestEqual(TEXT("Steady aim retains the ADS target"), Weapon->ADSBlend.Target, 1.0f);
	Weapon->RetargetADSPresentation(EIP1AimMode::None, 1.25);
	TestEqual(TEXT("Reversal samples the old transition at the input time"), Weapon->GetADSAlpha(), 0.5f);
	Weapon->AdvanceADSPresentation(1.3125);
	TestEqual(TEXT("Partial aim-out travels at the full-range rate"), Weapon->GetADSAlpha(), 0.25f);
	Weapon->RetargetADSPresentation(EIP1AimMode::ADS, 1.3125);
	TestEqual(TEXT("Reversing into ADS preserves the current blend"), Weapon->GetADSAlpha(), 0.25f);
	Weapon->AdvanceADSPresentation(1.6875);
	TestEqual(TEXT("Partial aim-in reaches exactly one on time"), Weapon->GetADSAlpha(), 1.0f);
	Weapon->RetargetADSPresentation(EIP1AimMode::None, 1.6875);
	Weapon->AdvanceADSPresentation(2.0);
	TestEqual(TEXT("An update past the endpoint cannot overshoot"), Weapon->GetADSAlpha(), 0.0f);

	Weapon->ADSSettings.AimInDuration = 0.0f;
	Weapon->ADSSettings.AimOutDuration = 0.0f;
	Weapon->RetargetADSPresentation(EIP1AimMode::ADS, 3.0);
	TestEqual(TEXT("Zero aim-in snaps immediately"), Weapon->GetADSAlpha(), 1.0f);
	Weapon->RetargetADSPresentation(EIP1AimMode::None, 3.0);
	TestEqual(TEXT("Zero aim-out snaps immediately"), Weapon->GetADSAlpha(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1WeaponADSFlowTest, "IP1.Weapons.ADS.LocalAimFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1WeaponADSFlowTest::RunTest(const FString& Parameters)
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
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	UIP1WeaponComponent* Weapon = Character->WeaponComponent;
	UCameraComponent* Camera = Character->GetFirstPersonCameraComponent();
	TestEqual(TEXT("A weapon without local presentation returns neutral sensitivity"),
		Weapon->GetEffectiveLookSensitivityMultiplier(), 1.0f);
	Weapon->DefaultFOV = 100.0f;
	Weapon->ADSZoomedFOV = 76.0f;
	Weapon->SAZoomedFOV = 44.0f;
	Weapon->ADSSettings.AimInDuration = 0.5f;
	Weapon->ADSSettings.AimOutDuration = 0.5f;
	Weapon->ADSSettings.ADSLookSensitivityMultiplier = 0.75f;
	Weapon->ADSSettings.SteadyAimLookSensitivityMultiplier = 0.25f;
	Weapon->EquipWeapon(Character);
	const auto AdvanceTo = [&](float Time)
	{
		World->TimeSeconds = Time;
		Weapon->UpdateAiming();
	};

	TestEqual(TEXT("Equipping applies authored hip FOV"), Camera->FieldOfView, 100.0f);
	TestEqual(TEXT("Hip look is neutral"), Weapon->GetEffectiveLookSensitivityMultiplier(), 1.0f);
	Weapon->StartAimingDownSights();
	AdvanceTo(0.125f);
	TestEqual(TEXT("ADS entry zoom uses the pose fraction"), Camera->FieldOfView, 94.0f);
	TestEqual(TEXT("ADS entry blends sensitivity with the pose"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.9375f);
	Weapon->StartSteadyAim();
	TestEqual(TEXT("Steady aim during ADS entry preserves FOV at retarget"), Camera->FieldOfView, 94.0f);
	AdvanceTo(0.25f);
	TestEqual(TEXT("Steady aim and ADS entry progress independently"), Camera->FieldOfView, 80.0f);
	TestEqual(TEXT("Both presentation fractions contribute to sensitivity"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.75f);
	AdvanceTo(0.5f);
	TestEqual(TEXT("Full steady aim reaches the authored steady FOV"), Camera->FieldOfView, 44.0f);
	TestEqual(TEXT("Full steady aim uses the ADS pose"), Weapon->GetADSAlpha(), 1.0f);
	TestEqual(TEXT("Full steady aim uses its absolute hip-relative scale"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.25f);

	Weapon->StopSteadyAim();
	TestEqual(TEXT("Releasing steady aim preserves current FOV"), Camera->FieldOfView, 44.0f);
	AdvanceTo(0.625f);
	TestEqual(TEXT("Steady aim release blends toward ordinary ADS"), Camera->FieldOfView, 60.0f);
	TestEqual(TEXT("Steady aim release keeps the full ADS pose"), Weapon->GetADSAlpha(), 1.0f);
	TestEqual(TEXT("Shift release blends toward ordinary ADS sensitivity"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.5f);
	Weapon->StartSteadyAim();
	TestEqual(TEXT("Reversing the steady blend keeps current FOV"), Camera->FieldOfView, 60.0f);
	TestEqual(TEXT("Reversing the steady blend keeps current sensitivity"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.5f);
	AdvanceTo(0.75f);
	TestEqual(TEXT("A partial steady blend reaches its target in proportionate time"), Camera->FieldOfView, 44.0f);

	Weapon->StopAimingDownSights();
	TestEqual(TEXT("Releasing ADS during steady aim preserves current FOV"), Camera->FieldOfView, 44.0f);
	AdvanceTo(0.875f);
	TestEqual(TEXT("ADS release blends both pose and steady zoom"), Camera->FieldOfView, 70.0f);
	TestEqual(TEXT("ADS release blends both fractions toward hip sensitivity"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.625f);
	Weapon->StartAimingDownSights();
	TestEqual(TEXT("Reversing ADS release keeps the composed FOV"), Camera->FieldOfView, 70.0f);
	TestEqual(TEXT("Reversing ADS release keeps the composed sensitivity"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.625f);
	AdvanceTo(1.0f);
	TestEqual(TEXT("Full ordinary ADS reaches the authored ADS FOV"), Camera->FieldOfView, 76.0f);
	TestEqual(TEXT("Full ordinary ADS reaches the authored scale"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.75f);

	// Weapon-action cancellation is also the character's downed/dead path.
	Weapon->CancelWeaponActions();
	TestEqual(TEXT("Gameplay cancellation starts from the current FOV"), Camera->FieldOfView, 76.0f);
	TestTrue(TEXT("The aim timer remains scheduled during aim-out"), World->GetTimerManager().TimerExists(Weapon->AimUpdateTimer));
	AdvanceTo(1.25f);
	TestEqual(TEXT("Cancellation blends the camera alongside the pose"), Camera->FieldOfView, 88.0f);
	TestEqual(TEXT("Cancellation is halfway through aim-out"), Weapon->GetADSAlpha(), 0.5f);
	TestEqual(TEXT("Cancellation blends look back toward hip"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.875f);
	AdvanceTo(1.5f);
	TestEqual(TEXT("Aim-out finishes at authored hip FOV"), Camera->FieldOfView, 100.0f);
	TestEqual(TEXT("Aim-out restores hip sensitivity"), Weapon->GetEffectiveLookSensitivityMultiplier(), 1.0f);
	TestFalse(TEXT("The aim timer stops at idle"), World->GetTimerManager().TimerExists(Weapon->AimUpdateTimer));

	Weapon->ADSSettings.AimInDuration = 0.0f;
	Weapon->ADSSettings.AimOutDuration = 0.0f;
	Weapon->DefaultFOV = std::numeric_limits<float>::quiet_NaN();
	Weapon->ADSZoomedFOV = std::numeric_limits<float>::infinity();
	Weapon->SAZoomedFOV = -1.0f;
	Weapon->ZoomInterSpeed = std::numeric_limits<float>::infinity();
	Weapon->ADSSettings.ADSLookSensitivityMultiplier = 0.0f;
	Weapon->ADSSettings.SteadyAimLookSensitivityMultiplier = std::numeric_limits<float>::quiet_NaN();
	Weapon->StartAimingDownSights();
	TestEqual(TEXT("Zero-duration aim-in applies the fallback ADS FOV immediately"), Camera->FieldOfView, 80.0f);
	TestEqual(TEXT("Invalid zero scale retains usable look"), Weapon->GetEffectiveLookSensitivityMultiplier(), 0.05f);
	Weapon->StartSteadyAim();
	AdvanceTo(1.75f);
	TestEqual(TEXT("Invalid speed uses the default duration and steady FOV clamps"), Camera->FieldOfView, 1.0f);
	TestEqual(TEXT("Non-finite steady scale falls back to its default"), Weapon->GetEffectiveLookSensitivityMultiplier(), 1.0f);
	Weapon->StopAimingDownSights();
	TestEqual(TEXT("Zero-duration aim-out restores fallback hip FOV immediately"), Camera->FieldOfView, 90.0f);
	TestTrue(TEXT("The timer waits for steady blend completion after zero-duration aim-out"),
		World->GetTimerManager().TimerExists(Weapon->AimUpdateTimer));
	AdvanceTo(2.0f);
	TestFalse(TEXT("The timer stops when both blends finish"), World->GetTimerManager().TimerExists(Weapon->AimUpdateTimer));

	Weapon->StartAimingDownSights();
	Weapon->UnequipWeapon();
	TestEqual(TEXT("Unequipping clears local alpha immediately"), Weapon->GetADSAlpha(), 0.0f);
	TestEqual(TEXT("Unequipping restores neutral look immediately"), Weapon->GetEffectiveLookSensitivityMultiplier(), 1.0f);
	TestEqual(TEXT("Unequipping restores hip FOV immediately"), Camera->FieldOfView, 90.0f);
	TestFalse(TEXT("Unequipping clears pending presentation work"), World->GetTimerManager().TimerExists(Weapon->AimUpdateTimer));

	Weapon->EquipWeapon(Character);
	Weapon->ADSSettings.AimOutDuration = 0.5f;
	Weapon->StartAimingDownSights();
	Weapon->StopAimingDownSights();
	TestEqual(TEXT("Aim-out is still zoomed when possession changes"), Camera->FieldOfView, 80.0f);
	Character->SetController(nullptr);
	TestEqual(TEXT("An unowned weapon returns neutral look before cleanup"), Weapon->GetEffectiveLookSensitivityMultiplier(), 1.0f);
	Weapon->RefreshWeaponRestrictions();
	TestEqual(TEXT("Cleanup restores the old local camera after the controller is gone"), Camera->FieldOfView, 90.0f);
	TestEqual(TEXT("Ownership loss clears the local pose blend"), Weapon->GetADSAlpha(), 0.0f);
	TestFalse(TEXT("Ownership loss stops an in-progress aim-out"), World->GetTimerManager().TimerExists(Weapon->AimUpdateTimer));
	Character->SetController(Controller);
	return true;
}

#endif
