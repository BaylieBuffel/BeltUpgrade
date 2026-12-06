#pragma once

#include "CoreMinimal.h"
#include "BeltUpgradeTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BeltUpgradeWidgetPopupHelper.generated.h"

class AFGBuildable;
class ABeltUpgradeEquipment;
class UFGRecipe;
class UFGBuildDescriptor;

USTRUCT(BlueprintType)
struct BELTUPGRADE_API FBeltUpgradeComboBoxItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "BeltUpgrade|Widget")
	TSubclassOf<UFGRecipe> Recipe = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "BeltUpgrade|Widget")
	TSubclassOf<UFGBuildDescriptor> BuildDescriptor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "BeltUpgrade|Widget")
	TSubclassOf<AFGBuildable> BuildableClass = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "BeltUpgrade|Widget")
	EBeltUpgradeFamily Family = EBeltUpgradeFamily::Unknown;

	UPROPERTY(BlueprintReadOnly, Category = "BeltUpgrade|Widget")
	float Amount = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "BeltUpgrade|Widget")
	FText Label;

	UPROPERTY(BlueprintReadOnly, Category = "BeltUpgrade|Widget")
	FName OptionName = NAME_None;
};

UCLASS()
class BELTUPGRADE_API UBeltUpgradeWidgetPopupHelper : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget", meta = (WorldContext = "WorldContextObject", HidePin = "WorldContextObject", DefaultToSelf = "WorldContextObject"))
	static TArray<FBeltUpgradeComboBoxItem> GetRecipeOptionsByFamily(UObject* WorldContextObject, EBeltUpgradeFamily Family);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget", meta = (WorldContext = "WorldContextObject", HidePin = "WorldContextObject", DefaultToSelf = "WorldContextObject"))
	static void GetConveyorsBySpeed(UObject* WorldContextObject, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& BeltBySpeed, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& LiftBySpeed, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& StorageByCapacity);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget", meta = (WorldContext = "WorldContextObject", HidePin = "WorldContextObject", DefaultToSelf = "WorldContextObject"))
	static void GetPipesBySpeed(UObject* WorldContextObject, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& PipeByFlowLimit, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& PumpByHeadLift);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget", meta = (WorldContext = "WorldContextObject", HidePin = "WorldContextObject", DefaultToSelf = "WorldContextObject"))
	static void GetPowerPolesByConnections(UObject* WorldContextObject, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& WireTypes, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& PowerPoleByConnection, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& PowerPoleWallByConnection, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& PowerPoleWallDoubleByConnection, UPARAM(ref) TArray<FBeltUpgradeComboBoxItem>& PowerTowerByConnection);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget")
	static FBeltUpgradeProductionInfoSet CollectConveyorProductionInfo(ABeltUpgradeEquipment* Equipment, AFGBuildable* TargetBuildable, bool bIncludeBelts, bool bIncludeLifts, bool bIncludeStorages, bool bCrossAttachmentsAndStorages, EBeltUpgradeProductionInfoIntent Intent = EBeltUpgradeProductionInfoIntent::UpdateWidget);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget")
	static FBeltUpgradeProductionInfoSet CollectPipelineProductionInfo(ABeltUpgradeEquipment* Equipment, AFGBuildable* TargetBuildable, bool bIncludePipelines, bool bIncludePumps, bool bCrossAttachmentsAndStorages, EBeltUpgradeProductionInfoIntent Intent = EBeltUpgradeProductionInfoIntent::UpdateWidget);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget")
	static FBeltUpgradeProductionInfoSet CollectPowerPoleProductionInfo(ABeltUpgradeEquipment* Equipment, AFGBuildable* TargetBuildable, bool bIncludeWires, bool bIncludePowerPoles, bool bIncludePowerPoleWalls, bool bIncludePowerPoleWallDoubles, bool bIncludePowerTowers, bool bCrossAttachmentsAndStorages, EBeltUpgradeProductionInfoIntent Intent = EBeltUpgradeProductionInfoIntent::UpdateWidget);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static FBeltUpgradeComboBoxItem GetSelectedComboBoxItem(FName OptionName, const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static TSubclassOf<UFGRecipe> GetSelectedRecipe(FName OptionName, const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static TSubclassOf<UFGBuildDescriptor> GetSelectedBuildDescriptor(FName OptionName, const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static FName GetDefaultSelectedOptionName(const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems, AFGBuildable* TargetBuildable, bool bPreferCurrentType = true);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static EBeltUpgradeFamily ClassifyBuildable(AFGBuildable* Buildable);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static EBeltUpgradeFamily ClassifyBuildableClass(TSubclassOf<AFGBuildable> BuildableClass);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static float GetBuildableSortValue(TSubclassOf<AFGBuildable> BuildableClass);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static FText MakeFamilyLabel(EBeltUpgradeFamily Family);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static FText MakeAmountLabel(float Amount, EBeltUpgradeFamily Family);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static FName GetCheckboxName(TSubclassOf<UFGBuildDescriptor> BuildDescriptor);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget")
	static void ResetCheckedBuildDescriptors();

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Widget")
	static void SetBuildDescriptorChecked(TSubclassOf<UFGBuildDescriptor> BuildDescriptor, bool bChecked);

	UFUNCTION(BlueprintPure, Category = "BeltUpgrade|Widget")
	static bool IsBuildDescriptorChecked(TSubclassOf<UFGBuildDescriptor> BuildDescriptor, bool bDefaultChecked = true);
};
