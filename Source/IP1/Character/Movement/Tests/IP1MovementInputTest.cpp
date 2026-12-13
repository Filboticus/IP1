#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "IP1/Character/IP1Character.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIP1MovementInputTest, "IP1.Movement.SprintAndCrouchToggles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIP1MovementInputTest::RunTest(const FString&)
{
	auto* Class = LoadClass<AIP1Character>(nullptr, TEXT("/Game/Blueprints/Character/BP_IP1Character.BP_IP1Character_C"));
	auto* Mapping = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Default.IMC_Default"));
	if (!TestNotNull(TEXT("Character Blueprint"), Class) || !TestNotNull(TEXT("Movement mapping"), Mapping))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Character = World->SpawnActor<AIP1Character>(Class);
	if (!TestNotNull(TEXT("Character"), Character) || !TestNotNull(TEXT("Sprint"), Character->SprintAction.Get())
		|| !TestNotNull(TEXT("Crouch"), Character->CrouchAction.Get()))
	{
		return false;
	}
	auto* Move = Character->GetIP1CharacterMovement();
	Move->SetMovementMode(MOVE_Walking);
	auto* Input = NewObject<UEnhancedInputComponent>(Character);
	Character->SetupPlayerInputComponent(Input);
	auto Dispatch = [&](FKey Key, ETriggerEvent Event)
	{
		for (const auto& Entry : Mapping->GetMappings())
		{
			if (Entry.Key != Key || !Entry.Action)
			{
				continue;
			}
			for (const auto& Binding : Input->GetActionEventBindings())
			{
				if (Binding->GetAction() == Entry.Action && Binding->GetTriggerEvent() == Event)
				{
					Binding->Execute(FInputActionInstance(Entry.Action));
				}
			}
		}
	};
	Dispatch(EKeys::LeftShift, ETriggerEvent::Started);
	Dispatch(EKeys::LeftShift, ETriggerEvent::Completed);
	TestTrue(TEXT("Sprint survives release"), Move->GetDesiredPace() == EIP1Pace::Sprinting);
	Dispatch(EKeys::LeftShift, ETriggerEvent::Started);
	TestTrue(TEXT("Second press restores run"), Move->GetDesiredPace() == EIP1Pace::Running);
	Dispatch(EKeys::LeftShift, ETriggerEvent::Completed);
	Dispatch(EKeys::LeftShift, ETriggerEvent::Started);
	Character->ResetMovementPaceInput();
	TestTrue(TEXT("Input reset clears sprint"), Move->GetDesiredPace() == EIP1Pace::Running);

	for (const auto End : {ETriggerEvent::Completed, ETriggerEvent::Canceled})
	{
		Dispatch(EKeys::LeftControl, ETriggerEvent::Started);
		TestTrue(TEXT("Ctrl requests crouch"), Move->GetDesiredStance() == EIP1Stance::Crouching);
		Dispatch(EKeys::LeftControl, End);
		TestTrue(TEXT("Crouch survives release or cancellation"), Move->GetDesiredStance() == EIP1Stance::Crouching);
		Dispatch(EKeys::LeftControl, ETriggerEvent::Started);
		TestTrue(TEXT("Second Ctrl press requests stand"), Move->GetDesiredStance() == EIP1Stance::Standing);
		Dispatch(EKeys::LeftControl, ETriggerEvent::Completed);
		TestTrue(TEXT("Standing survives release"), Move->GetDesiredStance() == EIP1Stance::Standing);
	}
	Dispatch(EKeys::LeftControl, ETriggerEvent::Started);
	Move->SetDesiredStance(EIP1Stance::Prone);
	Dispatch(EKeys::LeftControl, ETriggerEvent::Completed);
	TestTrue(TEXT("Ctrl release preserves prone"), Move->GetDesiredStance() == EIP1Stance::Prone);
	return true;
}

#endif
