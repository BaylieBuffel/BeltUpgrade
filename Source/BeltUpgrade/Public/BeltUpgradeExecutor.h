#pragma once

#include "CoreMinimal.h"
#include "FGCharacterPlayer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BeltUpgradeTypes.h"
#include "BeltUpgradeExecutor.generated.h"

class AFGBuildableConveyorBase;
class AFGConveyorChainActor;

UCLASS()
class BELTUPGRADE_API UBeltUpgradeExecutor : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade", meta = (WorldContext = "WorldContextObject"))
	static FBeltUpgradeCommitReport CommitPlan(UObject* WorldContextObject, AFGCharacterPlayer* Player, UPARAM(ref) FBeltUpgradePlan& Plan, const FBeltUpgradeCommitOptions& Options);

	static int32 SanitizeConveyorChainActorForPostLoad(AFGConveyorChainActor* ChainActor, const TCHAR* Context, bool& bOutShouldSkipVanillaPostLoad);

private:
	static bool CommitWithHologramPath(AFGCharacterPlayer* Player, FBeltUpgradePreviewRow& Row, const FBeltUpgradeCommitOptions& Options, FText& OutFailure);
	static bool CommitWithManualSpawnPath(AFGCharacterPlayer* Player, FBeltUpgradePreviewRow& Row, FText& OutFailure);
	static bool ConveyorSegmentBelongsToDifferentValidChain(const AFGConveyorChainActor* ExpectedChainActor, AFGBuildableConveyorBase* Conveyor);
	static bool ConveyorChainNeedsStructuralRescue(AFGConveyorChainActor* ChainActor);
	static int32 SanitizeConveyorChainActor(AFGConveyorChainActor* ChainActor, const TCHAR* Context);
};
