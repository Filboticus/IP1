#if WITH_DEV_AUTOMATION_TESTS

#include "IP1/Character/Animation/IP1ProceduralAnimationComponent.h"

#include "Animation/AnimInstance.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "IP1/Player/IP1PlayerState.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1LocomotionTest, "IP1.Animation.Procedural.StanceAndJump",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1LocomotionTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Character = World->SpawnActor<AIP1Character>();
	auto* Controller = World->SpawnActor<APlayerController>();
	Controller->SetAsLocalPlayerController();
	auto* Player = World->SpawnActor<AIP1PlayerState>();
	Player->SetDeploymentState(EIP1DeploymentState::Deployed);
	Player->SetLifeState(EIP1PlayerLifeState::Alive);
	Controller->SetPlayerState(Player);
	Character->PossessedBy(Controller);
	Controller->SetPawn(Character);
	auto* Move = Character->GetIP1CharacterMovement();
	auto* Anim = Character->GetProceduralAnimationComponent();
	Move->SetMovementMode(MOVE_Walking);
	Move->SetDesiredStance(EIP1Stance::Crouching);
	Move->UpdateCharacterStateBeforeMovement(.016f);
	TestTrue(TEXT("Resolved crouch"), Move->IsCrouchingStance());
	auto* Ceiling = NewObject<UBoxComponent>(World->SpawnActor<AActor>());
	Ceiling->InitBoxExtent(FVector(150, 150, 5));
	Ceiling->SetCollisionProfileName(TEXT("BlockAll"));
	Ceiling->SetWorldLocation(Character->GetActorLocation() + FVector(0, 0,
		Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 15));
	Ceiling->RegisterComponent();
	Move->SetDesiredStance(EIP1Stance::Standing);
	TestFalse(TEXT("Full capsule blocked"), Move->CanStand());
	Move->UpdateCharacterStateBeforeMovement(.016f);
	TestTrue(TEXT("Crouch held below ceiling"), Move->IsCrouchingStance());
	Anim->UpdateProceduralAnimation(.2f);
	TestEqual(TEXT("Pose follows actual stance"), Anim->GetProceduralAnimationState().CrouchAlpha, 1.f);
	Ceiling->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Clearance restored"), Move->CanStand());
	Move->UpdateCharacterStateBeforeMovement(.016f);
	TestTrue(TEXT("Queued request stands"), Move->GetCurrentStance() == EIP1Stance::Standing);
	Move->Velocity = FVector(380, 0, 0);
	Anim->UpdateProceduralAnimation(.2f);
	TestEqual(TEXT("Full walk"), Anim->GetProceduralAnimationState().WalkAnimAlpha, 1.f);
	auto LeaveLedge = [&]()
	{
		Move->HandleWalkingOffLedge(FVector::UpVector, FVector::UpVector, Character->GetActorLocation(), .016f);
		Move->SetMovementMode(MOVE_Falling);
	};
	LeaveLedge();
	Anim->UpdateProceduralAnimation(.016f);
	TestEqual(TEXT("No walk in air"), Anim->GetProceduralAnimationState().WalkAnimAlpha, 0.f);
	TestFalse(TEXT("Default cannot jump after ledge"), Character->CanJump());
	Move->SetMovementMode(MOVE_Walking);
	Move->MovementSettings.bEnableCoyoteTime = true;
	LeaveLedge();
	TestTrue(TEXT("Grace allows normal jump validation"), Character->CanJump());
	FNetworkPredictionData_Client_IP1 Prediction(*Move);
	FSavedMovePtr Saved = Prediction.AllocateNewMove();
	Saved->Clear();
	Saved->SetMoveFor(Character, .016f, FVector::ZeroVector, Prediction);
	TestFalse(TEXT("Active grace cannot combine"), Saved->CanCombineWith(Saved, Character, .1f));
	Move->ClearCoyoteTime();
	Move->bRestoreGraceOnReplay = true;
	Saved->PrepMoveFor(Character);
	TestTrue(TEXT("First replay restores grace"), Move->HasCoyoteTime());
	Move->UpdateCharacterStateBeforeMovement(.11f);
	Saved->PrepMoveFor(Character);
	TestFalse(TEXT("Grace expires in simulation time"), Character->CanJump());
	Move->SetMovementMode(MOVE_Walking);
	LeaveLedge();
	Character->Jump();
	Character->CheckJumpInput(.016f);
	TestTrue(TEXT("Jump launched"), Move->Velocity.Z > 0);
	TestFalse(TEXT("Grace consumed"), Move->HasCoyoteTime());
	TestFalse(TEXT("No second jump"), Character->CanJump());
	Controller->UnPossess();
	TestTrue(TEXT("Possession loss resets lag"), Anim->GetProceduralAnimationState().LocationLagPos.IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1ProceduralCurvesTest, "IP1.Animation.Procedural.CurveDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1ProceduralCurvesTest::RunTest(const FString&)
{
	const UClass* Class = LoadClass<AIP1Character>(nullptr,
		TEXT("/Game/Blueprints/Character/BP_IP1Character.BP_IP1Character_C"));
	if (!TestNotNull(TEXT("Character Blueprint"), Class))
	{
		return false;
	}
	const auto& S = Class->GetDefaultObject<AIP1Character>()->GetProceduralAnimationComponent()->Settings;
	auto Check = [this](const UCurveFloat* Curve, const TCHAR* Name, TArray<float> Times, TArray<float> Values)
	{
		if (!TestNotNull(Name, Curve))
		{
			return;
		}
		const auto& Keys = Curve->FloatCurve.GetConstRefOfKeys();
		TestEqual(TEXT("Curve assignment"), Curve->GetName(), FString(TEXT("CF_FP_")) + Name);
		if (!TestEqual(TEXT("Key count"), Keys.Num(), Times.Num()))
		{
			return;
		}
		for (int32 Id = 0; Id < Keys.Num(); ++Id)
		{
			TestEqual(TEXT("Time"), Keys[Id].Time, Times[Id]);
			TestEqual(TEXT("Value"), Keys[Id].Value, Values[Id]);
			TestTrue(TEXT("Cubic"), Keys[Id].InterpMode == RCIM_Cubic);
		}
		TestEqual(TEXT("Matching tangents"), Keys[0].LeaveTangent, Keys.Last().ArriveTangent);
	};
	const TArray<float> Cycle = {0, .15f, .3f, .5f, .65f, .8f, 1};
	Check(S.CrouchCurve, TEXT("Crouch"), {0, 1}, {0, 1});
	// Dip is a designer-tuned one-shot. Only looping curves require matching tangents.
	if (TestNotNull(TEXT("Dip"), S.DipCurve.Get()))
	{
		TestEqual(TEXT("Dip assignment"), S.DipCurve->GetName(), FString(TEXT("CF_FP_Dip")));
		TestEqual(TEXT("Dip starts at rest"), S.DipCurve->GetFloatValue(0), 0.f);
		TestEqual(TEXT("Dip ends at rest"), S.DipCurve->GetFloatValue(1), 0.f);
		float Minimum, Maximum;
		S.DipCurve->FloatCurve.GetValueRange(Minimum, Maximum);
		TestTrue(TEXT("Dip has a normalized peak"), Maximum > 0 && Maximum <= 1.f);
	}
	Check(S.WalkLeftRightCurve, TEXT("Walk_LeftRight"), Cycle, {0, .2f, .65f, 1, .8f, .35f, 0});
	Check(S.WalkUpDownCurve, TEXT("Walk_UpDown"), Cycle, {0, .65f, 1, 0, .65f, 1, 0});
	Check(S.WalkRollCurve, TEXT("Walk_Roll"), Cycle, {.1f, 0, .25f, .75f, 1, .75f, .1f});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1FirstPersonPoseTest, "IP1.Animation.Procedural.EvaluatedPose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1FirstPersonPoseTest::RunTest(const FString&)
{
	auto* Class = LoadClass<AIP1Character>(nullptr,
		TEXT("/Game/Blueprints/Character/BP_IP1Character.BP_IP1Character_C"));
	if (!Class)
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Character = World->SpawnActor<AIP1Character>(Class);
	auto* Controller = World->SpawnActor<APlayerController>();
	Controller->SetAsLocalPlayerController();
	auto* Player = World->SpawnActor<AIP1PlayerState>();
	Player->SetDeploymentState(EIP1DeploymentState::Deployed);
	Player->SetLifeState(EIP1PlayerLifeState::Alive);
	Controller->SetPlayerState(Player);
	Character->PossessedBy(Controller);
	Controller->SetPawn(Character);
	auto* Move = Character->GetIP1CharacterMovement();
	auto* Anim = Character->GetProceduralAnimationComponent();
	auto* Mesh = Character->Mesh1P;
	Move->SetMovementMode(MOVE_Walking);
	Mesh->InitAnim(true);
	if (!TestNotNull(TEXT("Arms Animation Blueprint"), Mesh->GetAnimInstance()))
	{
		return false;
	}
	auto Evaluate = [&](float Delta)
	{
		Anim->UpdateProceduralAnimation(Delta);
		Mesh->TickAnimation(Delta, false);
		Mesh->RefreshBoneTransforms();
		return Mesh->GetSocketTransform(TEXT("root"), RTS_Component);
	};
	const FTransform Base = Evaluate(.016f);
	const FVector CameraPivot = Mesh->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector);
	const FTransform StandingGripPose = Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component);
	const FVector StandingGrip = StandingGripPose.GetLocation();
	auto GripRelativeToHand = [&](FName Hand)
	{
		return Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).GetRelativeTransform(
			Mesh->GetSocketTransform(Hand, RTS_Component));
	};
	const FTransform LeftGrip = GripRelativeToHand(TEXT("hand_l"));
	const FTransform RightGrip = GripRelativeToHand(TEXT("hand_r"));
	auto CheckGrip = [&]()
	{
		TestTrue(TEXT("Support hand stays on stock"), GripRelativeToHand(TEXT("hand_l")).Equals(LeftGrip, .02));
		TestTrue(TEXT("Trigger hand stays on grip"), GripRelativeToHand(TEXT("hand_r")).Equals(RightGrip, .02));
	};
	Anim->HandleJumped();
	const FTransform Peak = Evaluate(.04f);
	CheckGrip();
	const float DipDepth = Anim->GetProceduralAnimationState().DipAlpha * Anim->Settings.MaximumDipDistance;
	TestTrue(TEXT("Graph applies the current dip depth to the shared parent"),
		DipDepth > 0 && (Peak.GetLocation() - Base.GetLocation()).Equals(FVector(0, 0, -DipDepth), .02));
	TestTrue(TEXT("Dip returns to original pose"), Evaluate(.3f).Equals(Base, .02));
	// Isolate the camera-relative offset before exercising both layers together.
	const FRotator Lowering = Anim->Settings.CrouchDipRotation;
	const FRotator Rising = Anim->Settings.StandDipRotation;
	Anim->Settings.CrouchDipRotation = Anim->Settings.StandDipRotation = FRotator::ZeroRotator;
	Move->SetDesiredStance(EIP1Stance::Crouching);
	Move->Crouch(false);
	Move->SynchronizeMovementStance();
	auto CheckCrouch = [&](double Alpha)
	{
		const FTransform Pose = Evaluate(.1f);
		CheckGrip();
		const FQuat Pitch = FRotator(-5 * Alpha, 0, 0).Quaternion();
		const FVector Expected = CameraPivot + Pitch.RotateVector(StandingGrip - CameraPivot)
			+ FVector(-2, 0, -2) * Alpha;
		const FVector Grip = Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).GetLocation();
		AddInfo(FString::Printf(TEXT("Alpha %.2f, pivot %s, base %s, grip delta %s, error %.3f cm"),
			Alpha, *CameraPivot.ToString(), *Base.GetLocation().ToString(), *(Grip - StandingGrip).ToString(),
			FVector::Distance(Grip, Expected)));
		TestTrue(TEXT("Crouch pivots about the camera"), FVector::Distance(Grip, Expected) < .25);
		TestTrue(TEXT("Crouch pitches around Y"),
			Pose.GetRotation().Equals(Pitch * Base.GetRotation(), .001));
	};
	CheckCrouch(.5);
	CheckCrouch(1);
	TestTrue(TEXT("Offset releases while still crouched"), Evaluate(.4f).Equals(Base, .02));
	Move->SetDesiredStance(EIP1Stance::Standing);
	Move->UnCrouch(false);
	Move->SynchronizeMovementStance();
	CheckCrouch(0);
	Anim->Settings.CrouchDipRotation = Lowering;
	Anim->Settings.StandDipRotation = Rising;
	Move->SetDesiredStance(EIP1Stance::Crouching);
	Move->Crouch(false);
	Move->SynchronizeMovementStance();
	Evaluate(.17f);
	CheckGrip();
	const FVector LoweringDelta = Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).GetLocation() - StandingGrip;
	TestTrue(TEXT("Lowering sweeps right"), LoweringDelta.Y > 2);
	TestTrue(TEXT("Lowering keeps grip depth stable"), FMath::Abs(LoweringDelta.X) < 6);
	TestTrue(TEXT("Crouched root settles to standing"), Evaluate(.45f).Equals(Base, .02));
	CheckGrip();
	TestTrue(TEXT("Crouched pose settles"), Anim->GetProceduralAnimationState().DirectionalRotation.IsZero());
	for (int32 Frame = 0; Frame < 180; ++Frame)
	{
		Evaluate(1.f / 60.f);
	}
	TestTrue(TEXT("Physical stance remains crouched"), Move->IsCrouchingStance());
	TestTrue(TEXT("Held crouch matches the standing grip"),
		Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).Equals(StandingGripPose, .02));
	Move->SetDesiredStance(EIP1Stance::Standing);
	Move->UnCrouch(false);
	Move->SynchronizeMovementStance();
	Evaluate(.12f);
	CheckGrip();
	const FVector RisingDelta = Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).GetLocation() - StandingGrip;
	AddInfo(FString::Printf(TEXT("Crouch grip delta %s, stand grip delta %s"), *LoweringDelta.ToString(), *RisingDelta.ToString()));
	TestTrue(TEXT("Rising dips the grip"), RisingDelta.Z < -3);
	TestTrue(TEXT("Standing settles"), Evaluate(.4f).Equals(Base, .02));

	// Measure ordinary gait independently of sprint pace, including the graph's alpha blend.
	for (float Speed : {220.f, 380.f, 550.f, -380.f})
	{
		Move->Velocity = Character->GetActorForwardVector() * Speed;
		FBox Travel(ForceInit);
		for (int32 Frame = 0; Frame < 180; ++Frame)
		{
			Evaluate(1.f / 60.f);
			const FVector Offset = Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).GetLocation() - StandingGrip;
			Travel += Offset;
			if (Frame % 30 == 0)
			{
				CheckGrip();
			}
		}
		AddInfo(FString::Printf(TEXT("Gait %.0f cm/s, grip min %s max %s"), Speed,
			*Travel.Min.ToString(), *Travel.Max.ToString()));
		TestTrue(TEXT("Movement keeps grip depth within one cm"), Travel.Min.X > -1 && Travel.Max.X < 1);
		TestTrue(TEXT("Walk has lateral sway and vertical bob"), Travel.GetSize().Y > .4 && Travel.GetSize().Z > .25);
		Move->Velocity = FVector::ZeroVector;
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Evaluate(1.f / 60.f);
		}
		TestTrue(TEXT("Stopping restores standing grip"),
			Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).Equals(StandingGripPose, .02));
	}
	Move->Velocity = Character->GetActorForwardVector() * 550;
	Move->SetCurrentPace(EIP1Pace::Sprinting);
	FBox SprintTravel(ForceInit);
	FBox SprintFrontTravel(ForceInit);
	for (int32 Frame = 0; Frame < 100; ++Frame)
	{
		const FTransform Root = Evaluate(1.f / 60.f);
		CheckGrip();
		if (Frame > 30)
		{
			SprintTravel += Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).GetLocation() - StandingGrip;
			const FQuat Turn = Root.GetRotation() * Base.GetRotation().Inverse();
			const double Yaw = Turn.Rotator().Yaw;
			TestTrue(TEXT("Sprint stays across the camera throughout the swing"), Yaw < -35 && Yaw > -55);
			// Track a point 60 cm ahead of the grip without depending on an equipped asset.
			SprintFrontTravel += Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).GetLocation()
				- StandingGrip + Turn.RotateVector(FVector(60, 0, 0)) - FVector(60, 0, 0);
		}
	}
	AddInfo(FString::Printf(TEXT("Sprint grip relative to camera %s, delta min %s max %s"),
		*(StandingGrip - CameraPivot).ToString(), *SprintTravel.Min.ToString(), *SprintTravel.Max.ToString()));
	TestTrue(TEXT("Sprint sweeps laterally with vertical lift"),
		SprintTravel.GetSize().Y > 7 && SprintTravel.GetSize().Z > 2 && SprintTravel.Max.Z < 0);
	// Pivot compensation and forward lag put the grip slightly behind the configured offset.
	const double CarryDepth = Anim->Settings.SprintOffset.X;
	TestTrue(TEXT("Sprint stays forward without pumping toward the camera"),
		SprintTravel.Min.X > 0 && SprintTravel.Min.X > CarryDepth - 2.5
		&& SprintTravel.Max.X < CarryDepth - .5 && SprintTravel.GetSize().X < 1);
	TestTrue(TEXT("Front of the pose turns toward the camera"), SprintFrontTravel.Max.X < -4);
	Move->SetCurrentPace(EIP1Pace::Running);
	Evaluate(.1f);
	TestTrue(TEXT("Sprint blends out"), Anim->GetProceduralAnimationState().SprintAlpha > 0);
	Move->Velocity = FVector::ZeroVector;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Evaluate(1.f / 60.f);
	}
	TestTrue(TEXT("Sprint restores standing grip"),
		Mesh->GetSocketTransform(TEXT("GripPoint"), RTS_Component).Equals(StandingGripPose, .02));
	return true;
}
#endif
