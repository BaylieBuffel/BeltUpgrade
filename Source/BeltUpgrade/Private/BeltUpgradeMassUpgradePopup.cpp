#include "BeltUpgradeMassUpgradePopup.h"

#include "BeltUpgrade.h"
#include "BeltUpgradeEquipment.h"
#include "BeltUpgradeSelectionLibrary.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildableWire.h"
#include "Components/CheckBox.h"
#include "Engine/Texture2D.h"
#include "FGRecipe.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Resources/FGBuildDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "BeltUpgradeMassUpgradePopup"

namespace
{
const FName ToggleBelts(TEXT("Belts"));
const FName ToggleLifts(TEXT("Lifts"));
const FName ToggleStorage(TEXT("Storage"));
const FName TogglePipelines(TEXT("Pipelines"));
const FName TogglePumps(TEXT("Pumps"));
const FName ToggleWires(TEXT("Wires"));
const FName TogglePowerPoles(TEXT("PowerPoles"));
const FName TogglePowerPoleWalls(TEXT("PowerPoleWalls"));
const FName TogglePowerPoleWallDoubles(TEXT("PowerPoleWallDoubles"));
const FName TogglePowerTowers(TEXT("PowerTowers"));
const FName ToggleCrossAttachments(TEXT("CrossAttachments"));
const FName ToggleDimensionalDepot(TEXT("DimensionalDepot"));
constexpr int32 MaxRenderedProductionRows = 80;

FLinearColor WindowBackground()
{
	return FLinearColor(0.145f, 0.170f, 0.178f, 0.90f);
}

FLinearColor TitleBackground()
{
	return FLinearColor(0.290f, 0.325f, 0.340f, 0.86f);
}

FLinearColor TitleIconBackground()
{
	return FLinearColor(0.070f, 0.080f, 0.085f, 0.95f);
}

FLinearColor CloseBackground()
{
	return FLinearColor(0.360f, 0.395f, 0.410f, 0.88f);
}

FLinearColor FieldBackground()
{
	return FLinearColor(0.760f, 0.790f, 0.820f, 0.92f);
}

FLinearColor DisabledFieldBackground()
{
	return FLinearColor(0.590f, 0.620f, 0.650f, 0.58f);
}

FLinearColor DropdownBackground()
{
	return FLinearColor(0.045f, 0.050f, 0.055f, 0.98f);
}

const FSlateBrush* FlatBrush()
{
	return FCoreStyle::Get().GetBrush("WhiteBrush");
}

FSlateFontInfo MassUpgradeFont(const TCHAR* Typeface, const int32 Size)
{
	return FCoreStyle::GetDefaultFontStyle(FName(Typeface), Size);
}

UTexture2D* ResolveDescriptorIcon(TSubclassOf<UFGItemDescriptor> Descriptor)
{
	if (UTexture2D* Icon = UFGItemDescriptor::GetBigIcon(Descriptor))
	{
		return Icon;
	}
	return UFGItemDescriptor::GetSmallIcon(Descriptor);
}

FText MakeDescriptorName(TSubclassOf<UFGItemDescriptor> Descriptor)
{
	return Descriptor
		? UFGItemDescriptor::GetItemName(Descriptor)
		: LOCTEXT("UnknownDescriptor", "Unknown");
}

void AddItemAmount(TArray<FItemAmount>& Accumulator, const FItemAmount& Source, const int32 Multiplier)
{
	if (!Source.ItemClass || Source.Amount <= 0 || Multiplier <= 0)
	{
		return;
	}

	const int32 AmountToAdd = Source.Amount * Multiplier;
	if (FItemAmount* Existing = Accumulator.FindByPredicate([&Source](const FItemAmount& Candidate)
	{
		return Candidate.ItemClass == Source.ItemClass;
	}))
	{
		Existing->Amount += AmountToAdd;
		return;
	}

	FItemAmount NewAmount = Source;
	NewAmount.Amount = AmountToAdd;
	Accumulator.Add(NewAmount);
}

FText FormatMeterAmount(const float Meters)
{
	FNumberFormattingOptions Format;
	Format.MinimumFractionalDigits = 0;
	Format.MaximumFractionalDigits = FMath::IsNearlyEqual(Meters, FMath::RoundToFloat(Meters), 0.05f) ? 0 : 1;
	return FText::Format(LOCTEXT("MetersAmount", "{0} m"), FText::AsNumber(Meters, &Format));
}

float BuildableLengthMeters(const AFGBuildable* Buildable)
{
	if (const AFGBuildableConveyorBase* Conveyor = Cast<AFGBuildableConveyorBase>(Buildable))
	{
		return FMath::Max(0.0f, Conveyor->GetLength() / 100.0f);
	}
	if (const AFGBuildablePipeline* Pipeline = Cast<AFGBuildablePipeline>(Buildable))
	{
		return FMath::Max(0.0f, Pipeline->GetLength() / 100.0f);
	}
	if (const AFGBuildableWire* Wire = Cast<AFGBuildableWire>(Buildable))
	{
		return FMath::Max(0.0f, Wire->GetLength() / 100.0f);
	}
	return 0.0f;
}
}

void UBeltUpgradeMassUpgradePopup::Configure(
	ABeltUpgradeEquipment* InEquipment,
	AFGBuildable* InTargetBuildable,
	EBeltUpgradeFamily InFamily,
	const TArray<FBeltUpgradeComboBoxItem>& InOptions,
	TSubclassOf<UFGRecipe> InSelectedRecipe,
	const FText& InSourceAmountLabel,
	const FText& InTargetAmountLabel,
	const FText& InRefundLabel,
	const FText& InInitialStatus)
{
	Equipment = InEquipment;
	TargetBuildable = InTargetBuildable;
	Family = InFamily;
	SourceAmountLabel = InSourceAmountLabel;
	TargetAmountLabel = InTargetAmountLabel;
	RefundLabel = InRefundLabel;
	CurrentStatusText = InInitialStatus;
	SetIsFocusable(true);

	DescriptorBrushes.Reset();
	ReferencedIcons.Reset();
	EmptyIconBrush = FSlateBrush();
	EmptyIconBrush.ImageSize = FVector2D(48.0f, 48.0f);

	BuildOptionBuckets(InOptions, InSelectedRecipe);

	FunctionToggles.Reset();
	switch (Family)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
	case EBeltUpgradeFamily::ConveyorLift:
	case EBeltUpgradeFamily::Storage:
		// This mod only ships belt upgrades.
		FunctionToggles.Add(ToggleBelts, true);
		FunctionToggles.Add(ToggleLifts, false);
		FunctionToggles.Add(ToggleStorage, false);
		FunctionToggles.Add(ToggleCrossAttachments, true);
		FunctionToggles.Add(ToggleDimensionalDepot, true);
		break;
	case EBeltUpgradeFamily::Pipeline:
	case EBeltUpgradeFamily::PipelinePump:
		FunctionToggles.Add(TogglePipelines, true);
		FunctionToggles.Add(TogglePumps, true);
		FunctionToggles.Add(ToggleCrossAttachments, true);
		FunctionToggles.Add(ToggleDimensionalDepot, true);
		break;
	case EBeltUpgradeFamily::Wire:
	case EBeltUpgradeFamily::PowerPole:
	case EBeltUpgradeFamily::PowerPoleWall:
	case EBeltUpgradeFamily::PowerPoleWallDouble:
	case EBeltUpgradeFamily::PowerTower:
		FunctionToggles.Add(ToggleWires, Family == EBeltUpgradeFamily::Wire);
		FunctionToggles.Add(TogglePowerPoles, Family == EBeltUpgradeFamily::PowerPole);
		FunctionToggles.Add(TogglePowerPoleWalls, Family == EBeltUpgradeFamily::PowerPoleWall);
		FunctionToggles.Add(TogglePowerPoleWallDoubles, Family == EBeltUpgradeFamily::PowerPoleWallDouble);
		FunctionToggles.Add(TogglePowerTowers, Family == EBeltUpgradeFamily::PowerTower);
		FunctionToggles.Add(ToggleCrossAttachments, true);
		FunctionToggles.Add(ToggleDimensionalDepot, true);
		break;
	case EBeltUpgradeFamily::Unknown:
	default:
		break;
	}

	RefreshProductionInfo();
}

void UBeltUpgradeMassUpgradePopup::SetStatusText(const FText& Status)
{
	CurrentStatusText = Status;
	if (StatusTextBlock.IsValid())
	{
		StatusTextBlock->SetText(Status);
	}
}

FReply UBeltUpgradeMassUpgradePopup::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		UE_LOG(LogBeltUpgrade, Display, TEXT("BeltUpgrade popup consumed Escape and closed before the pause menu could open."));
		if (Equipment.IsValid())
		{
			Equipment->CloseUpgradePopup();
		}
		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::RebuildWidget()
{
	TSharedRef<SWidget> Widget = SNew(SOverlay)
	+ SOverlay::Slot()
	.HAlign(HAlign_Fill)
	.VAlign(VAlign_Fill)
	[
		SNew(SBorder)
		.BorderImage(FlatBrush())
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.01f))
		.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent&)
		{
			UE_LOG(LogBeltUpgrade, Display, TEXT("BeltUpgrade popup closed by outside click."));
			return HandleCloseClicked();
		})
	]
	+ SOverlay::Slot()
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Top)
	.Padding(FMargin(116.0f, 96.0f, 0.0f, 0.0f))
	[
		SNew(SScaleBox)
		.Stretch(EStretch::UserSpecified)
		.UserSpecifiedScale(0.38f)
		[
			SNew(SBorder)
			.BorderImage(FlatBrush())
			.BorderBackgroundColor(WindowBackground())
			.Padding(0.0f)
			[
				SNew(SBox)
				.WidthOverride(1380.0f)
				.MinDesiredHeight(790.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeTitleBar()
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(38.0f, 42.0f, 38.0f, 0.0f))
					[
						MakeUpgradeTargetRow()
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(44.0f, 28.0f, 44.0f, 0.0f))
					[
						MakeCrossAttachmentsToggle()
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(44.0f, 28.0f, 44.0f, 0.0f))
					[
						MakeCostPanel()
					]
					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					.Padding(FMargin(44.0f, 24.0f, 44.0f, 0.0f))
					[
						MakeProductionRowsPanel()
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(44.0f, 16.0f, 44.0f, 30.0f))
					[
						MakeUpgradeFooter()
					]
				]
			]
		]
	];

	RebuildCostItems();
	RebuildProductionRows();
	return Widget;
}

void UBeltUpgradeMassUpgradePopup::NativeDestruct()
{
	if (APlayerController* OwningController = GetOwningPlayer())
	{
		OwningController->bShowMouseCursor = false;
		OwningController->SetInputMode(FInputModeGameOnly());
	}

	StatusTextBlock.Reset();
	ProductionSummaryTextBlock.Reset();
	CostItemsBox.Reset();
	ProductionRowsBox.Reset();
	TypeOptions.Reset();
	ConveyorBeltOptions.Reset();
	ConveyorLiftOptions.Reset();
	StorageOptions.Reset();
	PipelineOptions.Reset();
	PipelinePumpOptions.Reset();
	WireOptions.Reset();
	PowerPoleOptions.Reset();
	PowerPoleWallOptions.Reset();
	PowerPoleWallDoubleOptions.Reset();
	PowerTowerOptions.Reset();
	SelectedTypeOption.Reset();
	SelectedFamilyOptions.Reset();
	DescriptorBrushes.Reset();
	ReferencedIcons.Reset();
	ProductionInfo = FBeltUpgradeProductionInfoSet();
	Super::NativeDestruct();
}

void UBeltUpgradeMassUpgradePopup::BuildOptionBuckets(const TArray<FBeltUpgradeComboBoxItem>& InOptions, TSubclassOf<UFGRecipe> InSelectedRecipe)
{
	TypeOptions.Reset();
	ConveyorBeltOptions.Reset();
	ConveyorLiftOptions.Reset();
	StorageOptions.Reset();
	PipelineOptions.Reset();
	PipelinePumpOptions.Reset();
	WireOptions.Reset();
	PowerPoleOptions.Reset();
	PowerPoleWallOptions.Reset();
	PowerPoleWallDoubleOptions.Reset();
	PowerTowerOptions.Reset();
	SelectedTypeOption.Reset();
	SelectedFamilyOptions.Reset();

	if (Equipment.IsValid())
	{
		switch (Family)
		{
		case EBeltUpgradeFamily::ConveyorBelt:
		case EBeltUpgradeFamily::ConveyorLift:
		case EBeltUpgradeFamily::Storage:
		{
			TArray<FBeltUpgradeComboBoxItem> Belts;
			TArray<FBeltUpgradeComboBoxItem> Lifts;
			TArray<FBeltUpgradeComboBoxItem> Storages;
			UBeltUpgradeWidgetPopupHelper::GetConveyorsBySpeed(Equipment.Get(), Belts, Lifts, Storages);
			AddComboItems(Belts);
			AddComboItems(Lifts);
			AddComboItems(Storages);
			break;
		}
		case EBeltUpgradeFamily::Pipeline:
		case EBeltUpgradeFamily::PipelinePump:
		{
			TArray<FBeltUpgradeComboBoxItem> Pipelines;
			TArray<FBeltUpgradeComboBoxItem> Pumps;
			UBeltUpgradeWidgetPopupHelper::GetPipesBySpeed(Equipment.Get(), Pipelines, Pumps);
			AddComboItems(Pipelines);
			AddComboItems(Pumps);
			break;
		}
		case EBeltUpgradeFamily::Wire:
		case EBeltUpgradeFamily::PowerPole:
		case EBeltUpgradeFamily::PowerPoleWall:
		case EBeltUpgradeFamily::PowerPoleWallDouble:
		case EBeltUpgradeFamily::PowerTower:
		{
			TArray<FBeltUpgradeComboBoxItem> Wires;
			TArray<FBeltUpgradeComboBoxItem> Poles;
			TArray<FBeltUpgradeComboBoxItem> WallPoles;
			TArray<FBeltUpgradeComboBoxItem> DoubleWallPoles;
			TArray<FBeltUpgradeComboBoxItem> Towers;
			UBeltUpgradeWidgetPopupHelper::GetPowerPolesByConnections(Equipment.Get(), Wires, Poles, WallPoles, DoubleWallPoles, Towers);
			AddComboItems(Wires);
			AddComboItems(Poles);
			AddComboItems(WallPoles);
			AddComboItems(DoubleWallPoles);
			AddComboItems(Towers);
			break;
		}
		case EBeltUpgradeFamily::Unknown:
		default:
			break;
		}
	}

	if (TypeOptions.Num() == 0)
	{
		AddComboItems(InOptions);
	}

	SelectDefaultOption(EBeltUpgradeFamily::ConveyorBelt, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::ConveyorLift, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::Storage, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::Pipeline, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::PipelinePump, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::Wire, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::PowerPole, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::PowerPoleWall, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::PowerPoleWallDouble, InSelectedRecipe);
	SelectDefaultOption(EBeltUpgradeFamily::PowerTower, InSelectedRecipe);

	if (!SelectedTypeOption.IsValid())
	{
		SelectedTypeOption = GetSelectedOption(Family);
	}
}

void UBeltUpgradeMassUpgradePopup::AddComboItems(const TArray<FBeltUpgradeComboBoxItem>& Items)
{
	for (const FBeltUpgradeComboBoxItem& Item : Items)
	{
		AddPopupOption(Item, nullptr);
	}
}

void UBeltUpgradeMassUpgradePopup::AddPopupOption(const FBeltUpgradeComboBoxItem& Item, TSubclassOf<UFGRecipe> InSelectedRecipe)
{
	TArray<TSharedPtr<FBeltUpgradePopupOption>>* Bucket = GetMutableOptionsForFamily(Item.Family);
	if (!Bucket)
	{
		return;
	}

	TSharedPtr<FBeltUpgradePopupOption> PopupOption = MakeShared<FBeltUpgradePopupOption>();
	PopupOption->Item = Item;
	PopupOption->IconBrush.ImageSize = FVector2D(58.0f, 58.0f);
	if (UTexture2D* Icon = ResolveDescriptorIcon(Item.BuildDescriptor))
	{
		TrackIcon(Icon);
		PopupOption->IconBrush.SetResourceObject(Icon);
	}

	Bucket->Add(PopupOption);
	TypeOptions.Add(PopupOption);

	if (Item.Recipe == InSelectedRecipe)
	{
		SelectedFamilyOptions.Add(Item.Family, PopupOption);
	}
}

void UBeltUpgradeMassUpgradePopup::SelectDefaultOption(EBeltUpgradeFamily OptionFamily, TSubclassOf<UFGRecipe> InSelectedRecipe)
{
	TArray<TSharedPtr<FBeltUpgradePopupOption>>* Options = GetMutableOptionsForFamily(OptionFamily);
	if (!Options || Options->Num() == 0)
	{
		return;
	}

	TSharedPtr<FBeltUpgradePopupOption> Selection;
	if (InSelectedRecipe)
	{
		for (const TSharedPtr<FBeltUpgradePopupOption>& Option : *Options)
		{
			if (Option.IsValid() && Option->Item.Recipe == InSelectedRecipe)
			{
				Selection = Option;
				break;
			}
		}
	}

	if (!Selection.IsValid())
	{
		// Ensure Options array is not empty before accessing last element
		if (Options->Num() > 0)
		{
			Selection = (*Options)[Options->Num() - 1];
		}
	}

	SelectedFamilyOptions.Add(OptionFamily, Selection);
	if (OptionFamily == Family && Selection.IsValid())
	{
		SelectedTypeOption = Selection;
	}
}

TArray<TSharedPtr<FBeltUpgradePopupOption>>* UBeltUpgradeMassUpgradePopup::GetMutableOptionsForFamily(EBeltUpgradeFamily OptionFamily)
{
	switch (OptionFamily)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
		return &ConveyorBeltOptions;
	case EBeltUpgradeFamily::ConveyorLift:
		return &ConveyorLiftOptions;
	case EBeltUpgradeFamily::Storage:
		return &StorageOptions;
	case EBeltUpgradeFamily::Pipeline:
		return &PipelineOptions;
	case EBeltUpgradeFamily::PipelinePump:
		return &PipelinePumpOptions;
	case EBeltUpgradeFamily::Wire:
		return &WireOptions;
	case EBeltUpgradeFamily::PowerPole:
		return &PowerPoleOptions;
	case EBeltUpgradeFamily::PowerPoleWall:
		return &PowerPoleWallOptions;
	case EBeltUpgradeFamily::PowerPoleWallDouble:
		return &PowerPoleWallDoubleOptions;
	case EBeltUpgradeFamily::PowerTower:
		return &PowerTowerOptions;
	case EBeltUpgradeFamily::Unknown:
	default:
		return nullptr;
	}
}

const TArray<TSharedPtr<FBeltUpgradePopupOption>>* UBeltUpgradeMassUpgradePopup::GetOptionsForFamily(EBeltUpgradeFamily OptionFamily) const
{
	return const_cast<UBeltUpgradeMassUpgradePopup*>(this)->GetMutableOptionsForFamily(OptionFamily);
}

TSharedPtr<FBeltUpgradePopupOption> UBeltUpgradeMassUpgradePopup::GetSelectedOption(EBeltUpgradeFamily OptionFamily) const
{
	if (const TSharedPtr<FBeltUpgradePopupOption>* Selection = SelectedFamilyOptions.Find(OptionFamily))
	{
		return *Selection;
	}
	return nullptr;
}

FName UBeltUpgradeMassUpgradePopup::GetToggleNameForFamily(EBeltUpgradeFamily OptionFamily) const
{
	switch (OptionFamily)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
		return ToggleBelts;
	case EBeltUpgradeFamily::ConveyorLift:
		return ToggleLifts;
	case EBeltUpgradeFamily::Storage:
		return ToggleStorage;
	case EBeltUpgradeFamily::Pipeline:
		return TogglePipelines;
	case EBeltUpgradeFamily::PipelinePump:
		return TogglePumps;
	case EBeltUpgradeFamily::Wire:
		return ToggleWires;
	case EBeltUpgradeFamily::PowerPole:
		return TogglePowerPoles;
	case EBeltUpgradeFamily::PowerPoleWall:
		return TogglePowerPoleWalls;
	case EBeltUpgradeFamily::PowerPoleWallDouble:
		return TogglePowerPoleWallDoubles;
	case EBeltUpgradeFamily::PowerTower:
		return TogglePowerTowers;
	case EBeltUpgradeFamily::Unknown:
	default:
		return NAME_None;
	}
}

bool UBeltUpgradeMassUpgradePopup::IsLengthFamily(EBeltUpgradeFamily OptionFamily) const
{
	return OptionFamily == EBeltUpgradeFamily::ConveyorBelt ||
		OptionFamily == EBeltUpgradeFamily::ConveyorLift ||
		OptionFamily == EBeltUpgradeFamily::Pipeline ||
		OptionFamily == EBeltUpgradeFamily::Wire;
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeTitleBar()
{
	return SNew(SHorizontalBox)
	+ SHorizontalBox::Slot()
	.FillWidth(1.0f)
	[
		SNew(SBorder)
		.BorderImage(FlatBrush())
		.BorderBackgroundColor(TitleBackground())
		.Padding(FMargin(18.0f, 9.0f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.0f, 0.0f, 13.0f, 0.0f)
			[
				SNew(SBorder)
				.BorderImage(FlatBrush())
				.BorderBackgroundColor(FieldBackground())
				.Padding(3.0f)
				[
					SNew(SBox)
					.WidthOverride(26.0f)
					.HeightOverride(26.0f)
					[
						SNew(SBorder)
						.BorderImage(FlatBrush())
						.BorderBackgroundColor(TitleIconBackground())
					]
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("PopupTitle", "Belt Upgrade"))
				.Font(MassUpgradeFont(TEXT("Regular"), 28))
				.ColorAndOpacity(GetPanelTextColor())
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.ShadowColorAndOpacity(FLinearColor::Black)
			]
		]
	]
	+ SHorizontalBox::Slot()
	.AutoWidth()
	[
		SNew(SButton)
		.ButtonColorAndOpacity(CloseBackground())
		.ContentPadding(FMargin(30.0f, 5.0f))
		.OnClicked_Lambda([this]()
		{
			return HandleCloseClicked();
		})
		[
			SNew(STextBlock)
			.Text(LOCTEXT("CloseX", "X"))
			.Font(MassUpgradeFont(TEXT("Bold"), 34))
			.ColorAndOpacity(GetPanelTextColor())
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		]
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeUpgradeTargetRow()
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
	+ SHorizontalBox::Slot()
	.AutoWidth()
	.VAlign(VAlign_Center)
	.Padding(0.0f, 0.0f, 22.0f, 0.0f)
	[
		SNew(STextBlock)
		.Text(LOCTEXT("UpgradeToLabel", "Upgrade to:"))
		.Font(MassUpgradeFont(TEXT("Bold"), 32))
		.ColorAndOpacity(GetPanelTextColor())
		.ShadowOffset(FVector2D(1.0f, 1.0f))
		.ShadowColorAndOpacity(FLinearColor::Black)
	];

	auto AddSelector = [&Row, this](EBeltUpgradeFamily OptionFamily, const float Width)
	{
		const FName ToggleName = GetToggleNameForFamily(OptionFamily);
		if (!FunctionToggles.Contains(ToggleName))
		{
			return;
		}

		Row->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.0f, 0.0f, 24.0f, 0.0f)
		[
			MakeFamilySelector(ToggleName, OptionFamily, Width)
		];
	};

	// Belt Upgrade only has one family; keep the selector row for the
	// familiar MassUpgrade-style layout, but show only belts.
	AddSelector(EBeltUpgradeFamily::ConveyorBelt, 220.0f);

	Row->AddSlot()
	.FillWidth(1.0f)
	[
		SNew(SSpacer)
	];

	return Row;
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeFamilySelector(FName ToggleName, EBeltUpgradeFamily OptionFamily, float CardWidth)
{
	const TArray<TSharedPtr<FBeltUpgradePopupOption>>* Options = GetOptionsForFamily(OptionFamily);

	return SNew(SHorizontalBox)
	+ SHorizontalBox::Slot()
	.AutoWidth()
	.VAlign(VAlign_Center)
	.Padding(0.0f, 0.0f, 7.0f, 0.0f)
	[
		SNew(SCheckBox)
		.IsChecked_Lambda([this, ToggleName]()
		{
			return GetFunctionToggleState(ToggleName);
		})
		.OnCheckStateChanged_Lambda([this, ToggleName](ECheckBoxState NewState)
		{
			HandleFunctionToggleChanged(NewState, ToggleName);
		})
	]
	+ SHorizontalBox::Slot()
	.AutoWidth()
	[
		SNew(SBox)
		.WidthOverride(CardWidth)
		.HeightOverride(96.0f)
		[
			SNew(SBorder)
			.BorderImage(FlatBrush())
			.BorderBackgroundColor_Lambda([this, ToggleName]()
			{
				return GetFunctionToggleState(ToggleName) == ECheckBoxState::Checked ? FieldBackground() : DisabledFieldBackground();
			})
			.Padding(0.0f)
			[
				SNew(SComboBox<TSharedPtr<FBeltUpgradePopupOption>>)
				.OptionsSource(Options)
				.InitiallySelectedItem(GetSelectedOption(OptionFamily))
				.IsEnabled_Lambda([this, OptionFamily, ToggleName]()
				{
					const TArray<TSharedPtr<FBeltUpgradePopupOption>>* FamilyOptions = GetOptionsForFamily(OptionFamily);
					return FamilyOptions && FamilyOptions->Num() > 0 && GetFunctionToggleState(ToggleName) == ECheckBoxState::Checked;
				})
				.OnGenerateWidget_Lambda([this](TSharedPtr<FBeltUpgradePopupOption> Option)
				{
					return GenerateTypeOptionWidget(Option);
				})
				.OnSelectionChanged_Lambda([this](TSharedPtr<FBeltUpgradePopupOption> Option, ESelectInfo::Type SelectionType)
				{
					HandleTypeSelectionChanged(Option, SelectionType);
				})
				.Content()
				[
					MakeSelectedFamilyWidget(OptionFamily)
				]
			]
		]
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::GenerateTypeOptionWidget(TSharedPtr<FBeltUpgradePopupOption> Option) const
{
	const FSlateBrush* IconBrush = Option.IsValid() ? &Option->IconBrush : &EmptyIconBrush;
	const FText AmountText = GetOptionAmountText(Option);
	return SNew(SBorder)
	.BorderImage(FlatBrush())
	.BorderBackgroundColor(DropdownBackground())
	.Padding(FMargin(10.0f, 8.0f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.0f, 0.0f, 12.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(50.0f)
			.HeightOverride(50.0f)
			[
				SNew(SImage)
				.Image(IconBrush)
			]
		]
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(Option.IsValid() ? UFGRecipe::GetRecipeName(Option->Item.Recipe) : LOCTEXT("NoTypeOption", "No type"))
				.Font(MassUpgradeFont(TEXT("Regular"), 18))
				.ColorAndOpacity(GetPanelTextColor())
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.ShadowColorAndOpacity(FLinearColor::Black)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(AmountText)
				.Font(MassUpgradeFont(TEXT("Bold"), 20))
				.ColorAndOpacity(GetPanelTextColor())
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.ShadowColorAndOpacity(FLinearColor::Black)
			]
		]
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeSelectedFamilyWidget(EBeltUpgradeFamily OptionFamily) const
{
	return SNew(SVerticalBox)
	+ SVerticalBox::Slot()
	.FillHeight(0.58f)
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	.Padding(0.0f, 5.0f, 0.0f, 0.0f)
	[
		SNew(SImage)
		.Image_Lambda([this, OptionFamily]()
		{
			TSharedPtr<FBeltUpgradePopupOption> Option = GetSelectedOption(OptionFamily);
			return Option.IsValid() ? &Option->IconBrush : &EmptyIconBrush;
		})
	]
	+ SVerticalBox::Slot()
	.FillHeight(0.42f)
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	.Padding(FMargin(6.0f, 0.0f, 6.0f, 5.0f))
	[
		SNew(STextBlock)
		.Text_Lambda([this, OptionFamily]()
		{
			return GetSelectedFamilyText(OptionFamily);
		})
		.Font(MassUpgradeFont(TEXT("Bold"), 21))
		.ColorAndOpacity(GetPanelTextColor())
		.AutoWrapText(true)
		.ShadowOffset(FVector2D(1.0f, 1.0f))
		.ShadowColorAndOpacity(FLinearColor::Black)
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeCrossAttachmentsToggle()
{
	auto MakeToggle = [this](FName ToggleName, const FText& Label) -> TSharedRef<SWidget>
	{
		return SNew(SCheckBox)
		.IsChecked_Lambda([this, ToggleName]()
		{
			return GetFunctionToggleState(ToggleName);
		})
		.OnCheckStateChanged_Lambda([this, ToggleName](ECheckBoxState NewState)
		{
			HandleFunctionToggleChanged(NewState, ToggleName);
		})
		[
			SNew(STextBlock)
			.Text(Label)
			.Font(MassUpgradeFont(TEXT("Bold"), 30))
			.ColorAndOpacity(GetPanelTextColor())
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		];
	};

	return SNew(SHorizontalBox)
	+ SHorizontalBox::Slot()
	.AutoWidth()
	.Padding(0.0f, 0.0f, 42.0f, 0.0f)
	[
		MakeToggle(ToggleCrossAttachments, LOCTEXT("CrossAttachmentsToggle", "Cross splitters & mergers"))
	]
	+ SHorizontalBox::Slot()
	.AutoWidth()
	[
		MakeToggle(ToggleDimensionalDepot, LOCTEXT("DimensionalDepotToggle", "Use Dimensional Depot"))
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeCostPanel()
{
	return SNew(SHorizontalBox)
	+ SHorizontalBox::Slot()
	.AutoWidth()
	.VAlign(VAlign_Center)
	.Padding(0.0f, 0.0f, 38.0f, 0.0f)
	[
		SNew(STextBlock)
		.Text(LOCTEXT("CostLabel", "Cost:"))
		.Font(MassUpgradeFont(TEXT("Bold"), 32))
		.ColorAndOpacity(GetPanelTextColor())
		.ShadowOffset(FVector2D(1.0f, 1.0f))
		.ShadowColorAndOpacity(FLinearColor::Black)
	]
	+ SHorizontalBox::Slot()
	.FillWidth(1.0f)
	[
		SNew(SScrollBox)
		.Orientation(Orient_Horizontal)
		+ SScrollBox::Slot()
		[
			SAssignNew(CostItemsBox, SHorizontalBox)
		]
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeProductionRowsPanel()
{
	return SNew(SVerticalBox)
	+ SVerticalBox::Slot()
	.AutoHeight()
	.Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		SNew(SGridPanel)
		+ SGridPanel::Slot(0, 0)
		.Padding(78.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("BuildTypeHeader", "Build Type"))
			.Font(MassUpgradeFont(TEXT("Bold"), 32))
			.ColorAndOpacity(GetPanelTextColor())
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		]
		+ SGridPanel::Slot(1, 0)
		.Padding(40.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("AmountHeader", "Amount"))
			.Font(MassUpgradeFont(TEXT("Bold"), 32))
			.ColorAndOpacity(GetPanelTextColor())
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		]
		+ SGridPanel::Slot(2, 0)
		.Padding(80.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("RefundHeader", "Refund"))
			.Font(MassUpgradeFont(TEXT("Bold"), 32))
			.ColorAndOpacity(GetPanelTextColor())
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		]
	]
	+ SVerticalBox::Slot()
	.FillHeight(1.0f)
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SAssignNew(ProductionRowsBox, SVerticalBox)
		]
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeUpgradeFooter()
{
	return SNew(SVerticalBox)
	+ SVerticalBox::Slot()
	.AutoHeight()
	.HAlign(HAlign_Fill)
	.Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		SAssignNew(StatusTextBlock, STextBlock)
		.Text(CurrentStatusText)
		.Font(MassUpgradeFont(TEXT("Bold"), 26))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.78f, 0.35f)))
		.Justification(ETextJustify::Center)
		.AutoWrapText(true)
		.ShadowOffset(FVector2D(1.0f, 1.0f))
		.ShadowColorAndOpacity(FLinearColor::Black)
	]
	+ SVerticalBox::Slot()
	.AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		[
			SNew(SSpacer)
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.HAlign(HAlign_Center)
		[
			SNew(SButton)
			.ContentPadding(FMargin(58.0f, 13.0f))
			.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.94f, 0.97f, 1.0f)))
			.OnClicked_Lambda([this]()
			{
				return HandleUpgradeClicked();
			})
			[
				SNew(STextBlock)
				.Text(LOCTEXT("UpgradeButton", "Upgrade"))
				.Font(MassUpgradeFont(TEXT("Bold"), 30))
				.ColorAndOpacity(FSlateColor(FLinearColor::Black))
				.ShadowOffset(FVector2D::ZeroVector)
			]
		]
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		[
			SNew(SSpacer)
		]
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeItemAmountWidget(const FItemAmount& ItemAmount, float IconSize) const
{
	const FSlateBrush* IconBrush = const_cast<UBeltUpgradeMassUpgradePopup*>(this)->GetDescriptorBrush(ItemAmount.ItemClass);
	const FText ItemText = ItemAmount.ItemClass
		? FText::Format(LOCTEXT("ItemAmount", "{0} {1}"), FText::AsNumber(ItemAmount.Amount), UFGItemDescriptor::GetItemName(ItemAmount.ItemClass))
		: LOCTEXT("NoItemAmount", "--");

	return SNew(SBox)
	.WidthOverride(160.0f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(IconSize)
			.HeightOverride(IconSize)
			[
				SNew(SImage)
				.Image(IconBrush)
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(0.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(ItemText)
			.Font(MassUpgradeFont(TEXT("Bold"), 20))
			.ColorAndOpacity(GetPanelTextColor())
			.AutoWrapText(true)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		]
	];
}

TSharedRef<SWidget> UBeltUpgradeMassUpgradePopup::MakeRefundWidget(const FBeltUpgradeProductionGroup& Group)
{
	const TArray<FItemAmount> RefundItems = BuildRefundItems(Group);
	if (RefundItems.Num() == 0)
	{
		return SNew(STextBlock)
		.Text(LOCTEXT("NoRefund", "--"))
		.Font(MassUpgradeFont(TEXT("Bold"), 24))
		.ColorAndOpacity(GetPanelTextColor())
		.ShadowOffset(FVector2D(1.0f, 1.0f))
		.ShadowColorAndOpacity(FLinearColor::Black);
	}

	TSharedRef<SHorizontalBox> RefundRow = SNew(SHorizontalBox);
	for (const FItemAmount& RefundItem : RefundItems)
	{
		RefundRow->AddSlot()
		.AutoWidth()
		.Padding(0.0f, 0.0f, 10.0f, 0.0f)
		[
			MakeItemAmountWidget(RefundItem, 42.0f)
		];
	}
	return RefundRow;
}

void UBeltUpgradeMassUpgradePopup::HandleTypeSelectionChanged(TSharedPtr<FBeltUpgradePopupOption> Option, ESelectInfo::Type SelectionType)
{
	if (!Option.IsValid())
	{
		return;
	}

	SelectedFamilyOptions.Add(Option->Item.Family, Option);
	if (Option->Item.Family == Family)
	{
		SelectedTypeOption = Option;
		if (Equipment.IsValid())
		{
			Equipment->SelectTargetRecipe(Option->Item.Recipe);
		}
	}

	RefreshProductionInfo();
	SetStatusText(LOCTEXT("SelectionUpdated", "Selection updated."));
}

void UBeltUpgradeMassUpgradePopup::HandleFunctionToggleChanged(ECheckBoxState NewState, FName ToggleName)
{
	if (bool* Toggle = FunctionToggles.Find(ToggleName))
	{
		*Toggle = NewState == ECheckBoxState::Checked;
	}
	RefreshProductionInfo();
	SetStatusText(LOCTEXT("SelectionUpdated", "Selection updated."));
}

FReply UBeltUpgradeMassUpgradePopup::HandleUpgradeClicked()
{
	UE_LOG(LogBeltUpgrade, Display, TEXT("BeltUpgrade popup Upgrade button clicked: equipment=%s selectedType=%s family=%d targetFamily=%d uiEnabled=%s"),
		Equipment.IsValid() ? TEXT("valid") : TEXT("invalid"),
		SelectedTypeOption.IsValid() ? *GetNameSafe(SelectedTypeOption->Item.Recipe.Get()) : TEXT("none"),
		SelectedTypeOption.IsValid() ? static_cast<int32>(SelectedTypeOption->Item.Family) : -1,
		static_cast<int32>(Family),
		IsUpgradeEnabled() ? TEXT("true") : TEXT("false"));

	if (!Equipment.IsValid())
	{
		SetStatusText(LOCTEXT("UpgradeNoEquipment", "Upgrade failed: equipment actor is no longer valid."));
		return FReply::Handled();
	}

	if (!SelectedTypeOption.IsValid())
	{
		SetStatusText(LOCTEXT("UpgradeNoSelectedType", "Select an upgrade target first."));
		return FReply::Handled();
	}

	SetStatusText(LOCTEXT("UpgradeClicked", "Upgrade clicked; applying selected targets..."));
	return Equipment->UpgradeSelectedRequest(BuildRequestFromSelections(EBeltUpgradeScope::ConnectedNetwork));
}

FReply UBeltUpgradeMassUpgradePopup::HandleCloseClicked()
{
	if (Equipment.IsValid())
	{
		Equipment->CloseUpgradePopup();
	}
	return FReply::Handled();
}

ECheckBoxState UBeltUpgradeMassUpgradePopup::GetFunctionToggleState(FName ToggleName) const
{
	const bool* Toggle = FunctionToggles.Find(ToggleName);
	return Toggle && *Toggle ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

bool UBeltUpgradeMassUpgradePopup::IsUpgradeEnabled() const
{
	return Equipment.IsValid() && SelectedTypeOption.IsValid();
}

FText UBeltUpgradeMassUpgradePopup::GetSelectedFamilyText(EBeltUpgradeFamily OptionFamily) const
{
	return GetOptionAmountText(GetSelectedOption(OptionFamily));
}

FText UBeltUpgradeMassUpgradePopup::GetOptionAmountText(TSharedPtr<FBeltUpgradePopupOption> Option) const
{
	return Option.IsValid()
		? UBeltUpgradeWidgetPopupHelper::MakeAmountLabel(Option->Item.Amount, Option->Item.Family)
		: LOCTEXT("SelectType", "Select");
}

FText UBeltUpgradeMassUpgradePopup::GetProductionSummaryText() const
{
	if (ProductionInfo.TotalBuildables <= 0)
	{
		return LOCTEXT("NoProductionInfo", "No matching buildables selected.");
	}
	return FText::Format(
		LOCTEXT("ProductionSummary", "{0} buildables in {1} groups"),
		FText::AsNumber(ProductionInfo.TotalBuildables),
		FText::AsNumber(ProductionInfo.Groups.Num()));
}

FText UBeltUpgradeMassUpgradePopup::GetGroupAmountText(const FBeltUpgradeProductionGroup& Group) const
{
	if (IsLengthFamily(Group.Family))
	{
		float TotalMeters = 0.0f;
		for (const AFGBuildable* Buildable : Group.Buildables)
		{
			TotalMeters += BuildableLengthMeters(Buildable);
		}
		if (TotalMeters > 0.0f)
		{
			return FormatMeterAmount(TotalMeters);
		}
	}

	return Group.Buildables.Num() == 1
		? LOCTEXT("OneBuildable", "1")
		: FText::AsNumber(Group.Buildables.Num());
}

void UBeltUpgradeMassUpgradePopup::RefreshProductionInfo()
{
	if (!Equipment.IsValid() || !TargetBuildable.IsValid())
	{
		ProductionInfo = FBeltUpgradeProductionInfoSet();
		RebuildCostItems();
		RebuildProductionRows();
		return;
	}

	switch (Family)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
	case EBeltUpgradeFamily::ConveyorLift:
	case EBeltUpgradeFamily::Storage:
		ProductionInfo = UBeltUpgradeWidgetPopupHelper::CollectConveyorProductionInfo(
			Equipment.Get(),
			TargetBuildable.Get(),
			FunctionToggles.FindRef(ToggleBelts),
			FunctionToggles.FindRef(ToggleLifts),
			FunctionToggles.FindRef(ToggleStorage),
			FunctionToggles.FindRef(ToggleCrossAttachments));
		break;
	case EBeltUpgradeFamily::Pipeline:
	case EBeltUpgradeFamily::PipelinePump:
		ProductionInfo = UBeltUpgradeWidgetPopupHelper::CollectPipelineProductionInfo(
			Equipment.Get(),
			TargetBuildable.Get(),
			FunctionToggles.FindRef(TogglePipelines),
			FunctionToggles.FindRef(TogglePumps),
			FunctionToggles.FindRef(ToggleCrossAttachments));
		break;
	case EBeltUpgradeFamily::Wire:
	case EBeltUpgradeFamily::PowerPole:
	case EBeltUpgradeFamily::PowerPoleWall:
	case EBeltUpgradeFamily::PowerPoleWallDouble:
	case EBeltUpgradeFamily::PowerTower:
		ProductionInfo = UBeltUpgradeWidgetPopupHelper::CollectPowerPoleProductionInfo(
			Equipment.Get(),
			TargetBuildable.Get(),
			FunctionToggles.FindRef(ToggleWires),
			FunctionToggles.FindRef(TogglePowerPoles),
			FunctionToggles.FindRef(TogglePowerPoleWalls),
			FunctionToggles.FindRef(TogglePowerPoleWallDoubles),
			FunctionToggles.FindRef(TogglePowerTowers),
			FunctionToggles.FindRef(ToggleCrossAttachments));
		break;
	case EBeltUpgradeFamily::Unknown:
	default:
		ProductionInfo = FBeltUpgradeProductionInfoSet();
		break;
	}

	if (ProductionSummaryTextBlock.IsValid())
	{
		ProductionSummaryTextBlock->SetText(GetProductionSummaryText());
	}
	RebuildCostItems();
	RebuildProductionRows();
}

FBeltUpgradeRequest UBeltUpgradeMassUpgradePopup::BuildRequestFromSelections(EBeltUpgradeScope Scope) const
{
	FBeltUpgradeRequest Request;
	Request.Family = Family;
	Request.Scope = Scope;
	Request.TargetRecipe = SelectedTypeOption.IsValid() ? SelectedTypeOption->Item.Recipe : nullptr;

	const auto SelectedRecipeForFamily = [this](EBeltUpgradeFamily OptionFamily) -> TSubclassOf<UFGRecipe>
	{
		const TSharedPtr<FBeltUpgradePopupOption> Selection = GetSelectedOption(OptionFamily);
		return Selection.IsValid() ? Selection->Item.Recipe : nullptr;
	};

	Request.TargetConveyorBeltRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::ConveyorBelt);
	Request.TargetConveyorLiftRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::ConveyorLift);
	Request.TargetStorageRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::Storage);
	Request.TargetPipelineRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::Pipeline);
	Request.TargetPipelinePumpRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::PipelinePump);
	Request.TargetWireRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::Wire);
	Request.TargetPowerPoleRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::PowerPole);
	Request.TargetPowerPoleWallRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::PowerPoleWall);
	Request.TargetPowerPoleWallDoubleRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::PowerPoleWallDouble);
	Request.TargetPowerTowerRecipe = SelectedRecipeForFamily(EBeltUpgradeFamily::PowerTower);

	// Belt Upgrade is belt-only and always uses the vanilla material policy.
	Request.Family = EBeltUpgradeFamily::ConveyorBelt;
	Request.TargetRecipe = Request.TargetConveyorBeltRecipe;
	Request.MaxOperations = Scope == EBeltUpgradeScope::Single ? 1 : 1000;
	Request.ExecutionProfile = EBeltUpgradeExecutionProfile::ReleaseCandidate;
	Request.CostPolicy = EBeltUpgradeCostPolicy::VerifiedVanillaCost;
	Request.bAllowConnectedScope = Scope != EBeltUpgradeScope::Single;
	Request.bCrossConveyorAttachments = FunctionToggles.FindRef(ToggleCrossAttachments);
	Request.bUseDimensionalDepot = FunctionToggles.FindRef(ToggleDimensionalDepot);
	Request.bAllowConveyorBelts = true;
	Request.bAllowConveyorLifts = false;
	Request.bAllowPipelines = false;
	Request.bAllowStorage = false;
	Request.bAllowPipelinePumps = false;
	Request.bAllowWire = false;
	Request.bAllowPowerPole = false;
	Request.bAllowPowerPoleWall = false;
	Request.bAllowPowerPoleWallDouble = false;
	Request.bAllowPowerTower = false;
	Request.bAllowPower = false;
	Request.bEstimateCosts = true;

	for (const FBeltUpgradeProductionGroup& Group : ProductionInfo.Groups)
	{
		if (Group.BuildDescriptor && !UBeltUpgradeWidgetPopupHelper::IsBuildDescriptorChecked(Group.BuildDescriptor, true))
		{
			Request.ExcludedBuildDescriptors.AddUnique(Group.BuildDescriptor);
		}
	}

	return Request;
}

void UBeltUpgradeMassUpgradePopup::RebuildProductionRows()
{
	if (!ProductionRowsBox.IsValid())
	{
		return;
	}

	ProductionRowsBox->ClearChildren();
	if (ProductionInfo.Groups.Num() == 0)
	{
		ProductionRowsBox->AddSlot()
		.AutoHeight()
		.Padding(0.0f, 18.0f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("NoRows", "No selected buildables."))
			.AutoWrapText(true)
			.Font(MassUpgradeFont(TEXT("Bold"), 24))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.78f, 0.35f)))
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		];
		return;
	}

	int32 RenderedRows = 0;
	for (const FBeltUpgradeProductionGroup& Group : ProductionInfo.Groups)
	{
		if (RenderedRows >= MaxRenderedProductionRows)
		{
			const int32 HiddenRows = ProductionInfo.Groups.Num() - RenderedRows;
			ProductionRowsBox->AddSlot()
			.AutoHeight()
			.Padding(0.0f, 14.0f)
			[
				SNew(STextBlock)
				.Text(FText::Format(LOCTEXT("RowsCapped", "{0} more groups hidden in this safety build."), FText::AsNumber(HiddenRows)))
				.AutoWrapText(true)
				.Font(MassUpgradeFont(TEXT("Bold"), 22))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.78f, 0.35f)))
			];
			break;
		}
		AddProductionRow(Group);
		++RenderedRows;
	}
}

void UBeltUpgradeMassUpgradePopup::RebuildCostItems()
{
	if (!CostItemsBox.IsValid())
	{
		return;
	}

	CostItemsBox->ClearChildren();
	const TArray<FItemAmount> CostItems = BuildCostItems();
	if (CostItems.Num() == 0)
	{
		CostItemsBox->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("NoCostItems", "--"))
			.Font(MassUpgradeFont(TEXT("Bold"), 24))
			.ColorAndOpacity(GetPanelTextColor())
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.ShadowColorAndOpacity(FLinearColor::Black)
		];
		return;
	}

	for (const FItemAmount& ItemAmount : CostItems)
	{
		CostItemsBox->AddSlot()
		.AutoWidth()
		.Padding(0.0f, 0.0f, 28.0f, 0.0f)
		[
			MakeItemAmountWidget(ItemAmount, 48.0f)
		];
	}
}

void UBeltUpgradeMassUpgradePopup::AddProductionRow(const FBeltUpgradeProductionGroup& Group)
{
	TSubclassOf<UFGBuildDescriptor> BuildDescriptor = Group.BuildDescriptor;
	const FSlateBrush* IconBrush = GetDescriptorBrush(BuildDescriptor);

	ProductionRowsBox->AddSlot()
	.AutoHeight()
	.Padding(0.0f, 7.0f)
	[
		SNew(SGridPanel)
		+ SGridPanel::Slot(0, 0)
		.Padding(0.0f, 0.0f, 30.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(450.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 16.0f, 0.0f)
				[
					SNew(SCheckBox)
					.IsChecked_Lambda([BuildDescriptor]()
					{
						return UBeltUpgradeWidgetPopupHelper::IsBuildDescriptorChecked(BuildDescriptor, true)
							? ECheckBoxState::Checked
							: ECheckBoxState::Unchecked;
					})
					.OnCheckStateChanged_Lambda([this, BuildDescriptor](ECheckBoxState State)
					{
						UBeltUpgradeWidgetPopupHelper::SetBuildDescriptorChecked(BuildDescriptor, State == ECheckBoxState::Checked);
						RebuildCostItems();
					})
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 12.0f, 0.0f)
				[
					SNew(SBox)
					.WidthOverride(48.0f)
					.HeightOverride(48.0f)
					[
						SNew(SImage)
						.Image(IconBrush)
					]
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(MakeDescriptorName(BuildDescriptor))
					.Font(MassUpgradeFont(TEXT("Bold"), 23))
					.AutoWrapText(true)
					.ColorAndOpacity(GetPanelTextColor())
					.ShadowOffset(FVector2D(1.0f, 1.0f))
					.ShadowColorAndOpacity(FLinearColor::Black)
				]
			]
		]
		+ SGridPanel::Slot(1, 0)
		.Padding(0.0f, 0.0f, 30.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(270.0f)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(GetGroupAmountText(Group))
				.Font(MassUpgradeFont(TEXT("Bold"), 27))
				.Justification(ETextJustify::Center)
				.ColorAndOpacity(GetPanelTextColor())
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.ShadowColorAndOpacity(FLinearColor::Black)
			]
		]
		+ SGridPanel::Slot(2, 0)
		[
			SNew(SBox)
			.WidthOverride(360.0f)
			.VAlign(VAlign_Center)
			[
				MakeRefundWidget(Group)
			]
		]
	];
}

TArray<FItemAmount> UBeltUpgradeMassUpgradePopup::BuildCostItems() const
{
	TArray<FItemAmount> CostItems;
	for (const FBeltUpgradeProductionGroup& Group : ProductionInfo.Groups)
	{
		const FName ToggleName = GetToggleNameForFamily(Group.Family);
		if (FunctionToggles.Contains(ToggleName) && GetFunctionToggleState(ToggleName) != ECheckBoxState::Checked)
		{
			continue;
		}

		if (!UBeltUpgradeWidgetPopupHelper::IsBuildDescriptorChecked(Group.BuildDescriptor, true))
		{
			continue;
		}

		const TSharedPtr<FBeltUpgradePopupOption> SelectedOption = GetSelectedOption(Group.Family);
		if (!SelectedOption.IsValid() || !SelectedOption->Item.Recipe)
		{
			continue;
		}

		int32 Multiplier = 0;
		for (const AFGBuildable* Buildable : Group.Buildables)
		{
			if (!IsValid(Buildable) || Buildable->GetClass() == SelectedOption->Item.BuildableClass.Get())
			{
				continue;
			}

			Multiplier += FMath::Max(1, FMath::RoundToInt(GetBuildableCostMultiplier(Buildable)));
		}

		const TArray<FItemAmount> Ingredients = UFGRecipe::GetIngredients(this, SelectedOption->Item.Recipe);
		for (const FItemAmount& Ingredient : Ingredients)
		{
			AddItemAmount(CostItems, Ingredient, Multiplier);
		}
	}
	return CostItems;
}

TArray<FItemAmount> UBeltUpgradeMassUpgradePopup::BuildRefundItems(const FBeltUpgradeProductionGroup& Group) const
{
	TArray<FItemAmount> RefundItems;
	const TSharedPtr<FBeltUpgradePopupOption> SelectedOption = GetSelectedOption(Group.Family);
	const UClass* TargetClass = SelectedOption.IsValid() ? SelectedOption->Item.BuildableClass.Get() : nullptr;

	for (const AFGBuildable* Buildable : Group.Buildables)
	{
		if (!IsValid(Buildable) || !Buildable->GetBuiltWithRecipe())
		{
			continue;
		}

		// A belt that is already the selected target is skipped by the plan and
		// therefore is not refunded either.
		if (TargetClass && Buildable->GetClass() == TargetClass)
		{
			continue;
		}

		const int32 Multiplier = FMath::Max(1, FMath::RoundToInt(GetBuildableCostMultiplier(Buildable)));
		const TArray<FItemAmount> Ingredients = UFGRecipe::GetIngredients(this, Buildable->GetBuiltWithRecipe());
		for (const FItemAmount& Ingredient : Ingredients)
		{
			AddItemAmount(RefundItems, Ingredient, Multiplier);
		}
	}
	return RefundItems;
}

float UBeltUpgradeMassUpgradePopup::GetBuildableCostMultiplier(const AFGBuildable* Buildable) const
{
	return IsValid(Buildable)
		? static_cast<float>(UBeltUpgradeSelectionLibrary::GetBuildableCostMultiplier(Buildable))
		: 1.0f;
}

void UBeltUpgradeMassUpgradePopup::TrackIcon(UTexture2D* Icon)
{
	if (Icon)
	{
		ReferencedIcons.AddUnique(Icon);
	}
}

const FSlateBrush* UBeltUpgradeMassUpgradePopup::GetDescriptorBrush(TSubclassOf<UFGItemDescriptor> Descriptor)
{
	if (!Descriptor)
	{
		return &EmptyIconBrush;
	}

	TSharedPtr<FSlateBrush>& Brush = DescriptorBrushes.FindOrAdd(Descriptor.Get());
	if (!Brush.IsValid())
	{
		Brush = MakeShared<FSlateBrush>();
		Brush->ImageSize = FVector2D(48.0f, 48.0f);
		if (UTexture2D* Icon = ResolveDescriptorIcon(Descriptor))
		{
			TrackIcon(Icon);
			Brush->SetResourceObject(Icon);
		}
	}
	return Brush.Get();
}

FSlateColor UBeltUpgradeMassUpgradePopup::GetPanelTextColor() const
{
	return FSlateColor(FLinearColor(0.94f, 0.96f, 0.98f, 1.0f));
}

#undef LOCTEXT_NAMESPACE
