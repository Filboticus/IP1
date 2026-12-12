#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Player/IP1PlayerState.h"
#include "IP1/Weapons/IP1ADSAlignment.h"
#include "IP1/Weapons/IP1WeaponComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1ADSAlignmentTest, "IP1.Weapons.ADS.Alignment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1ADSAlignmentTest::RunTest(const FString& Parameters)
{
	constexpr double Tolerance = 1.e-6;
	const FTransform Frame(FRotator(-7.0, 35.0, 13.0), FVector(100.0, 42.0, -68.0));
	const FTransform Target(FRotator(14.0, -28.0, 12.0), FVector(10.0, -15.0, 23.0));

	FTransform Correction;
	TestTrue(TEXT("An aligned sight solves"), IP1ADSAlignment::TrySolve(Target, Target, Frame, Correction));
	TestTrue(TEXT("An aligned sight needs no correction"), Correction.Equals(FTransform::Identity, Tolerance));

	const auto VerifyAlignment = [this, &Frame, &Target](const TCHAR* Case, const FTransform& Sight)
	{
		FTransform Result;
		TestTrue(FString::Printf(TEXT("%s solves"), Case), IP1ADSAlignment::TrySolve(Sight, Target, Frame, Result));
		const FTransform Aligned = Sight * Frame.Inverse() * Result * Frame;
		TestTrue(FString::Printf(TEXT("%s position"), Case), Aligned.GetLocation().Equals(Target.GetLocation(), Tolerance));
		TestTrue(FString::Printf(TEXT("%s orientation"), Case), Aligned.GetRotation().Equals(Target.GetRotation(), Tolerance));
		return Result;
	};

	VerifyAlignment(TEXT("Translation"), FTransform(Target.GetRotation(), FVector(-22.0, 8.0, 62.0)));
	VerifyAlignment(TEXT("Rotation"), FTransform(FRotator(9.0, 80.0, 30.0), Target.GetLocation()));
	const FTransform Sight(FRotator(9.0, 80.0, 30.0), FVector(-22.0, 8.0, 62.0));
	const FTransform Combined = VerifyAlignment(TEXT("Combined translation and rotation"), Sight);

	const FTransform WorldMove(FRotator(28.0, 97.0, -18.0), FVector(8400.0, -3600.0, 30.0));
	TestTrue(TEXT("Moving the whole rig solves"),
		IP1ADSAlignment::TrySolve(Sight * WorldMove, Target * WorldMove, Frame * WorldMove, Correction));
	TestTrue(TEXT("Moving the whole rig preserves the frame-local correction"), Correction.Equals(Combined, Tolerance));

	FIP1WeaponADSSettings Settings;
	Settings.EyeDistance = 19.0f;
	Settings.SightLocationOffset = FVector(-3.0, 4.0, 2.0);
	Settings.SightRotationOffset = FRotator(12.0, 90.0, -16.0);
	const FTransform DesiredInCamera = IP1ADSAlignment::MakeDesiredSightInCamera(Settings);
	TestEqual(TEXT("Eye distance and location tuning add in camera axes before rotation"),
		DesiredInCamera.GetLocation(), FVector(16.0, 4.0, 2.0));
	const FTransform DesiredInWorld = DesiredInCamera * Frame;
	TestTrue(TEXT("Sight origin uses camera axes with a rotated camera"),
		DesiredInWorld.GetLocation().Equals(Frame.TransformPositionNoScale(FVector(16.0, 4.0, 2.0)), Tolerance));
	TestTrue(TEXT("Sight rotation is relative to the camera orientation"),
		DesiredInWorld.GetRotation().Equals(Frame.GetRotation() * Settings.SightRotationOffset.Quaternion(), Tolerance));

	const auto VerifyFailure = [this, &Combined](const TCHAR* Case,
		const FTransform& BadSight, const FTransform& BadTarget, const FTransform& BadFrame)
	{
		FTransform Result = Combined;
		TestFalse(Case, IP1ADSAlignment::TrySolve(BadSight, BadTarget, BadFrame, Result));
		TestTrue(TEXT("Failure clears the previous correction"), Result.Equals(FTransform::Identity));
	};

	VerifyFailure(TEXT("Reject zero scale in the sight"), FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector),
		Target, Frame);
	VerifyFailure(TEXT("Reject nonuniform scale in the target"), Sight,
		FTransform(FQuat::Identity, FVector::ZeroVector, FVector(1.0, 2.0, 1.0)), Frame);
	VerifyFailure(TEXT("Reject mirrored reference frame"), Sight, Target,
		FTransform(FQuat::Identity, FVector::ZeroVector, FVector(1.0, -1.0, 1.0)));
	VerifyFailure(TEXT("Reject invalid sight rotation"), FTransform(FQuat(0.0, 0.0, 0.0, 0.0)), Target, Frame);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1ADSReferenceTest, "IP1.Weapons.ADS.RifleReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1ADSReferenceTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* ArmsMesh = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/FirstPersonArms/Character/Mesh/SK_Mannequin_Arms.SK_Mannequin_Arms"));
	USkeletalMesh* RifleMesh = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Weapons/M1_Garand/SK_M1Garand.SK_M1Garand"));
	if (!TestNotNull(TEXT("First-person arms"), ArmsMesh) || !TestNotNull(TEXT("Reference rifle"), RifleMesh))
	{
		return false;
	}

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
	Character->GetMesh1P()->SetSkeletalMeshAsset(ArmsMesh);
	Character->DispatchBeginPlay();
	UCameraComponent* Camera = Character->GetFirstPersonCameraComponent();
	Camera->Activate(true);

	UIP1WeaponComponent* Weapon = Character->WeaponComponent;
	Weapon->EquipWeapon(Character);
	FTransform Correction(FVector(20.0, 0.0, 0.0));
	TestFalse(TEXT("A weapon with no mesh has no alignment"), Weapon->TryGetADSAlignmentTransform(Correction));
	TestTrue(TEXT("No mesh returns identity"), Correction.Equals(FTransform::Identity));

	Weapon->SetSkeletalMeshAsset(ArmsMesh);
	TestFalse(TEXT("A mesh without a sight socket has no alignment"), Weapon->HasValidADSSightReference());

	Weapon->SetSkeletalMeshAsset(RifleMesh);
	TestTrue(TEXT("The equipped rifle provides alignment"), Weapon->TryGetADSAlignmentTransform(Correction));

	USkeletalMeshComponent* Arms = Character->GetMesh1P();
	USceneComponent* ADSLayer = Arms->GetAttachParent();
	USceneComponent* SwayPivot = ADSLayer->GetAttachParent();
	const FTransform AuthoredHip(FRotator(5.0, -10.0, 3.0), FVector(0.0, 0.0, -162.5));
	Arms->SetRelativeTransform(AuthoredHip);
	SwayPivot->SetRelativeLocation(FVector(12.0, -3.0, 5.0));
	Weapon->MuzzleSocketName = TEXT("root");
	Weapon->ADSSettings.AimInDuration = 1.0f;
	Weapon->ADSSettings.AimOutDuration = 1.0f;

	const FTransform DesiredSight = IP1ADSAlignment::MakeDesiredSightInCamera(Weapon->GetADSSettings());
	const FTransform NeutralFrameInCamera(SwayPivot->GetRelativeLocation());
	const auto SightMatchesTarget = [&]()
	{
		const FTransform TargetInWorld = DesiredSight * NeutralFrameInCamera.Inverse() * SwayPivot->GetComponentTransform();
		const FTransform Sight = Weapon->GetSocketTransform(Weapon->ADSSettings.SightSocketName);
		return Sight.GetLocation().Equals(TargetInWorld.GetLocation(), 1.e-4) &&
			Sight.GetRotation().Equals(TargetInWorld.GetRotation(), 1.e-5);
	};
	if (!TestTrue(TEXT("A translated sway pivot and authored hip pose solve"), Weapon->TryGetADSAlignmentTransform(Correction)))
	{
		return false;
	}
	TestTrue(TEXT("The ADS layer starts at exact identity"), ADSLayer->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
	TestEqual(TEXT("The hip rig starts at the default FOV"), Camera->FieldOfView, Weapon->DefaultFOV);
	const FTransform CameraRelative = Camera->GetRelativeTransform();
	SwayPivot->SetRelativeRotation(FRotator(12.0, 21.0, -5.0));
	const FQuat SwayRotation = SwayPivot->GetRelativeRotation().Quaternion();
	FTransform SwayedCorrection;
	TestTrue(TEXT("The rifle aligns with the sway pivot rotated"), Weapon->TryGetADSAlignmentTransform(SwayedCorrection));
	TestTrue(TEXT("Pivot sway does not change the correction"), SwayedCorrection.Equals(Correction));

	const FVector HipMuzzle = Weapon->GetSocketLocation(Weapon->MuzzleSocketName);
	Weapon->StartAimingDownSights();
	World->TimeSeconds = 0.5;
	Weapon->UpdateAiming();
	const FTransform Halfway = ADSLayer->GetRelativeTransform();
	TestTrue(TEXT("Half ADS translates halfway"), Halfway.GetTranslation().Equals(Correction.GetTranslation() * 0.5));
	TestTrue(TEXT("Half ADS rotates halfway by angle"), FMath::IsNearlyEqual(
		Halfway.GetRotation().AngularDistance(FQuat::Identity),
		0.5 * Correction.GetRotation().AngularDistance(FQuat::Identity), 1.e-6));
	TestEqual(TEXT("The layer uses unit scale"), Halfway.GetScale3D(), FVector::OneVector);
	TestEqual(TEXT("FOV reaches its midpoint alongside the pose"), Camera->FieldOfView,
		FMath::Lerp(Weapon->DefaultFOV, Weapon->ADSZoomedFOV, 0.5f));

	Weapon->StopAimingDownSights();
	TestTrue(TEXT("A mid-transition reversal preserves the current pose"), ADSLayer->GetRelativeTransform().Equals(Halfway));
	World->TimeSeconds = 0.75;
	Weapon->UpdateAiming();
	Weapon->StartAimingDownSights();
	World->TimeSeconds = 1.5;
	Weapon->UpdateAiming();
	const FTransform FullADS = ADSLayer->GetRelativeTransform();
	TestTrue(TEXT("Full ADS applies the sway-local correction"), FullADS.Equals(Correction, 1.e-6));
	TestEqual(TEXT("Full ADS applies ADS FOV alongside the aligned pose"), Camera->FieldOfView, Weapon->ADSZoomedFOV);
	TestTrue(TEXT("ADS leaves the camera's relative transform intact"), Camera->GetRelativeTransform().Equals(CameraRelative, 0.0));
	TestTrue(TEXT("The live sight reaches the target position and orientation under sway"), SightMatchesTarget());
	TestTrue(TEXT("ADS leaves the outer sway rotation intact"), SwayPivot->GetRelativeRotation().Quaternion().Equals(SwayRotation));
	TestTrue(TEXT("ADS leaves the authored arms offset intact"), Arms->GetRelativeTransform().Equals(AuthoredHip));
	TestTrue(TEXT("Solving with the layer applied preserves the original correction"), Weapon->TryGetADSAlignmentTransform(Correction) && Correction.Equals(FullADS));
	Weapon->StartSteadyAim();
	TestTrue(TEXT("Steady aim keeps the full correction"), ADSLayer->GetRelativeTransform().Equals(FullADS));

	TestFalse(TEXT("The visible rig moves the evaluated muzzle"), Weapon->GetSocketLocation(Weapon->MuzzleSocketName).Equals(HipMuzzle));
	FVector EyeLocation;
	FRotator EyeRotation;
	Character->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	FVector ShotDirection;
	TestTrue(TEXT("The local authority accepts an ADS shot"), Weapon->TryServerShot(EyeLocation, Controller->GetControlRotation().Vector(), ShotDirection));
	TestTrue(TEXT("Authority uses the uncorrected evaluated muzzle"), Weapon->GetLastShotResolution().ShotStart.Equals(HipMuzzle, 1.e-5));

	Weapon->ADSSettings.SightSocketName = TEXT("MissingADSSight");
	Weapon->UpdateAiming();
	TestTrue(TEXT("Losing the sight at full aim restores hip"), ADSLayer->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
	TestEqual(TEXT("Missing sight keeps the existing aim blend"), Weapon->GetADSAlpha(), 1.0f);
	Weapon->ADSSettings.SightSocketName = FIP1WeaponADSSettings().SightSocketName;
	Weapon->UpdateAiming();
	TestTrue(TEXT("Restoring the configuration reapplies ADS"), ADSLayer->GetRelativeTransform().Equals(FullADS));

	Camera->Deactivate();
	TestFalse(TEXT("An inactive first-person camera has no alignment"), Weapon->HasValidADSSightReference());
	Weapon->UpdateAiming();
	TestTrue(TEXT("An inactive camera restores hip"), ADSLayer->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
	Camera->Activate(true);

	for (int32 Cycle = 0; Cycle < 3; ++Cycle)
	{
		Weapon->StopAimingDownSights();
		World->TimeSeconds += 1.0;
		Weapon->UpdateAiming();
		TestTrue(TEXT("Aim-out returns to exact identity"), ADSLayer->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
		Weapon->StartAimingDownSights();
		World->TimeSeconds += 1.0;
		Weapon->UpdateAiming();
		TestTrue(TEXT("Repeated aim-in reaches the same correction"), ADSLayer->GetRelativeTransform().Equals(FullADS, 1.e-6));
	}

	UAnimSequence* RifleIdle = LoadObject<UAnimSequence>(nullptr, TEXT(
		"/Game/Weapons/M1_Garand/Animations/Anim_M1Garand_Idle_Loop.Anim_M1Garand_Idle_Loop"));
	if (!TestNotNull(TEXT("Garand idle animation"), RifleIdle))
	{
		return false;
	}

	Weapon->PlayAnimation(RifleIdle, true);
	Weapon->TickAnimation(0.0f, false);
	Weapon->RefreshBoneTransforms();
	Weapon->UpdateAiming();
	TestFalse(TEXT("Evaluating Garand idle changes the reference-pose correction"),
		ADSLayer->GetRelativeTransform().Equals(FullADS, 1.e-5));
	TestTrue(TEXT("The animated Garand sight reaches the intended eye relief and axes"), SightMatchesTarget());

	USceneComponent* LeanRoot = Camera->GetAttachParent();
	LeanRoot->GetAttachParent()->AddLocalOffset(FVector(0.0, 0.0, -48.0));
	LeanRoot->SetRelativeLocationAndRotation(FVector(0.0, 22.0, 0.0), FRotator(0.0, 0.0, 15.0));
	Weapon->UpdateAiming();
	TestTrue(TEXT("Moving and rolling the camera rig preserves animated sight alignment"), SightMatchesTarget());

	Weapon->StopAimingDownSights();
	World->TimeSeconds += 1.0;
	Weapon->UpdateAiming();
	TestTrue(TEXT("The animated hold returns to the exact authored hip placement"),
		ADSLayer->GetRelativeTransform().Equals(FTransform::Identity, 0.0) && Arms->GetRelativeTransform().Equals(AuthoredHip));
	Weapon->StartAimingDownSights();
	World->TimeSeconds += 1.0;
	Weapon->UpdateAiming();
	TestTrue(TEXT("Repeated ADS with the animated hold stays aligned"), SightMatchesTarget());

	Weapon->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	TestFalse(TEXT("A detached rifle has no alignment"), Weapon->TryGetADSAlignmentTransform(Correction));
	TestTrue(TEXT("Detachment returns identity"), Correction.Equals(FTransform::Identity));
	TestTrue(TEXT("Detachment restores the ADS layer immediately"), ADSLayer->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
	TestEqual(TEXT("Detachment restores hip FOV immediately"), Camera->FieldOfView, Weapon->DefaultFOV);
	return true;
}

#endif
