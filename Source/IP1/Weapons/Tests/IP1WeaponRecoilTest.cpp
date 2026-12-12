#if WITH_DEV_AUTOMATION_TESTS

#include "IP1/Weapons/IP1WeaponComponent.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Player/IP1PlayerState.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1WeaponRecoilTest, "IP1.Weapons.Recoil",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1WeaponRecoilTest::RunTest(const FString& Parameters)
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
	Character->GetFirstPersonCameraComponent()->Activate();
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	UIP1WeaponComponent* Weapon = Character->WeaponComponent;
	Weapon->EquipWeapon(Character);
	Weapon->SetServerAmmo(5, 10);
	Weapon->Recoil.YawPerShot = FVector2D::ZeroVector;
	const double HipPitch = Weapon->Recoil.PitchPerShot;
	const double ADSPitch = HipPitch * Weapon->Recoil.ADSMultiplier;
	Weapon->MinAimDirectionDot = 0.999999f;
	const FTransform AuthoredOffset(FRotator(0.0, 8.0, 0.0), FVector(12.0, 2.0, 1.0));
	Weapon->SetRelativeTransform(AuthoredOffset);
	if (!TestTrue(TEXT("Fixture permits recoil"), Weapon->GetLocalRecoilController() == Controller))
	{
		return false;
	}

	FVector ViewLocation;
	FVector DirectionBefore;
	TestTrue(TEXT("An eligible shot can sample the current view"), Weapon->ReadLocalShot(ViewLocation, DirectionBefore, false));
	Weapon->Fire();
	TestEqual(TEXT("Local authority validates the original direction before recoil"), Weapon->GetCurrentAmmo(), 4);
	TestTrue(TEXT("One shot applies one pitch impulse"), FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Y, HipPitch, 0.001));
	TestTrue(TEXT("One shot sets one visual kick target"), Weapon->VisualTranslationTarget.Equals(Weapon->Recoil.VisualTranslationPerShot));
	FVector DirectionAfter;
	TestTrue(TEXT("Follow-up aim can be sampled before the camera cache updates"), Weapon->ReadLocalShot(ViewLocation, DirectionAfter, false));
	TestTrue(TEXT("The next shot uses recoiled aim"), DirectionAfter.Z > DirectionBefore.Z + 0.01);

	{
		const double ShotTime = World->TimeSeconds;
		const double ShakeEndTime = Weapon->CameraShakeEndTime;
		ON_SCOPE_EXIT
		{
			World->TimeSeconds = ShotTime;
			Weapon->CameraShakeEndTime = ShakeEndTime;
		};
		World->TimeSeconds = ShotTime + Weapon->Recoil.CameraShakeDuration / 6.0f;
		const FRotator ControlBeforeShake = Controller->GetControlRotation();
		FMinimalViewInfo ShakenView;
		Character->CalcCamera(0.0f, ShakenView);
		TestEqual(TEXT("Camera shake leaves control rotation alone"), Controller->GetControlRotation(), ControlBeforeShake);
		FVector AimDuringShake;
		TestTrue(TEXT("Camera shake leaves the next shot direction alone"),
			Weapon->ReadLocalShot(ViewLocation, AimDuringShake, false) && AimDuringShake.Equals(DirectionAfter, 1.e-6));
		Weapon->CameraShakeEndTime = ShotTime;
		FMinimalViewInfo UnshakenView;
		Character->CalcCamera(0.0f, UnshakenView);
		TestFalse(TEXT("The first-person view shakes after firing"), ShakenView.Rotation.Equals(UnshakenView.Rotation, 0.001));
		Weapon->CameraShakeEndTime = ShakeEndTime;
		World->TimeSeconds = ShakeEndTime + 0.01;
		TestTrue(TEXT("The shake returns to zero after its duration"), Weapon->GetCameraShakeOffset().IsZero());
	}

	const auto AdvanceRecoil = [World, Weapon](double DeltaSeconds)
	{
		Weapon->LastRecoilUpdateTime = Weapon->LastVisualRecoilUpdateTime = World->GetTimeSeconds() - DeltaSeconds;
		Weapon->UpdateRecoil();
	};
	USkeletalMeshComponent* Arms = Character->GetMesh1P();
	const FTransform ArmsBeforeRecoil = Arms->GetComponentTransform();
	const FTransform WeaponBeforeRecoil = Weapon->GetComponentTransform();
	const FMatrix WeaponToArms = WeaponBeforeRecoil.ToMatrixWithScale() * ArmsBeforeRecoil.ToInverseMatrixWithScale();
	AdvanceRecoil(1.0 / 60.0);
	TestTrue(TEXT("Aim holds before the recovery delay"), FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Y, HipPitch, 0.001));
	TestFalse(TEXT("Visual kick moves the render transform"), Weapon->GetVisualRecoilTransform().Equals(FTransform::Identity));
	TestTrue(TEXT("The authored relative transform is preserved"), Weapon->GetRelativeTransform().Equals(AuthoredOffset));
	TestFalse(TEXT("The render transform is separate from the collision transform"),
		Weapon->GetRenderMatrix().Equals(Weapon->GetComponentTransform().ToMatrixWithScale()));
	TestTrue(TEXT("The hands keep their grip throughout the visual kick"),
		(WeaponToArms * Arms->GetRenderMatrix()).Equals(Weapon->GetRenderMatrix()));
	TestTrue(TEXT("Visual recoil leaves the arms and weapon attachment transforms in place"),
		Arms->GetComponentTransform().Equals(ArmsBeforeRecoil) && Weapon->GetComponentTransform().Equals(WeaponBeforeRecoil));

	USkeletalMesh* RifleMesh = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Weapons/M1_Garand/SK_M1Garand.SK_M1Garand"));
	if (TestNotNull(TEXT("The reference rifle exists"), RifleMesh))
	{
		Weapon->SetSkeletalMeshAsset(RifleMesh);
		const FTransform Sight = Weapon->GetSocketTransform(Weapon->ADSSettings.SightSocketName, RTS_Component);
		const FTransform Kick = Weapon->GetVisualRecoilTransform();
		const FVector TravelInSight = Sight.InverseTransformVectorNoScale(Kick.GetTranslation());
		const FVector SightForward = Sight.GetUnitAxis(EAxis::X);
		TestTrue(TEXT("The Garand sight points along mesh +Y"), SightForward.Y > 0.99);
		const FVector ForwardAfterKick = Kick.TransformVectorNoScale(SightForward);
		TestTrue(TEXT("The Garand kicks right by a quarter of its rearward travel"),
			TravelInSight.X < 0.0 && FMath::IsNearlyEqual(TravelInSight.Y, -TravelInSight.X * 0.25, 0.001));
		TestTrue(TEXT("The Garand's muzzle rises relative to the receiver"),
			FVector::DotProduct(ForwardAfterKick - SightForward, Sight.GetUnitAxis(EAxis::Z)) > 0.0);
		Weapon->SetSkeletalMeshAsset(nullptr);
	}

	const double PartiallyCompensatedPitch = HipPitch * 0.5;
	Controller->SetControlRotation(FRotator(PartiallyCompensatedPitch, 15.0, 0.0));
	AdvanceRecoil(1.0 / 60.0);
	TestTrue(TEXT("Opposing look retires only the pitch it counters"),
		FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Y, PartiallyCompensatedPitch, 0.001));
	Controller->SetControlRotation(FRotator(-0.6, 15.0, 0.0));
	Weapon->AimRecoveryStartTime = -10.0;
	AdvanceRecoil(0.5);
	TestTrue(TEXT("Full compensation leaves the player's new aim intact"), Controller->GetControlRotation().Equals(FRotator(-0.6, 15.0, 0.0), 0.001));
	TestTrue(TEXT("Full compensation retires the aiming offset"), Weapon->GetAimRecoilOffset().IsZero());

	const double PitchLimit = Controller->PlayerCameraManager ? Controller->PlayerCameraManager->ViewPitchMax : 89.9;
	Controller->SetControlRotation(FRotator(PitchLimit - 0.1, 0.0, 0.0));
	for (int32 Shot = 0; Shot < 10; ++Shot)
	{
		Weapon->ApplyShotRecoil();
	}
	TestTrue(TEXT("The pitch limit creates no hidden recoil"), FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Y, 0.1, 0.001));
	TestTrue(TEXT("Repeated kick respects its translation cap"), Weapon->VisualTranslationTarget.Size() <= Weapon->Recoil.MaxVisualTranslation + 0.001);
	TestTrue(TEXT("Repeated kick respects its rotation cap"), Weapon->VisualRotationTarget.Size() <= Weapon->Recoil.MaxVisualRotation + 0.001);
	Weapon->ClearRecoil();
	Controller->SetControlRotation(FRotator::ZeroRotator);
	for (int32 Shot = 0; Shot < 20; ++Shot)
	{
		Weapon->ApplyShotRecoil();
	}
	TestTrue(TEXT("Sustained aiming recoil reaches its configured cap"),
		FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Size(), static_cast<double>(Weapon->Recoil.MaxAimOffset), 0.001));

	FTransform ReferenceVisual;
	FVector2D ReferenceAim;
	for (const int32 Fps : {30, 60, 120})
	{
		Weapon->ClearRecoil();
		Controller->SetControlRotation(FRotator::ZeroRotator);
		Weapon->ApplyShotRecoil();
		Weapon->AimRecoveryStartTime = -10.0;
		for (int32 Frame = 0; Frame < Fps / 5; ++Frame)
		{
			AdvanceRecoil(1.0 / Fps);
		}
		if (Fps == 30)
		{
			ReferenceVisual = Weapon->GetVisualRecoilTransform();
			ReferenceAim = Weapon->GetAimRecoilOffset();
		}
		TestTrue(TEXT("Fixed elapsed recovery agrees across frame rates"), ReferenceVisual.Equals(Weapon->GetVisualRecoilTransform(), 0.001) &&
			ReferenceAim.Equals(Weapon->GetAimRecoilOffset(), 0.001));
		TestTrue(TEXT("The hands keep their grip during recovery"),
			(WeaponToArms * Arms->GetRenderMatrix()).Equals(Weapon->GetRenderMatrix()));
	}
	const FRotator ViewBeforeUnequip = Controller->GetControlRotation();

	Weapon->UnequipWeapon();
	TestTrue(TEXT("Unequip clears the render offset"), Weapon->GetVisualRecoilTransform().Equals(FTransform::Identity));
	TestTrue(TEXT("Unequip restores the arms' base render matrix"),
		Arms->GetRenderMatrix().Equals(Arms->GetComponentTransform().ToMatrixWithScale()));
	TestFalse(TEXT("Unequip cancels recoil updates"), Weapon->RecoilUpdateHandle.IsValid());
	TestTrue(TEXT("Unequip keeps the current view"), Controller->GetControlRotation().Equals(ViewBeforeUnequip));

	Weapon->EquipWeapon(Character);
	Weapon->LastServerFireTime = -10.0;
	World->GetTimerManager().ClearTimer(Weapon->FireTimerHandle);
	Weapon->ResetFireDelay();
	Weapon->SetServerAmmo(0, 10);
	Weapon->Fire();
	TestFalse(TEXT("Dry fire starts no recoil updates"), Weapon->RecoilUpdateHandle.IsValid());
	TestTrue(TEXT("Dry fire does not arm a camera shake"), Weapon->CameraShakeEndTime <= Weapon->CameraShakeStartTime);

	Weapon->SetServerAmmo(3, 10);
	Weapon->FireMode = EIP1FireMode::Automatic;
	Controller->SetControlRotation(FRotator::ZeroRotator);
	Weapon->SetLocalAimMode(EIP1AimMode::ADS);
	Weapon->StartFire();
	TestEqual(TEXT("Automatic fire accepts one shot"), Weapon->GetCurrentAmmo(), 2);
	TestTrue(TEXT("ADS reduces the automatic shot's recoil once"), FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Y, ADSPitch, 0.001));
	TestTrue(TEXT("ADS scales camera shake at the shot"),
		Weapon->ActiveCameraShakeAmplitude.Equals(Weapon->Recoil.CameraShakeAmplitude * Weapon->Recoil.ADSMultiplier, 0.001));
	Weapon->SetLocalAimMode(EIP1AimMode::None);
	TestTrue(TEXT("Leaving ADS preserves accumulated recoil"), FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Y, ADSPitch, 0.001));
	Weapon->LastServerFireTime = -10.0;
	World->GetTimerManager().ClearTimer(Weapon->FireTimerHandle);
	Weapon->ResetFireDelay();
	Weapon->TryAutomaticShot();
	TestEqual(TEXT("Held automatic fire accepts a follow-up"), Weapon->GetCurrentAmmo(), 1);
	TestTrue(TEXT("The follow-up adds one hip-fire impulse"), FMath::IsNearlyEqual(Weapon->GetAimRecoilOffset().Y, ADSPitch + HipPitch, 0.001));
	Weapon->StopFire();
	AdvanceRecoil(1.0 / 60.0);
	Weapon->SetServerReloading(true);
	TestTrue(TEXT("Reload leaves the displayed offset in place to settle"), !Weapon->GetVisualRecoilTransform().Equals(FTransform::Identity));
	TestTrue(TEXT("Reload clears the remaining kick target"), Weapon->VisualTranslationTarget.IsZero() && Weapon->VisualRotationTarget.IsZero());
	Weapon->SetServerReloading(false);
	PlayerState->SetLifeState(EIP1PlayerLifeState::Downed);
	AdvanceRecoil(1.0 / 60.0);
	TestFalse(TEXT("Downing stops updates"), Weapon->RecoilUpdateHandle.IsValid());
	TestTrue(TEXT("Downing clears presentation"), Weapon->GetVisualRecoilTransform().Equals(FTransform::Identity));
	return true;
}

#endif
