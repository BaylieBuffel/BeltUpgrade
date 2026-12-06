#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BeltUpgradeTypes.h"
#include "BeltUpgradePlanner.generated.h"

UCLASS()
class BELTUPGRADE_API UBeltUpgradePlanner : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade", meta = (WorldContext = "WorldContextObject"))
	static FBeltUpgradePlan BuildPlan(UObject* WorldContextObject, AActor* SeedActor, const FBeltUpgradeRequest& Request);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade", meta = (WorldContext = "WorldContextObject"))
	static FBeltUpgradePlan BuildPlanFromActors(UObject* WorldContextObject, const TArray<AActor*>& Actors, const FBeltUpgradeRequest& Request);

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade", meta = (WorldContext = "WorldContextObject"))
	static FBeltUpgradePlan BuildPlanFromProductionInfo(UObject* WorldContextObject, const FBeltUpgradeProductionInfoSet& ProductionInfo, const FBeltUpgradeRequest& Request);
};
