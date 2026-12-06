#include "BeltUpgradeWidgetPopupHelper.h"

#include "BeltUpgradeEquipment.h"
#include "BeltUpgradeSelectionLibrary.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "Buildables/FGBuildableConveyorLift.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildablePipelinePump.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGBuildableWire.h"
#include "FGPowerConnectionComponent.h"
#include "FGRecipeManager.h"
#include "Resources/FGBuildDescriptor.h"
#include "Resources/FGBuildingDescriptor.h"

#define LOCTEXT_NAMESPACE "BeltUpgradeWidgetPopupHelper"

namespace
{
TMap<UClass*, bool> GCheckedBuildDescriptors;

FName MakeOptionName(int32 Index)
{
	return FName(*LexToString(Index));
}

float GetPipelineFlowLimitFallbackFromText(const FString& Text)
{
	if (Text.Contains(TEXT("Mk.2"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("Mk 2"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("MK2"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("Mk2"), ESearchCase::IgnoreCase))
	{
		return 600.0f;
	}

	if (Text.Contains(TEXT("Mk.1"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("Mk 1"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("MK1"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("Mk1"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("Pipeline"), ESearchCase::IgnoreCase) ||
		Text.Contains(TEXT("Pipe"), ESearchCase::IgnoreCase))
	{
		return 300.0f;
	}

	return 0.0f;
}

FText MakeRecipeOptionLabel(TSubclassOf<UFGRecipe> Recipe, float Amount, EBeltUpgradeFamily Family)
{
	FText RecipeName = UFGRecipe::GetRecipeName(Recipe);
	if (RecipeName.IsEmpty())
	{
		RecipeName = FText::FromString(GetNameSafe(Recipe.Get()));
	}

	const FText AmountLabel = UBeltUpgradeWidgetPopupHelper::MakeAmountLabel(Amount, Family);
	return Amount > 0.0f
		? FText::Format(LOCTEXT("RecipeOptionWithAmount", "{0} ({1})"), RecipeName, AmountLabel)
		: RecipeName;
}

float GetPipelineFlowLimitFallbackPerMinute(TSubclassOf<AFGBuildable> BuildableClass)
{
	const FString ClassPath = GetPathNameSafe(BuildableClass.Get());
	return GetPipelineFlowLimitFallbackFromText(ClassPath);
}

bool TryMakeComboBoxItem(TSubclassOf<UFGRecipe> Recipe, int32 Index, FBeltUpgradeComboBoxItem& OutItem)
{
	if (!Recipe)
	{
		return false;
	}

	const TArray<FItemAmount> Products = UFGRecipe::GetProducts(Recipe);
	if (Products.Num() == 0 || !Products[0].ItemClass || !Products[0].ItemClass->IsChildOf(UFGBuildingDescriptor::StaticClass()))
	{
		return false;
	}

	const TSubclassOf<UFGBuildingDescriptor> BuildingDescriptor(Products[0].ItemClass.Get());
	const TSubclassOf<UFGBuildDescriptor> BuildDescriptor(Products[0].ItemClass.Get());
	const TSubclassOf<AFGBuildable> BuildableClass = UFGBuildingDescriptor::GetBuildableClass(BuildingDescriptor);
	const EBeltUpgradeFamily Family = UBeltUpgradeWidgetPopupHelper::ClassifyBuildableClass(BuildableClass);
	if (Family == EBeltUpgradeFamily::Unknown)
	{
		return false;
	}

	float Amount = UBeltUpgradeWidgetPopupHelper::GetBuildableSortValue(BuildableClass);
	if (Family == EBeltUpgradeFamily::Pipeline)
	{
		const FString PipelineIdentity = FString::Printf(TEXT("%s %s %s"),
			*GetPathNameSafe(BuildableClass.Get()),
			*UFGRecipe::GetRecipeName(Recipe).ToString(),
			*UFGItemDescriptor::GetItemName(BuildingDescriptor).ToString());
		const float NamedFlowPerMinute = GetPipelineFlowLimitFallbackFromText(PipelineIdentity);
		if (NamedFlowPerMinute > 0.0f)
		{
			Amount = NamedFlowPerMinute;
		}
	}
	OutItem.Recipe = Recipe;
	OutItem.BuildDescriptor = BuildDescriptor;
	OutItem.BuildableClass = BuildableClass;
	OutItem.Family = Family;
	OutItem.Amount = Amount;
	OutItem.Label = MakeRecipeOptionLabel(Recipe, Amount, Family);
	OutItem.OptionName = MakeOptionName(Index);
	return true;
}

void SortAndRenumber(TArray<FBeltUpgradeComboBoxItem>& Items)
{
	Items.Sort([](const FBeltUpgradeComboBoxItem& Left, const FBeltUpgradeComboBoxItem& Right)
	{
		if (!FMath::IsNearlyEqual(Left.Amount, Right.Amount))
		{
			return Left.Amount < Right.Amount;
		}
		return Left.Label.ToString() < Right.Label.ToString();
	});

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		Items[Index].OptionName = MakeOptionName(Index);
	}
}

void AppendRecipeOptions(UObject* WorldContextObject, EBeltUpgradeFamily Family, TArray<FBeltUpgradeComboBoxItem>& OutItems)
{
	OutItems.Reset();

	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World)
	{
		UE_LOG(LogBeltUpgrade, Warning, TEXT("GetAvailableRecipesForFamily: Failed to get world from context object"));
		return;
	}

	AFGRecipeManager* RecipeManager = AFGRecipeManager::Get(World);
	if (!RecipeManager)
	{
		UE_LOG(LogBeltUpgrade, Warning, TEXT("GetAvailableRecipesForFamily: Failed to get recipe manager from world"));
		return;
	}

	if (Family == EBeltUpgradeFamily::Unknown)
	{
		return;
	}

	TArray<TSubclassOf<UFGRecipe>> AvailableRecipes;
	RecipeManager->GetAllAvailableRecipes(AvailableRecipes);

	TSet<UClass*> SeenRecipeClasses;
	int32 SourceIndex = 0;
	for (const TSubclassOf<UFGRecipe>& Recipe : AvailableRecipes)
	{
		if (!Recipe || SeenRecipeClasses.Contains(Recipe.Get()))
		{
			continue;
		}
		SeenRecipeClasses.Add(Recipe.Get());

		FBeltUpgradeComboBoxItem Item;
		if (TryMakeComboBoxItem(Recipe, SourceIndex++, Item) && Item.Family == Family)
		{
			OutItems.Add(Item);
		}
	}

	SortAndRenumber(OutItems);
}
}

TArray<FBeltUpgradeComboBoxItem> UBeltUpgradeWidgetPopupHelper::GetRecipeOptionsByFamily(UObject* WorldContextObject, EBeltUpgradeFamily Family)
{
	TArray<FBeltUpgradeComboBoxItem> Items;
	AppendRecipeOptions(WorldContextObject, Family, Items);
	return Items;
}

void UBeltUpgradeWidgetPopupHelper::GetConveyorsBySpeed(UObject* WorldContextObject, TArray<FBeltUpgradeComboBoxItem>& BeltBySpeed, TArray<FBeltUpgradeComboBoxItem>& LiftBySpeed, TArray<FBeltUpgradeComboBoxItem>& StorageByCapacity)
{
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::ConveyorBelt, BeltBySpeed);
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::ConveyorLift, LiftBySpeed);
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::Storage, StorageByCapacity);
}

void UBeltUpgradeWidgetPopupHelper::GetPipesBySpeed(UObject* WorldContextObject, TArray<FBeltUpgradeComboBoxItem>& PipeByFlowLimit, TArray<FBeltUpgradeComboBoxItem>& PumpByHeadLift)
{
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::Pipeline, PipeByFlowLimit);
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::PipelinePump, PumpByHeadLift);
}

void UBeltUpgradeWidgetPopupHelper::GetPowerPolesByConnections(UObject* WorldContextObject, TArray<FBeltUpgradeComboBoxItem>& WireTypes, TArray<FBeltUpgradeComboBoxItem>& PowerPoleByConnection, TArray<FBeltUpgradeComboBoxItem>& PowerPoleWallByConnection, TArray<FBeltUpgradeComboBoxItem>& PowerPoleWallDoubleByConnection, TArray<FBeltUpgradeComboBoxItem>& PowerTowerByConnection)
{
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::Wire, WireTypes);
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::PowerPole, PowerPoleByConnection);
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::PowerPoleWall, PowerPoleWallByConnection);
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::PowerPoleWallDouble, PowerPoleWallDoubleByConnection);
	AppendRecipeOptions(WorldContextObject, EBeltUpgradeFamily::PowerTower, PowerTowerByConnection);
}

FBeltUpgradeProductionInfoSet UBeltUpgradeWidgetPopupHelper::CollectConveyorProductionInfo(ABeltUpgradeEquipment* Equipment, AFGBuildable* TargetBuildable, bool bIncludeBelts, bool bIncludeLifts, bool bIncludeStorages, bool bCrossAttachmentsAndStorages, EBeltUpgradeProductionInfoIntent Intent)
{
	FBeltUpgradeCollectionOptions Options;
	Options.bIncludeBelts = bIncludeBelts;
	Options.bIncludeLifts = bIncludeLifts;
	Options.bIncludeStorages = bIncludeStorages;
	Options.bCrossAttachments = bCrossAttachmentsAndStorages;
	Options.MaxVisited = 2000;

	FBeltUpgradeProductionInfoSet ProductionInfo = UBeltUpgradeSelectionLibrary::CollectProductionInfoFromSeed(TargetBuildable, Options);
	if (Equipment)
	{
		Equipment->SetProductionInfos(ProductionInfo, Intent);
	}
	return ProductionInfo;
}

FBeltUpgradeProductionInfoSet UBeltUpgradeWidgetPopupHelper::CollectPipelineProductionInfo(ABeltUpgradeEquipment* Equipment, AFGBuildable* TargetBuildable, bool bIncludePipelines, bool bIncludePumps, bool bCrossAttachmentsAndStorages, EBeltUpgradeProductionInfoIntent Intent)
{
	FBeltUpgradeCollectionOptions Options;
	Options.bIncludePipelines = bIncludePipelines;
	Options.bIncludePipelinePumps = bIncludePumps;
	Options.bCrossAttachments = bCrossAttachmentsAndStorages;

	FBeltUpgradeProductionInfoSet ProductionInfo = UBeltUpgradeSelectionLibrary::CollectProductionInfoFromSeed(TargetBuildable, Options);
	if (Equipment)
	{
		Equipment->SetProductionInfos(ProductionInfo, Intent);
	}
	return ProductionInfo;
}

FBeltUpgradeProductionInfoSet UBeltUpgradeWidgetPopupHelper::CollectPowerPoleProductionInfo(ABeltUpgradeEquipment* Equipment, AFGBuildable* TargetBuildable, bool bIncludeWires, bool bIncludePowerPoles, bool bIncludePowerPoleWalls, bool bIncludePowerPoleWallDoubles, bool bIncludePowerTowers, bool bCrossAttachmentsAndStorages, EBeltUpgradeProductionInfoIntent Intent)
{
	FBeltUpgradeCollectionOptions Options;
	Options.bIncludeWires = bIncludeWires;
	Options.bIncludePowerPoles = bIncludePowerPoles;
	Options.bIncludePowerPoleWalls = bIncludePowerPoleWalls;
	Options.bIncludePowerPoleWallDoubles = bIncludePowerPoleWallDoubles;
	Options.bIncludePowerTowers = bIncludePowerTowers;
	Options.bCrossAttachments = bCrossAttachmentsAndStorages;

	FBeltUpgradeProductionInfoSet ProductionInfo = UBeltUpgradeSelectionLibrary::CollectProductionInfoFromSeed(TargetBuildable, Options);
	if (Equipment)
	{
		Equipment->SetProductionInfos(ProductionInfo, Intent);
	}
	return ProductionInfo;
}

FBeltUpgradeComboBoxItem UBeltUpgradeWidgetPopupHelper::GetSelectedComboBoxItem(FName OptionName, const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems)
{
	int32 Index = -1;
	if (OptionName.ToString().IsNumeric())
	{
		LexFromString(Index, *OptionName.ToString());
	}

	// Ensure Index is non-negative and within array bounds
	if (Index >= 0 && ComboBoxItems.IsValidIndex(Index))
	{
		return ComboBoxItems[Index];
	}
	
	return FBeltUpgradeComboBoxItem();
}

TSubclassOf<UFGRecipe> UBeltUpgradeWidgetPopupHelper::GetSelectedRecipe(FName OptionName, const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems)
{
	return GetSelectedComboBoxItem(OptionName, ComboBoxItems).Recipe;
}

TSubclassOf<UFGBuildDescriptor> UBeltUpgradeWidgetPopupHelper::GetSelectedBuildDescriptor(FName OptionName, const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems)
{
	return GetSelectedComboBoxItem(OptionName, ComboBoxItems).BuildDescriptor;
}

FName UBeltUpgradeWidgetPopupHelper::GetDefaultSelectedOptionName(const TArray<FBeltUpgradeComboBoxItem>& ComboBoxItems, AFGBuildable* TargetBuildable, bool bPreferCurrentType)
{
	if (ComboBoxItems.Num() == 0)
	{
		return NAME_None;
	}

	if (bPreferCurrentType && IsValid(TargetBuildable))
	{
		const UClass* CurrentClass = TargetBuildable->GetClass();
		const FBeltUpgradeComboBoxItem* CurrentItem = ComboBoxItems.FindByPredicate([CurrentClass](const FBeltUpgradeComboBoxItem& Item)
		{
			return CurrentClass && Item.BuildableClass.Get() == CurrentClass;
		});
		if (CurrentItem)
		{
			return CurrentItem->OptionName;
		}
	}

	return ComboBoxItems[0].OptionName;
}

EBeltUpgradeFamily UBeltUpgradeWidgetPopupHelper::ClassifyBuildable(AFGBuildable* Buildable)
{
	return IsValid(Buildable) ? ClassifyBuildableClass(Buildable->GetClass()) : EBeltUpgradeFamily::Unknown;
}

EBeltUpgradeFamily UBeltUpgradeWidgetPopupHelper::ClassifyBuildableClass(TSubclassOf<AFGBuildable> BuildableClass)
{
	if (!BuildableClass)
	{
		return EBeltUpgradeFamily::Unknown;
	}
	if (BuildableClass->IsChildOf(AFGBuildableConveyorBelt::StaticClass()))
	{
		return EBeltUpgradeFamily::ConveyorBelt;
	}
	if (BuildableClass->IsChildOf(AFGBuildableConveyorLift::StaticClass()))
	{
		return EBeltUpgradeFamily::ConveyorLift;
	}
	if (BuildableClass->IsChildOf(AFGBuildableStorage::StaticClass()))
	{
		return EBeltUpgradeFamily::Storage;
	}
	if (BuildableClass->IsChildOf(AFGBuildablePipeline::StaticClass()))
	{
		return EBeltUpgradeFamily::Pipeline;
	}
	if (BuildableClass->IsChildOf(AFGBuildablePipelinePump::StaticClass()))
	{
		const AFGBuildablePipelinePump* PumpDefault = BuildableClass->GetDefaultObject<AFGBuildablePipelinePump>();
		return PumpDefault && PumpDefault->GetDesignHeadLift() > 0.0f ? EBeltUpgradeFamily::PipelinePump : EBeltUpgradeFamily::Unknown;
	}
	if (BuildableClass->IsChildOf(AFGBuildableWire::StaticClass()))
	{
		return EBeltUpgradeFamily::Wire;
	}
	if (BuildableClass->IsChildOf(AFGBuildablePowerPole::StaticClass()))
	{
		const AFGBuildablePowerPole* PowerPole = BuildableClass->GetDefaultObject<AFGBuildablePowerPole>();
		if (!PowerPole)
		{
			return EBeltUpgradeFamily::Unknown;
		}

		switch (PowerPole->GetPowerPoleType())
		{
		case EPowerPoleType::PPT_POLE:
			return EBeltUpgradeFamily::PowerPole;
		case EPowerPoleType::PPT_WALL:
			return EBeltUpgradeFamily::PowerPoleWall;
		case EPowerPoleType::PPT_WALL_DOUBLE:
			return EBeltUpgradeFamily::PowerPoleWallDouble;
		case EPowerPoleType::PPT_TOWER:
			return EBeltUpgradeFamily::PowerTower;
		default:
			return EBeltUpgradeFamily::Unknown;
		}
	}
	return EBeltUpgradeFamily::Unknown;
}

float UBeltUpgradeWidgetPopupHelper::GetBuildableSortValue(TSubclassOf<AFGBuildable> BuildableClass)
{
	if (!BuildableClass)
	{
		return 0.0f;
	}

	if (BuildableClass->IsChildOf(AFGBuildableConveyorBase::StaticClass()))
	{
		const AFGBuildableConveyorBase* ConveyorDefault = BuildableClass->GetDefaultObject<AFGBuildableConveyorBase>();
		return ConveyorDefault ? ConveyorDefault->GetSpeed() / 2.0f : 0.0f;
	}

	if (BuildableClass->IsChildOf(AFGBuildablePipeline::StaticClass()))
	{
		const AFGBuildablePipeline* PipelineDefault = BuildableClass->GetDefaultObject<AFGBuildablePipeline>();
		const float FlowPerMinute = PipelineDefault ? PipelineDefault->GetFlowLimit() * 60.0f : 0.0f;
		return FlowPerMinute > 0.0f ? FlowPerMinute : GetPipelineFlowLimitFallbackPerMinute(BuildableClass);
	}

	if (BuildableClass->IsChildOf(AFGBuildablePipelinePump::StaticClass()))
	{
		const AFGBuildablePipelinePump* PumpDefault = BuildableClass->GetDefaultObject<AFGBuildablePipelinePump>();
		return PumpDefault ? PumpDefault->GetDesignHeadLift() : 0.0f;
	}

	if (BuildableClass->IsChildOf(AFGBuildableStorage::StaticClass()))
	{
		const AFGBuildableStorage* StorageDefault = BuildableClass->GetDefaultObject<AFGBuildableStorage>();
		return StorageDefault ? static_cast<float>(StorageDefault->mInventorySizeX * StorageDefault->mInventorySizeY) : 0.0f;
	}

	if (BuildableClass->IsChildOf(AFGBuildablePowerPole::StaticClass()))
	{
		const AFGBuildablePowerPole* PowerPoleDefault = BuildableClass->GetDefaultObject<AFGBuildablePowerPole>();
		if (PowerPoleDefault && PowerPoleDefault->GetPowerConnections().Num() > 0 && PowerPoleDefault->GetPowerConnection(0))
		{
			return PowerPoleDefault->GetPowerConnection(0)->GetMaxNumConnections();
		}
	}

	if (BuildableClass->IsChildOf(AFGBuildableWire::StaticClass()))
	{
		const AFGBuildableWire* WireDefault = BuildableClass->GetDefaultObject<AFGBuildableWire>();
		return WireDefault ? WireDefault->mMaxLength / 100.0f : 0.0f;
	}

	return 0.0f;
}

FText UBeltUpgradeWidgetPopupHelper::MakeFamilyLabel(EBeltUpgradeFamily Family)
{
	switch (Family)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
		return LOCTEXT("FamilyBelt", "Conveyor Belt");
	case EBeltUpgradeFamily::ConveyorLift:
		return LOCTEXT("FamilyLift", "Conveyor Lift");
	case EBeltUpgradeFamily::Storage:
		return LOCTEXT("FamilyStorage", "Storage Container");
	case EBeltUpgradeFamily::Pipeline:
		return LOCTEXT("FamilyPipe", "Pipeline");
	case EBeltUpgradeFamily::PipelinePump:
		return LOCTEXT("FamilyPump", "Pipeline Pump");
	case EBeltUpgradeFamily::Wire:
		return LOCTEXT("FamilyWire", "Wire");
	case EBeltUpgradeFamily::PowerPole:
		return LOCTEXT("FamilyPowerPole", "Power Pole");
	case EBeltUpgradeFamily::PowerPoleWall:
		return LOCTEXT("FamilyPowerPoleWall", "Power Pole Wall");
	case EBeltUpgradeFamily::PowerPoleWallDouble:
		return LOCTEXT("FamilyPowerPoleWallDouble", "Power Pole Wall Double");
	case EBeltUpgradeFamily::PowerTower:
		return LOCTEXT("FamilyPowerTower", "Power Tower");
	case EBeltUpgradeFamily::Unknown:
	default:
		return LOCTEXT("FamilyUnknown", "Unsupported target");
	}
}

FText UBeltUpgradeWidgetPopupHelper::MakeAmountLabel(float Amount, EBeltUpgradeFamily Family)
{
	if (Amount <= 0.0f)
	{
		return LOCTEXT("UnknownAmountLabel", "Unknown");
	}

	FNumberFormattingOptions WholeNumber;
	WholeNumber.MinimumFractionalDigits = 0;
	WholeNumber.MaximumFractionalDigits = 0;

	switch (Family)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
	case EBeltUpgradeFamily::ConveyorLift:
		return FText::Format(LOCTEXT("RateLabel", "{0} /min"), FText::AsNumber(Amount, &WholeNumber));
	case EBeltUpgradeFamily::Pipeline:
		return FText::Format(LOCTEXT("PipelineFlowRateLabel", "{0} m3/min"), FText::AsNumber(Amount, &WholeNumber));
	case EBeltUpgradeFamily::Storage:
		return FText::Format(LOCTEXT("SlotLabel", "{0} slots"), FText::AsNumber(Amount, &WholeNumber));
	case EBeltUpgradeFamily::PipelinePump:
		return FText::Format(LOCTEXT("HeadLiftLabel", "{0} m"), FText::AsNumber(Amount, &WholeNumber));
	case EBeltUpgradeFamily::PowerPole:
	case EBeltUpgradeFamily::PowerPoleWall:
	case EBeltUpgradeFamily::PowerPoleWallDouble:
	case EBeltUpgradeFamily::PowerTower:
		return FText::Format(LOCTEXT("ConnectionLabel", "{0} connections"), FText::AsNumber(Amount, &WholeNumber));
	case EBeltUpgradeFamily::Wire:
		return FText::Format(LOCTEXT("WireMaxLengthLabel", "{0} m max"), FText::AsNumber(Amount, &WholeNumber));
	case EBeltUpgradeFamily::Unknown:
	default:
		return FText::AsNumber(Amount, &WholeNumber);
	}
}

FName UBeltUpgradeWidgetPopupHelper::GetCheckboxName(TSubclassOf<UFGBuildDescriptor> BuildDescriptor)
{
	return BuildDescriptor
		? FName(*(TEXT("check") + BuildDescriptor->GetName()))
		: NAME_None;
}

void UBeltUpgradeWidgetPopupHelper::ResetCheckedBuildDescriptors()
{
	GCheckedBuildDescriptors.Reset();
}

void UBeltUpgradeWidgetPopupHelper::SetBuildDescriptorChecked(TSubclassOf<UFGBuildDescriptor> BuildDescriptor, bool bChecked)
{
	if (BuildDescriptor)
	{
		GCheckedBuildDescriptors.FindOrAdd(BuildDescriptor.Get()) = bChecked;
	}
}

bool UBeltUpgradeWidgetPopupHelper::IsBuildDescriptorChecked(TSubclassOf<UFGBuildDescriptor> BuildDescriptor, bool bDefaultChecked)
{
	if (!BuildDescriptor)
	{
		return bDefaultChecked;
	}

	if (const bool* Checked = GCheckedBuildDescriptors.Find(BuildDescriptor.Get()))
	{
		return *Checked;
	}
	return bDefaultChecked;
}

#undef LOCTEXT_NAMESPACE
