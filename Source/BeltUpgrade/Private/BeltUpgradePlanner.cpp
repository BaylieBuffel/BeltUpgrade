#include "BeltUpgradePlanner.h"

#include "Adapters/BeltUpgradeLogisticsAdapters.h"
#include "Buildables/FGBuildableConveyorAttachment.h"
#include "Misc/DateTime.h"

#define LOCTEXT_NAMESPACE "BeltUpgradePlanner"

namespace
{
int32 NormalizeMaxOperations(const FBeltUpgradeRequest& Request)
{
	return FMath::Clamp(Request.MaxOperations, 1, 10000);
}

void AddPlannerCost(TArray<FItemAmount>& Accumulator, const TArray<FItemAmount>& Cost)
{
	for (const FItemAmount& ItemAmount : Cost)
	{
		if (!ItemAmount.ItemClass || ItemAmount.Amount <= 0)
		{
			continue;
		}

		if (FItemAmount* Existing = Accumulator.FindByPredicate([&ItemAmount](const FItemAmount& Candidate)
		{
			return Candidate.ItemClass == ItemAmount.ItemClass;
		}))
		{
			Existing->Amount += ItemAmount.Amount;
		}
		else
		{
			Accumulator.Add(ItemAmount);
		}
	}
}

void RecountPlannerPlan(FBeltUpgradePlan& Plan)
{
	Plan.EligibleCount = 0;
	Plan.SkippedCount = 0;
	Plan.FailedCount = 0;
	Plan.CommittedCount = 0;
	Plan.bCostIsFinal = Plan.Request.CostPolicy == EBeltUpgradeCostPolicy::FreeLocalDev;
	Plan.TotalEstimatedGrossCost.Reset();

	for (const FBeltUpgradePreviewRow& Row : Plan.Rows)
	{
		switch (Row.Status)
		{
		case EBeltUpgradeRowStatus::Eligible:
			Plan.EligibleCount += 1;
			AddPlannerCost(Plan.TotalEstimatedGrossCost, Row.EstimatedGrossCost);
			break;
		case EBeltUpgradeRowStatus::Skipped:
			Plan.SkippedCount += 1;
			break;
		case EBeltUpgradeRowStatus::Failed:
			Plan.FailedCount += 1;
			break;
		case EBeltUpgradeRowStatus::Committed:
			Plan.CommittedCount += 1;
			break;
		}
	}
}

FBeltUpgradePreviewRow MakePlannerSkippedRow(AActor* Actor, EBeltUpgradeFamily Family, const FText& Reason)
{
	FBeltUpgradePreviewRow Row;
	Row.Actor = Actor;
	Row.ActorName = IsValid(Actor) ? FName(*Actor->GetName()) : NAME_None;
	Row.Family = Family;
	Row.Status = EBeltUpgradeRowStatus::Skipped;
	Row.StatusText = Reason;
	return Row;
}

FBeltUpgradePlan MakeEmptyPlan(UObject* WorldContextObject, const FBeltUpgradeRequest& Request)
{
	FBeltUpgradePlan Plan;
	Plan.Request = Request;
	Plan.GeneratedAtIsoUtc = FDateTime::UtcNow().ToIso8601();
	Plan.bCostIsFinal = false;

	if (!WorldContextObject)
	{
		Plan.Warnings.Add(LOCTEXT("NoWorldContext", "No world context was provided."));
	}

	return Plan;
}

const IBeltUpgradeAdapter* SelectAdapter(AActor* SeedActor, EBeltUpgradeFamily RequestedFamily)
{
	for (const IBeltUpgradeAdapter* Adapter : GetBeltUpgradeAdapters())
	{
		if (!Adapter)
		{
			continue;
		}

		const bool bFamilyMatches = RequestedFamily == EBeltUpgradeFamily::Unknown || Adapter->GetFamily() == RequestedFamily;
		if (bFamilyMatches && Adapter->CanClassify(SeedActor))
		{
			return Adapter;
		}
	}

	return nullptr;
}

bool RequestAllowsFamily(EBeltUpgradeFamily Family, const FBeltUpgradeRequest& Request)
{
	switch (Family)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
		return Request.bAllowConveyorBelts;
	case EBeltUpgradeFamily::ConveyorLift:
		return Request.bAllowConveyorLifts;
	case EBeltUpgradeFamily::Storage:
		return Request.bAllowStorage;
	case EBeltUpgradeFamily::Pipeline:
		return Request.bAllowPipelines;
	case EBeltUpgradeFamily::PipelinePump:
		return Request.bAllowPipelinePumps;
	case EBeltUpgradeFamily::Wire:
		return Request.bAllowPower && Request.bAllowWire;
	case EBeltUpgradeFamily::PowerPole:
		return Request.bAllowPower && Request.bAllowPowerPole;
	case EBeltUpgradeFamily::PowerPoleWall:
		return Request.bAllowPower && Request.bAllowPowerPoleWall;
	case EBeltUpgradeFamily::PowerPoleWallDouble:
		return Request.bAllowPower && Request.bAllowPowerPoleWallDouble;
	case EBeltUpgradeFamily::PowerTower:
		return Request.bAllowPower && Request.bAllowPowerTower;
	case EBeltUpgradeFamily::Unknown:
	default:
		return false;
	}
}

const IBeltUpgradeAdapter* SelectAllowedAdapter(AActor* Actor, const FBeltUpgradeRequest& Request)
{
	const IBeltUpgradeAdapter* Adapter = SelectAdapter(Actor, EBeltUpgradeFamily::Unknown);
	return Adapter && RequestAllowsFamily(Adapter->GetFamily(), Request) ? Adapter : nullptr;
}

FBeltUpgradePreviewRow BuildPlannerRowForActor(AActor* Actor, const FBeltUpgradeRequest& Request)
{
	const IBeltUpgradeAdapter* Adapter = SelectAdapter(Actor, EBeltUpgradeFamily::Unknown);
	if (!Adapter)
	{
		return MakePlannerSkippedRow(Actor, EBeltUpgradeFamily::Unknown, LOCTEXT("UnsupportedActorInList", "Actor is not a supported conveyor belt."));
	}

	if (!RequestAllowsFamily(Adapter->GetFamily(), Request))
	{
		return MakePlannerSkippedRow(Actor, Adapter->GetFamily(), LOCTEXT("FamilyNotRequested", "This buildable family is not enabled for this request."));
	}

	return Adapter->BuildPreviewRow(Actor, Request);
}

TArray<AActor*> CollectActors(AActor* SeedActor, const IBeltUpgradeAdapter& Adapter, const FBeltUpgradeRequest& Request, TArray<FText>& Warnings)
{
	TArray<AActor*> Result;
	if (!IsValid(SeedActor))
	{
		UE_LOG(LogBeltUpgrade, Warning, TEXT("CollectActors: SeedActor is invalid"));
		return Result;
	}

	Result.Add(SeedActor);

	if (Request.Scope == EBeltUpgradeScope::Single)
	{
		return Result;
	}

	if (Request.Scope == EBeltUpgradeScope::Radius)
	{
		Warnings.Add(LOCTEXT("RadiusScopeNotImplemented", "Radius scope is not implemented yet; planning only the seed actor."));
		return Result;
	}

	if (!Request.bAllowConnectedScope)
	{
		Warnings.Add(LOCTEXT("ConnectedScopeDisabled", "Connected scope was requested but disabled; planning only the seed actor."));
		return Result;
	}

	const int32 MaxOperations = NormalizeMaxOperations(Request);
	const int32 MaxVisitedActors = FMath::Max(MaxOperations * 8, MaxOperations + 64);
	TSet<AActor*> Visited;
	TArray<AActor*> Queue;
	Visited.Add(SeedActor);
	Queue.Add(SeedActor);

	for (int32 QueueIndex = 0; QueueIndex < Queue.Num() && Result.Num() < MaxOperations && Visited.Num() < MaxVisitedActors; ++QueueIndex)
	{
		AActor* Current = Queue[QueueIndex];
		if (!IsValid(Current))
		{
			UE_LOG(LogBeltUpgrade, Warning, TEXT("CollectActors: Current actor in queue is invalid"));
			continue;
		}

		// Stop at machines and other non-belt actors. Belt runs may only pass
		// through splitters and mergers, and only when the request allows it.
		if (Current != SeedActor && !Adapter.ShouldTraverseThrough(Current))
		{
			continue;
		}

		if (Current != SeedActor &&
			!Request.bCrossConveyorAttachments &&
			Current->IsA<AFGBuildableConveyorAttachment>())
		{
			continue;
		}

		TArray<AActor*> Neighbors;
		Adapter.AppendConnectedActors(Current, Neighbors);

		for (AActor* Neighbor : Neighbors)
		{
			if (!IsValid(Neighbor) || Visited.Contains(Neighbor))
			{
				continue;
			}

			Visited.Add(Neighbor);
			Queue.Add(Neighbor);
			if (SelectAllowedAdapter(Neighbor, Request))
			{
				Result.Add(Neighbor);

				if (Result.Num() >= MaxOperations)
				{
					Warnings.Add(LOCTEXT("ScopeCapped", "Connected scope reached MaxOperations and was capped."));
					break;
				}
			}
		}
	}

	if (Visited.Num() >= MaxVisitedActors && Result.Num() < MaxOperations)
	{
		Warnings.Add(LOCTEXT("TraversalCapped", "Connected scope reached its traversal guard before all connected actors were inspected."));
	}

	return Result;
}
}

FBeltUpgradePlan UBeltUpgradePlanner::BuildPlan(UObject* WorldContextObject, AActor* SeedActor, const FBeltUpgradeRequest& Request)
{
	FBeltUpgradePlan Plan = MakeEmptyPlan(WorldContextObject, Request);

	if (!IsValid(SeedActor))
	{
		Plan.Warnings.Add(LOCTEXT("NoSeedActor", "No valid seed actor was provided."));
		RecountPlannerPlan(Plan);
		return Plan;
	}

	const IBeltUpgradeAdapter* Adapter = SelectAdapter(SeedActor, Request.Family);
	if (!Adapter)
	{
		Plan.Warnings.Add(LOCTEXT("NoAdapter", "Seed actor does not match a supported upgrade family."));
		RecountPlannerPlan(Plan);
		return Plan;
	}

	const TArray<AActor*> Actors = CollectActors(SeedActor, *Adapter, Request, Plan.Warnings);
	for (AActor* Actor : Actors)
	{
		Plan.Rows.Add(BuildPlannerRowForActor(Actor, Request));
	}

	if (Plan.Rows.Num() == 0)
	{
		Plan.Warnings.Add(LOCTEXT("NoRows", "No actors were collected for this plan."));
	}

	RecountPlannerPlan(Plan);
	return Plan;
}

FBeltUpgradePlan UBeltUpgradePlanner::BuildPlanFromActors(UObject* WorldContextObject, const TArray<AActor*>& Actors, const FBeltUpgradeRequest& Request)
{
	FBeltUpgradePlan Plan = MakeEmptyPlan(WorldContextObject, Request);
	const int32 MaxOperations = NormalizeMaxOperations(Request);
	TSet<AActor*> SeenActors;

	for (AActor* Actor : Actors)
	{
		if (Plan.Rows.Num() >= MaxOperations)
		{
			Plan.Warnings.Add(LOCTEXT("ActorPlanCapped", "Actor plan reached MaxOperations and was capped."));
			break;
		}

		if (!IsValid(Actor))
		{
			Plan.Rows.Add(MakePlannerSkippedRow(Actor, EBeltUpgradeFamily::Unknown, LOCTEXT("InvalidActorInList", "Actor list contains an invalid actor.")));
			continue;
		}

		if (SeenActors.Contains(Actor))
		{
			continue;
		}
		SeenActors.Add(Actor);

		FBeltUpgradePreviewRow Row = BuildPlannerRowForActor(Actor, Request);
		if (Row.Status == EBeltUpgradeRowStatus::Skipped)
		{
			Plan.Rows.Add(Row);
			continue;
		}

		Plan.Rows.Add(Row);
	}

	if (Plan.Rows.Num() == 0)
	{
		Plan.Warnings.Add(LOCTEXT("NoActorRows", "No actors were available for this plan."));
	}

	RecountPlannerPlan(Plan);
	return Plan;
}

FBeltUpgradePlan UBeltUpgradePlanner::BuildPlanFromProductionInfo(UObject* WorldContextObject, const FBeltUpgradeProductionInfoSet& ProductionInfo, const FBeltUpgradeRequest& Request)
{
	TArray<AActor*> Actors;
	for (const FBeltUpgradeProductionGroup& Group : ProductionInfo.Groups)
	{
		for (AFGBuildable* Buildable : Group.Buildables)
		{
			Actors.Add(Buildable);
		}
	}

	FBeltUpgradePlan Plan = BuildPlanFromActors(WorldContextObject, Actors, Request);
	for (const FText& Warning : ProductionInfo.Warnings)
	{
		Plan.Warnings.Add(Warning);
	}

	return Plan;
}

#undef LOCTEXT_NAMESPACE
