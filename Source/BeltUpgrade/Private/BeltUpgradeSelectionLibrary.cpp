#include "BeltUpgradeSelectionLibrary.h"

#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildableConveyorAttachment.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "Buildables/FGBuildableConveyorLift.h"
#include "Buildables/FGBuildablePipeBase.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildablePipelineAttachment.h"
#include "Buildables/FGBuildablePipelinePump.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGBuildableWire.h"
#include "FGCircuitConnectionComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "FGPowerConnectionComponent.h"

#define LOCTEXT_NAMESPACE "BeltUpgradeSelectionLibrary"

namespace
{
int32 NormalizeMaxVisited(const FBeltUpgradeCollectionOptions& Options)
{
	return FMath::Clamp(Options.MaxVisited, 1, 10000);
}

EBeltUpgradeFamily ClassifyBuildable(const AFGBuildable* Buildable)
{
	if (!IsValid(Buildable))
	{
		return EBeltUpgradeFamily::Unknown;
	}

	if (Buildable->IsA<AFGBuildableConveyorBelt>())
	{
		return EBeltUpgradeFamily::ConveyorBelt;
	}

	if (Buildable->IsA<AFGBuildableConveyorLift>())
	{
		return EBeltUpgradeFamily::ConveyorLift;
	}

	if (Buildable->IsA<AFGBuildableStorage>())
	{
		return EBeltUpgradeFamily::Storage;
	}

	if (Buildable->IsA<AFGBuildablePipeline>())
	{
		return EBeltUpgradeFamily::Pipeline;
	}

	if (const AFGBuildablePipelinePump* Pump = Cast<AFGBuildablePipelinePump>(Buildable))
	{
		return Pump->GetDesignHeadLift() > 0.0f ? EBeltUpgradeFamily::PipelinePump : EBeltUpgradeFamily::Unknown;
	}

	if (Buildable->IsA<AFGBuildableWire>())
	{
		return EBeltUpgradeFamily::Wire;
	}

	if (const AFGBuildablePowerPole* PowerPole = Cast<AFGBuildablePowerPole>(Buildable))
	{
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

bool ShouldCollectFamily(EBeltUpgradeFamily Family, const FBeltUpgradeCollectionOptions& Options)
{
	switch (Family)
	{
	case EBeltUpgradeFamily::ConveyorBelt:
		return Options.bIncludeBelts;
	case EBeltUpgradeFamily::ConveyorLift:
		return Options.bIncludeLifts;
	case EBeltUpgradeFamily::Storage:
		return Options.bIncludeStorages;
	case EBeltUpgradeFamily::Pipeline:
		return Options.bIncludePipelines;
	case EBeltUpgradeFamily::PipelinePump:
		return Options.bIncludePipelinePumps;
	case EBeltUpgradeFamily::Wire:
		return Options.bIncludeWires;
	case EBeltUpgradeFamily::PowerPole:
		return Options.bIncludePowerPoles;
	case EBeltUpgradeFamily::PowerPoleWall:
		return Options.bIncludePowerPoleWalls;
	case EBeltUpgradeFamily::PowerPoleWallDouble:
		return Options.bIncludePowerPoleWallDoubles;
	case EBeltUpgradeFamily::PowerTower:
		return Options.bIncludePowerTowers;
	case EBeltUpgradeFamily::Unknown:
	default:
		return false;
	}
}

bool IsDescriptorExcluded(TSubclassOf<UFGBuildDescriptor> Descriptor, const FBeltUpgradeCollectionOptions& Options)
{
	return Descriptor && Options.ExcludedBuildDescriptors.Contains(Descriptor);
}

FName SelectionClassNameOf(const UClass* Class)
{
	return Class ? Class->GetFName() : NAME_None;
}

void AddBuildableToGroup(FBeltUpgradeProductionInfoSet& Result, AFGBuildable* Buildable, EBeltUpgradeFamily Family)
{
	if (!IsValid(Buildable))
	{
		return;
	}

	TSubclassOf<UFGBuildDescriptor> Descriptor = Buildable->GetBuiltWithDescriptor<UFGBuildDescriptor>();
	TSubclassOf<AFGBuildable> BuildableClass = Buildable->GetClass();

	FBeltUpgradeProductionGroup* ExistingGroup = Result.Groups.FindByPredicate(
		[Family, Descriptor, BuildableClass](const FBeltUpgradeProductionGroup& Group)
		{
			return Group.Family == Family &&
				Group.BuildDescriptor == Descriptor &&
				Group.BuildableClass == BuildableClass;
		});

	if (!ExistingGroup)
	{
		FBeltUpgradeProductionGroup& NewGroup = Result.Groups.AddDefaulted_GetRef();
		NewGroup.Family = Family;
		NewGroup.BuildDescriptor = Descriptor;
		NewGroup.BuildableClass = BuildableClass;
		NewGroup.BuildableClassName = SelectionClassNameOf(BuildableClass.Get());
		ExistingGroup = &NewGroup;
	}

	ExistingGroup->Buildables.AddUnique(Buildable);
	Result.TotalBuildables += 1;
}

void AddFactoryNeighborFromConnection(UFGFactoryConnectionComponent* Connection, TArray<AFGBuildable*>& OutBuildables)
{
	if (!Connection || !Connection->IsConnected())
	{
		return;
	}

	UFGFactoryConnectionComponent* OtherConnection = Connection->GetConnection();
	if (!OtherConnection)
	{
		return;
	}

	if (AFGBuildable* OtherBuildable = OtherConnection->GetOuterBuildable())
	{
		OutBuildables.AddUnique(OtherBuildable);
	}
}

void AddPipeNeighborFromConnection(UFGPipeConnectionComponentBase* Connection, TArray<AFGBuildable*>& OutBuildables)
{
	if (!Connection || !Connection->IsConnected())
	{
		return;
	}

	UFGPipeConnectionComponentBase* OtherConnection = Connection->GetConnection();
	if (!OtherConnection)
	{
		return;
	}

	if (AFGBuildable* OtherBuildable = Cast<AFGBuildable>(OtherConnection->GetOwner()))
	{
		OutBuildables.AddUnique(OtherBuildable);
	}
}

void AppendDirectLogisticsNeighbors(AFGBuildable* Buildable, TArray<AFGBuildable*>& OutBuildables)
{
	if (AFGBuildableConveyorBase* Conveyor = Cast<AFGBuildableConveyorBase>(Buildable))
	{
		if (Conveyor->GetConnection0())
		{
			AddFactoryNeighborFromConnection(Conveyor->GetConnection0(), OutBuildables);
		}
		if (Conveyor->GetConnection1())
		{
			AddFactoryNeighborFromConnection(Conveyor->GetConnection1(), OutBuildables);
		}
	}
	else if (Buildable->IsA<AFGBuildableStorage>())
	{
		TArray<UFGFactoryConnectionComponent*> FactoryConnections;
		Buildable->GetComponents<UFGFactoryConnectionComponent>(FactoryConnections);
		for (UFGFactoryConnectionComponent* Connection : FactoryConnections)
		{
			AddFactoryNeighborFromConnection(Connection, OutBuildables);
		}
	}

	if (AFGBuildablePipeBase* Pipe = Cast<AFGBuildablePipeBase>(Buildable))
	{
		if (Pipe->GetConnection0())
		{
			AddPipeNeighborFromConnection(Pipe->GetConnection0(), OutBuildables);
		}
		if (Pipe->GetConnection1())
		{
			AddPipeNeighborFromConnection(Pipe->GetConnection1(), OutBuildables);
		}
	}
	else if (AFGBuildablePipelineAttachment* Attachment = Cast<AFGBuildablePipelineAttachment>(Buildable))
	{
		for (UFGPipeConnectionComponent* Connection : Attachment->GetPipeConnections())
		{
			AddPipeNeighborFromConnection(Connection, OutBuildables);
		}
	}

	if (const AFGBuildableWire* Wire = Cast<AFGBuildableWire>(Buildable))
	{
		for (int32 Index = 0; Index < 2; ++Index)
		{
			UFGCircuitConnectionComponent* Connection = Wire->GetConnection(Index);
			if (Connection)
			{
				if (AFGBuildable* OtherBuildable = Cast<AFGBuildable>(Connection->GetOwner()))
				{
					OutBuildables.AddUnique(OtherBuildable);
				}
			}
		}
	}
	else
	{
		TArray<UFGPowerConnectionComponent*> PowerConnections;
		Buildable->GetComponents<UFGPowerConnectionComponent>(PowerConnections);
		for (UFGPowerConnectionComponent* PowerConnection : PowerConnections)
		{
			if (!PowerConnection)
			{
				continue;
			}

			TArray<UFGCircuitConnectionComponent*> Connections;
			PowerConnection->GetConnections(Connections);
			for (UFGCircuitConnectionComponent* Connection : Connections)
			{
				if (Connection)
				{
					if (AFGBuildable* OtherBuildable = Cast<AFGBuildable>(Connection->GetOwner()))
					{
						OutBuildables.AddUnique(OtherBuildable);
					}
				}
			}

			TArray<AFGBuildableWire*> Wires;
			PowerConnection->GetWires(Wires);
			for (AFGBuildableWire* ConnectedWire : Wires)
			{
				if (IsValid(ConnectedWire))
				{
					OutBuildables.AddUnique(ConnectedWire);
				}
			}
		}
	}
}

void AppendAttachmentCrossingNeighbors(AFGBuildable* Buildable, TArray<AFGBuildable*>& OutBuildables)
{
	TArray<UFGFactoryConnectionComponent*> FactoryConnections;
	Buildable->GetComponents<UFGFactoryConnectionComponent>(FactoryConnections);
	for (UFGFactoryConnectionComponent* Connection : FactoryConnections)
	{
		AddFactoryNeighborFromConnection(Connection, OutBuildables);
	}

	TArray<UFGPipeConnectionComponentBase*> PipeConnections;
	Buildable->GetComponents<UFGPipeConnectionComponentBase>(PipeConnections);
	for (UFGPipeConnectionComponentBase* Connection : PipeConnections)
	{
		AddPipeNeighborFromConnection(Connection, OutBuildables);
	}
}

void AppendNeighbors(AFGBuildable* Buildable, const FBeltUpgradeCollectionOptions& Options, TArray<AFGBuildable*>& OutBuildables)
{
	AppendDirectLogisticsNeighbors(Buildable, OutBuildables);

	if (Options.bCrossAttachments)
	{
		AppendAttachmentCrossingNeighbors(Buildable, OutBuildables);
	}
}

void SortGroups(FBeltUpgradeProductionInfoSet& Result)
{
	Result.Groups.Sort([](const FBeltUpgradeProductionGroup& Left, const FBeltUpgradeProductionGroup& Right)
	{
		const uint8 LeftFamily = static_cast<uint8>(Left.Family);
		const uint8 RightFamily = static_cast<uint8>(Right.Family);
		if (LeftFamily != RightFamily)
		{
			return LeftFamily < RightFamily;
		}

		return Left.BuildableClassName.ToString() < Right.BuildableClassName.ToString();
	});
}
}

FBeltUpgradeProductionInfoSet UBeltUpgradeSelectionLibrary::CollectProductionInfoFromSeed(AActor* SeedActor, const FBeltUpgradeCollectionOptions& Options)
{
	FBeltUpgradeProductionInfoSet Result;
	AFGBuildable* SeedBuildable = Cast<AFGBuildable>(SeedActor);
	if (!IsValid(SeedBuildable))
	{
		Result.Warnings.Add(LOCTEXT("NoSeedBuildable", "No valid buildable seed was provided."));
		return Result;
	}

	const int32 MaxVisited = NormalizeMaxVisited(Options);
	const bool bBeltsOnly =
		Options.bIncludeBelts &&
		!Options.bIncludeLifts &&
		!Options.bIncludeStorages &&
		!Options.bIncludePipelines &&
		!Options.bIncludePipelinePumps &&
		!Options.bIncludeWires &&
		!Options.bIncludePowerPoles &&
		!Options.bIncludePowerPoleWalls &&
		!Options.bIncludePowerPoleWallDoubles &&
		!Options.bIncludePowerTowers;

	TSet<AFGBuildable*> Visited;
	TArray<AFGBuildable*> Queue;
	Visited.Add(SeedBuildable);
	Queue.Add(SeedBuildable);

	for (int32 QueueIndex = 0; QueueIndex < Queue.Num() && Result.VisitedBuildables < MaxVisited; ++QueueIndex)
	{
		AFGBuildable* Current = Queue[QueueIndex];
		if (!IsValid(Current))
		{
			continue;
		}

		// For the belts-only popup, never collect or walk through machines,
		// storage, or lifts. Belts and splitters/mergers are the only path that
		// continues a run, matching the actual planner.
		if (bBeltsOnly && Current != SeedBuildable &&
			!Current->IsA<AFGBuildableConveyorBelt>() &&
			!Current->IsA<AFGBuildableConveyorAttachment>())
		{
			continue;
		}

		Result.VisitedBuildables += 1;

		const EBeltUpgradeFamily Family = ClassifyBuildable(Current);
		const TSubclassOf<UFGBuildDescriptor> Descriptor = Current->GetBuiltWithDescriptor<UFGBuildDescriptor>();
		if (ShouldCollectFamily(Family, Options) && !IsDescriptorExcluded(Descriptor, Options))
		{
			AddBuildableToGroup(Result, Current, Family);
		}

		TArray<AFGBuildable*> Neighbors;
		AppendNeighbors(Current, Options, Neighbors);
		for (AFGBuildable* Neighbor : Neighbors)
		{
			if (!IsValid(Neighbor) || Visited.Contains(Neighbor))
			{
				continue;
			}

			Visited.Add(Neighbor);
			Queue.Add(Neighbor);
		}
	}

	if (Queue.Num() > Result.VisitedBuildables)
	{
		Result.Warnings.Add(LOCTEXT("CollectionCapped", "Connected collection reached MaxVisited and was capped."));
	}

	if (Result.Groups.Num() == 0)
	{
		Result.Warnings.Add(LOCTEXT("NoGroups", "No supported conveyor belts were collected from the seed."));
	}

	SortGroups(Result);
	return Result;
}

TArray<AActor*> UBeltUpgradeSelectionLibrary::FlattenProductionInfo(const FBeltUpgradeProductionInfoSet& ProductionInfo)
{
	TArray<AActor*> Actors;
	for (const FBeltUpgradeProductionGroup& Group : ProductionInfo.Groups)
	{
		for (AFGBuildable* Buildable : Group.Buildables)
		{
			if (IsValid(Buildable))
			{
				Actors.AddUnique(Buildable);
			}
		}
	}

	return Actors;
}

int32 UBeltUpgradeSelectionLibrary::GetBuildableCostMultiplier(const AFGBuildable* Buildable)
{
	return IsValid(Buildable)
		? FMath::Max(1, Buildable->GetDismantleRefundReturnsMultiplier())
		: 1;
}

#undef LOCTEXT_NAMESPACE
