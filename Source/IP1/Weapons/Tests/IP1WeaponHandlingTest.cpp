#if WITH_DEV_AUTOMATION_TESTS

#include "IP1/Weapons/IP1WeaponComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Character/IP1HealthComponent.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "IP1/Player/IP1PlayerState.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1WeaponHandlingMathTest, "IP1.Weapons.Handling.Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1WeaponHandlingMathTest::RunTest(const FString& Parameters)
{
	using namespace IP1WeaponHandling;
	const FIP1MovementSettings Movement;
	TestEqual(TEXT("Rest has no movement modifier"), MovementMultiplier(EIP1Stance::Standing, Movement, 0, 1.5, 2.0), 1.0);
	TestEqual(TEXT("Walk speed uses walking modifier"), MovementMultiplier(EIP1Stance::Standing, Movement, Movement.WalkSpeed, 1.5, 2.0), 1.5);
	TestEqual(TEXT("Run speed uses running modifier"), MovementMultiplier(EIP1Stance::Standing, Movement, Movement.RunSpeed, 1.5, 2.0), 2.0);
	TestEqual(TEXT("Crouch speed uses its own cap"), MovementMultiplier(EIP1Stance::Crouching, Movement, Movement.CrouchSpeed, 1.5, 2.0), 1.5);
	TestEqual(TEXT("Half prone speed applies half the walking increase"),
		MovementMultiplier(EIP1Stance::Prone, Movement, Movement.ProneSpeed * 0.5, 1.5, 2.0), 1.25);
	TestEqual(TEXT("Prone selects the prone modifier"), StanceMultiplier(EIP1Stance::Prone, 1.0, 0.8, 0.6), 0.6);

	const FVector Base(0.6, 0.0, 0.8);
	TestEqual(TEXT("Zero spread preserves aim"), SampleCone(Base, 0.0, 0.8, 0.2), Base);
	const double MinDot = FMath::Cos(FMath::DegreesToRadians(MaxSpread));
	FRandomStream Random(1987);
	int32 InnerHalf = 0;
	constexpr int32 SampleCount = 8192;
	bool bAllSamplesInCone = true;
	for (int32 Index = 0; Index < SampleCount; ++Index)
	{
		const FVector Sample = SampleCone(Base, MaxSpread, Random.GetFraction(), Random.GetFraction());
		const double Cosine = FVector::DotProduct(Sample, Base);
		bAllSamplesInCone &= Cosine >= MinDot - 1e-9 && Sample.IsUnit(1e-9);
		InnerHalf += Cosine > (1.0 + MinDot) * 0.5 ? 1 : 0;
	}
	TestTrue(TEXT("All samples are unit vectors inside the cone"), bAllSamplesInCone);
	TestTrue(TEXT("Equal solid-angle rings receive equal mass"), FMath::Abs(InnerHalf / double(SampleCount) - 0.5) < 0.02);

	const FQuat RolledView = FRotator(25.0, 75.0, 12.0).Quaternion();
	const FRotator Sway = SampleSway(FIP1WeaponHandlingSettings(), 1.0, 0.6);
	const FQuat SwayedView = ComposeSway(RolledView, Sway);
	const FQuat ServerBase = RolledView.GetForwardVector().Rotation().Quaternion();
	TestTrue(TEXT("A rolled camera and the server's forward-only basis agree"),
		SwayedView.GetForwardVector().Equals(ComposeSway(ServerBase, Sway).GetForwardVector(), 1e-9));
	TestFalse(TEXT("One sway changes forward"), SwayedView.GetForwardVector().Equals(RolledView.GetForwardVector(), 1e-4));
	TestFalse(TEXT("Applying sway twice changes the result"), ComposeSway(SwayedView, Sway).Equals(SwayedView, 1e-4));
	const FRotator CappedSway = SampleSway(FIP1WeaponHandlingSettings(), 100.0, 0.6);
	TestTrue(TEXT("Sway magnitude stays within the authored safety bound"), FVector2D(CappedSway.Pitch, CappedSway.Yaw).Size() <= MaxSway);
	const FIP1WeaponHandlingSettings Handling;
	const double CappedScale = SwayTargetScale(Handling, 16.0, false);
	TestEqual(TEXT("Steady aim still reduces an ADS envelope at the cap"), SwayTargetScale(Handling, 16.0, true),
		CappedScale * Handling.SteadyAimSwayMultiplier);

	for (int32 Fps : {30, 60, 120})
	{
		FTransition Amplitude{1.0, 1.0, 0.0};
		Amplitude.Retarget(0.3, 0.0, 10.0);
		double Steady = 1.0;
		for (int32 Frame = 1; Frame <= Fps / 5; ++Frame)
		{
			const double NewValue = Amplitude.Get(double(Frame) / Fps, 10.0);
			TestTrue(TEXT("Steady aim transitions monotonically"), NewValue < Steady && NewValue > 0.3);
			Steady = NewValue;
		}
		TestTrue(TEXT("Equal elapsed time gives equal amplitude"), FMath::IsNearlyEqual(Steady, 0.3 + 0.7 * FMath::Exp(-2.0)));
		Amplitude.Retarget(1.0, 0.2, 10.0);
		TestEqual(TEXT("Releasing steady aim has no discontinuity"), Amplitude.Get(0.2, 10.0), Steady);
		TestTrue(TEXT("Releasing steady aim restores sway"), Amplitude.Get(0.4, 10.0) > Steady);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1WeaponHandlingTest, "IP1.Weapons.Handling.Authority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1WeaponHandlingTest::RunTest(const FString& Parameters)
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
	// This fixture skips game initialization, which normally activates the inherited camera.
	Character->GetFirstPersonCameraComponent()->Activate();
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	UIP1WeaponComponent* Weapon = Character->WeaponComponent;
	Weapon->EquipWeapon(Character);
	Weapon->SetServerAmmo(5, 10);
	TestEqual(TEXT("Stationary hip fire uses the base cone"), Weapon->GetCurrentSpreadHalfAngle(), Weapon->Handling.HipSpreadHalfAngle);
	Weapon->StartAimingDownSights();
	TestEqual(TEXT("ADS retargets the authoritative spread"), Weapon->SpreadTransition.Target, double(Weapon->Handling.ADSSpreadHalfAngle));
	TestEqual(TEXT("ADS starts at the previous spread"), Weapon->GetCurrentSpreadHalfAngle(), Weapon->Handling.HipSpreadHalfAngle);
	Weapon->StartSteadyAim();
	TestEqual(TEXT("Steady aim reduces only sway"), Weapon->SwayTransition.Target, double(Weapon->Handling.SteadyAimSwayMultiplier));
	TestEqual(TEXT("Steady aim keeps the same spread target"), Weapon->SpreadTransition.Target, double(Weapon->Handling.ADSSpreadHalfAngle));
	Weapon->StopAimingDownSights();
	Weapon->Handling.HipSpreadHalfAngle = 0.0f;
	Weapon->Handling.SpreadInterpolationSpeed = 0.0f;
	Weapon->MinAimDirectionDot = 0.999999f;
	FVector EyeLocation;
	FRotator EyeRotation;
	Character->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	const FVector Base = Controller->GetControlRotation().Vector();
	FVector Final = FVector::ZeroVector;
	const double LastShot = Weapon->LastServerFireTime;
	TestFalse(TEXT("Invalid base aim is rejected before handling"), Weapon->TryServerShot(EyeLocation, -Base, Final));
	TestEqual(TEXT("Rejection preserves cadence"), Weapon->LastServerFireTime, LastShot);
	TestEqual(TEXT("Rejection preserves ammo"), Weapon->GetCurrentAmmo(), 5);

	AIP1Character* Target = World->SpawnActor<AIP1Character>(EyeLocation + Base * 600.0, FRotator::ZeroRotator);
	Target->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	const float InitialHealth = Target->GetHealthComponent()->GetCurrentHealth();
	TestTrue(TEXT("Authority accepts the aimed hit"), Weapon->TryServerShot(EyeLocation, Base, Final));
	TestEqual(TEXT("Zero spread and sway preserve the validated direction"), Final, Base);
	TestEqual(TEXT("The trace uses the confirmed direction"), Target->GetHealthComponent()->GetCurrentHealth(),
		InitialHealth - Weapon->WeaponDamage);
	TestTrue(TEXT("Server result records a non-origin muzzle start"), !Weapon->GetLastShotResolution().ShotStart.IsNearlyZero());
	TestTrue(TEXT("Server result records the actual blocking impact"), Weapon->GetLastShotResolution().bBlockingHit);
	TestFalse(TEXT("Clear muzzle path is not marked obstructed"), Weapon->GetLastShotResolution().bMuzzleObstructed);
	TestEqual(TEXT("A hit spends one round"), Weapon->GetCurrentAmmo(), 4);
	Target->SetActorEnableCollision(false);
	Weapon->LastServerFireTime = World->GetTimeSeconds() - 2.0 * Weapon->FireInterval;
	TestTrue(TEXT("Authority accepts a miss"), Weapon->TryServerShot(EyeLocation, Base, Final));
	TestEqual(TEXT("A miss spends one round"), Weapon->GetCurrentAmmo(), 3);

	Weapon->Handling.ADSSpreadHalfAngle = 0.0f;
	Weapon->Recoil.YawPerShot = FVector2D::ZeroVector;
	Weapon->ApplyShotRecoil();
	Weapon->StartAimingDownSights();
	World->TimeSeconds = 0.6;
	const FRotator RecoiledView = Controller->GetControlRotation();
	FMinimalViewInfo View;
	Character->CalcCamera(0.0f, View);
	TestFalse(TEXT("ADS sway rotates the presented view"), View.Rotation.Vector().Equals(RecoiledView.Vector(), 1e-4));
	TestEqual(TEXT("Sway leaves control rotation alone"), Controller->GetControlRotation(), RecoiledView);
	FVector ReadLocation;
	FVector ReadBase;
	TestTrue(TEXT("The aiming client can sample raw aim"), Weapon->ReadLocalShot(ReadLocation, ReadBase, false));
	TestTrue(TEXT("The shot request carries recoil and leaves presentation sway out"), ReadBase.Equals(RecoiledView.Vector(), 1e-9));
	TestTrue(TEXT("Authority accepts an ADS shot with tightly validated raw aim"), Weapon->TryServerShot(EyeLocation, ReadBase, Final));
	TestTrue(TEXT("The local-authority shot and rendered view include one sway"), Final.Equals(View.Rotation.Vector(), 1e-9));
	USceneComponent* SwayPivot = Character->GetMesh1P()->GetAttachParent()->GetAttachParent();
	TestFalse(TEXT("The first-person sight uses the sway pivot"), SwayPivot->GetRelativeRotation().IsZero());
	PlayerState->SetLifeState(EIP1PlayerLifeState::Downed);
	Character->CalcCamera(0.0f, View);
	TestTrue(TEXT("Downing restores the sight pivot"), SwayPivot->GetRelativeRotation().IsZero());
	Weapon->UnequipWeapon();
	TestEqual(TEXT("Unequip clears sway"), Weapon->GetCurrentSwayOffset(), FRotator::ZeroRotator);
	return true;
}

#endif
