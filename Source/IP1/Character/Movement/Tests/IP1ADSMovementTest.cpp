#if WITH_DEV_AUTOMATION_TESTS

#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Player/IP1PlayerState.h"
#include "IP1/Weapons/IP1WeaponComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1ADSMovementTest, "IP1.Movement.ADS.SpeedAndPrediction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1ADSMovementTest::RunTest(const FString& Parameters)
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

	UIP1CharacterMovementComponent* Movement = Character->GetIP1CharacterMovement();
	Movement->SetMovementMode(MOVE_Walking);
	UIP1WeaponComponent* Weapon = Character->WeaponComponent;
	Weapon->EquipWeapon(Character);
	FIP1MovementSettings& Settings = Movement->MovementSettings;
	FNetworkPredictionData_Client_IP1 Prediction(*Movement);
	FSavedMovePtr HipMove = Prediction.AllocateNewMove();
	HipMove->Clear();
	HipMove->SetMoveFor(Character, 0.016f, FVector::ZeroVector, Prediction);
	TestEqual(TEXT("Hip speed uses the resolved pace"), Movement->GetMaxSpeed(), Settings.RunSpeed);
	Movement->Acceleration = Character->GetActorForwardVector() * 100.0;
	TestTrue(TEXT("Standing forward input can sprint from hip"), Movement->CanSprint());

	Weapon->StartAimingDownSights();
	TestEqual(TEXT("Standing ADS applies immediately"), Movement->GetMaxSpeed(), Settings.StandingADSSpeed);
	TestEqual(TEXT("Presentation is still at the start of the blend"), Weapon->GetADSAlpha(), 0.0f);
	TestFalse(TEXT("ADS disallows sprint"), Movement->CanSprint());
	FSavedMovePtr ADSMove = Prediction.AllocateNewMove();
	ADSMove->Clear();
	ADSMove->SetMoveFor(Character, 0.016f, FVector::ZeroVector, Prediction);
	TestTrue(TEXT("An aimed move carries the ADS bit"), (ADSMove->GetCompressedFlags() & FSavedMove_IP1::ADSMovementFlag) != 0);
	TestTrue(TEXT("An ADS edge is important for resend"), ADSMove->IsImportantMove(HipMove));
	TestFalse(TEXT("Hip and ADS moves cannot combine"), HipMove->CanCombineWith(ADSMove, Character, 1.0f));

	Weapon->StartSteadyAim();
	TestTrue(TEXT("Steady aim is active"), Weapon->IsSteadyAiming());
	TestEqual(TEXT("Steady aim has the same cap"), Movement->GetMaxSpeed(), Settings.StandingADSSpeed);
	Weapon->StopSteadyAim();
	TestTrue(TEXT("Shift release returns to regular ADS"), Weapon->IsAimingDownSights() && !Weapon->IsSteadyAiming());
	Character->bIsCrouched = true;
	TestEqual(TEXT("Crouching selects the crouch ADS cap"), Movement->GetMaxSpeed(), Settings.CrouchingADSSpeed);
	Movement->bIsProne = true;
	TestEqual(TEXT("Prone selects the prone ADS cap"), Movement->GetMaxSpeed(), Settings.ProneADSSpeed);
	Movement->bIsProne = false;
	Character->bIsCrouched = false;

	Movement->CurrentLean = EIP1Lean::Left;
	Settings.LeanMovementSpeed = 100.0f;
	TestEqual(TEXT("ADS preserves a stricter lean limit"), Movement->GetMaxSpeed(), 100.0f);
	Movement->CurrentLean = EIP1Lean::None;

	UCameraComponent* Camera = Character->GetFirstPersonCameraComponent();
	Camera->Activate();
	const FRotator Aim(25.0, 40.0, 0.0);
	Controller->SetControlRotation(Aim);
	FMinimalViewInfo NeutralView;
	Character->CalcCamera(0.0f, NeutralView);
	const USceneComponent* Rig = Character->GetMesh1P()->GetAttachParent()->GetAttachParent();
	for (const float LeanAlpha : {-0.5f, 0.5f})
	{
		Movement->CurrentLeanAlpha = LeanAlpha;
		FMinimalViewInfo View;
		Character->CalcCamera(0.0f, View);
		const FQuat BankFromNeutral = NeutralView.Rotation.Quaternion().Inverse() * View.Rotation.Quaternion();
		const FQuat RigFromView = View.Rotation.Quaternion().Inverse() * Rig->GetComponentQuat();
		TestTrue(TEXT("Camera banks around the aim axis with the resolved lean"),
			BankFromNeutral.Equals(FRotator(0.0, 0.0, LeanAlpha * Settings.MaxLeanAngle).Quaternion(), 1.e-5));
		TestTrue(TEXT("The arms and weapon bank farther while staying on the view axis"),
			RigFromView.Equals(FRotator(0.0, 0.0, LeanAlpha * Settings.MaxLeanWeaponRoll).Quaternion(), 1.e-5));
		TestEqual(TEXT("Banking leaves control rotation alone"), Controller->GetControlRotation(), Aim);
	}
	Movement->ResetLeanState();
	FMinimalViewInfo ResetView;
	Character->CalcCamera(0.0f, ResetView);
	TestTrue(TEXT("Resetting lean restores the camera and first-person rig"),
		ResetView.Rotation.Equals(NeutralView.Rotation) && Rig->GetComponentQuat().Equals(NeutralView.Rotation.Quaternion()));
	Controller->SetControlRotation(FRotator::ZeroRotator);

	Settings.StandingADSSpeed = std::numeric_limits<float>::infinity();
	TestEqual(TEXT("Non-finite values use the tuning default"), Movement->GetMaxSpeed(), FIP1MovementSettings().StandingADSSpeed);
	Settings.StandingADSSpeed = -1.0f;
	Movement->MinAnalogWalkSpeed = 30.0f;
	TestEqual(TEXT("Negative caps clamp to zero"), Movement->GetMaxSpeed(), 0.0f);
	TestEqual(TEXT("Analog input cannot bypass a zero cap"), Movement->GetMinAnalogSpeed(), 0.0f);
	Settings.StandingADSSpeed = FIP1MovementSettings().StandingADSSpeed;

	// A received hip move cannot override authority's accepted aim.
	Movement->MoveADSIntent = false;
	TestEqual(TEXT("Authority retains ADS before a release RPC arrives"), Movement->GetMaxSpeed(), Settings.StandingADSSpeed);
	Movement->SetDesiredPace(EIP1Pace::Sprinting);
	Movement->ResolveMovementPace();
	TestFalse(TEXT("A received sprint request cannot bypass accepted ADS"), Movement->IsSprinting());
	Movement->MoveADSIntent.Reset();
	Weapon->StopAimingDownSights();
	TestEqual(TEXT("Exit restores the current permitted speed"), Movement->GetMaxSpeed(), Settings.RunSpeed);

	Movement->MoveADSIntent = true;
	TestEqual(TEXT("An eligible ADS move can arrive before its RPC"), Movement->GetMaxSpeed(), Settings.StandingADSSpeed);
	TestEqual(TEXT("The movement hint cannot start authoritative weapon aim"), Weapon->GetAuthoritativeAimMode(), EIP1AimMode::None);
	Movement->MoveADSIntent.Reset();
	Movement->CurrentPace = EIP1Pace::Sprinting;
	Weapon->StartAimingDownSights();
	TestFalse(TEXT("An ADS press is rejected during a resolved sprint"), Weapon->IsAimingDownSights());
	Movement->MoveADSIntent = true;
	TestEqual(TEXT("The received ADS hint cannot bypass the sprint check"), Movement->GetMaxSpeed(), Settings.SprintSpeed);
	Movement->MoveADSIntent.Reset();
	Movement->CurrentPace = EIP1Pace::Running;
	Weapon->StopAimingDownSights();

	const float HipFOV = Character->GetFirstPersonCameraComponent()->FieldOfView;
	Character->bClientUpdating = true;
	ADSMove->PrepMoveFor(Character);
	Movement->MoveADSIntent = (ADSMove->GetCompressedFlags() & FSavedMove_IP1::ADSMovementFlag) != 0;
	TestEqual(TEXT("Replaying ADS uses the recorded cap after releasing the real input"), Movement->GetMaxSpeed(), Settings.StandingADSSpeed);
	Movement->MoveADSIntent.Reset();
	Character->bClientUpdating = false;
	TestFalse(TEXT("Replay leaves the live weapon mode alone"), Weapon->IsAimingDownSights());
	TestEqual(TEXT("Replay leaves the camera alone"), Character->GetFirstPersonCameraComponent()->FieldOfView, HipFOV);
	ADSMove->Clear();
	TestFalse(TEXT("Recycled saved moves clear the ADS bit"), (ADSMove->GetCompressedFlags() & FSavedMove_IP1::ADSMovementFlag) != 0);

	Weapon->StartAimingDownSights();
	Weapon->UnequipWeapon();
	Movement->MoveADSIntent = true;
	TestFalse(TEXT("An unequipped weapon cannot validate an in-flight ADS hint"), Movement->IsUsingADSMovementLimit());
	Movement->MoveADSIntent.Reset();
	TestEqual(TEXT("Unequip restores hip speed"), Movement->GetMaxSpeed(), Settings.RunSpeed);
	Movement->DisableMovement();
	TestEqual(TEXT("Disabled movement retains its native zero speed"), Movement->GetMaxSpeed(), 0.0f);
	return true;
}

#endif
