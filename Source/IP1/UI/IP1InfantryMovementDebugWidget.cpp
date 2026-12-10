#include "IP1InfantryMovementDebugWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "IP1/Character/IP1Character.h"
#include "IP1/Character/Movement/IP1CharacterMovementComponent.h"
#include "Styling/SlateBrush.h"

#define LOCTEXT_NAMESPACE "IP1InfantryMovementDebugWidget"

namespace
{
	const FLinearColor PanelColor = FLinearColor::FromSRGBColor(FColor(24, 29, 25));
	const FLinearColor RuleColor = FLinearColor::FromSRGBColor(FColor(64, 73, 60));
	const FLinearColor LabelColor = FLinearColor::FromSRGBColor(FColor(177, 184, 178));
	const FLinearColor TitleColor = FLinearColor::FromSRGBColor(FColor(193, 210, 186));
	const FLinearColor CurrentColor = FLinearColor::FromSRGBColor(FColor(169, 201, 158));
	const FLinearColor DesiredColor = FLinearColor::FromSRGBColor(FColor(235, 219, 172));
	const FLinearColor RoleColor = FLinearColor::FromSRGBColor(FColor(163, 210, 249));
	const FLinearColor SpeedBarColor = FLinearColor::FromSRGBColor(FColor(146, 171, 131));

	UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text, const FLinearColor& Color,
		int32 Size = 10, bool bBold = false)
	{
		UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetText(Text);
		return Block;
	}

	FSlateBrush MakeRoundedBrush(const FLinearColor& Color, float Radius)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Color);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(Radius);
		return Brush;
	}

	void AddDivider(UWidgetTree& Tree, UVerticalBox& Column)
	{
		USizeBox* RuleSize = Tree.ConstructWidget<USizeBox>();
		RuleSize->SetHeightOverride(1.0f);
		UBorder* Rule = Tree.ConstructWidget<UBorder>();
		Rule->SetBrush(MakeRoundedBrush(RuleColor, 0.0f));
		RuleSize->SetContent(Rule);
		Column.AddChildToVerticalBox(RuleSize)->SetPadding(FMargin(0.0f, 10.0f));
	}

	void AddHalfWidth(UHorizontalBox& Row, UWidget* Child)
	{
		Row.AddChildToHorizontalBox(Child)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	FText FormatNumber(double Value, int32 FractionDigits)
	{
		FNumberFormattingOptions Format;
		Format.SetUseGrouping(false).SetMinimumFractionalDigits(FractionDigits).SetMaximumFractionalDigits(FractionDigits);
		return FText::AsNumber(Value, &Format);
	}

	FText GetNetworkRoleLabel(ENetRole Role)
	{
		switch (Role)
		{
		case ROLE_Authority:
			return LOCTEXT("Authority", "Authority");
		case ROLE_AutonomousProxy:
			return LOCTEXT("AutonomousProxy", "Autonomous Proxy");
		case ROLE_SimulatedProxy:
			return LOCTEXT("SimulatedProxy", "Simulated Proxy");
		default:
			return LOCTEXT("NoRole", "None");
		}
	}

	void SetFlag(UTextBlock& Block, bool bValue)
	{
		Block.SetText(bValue ? LOCTEXT("True", "TRUE") : LOCTEXT("False", "FALSE"));
		Block.SetColorAndOpacity(FSlateColor(bValue ? CurrentColor : FLinearColor::White));
	}
}

void UIP1InfantryMovementDebugWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UWidgetTree& Tree = *WidgetTree;
	USizeBox* PanelSize = Tree.ConstructWidget<USizeBox>();
	PanelSize->SetWidthOverride(400.0f);
	Tree.RootWidget = PanelSize;

	UBorder* Panel = Tree.ConstructWidget<UBorder>();
	Panel->SetBrush(MakeRoundedBrush(PanelColor, 8.0f));
	Panel->SetPadding(FMargin(9.0f, 10.0f));
	PanelSize->SetContent(Panel);

	UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
	Panel->SetContent(Content);
	Content->AddChildToVerticalBox(MakeText(Tree, LOCTEXT("Title", "COBRA // INFANTRY DEBUG"), TitleColor, 11, true));
	AddDivider(Tree, *Content);

	UHorizontalBox* Network = Tree.ConstructWidget<UHorizontalBox>();
	Content->AddChildToVerticalBox(Network);
	const auto AddNetworkField = [&Tree, Network](const FText& Label, const FLinearColor& ValueColor)
	{
		UVerticalBox* Field = Tree.ConstructWidget<UVerticalBox>();
		AddHalfWidth(*Network, Field);
		Field->AddChildToVerticalBox(MakeText(Tree, Label, LabelColor));
		UTextBlock* Value = MakeText(Tree, FText::GetEmpty(), ValueColor);
		Field->AddChildToVerticalBox(Value)->SetPadding(FMargin(0.0f, 1.0f, 0.0f, 0.0f));
		return Value;
	};
	NetworkRoleText = AddNetworkField(LOCTEXT("NetworkRole", "Network role"), RoleColor);
	MovementModeText = AddNetworkField(LOCTEXT("MovementMode", "Movement mode"), CurrentColor);
	AddDivider(Tree, *Content);

	UGridPanel* States = Tree.ConstructWidget<UGridPanel>();
	States->SetColumnFill(0, 0.26f);
	States->SetColumnFill(1, 0.40f);
	States->SetColumnFill(2, 0.34f);
	Content->AddChildToVerticalBox(States);
	const auto AddStateCell = [States](UTextBlock* Block, int32 Row, int32 Column)
	{
		UGridSlot* Slot = States->AddChildToGrid(Block, Row, Column);
		Slot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 5.0f));
	};
	AddStateCell(MakeText(Tree, LOCTEXT("State", "State"), LabelColor), 0, 0);
	AddStateCell(MakeText(Tree, LOCTEXT("Desired", "Desired"), LabelColor), 0, 1);
	AddStateCell(MakeText(Tree, LOCTEXT("Current", "Current"), LabelColor), 0, 2);

	const auto AddStateRow = [&Tree, &AddStateCell](const FText& Label, int32 Row,
		TObjectPtr<UTextBlock>& Desired, TObjectPtr<UTextBlock>& Current)
	{
		AddStateCell(MakeText(Tree, Label, FLinearColor::White), Row, 0);
		Desired = MakeText(Tree, FText::GetEmpty(), DesiredColor);
		Current = MakeText(Tree, FText::GetEmpty(), CurrentColor);
		AddStateCell(Desired, Row, 1);
		AddStateCell(Current, Row, 2);
	};
	AddStateRow(LOCTEXT("Stance", "Stance"), 1, DesiredStanceText, CurrentStanceText);
	AddStateRow(LOCTEXT("Pace", "Pace"), 2, DesiredPaceText, CurrentPaceText);
	AddStateRow(LOCTEXT("Lean", "Lean"), 3, DesiredLeanText, CurrentLeanText);
	AddDivider(Tree, *Content);

	UHorizontalBox* Speeds = Tree.ConstructWidget<UHorizontalBox>();
	Content->AddChildToVerticalBox(Speeds);
	const auto AddSpeed = [&Tree, Speeds](const FText& Label, const FLinearColor& ValueColor)
	{
		UVerticalBox* Field = Tree.ConstructWidget<UVerticalBox>();
		AddHalfWidth(*Speeds, Field);
		Field->AddChildToVerticalBox(MakeText(Tree, Label, LabelColor));
		UTextBlock* Value = MakeText(Tree, FText::GetEmpty(), ValueColor, 27, true);
		Field->AddChildToVerticalBox(Value)->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 7.0f));
		Field->AddChildToVerticalBox(MakeText(Tree, LOCTEXT("SpeedUnits", "cm/s"), LabelColor));
		return Value;
	};
	GroundSpeedText = AddSpeed(LOCTEXT("GroundSpeed", "Ground speed"), CurrentColor);
	MaxSpeedText = AddSpeed(LOCTEXT("MaxSpeed", "Maximum speed"), FLinearColor::White);

	USizeBox* BarSize = Tree.ConstructWidget<USizeBox>();
	BarSize->SetHeightOverride(4.0f);
	SpeedBar = Tree.ConstructWidget<UProgressBar>();
	FProgressBarStyle BarStyle;
	BarStyle.SetBackgroundImage(MakeRoundedBrush(RuleColor, 2.0f));
	BarStyle.SetFillImage(MakeRoundedBrush(SpeedBarColor, 2.0f));
	SpeedBar->SetWidgetStyle(BarStyle);
	SpeedBar->SetBorderPadding(FVector2D::ZeroVector);
	SpeedBar->SetFillColorAndOpacity(FLinearColor::White);
	BarSize->SetContent(SpeedBar);
	Content->AddChildToVerticalBox(BarSize)->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 4.0f));

	const auto AddStatus = [&Tree, Content](const FText& Label)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		Content->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 3.0f));
		AddHalfWidth(*Row, MakeText(Tree, Label, LabelColor));
		UTextBlock* Value = MakeText(Tree, FText::GetEmpty(), FLinearColor::White);
		Row->AddChildToHorizontalBox(Value);
		return Value;
	};
	LeanAlphaText = AddStatus(LOCTEXT("LeanAlpha", "Lean alpha"));
	GroundedText = AddStatus(LOCTEXT("Grounded", "Grounded"));
	NativeCrouchText = AddStatus(LOCTEXT("NativeCrouch", "Native crouch"));
	AddDivider(Tree, *Content);
	Content->AddChildToVerticalBox(MakeText(Tree, LOCTEXT("Footer", "DEVELOPMENT BUILD — MOVEMENT TELEMETRY"), LabelColor, 9));

	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UIP1InfantryMovementDebugWidget::NativeConstruct()
{
	Super::NativeConstruct();
	OnNativeVisibilityChanged.AddUObject(this, &ThisClass::UpdateRefreshTimer);
	UpdateRefreshTimer(GetVisibility());
}

void UIP1InfantryMovementDebugWidget::NativeDestruct()
{
	OnNativeVisibilityChanged.RemoveAll(this);
	UpdateRefreshTimer(ESlateVisibility::Collapsed);
	Super::NativeDestruct();
}

void UIP1InfantryMovementDebugWidget::UpdateRefreshTimer(ESlateVisibility NewVisibility)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FTimerManager& Timers = World->GetTimerManager();
	if (NewVisibility == ESlateVisibility::Hidden || NewVisibility == ESlateVisibility::Collapsed)
	{
		Timers.ClearTimer(RefreshTimer);
		return;
	}

	RefreshMovementText();
	Timers.SetTimer(RefreshTimer, this, &ThisClass::RefreshMovementText, 0.1f, true);
}

void UIP1InfantryMovementDebugWidget::RefreshMovementText()
{
	const AIP1Character* Character = Cast<AIP1Character>(GetOwningPlayerPawn());
	const UIP1CharacterMovementComponent* Movement = IsValid(Character) ? Character->GetIP1CharacterMovement() : nullptr;
	if (!IsValid(Movement))
	{
		const FText Unavailable = LOCTEXT("Unavailable", "—");
		NetworkRoleText->SetText(LOCTEXT("WaitingForPawn", "Waiting for an infantry pawn."));
		for (UTextBlock* Value : { MovementModeText.Get(), DesiredStanceText.Get(), CurrentStanceText.Get(),
			DesiredPaceText.Get(), CurrentPaceText.Get(), DesiredLeanText.Get(), CurrentLeanText.Get(),
			GroundSpeedText.Get(), MaxSpeedText.Get(), LeanAlphaText.Get(), GroundedText.Get(), NativeCrouchText.Get() })
		{
			Value->SetText(Unavailable);
		}
		GroundedText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		NativeCrouchText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		SpeedBar->SetPercent(0.0f);
		return;
	}

	NetworkRoleText->SetText(GetNetworkRoleLabel(Character->GetLocalRole()));
	MovementModeText->SetText(FText::FromString(Movement->GetMovementName()));
	DesiredStanceText->SetText(UEnum::GetDisplayValueAsText(Movement->GetDesiredStance()));
	CurrentStanceText->SetText(UEnum::GetDisplayValueAsText(Movement->GetCurrentStance()));
	DesiredPaceText->SetText(UEnum::GetDisplayValueAsText(Movement->GetDesiredPace()));
	CurrentPaceText->SetText(UEnum::GetDisplayValueAsText(Movement->GetCurrentPace()));
	DesiredLeanText->SetText(UEnum::GetDisplayValueAsText(Movement->GetDesiredLean()));
	CurrentLeanText->SetText(UEnum::GetDisplayValueAsText(Movement->GetCurrentLean()));

	const double GroundSpeed = Movement->Velocity.Size2D();
	const double MaxSpeed = Movement->GetMaxSpeed();
	GroundSpeedText->SetText(FormatNumber(GroundSpeed, 1));
	MaxSpeedText->SetText(FormatNumber(MaxSpeed, 1));
	SpeedBar->SetPercent(MaxSpeed > 0.0 ? static_cast<float>(FMath::Clamp(GroundSpeed / MaxSpeed, 0.0, 1.0)) : 0.0f);
	LeanAlphaText->SetText(FormatNumber(Movement->GetCurrentLeanAlpha(), 2));
	SetFlag(*GroundedText, Movement->IsMovingOnGround());
	SetFlag(*NativeCrouchText, Movement->IsCrouching());
}

#undef LOCTEXT_NAMESPACE
