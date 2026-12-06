#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "BeltUpgradeContent.generated.h"

UCLASS()
class BELTUPGRADE_API UBeltUpgradeToolRecipe : public UFGRecipe
{
	GENERATED_BODY()

public:
	UBeltUpgradeToolRecipe();
};

UCLASS()
class BELTUPGRADE_API UBeltUpgradeToolUnlock : public UFGUnlockRecipe
{
	GENERATED_BODY()

public:
	UBeltUpgradeToolUnlock();
};

UCLASS()
class BELTUPGRADE_API UBeltUpgradeToolSchematic : public UFGSchematic
{
	GENERATED_BODY()

public:
	UBeltUpgradeToolSchematic();
};
