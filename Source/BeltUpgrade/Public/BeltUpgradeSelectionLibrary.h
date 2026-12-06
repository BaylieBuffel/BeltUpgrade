#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BeltUpgradeTypes.h"
#include "BeltUpgradeSelectionLibrary.generated.h"

UCLASS()
class BELTUPGRADE_API UBeltUpgradeSelectionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Collection")
	static FBeltUpgradeProductionInfoSet CollectProductionInfoFromSeed(AActor* SeedActor, const FBeltUpgradeCollectionOptions& Options);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade|Collection")
	static TArray<AActor*> FlattenProductionInfo(const FBeltUpgradeProductionInfoSet& ProductionInfo);

	/**
	 * Vanilla build-cost/refund multiplier for an in-place upgrade. For conveyor
	 * belts this is the length in whole build-cost units.
	 *
	 * GetDismantleRefundReturnsMultiplier is protected on AFGBuildable, so all
	 * callers go through this access-transformer-enabled library function.
	 */
	static int32 GetBuildableCostMultiplier(const AFGBuildable* Buildable);
};
