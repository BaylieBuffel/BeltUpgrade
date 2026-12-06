#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BeltUpgradeTypes.h"
#include "BeltUpgradeWidgetPopupHelper.h"
#include "Styling/SlateBrush.h"
#include "Types/SlateEnums.h"
#include "BeltUpgradeMassUpgradePopup.generated.h"

class ABeltUpgradeEquipment;
class AFGBuildable;
class SHorizontalBox;
class STextBlock;
class SVerticalBox;
class UFGItemDescriptor;
class UFGRecipe;
class UFGBuildDescriptor;
class UTexture2D;

struct FBeltUpgradePopupOption
{
	FBeltUpgradeComboBoxItem Item;
	FSlateBrush IconBrush;
};

UCLASS()
class BELTUPGRADE_API UBeltUpgradeMassUpgradePopup : public UUserWidget
{
	GENERATED_BODY()

public:
	void Configure(
		ABeltUpgradeEquipment* InEquipment,
		AFGBuildable* InTargetBuildable,
		EBeltUpgradeFamily InFamily,
		const TArray<FBeltUpgradeComboBoxItem>& InOptions,
		TSubclassOf<UFGRecipe> InSelectedRecipe,
		const FText& InSourceAmountLabel,
		const FText& InTargetAmountLabel,
		const FText& InRefundLabel,
		const FText& InInitialStatus);

	void SetStatusText(const FText& Status);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildOptionBuckets(const TArray<FBeltUpgradeComboBoxItem>& InOptions, TSubclassOf<UFGRecipe> InSelectedRecipe);
	void AddComboItems(const TArray<FBeltUpgradeComboBoxItem>& Items);
	void AddPopupOption(const FBeltUpgradeComboBoxItem& Item, TSubclassOf<UFGRecipe> InSelectedRecipe);
	void SelectDefaultOption(EBeltUpgradeFamily OptionFamily, TSubclassOf<UFGRecipe> InSelectedRecipe);
	TArray<TSharedPtr<FBeltUpgradePopupOption>>* GetMutableOptionsForFamily(EBeltUpgradeFamily OptionFamily);
	const TArray<TSharedPtr<FBeltUpgradePopupOption>>* GetOptionsForFamily(EBeltUpgradeFamily OptionFamily) const;
	TSharedPtr<FBeltUpgradePopupOption> GetSelectedOption(EBeltUpgradeFamily OptionFamily) const;
	FName GetToggleNameForFamily(EBeltUpgradeFamily OptionFamily) const;
	bool IsLengthFamily(EBeltUpgradeFamily OptionFamily) const;

	TSharedRef<SWidget> MakeTitleBar();
	TSharedRef<SWidget> MakeUpgradeTargetRow();
	TSharedRef<SWidget> MakeFamilySelector(FName ToggleName, EBeltUpgradeFamily OptionFamily, float CardWidth);
	TSharedRef<SWidget> GenerateTypeOptionWidget(TSharedPtr<FBeltUpgradePopupOption> Option) const;
	TSharedRef<SWidget> MakeSelectedFamilyWidget(EBeltUpgradeFamily OptionFamily) const;
	TSharedRef<SWidget> MakeCrossAttachmentsToggle();
	TSharedRef<SWidget> MakeCostPanel();
	TSharedRef<SWidget> MakeProductionRowsPanel();
	TSharedRef<SWidget> MakeUpgradeFooter();
	TSharedRef<SWidget> MakeItemAmountWidget(const FItemAmount& ItemAmount, float IconSize) const;
	TSharedRef<SWidget> MakeRefundWidget(const FBeltUpgradeProductionGroup& Group);

	void HandleTypeSelectionChanged(TSharedPtr<FBeltUpgradePopupOption> Option, ESelectInfo::Type SelectionType);
	void HandleFunctionToggleChanged(ECheckBoxState NewState, FName ToggleName);
	FReply HandleUpgradeClicked();
	FReply HandleCloseClicked();

	ECheckBoxState GetFunctionToggleState(FName ToggleName) const;
	bool IsUpgradeEnabled() const;
	FText GetSelectedFamilyText(EBeltUpgradeFamily OptionFamily) const;
	FText GetOptionAmountText(TSharedPtr<FBeltUpgradePopupOption> Option) const;
	FText GetProductionSummaryText() const;
	FText GetGroupAmountText(const FBeltUpgradeProductionGroup& Group) const;

	void RefreshProductionInfo();
	FBeltUpgradeRequest BuildRequestFromSelections(EBeltUpgradeScope Scope) const;
	void RebuildProductionRows();
	void RebuildCostItems();
	void AddProductionRow(const FBeltUpgradeProductionGroup& Group);
	TArray<FItemAmount> BuildCostItems() const;
	TArray<FItemAmount> BuildRefundItems(const FBeltUpgradeProductionGroup& Group) const;
	float GetBuildableCostMultiplier(const AFGBuildable* Buildable) const;
	void TrackIcon(UTexture2D* Icon);
	const FSlateBrush* GetDescriptorBrush(TSubclassOf<UFGItemDescriptor> Descriptor);
	FSlateColor GetPanelTextColor() const;

	UPROPERTY(Transient)
	TWeakObjectPtr<ABeltUpgradeEquipment> Equipment;

	UPROPERTY(Transient)
	TWeakObjectPtr<AFGBuildable> TargetBuildable;

	EBeltUpgradeFamily Family = EBeltUpgradeFamily::Unknown;

	TArray<TSharedPtr<FBeltUpgradePopupOption>> TypeOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> ConveyorBeltOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> ConveyorLiftOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> StorageOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> PipelineOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> PipelinePumpOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> WireOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> PowerPoleOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> PowerPoleWallOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> PowerPoleWallDoubleOptions;
	TArray<TSharedPtr<FBeltUpgradePopupOption>> PowerTowerOptions;
	TSharedPtr<FBeltUpgradePopupOption> SelectedTypeOption;
	TMap<EBeltUpgradeFamily, TSharedPtr<FBeltUpgradePopupOption>> SelectedFamilyOptions;

	UPROPERTY(Transient)
	FBeltUpgradeProductionInfoSet ProductionInfo;

	FText SourceAmountLabel;
	FText TargetAmountLabel;
	FText RefundLabel;
	FText CurrentStatusText;

	TMap<FName, bool> FunctionToggles;
	TMap<UClass*, TSharedPtr<FSlateBrush>> DescriptorBrushes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> ReferencedIcons;

	FSlateBrush EmptyIconBrush;

	TSharedPtr<STextBlock> StatusTextBlock;
	TSharedPtr<STextBlock> ProductionSummaryTextBlock;
	TSharedPtr<SHorizontalBox> CostItemsBox;
	TSharedPtr<SVerticalBox> ProductionRowsBox;
};
