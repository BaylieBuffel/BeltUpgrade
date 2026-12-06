#pragma once

#include "CoreMinimal.h"
#include "BeltUpgradeTypes.h"

class IBeltUpgradeAdapter
{
public:
	virtual ~IBeltUpgradeAdapter() = default;

	virtual EBeltUpgradeFamily GetFamily() const = 0;
	virtual bool CanClassify(const AActor* Actor) const = 0;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const = 0;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const = 0;

	/** Whether the connected-scope walk should expand out of this actor. */
	virtual bool ShouldTraverseThrough(const AActor* Actor) const
	{
		return CanClassify(Actor);
	}
};
