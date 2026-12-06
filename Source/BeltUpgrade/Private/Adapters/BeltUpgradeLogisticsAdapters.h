#pragma once

#include "Adapters/BeltUpgradeAdapter.h"

class FConveyorBeltUpgradeAdapter final : public IBeltUpgradeAdapter
{
public:
	virtual EBeltUpgradeFamily GetFamily() const override;
	virtual bool CanClassify(const AActor* Actor) const override;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const override;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const override;
	virtual bool ShouldTraverseThrough(const AActor* Actor) const override;
};

class FConveyorLiftUpgradeAdapter final : public IBeltUpgradeAdapter
{
public:
	virtual EBeltUpgradeFamily GetFamily() const override;
	virtual bool CanClassify(const AActor* Actor) const override;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const override;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const override;
};

class FPipelineUpgradeAdapter final : public IBeltUpgradeAdapter
{
public:
	virtual EBeltUpgradeFamily GetFamily() const override;
	virtual bool CanClassify(const AActor* Actor) const override;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const override;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const override;
};

class FStorageUpgradeAdapter final : public IBeltUpgradeAdapter
{
public:
	virtual EBeltUpgradeFamily GetFamily() const override;
	virtual bool CanClassify(const AActor* Actor) const override;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const override;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const override;
};

class FPipelinePumpUpgradeAdapter final : public IBeltUpgradeAdapter
{
public:
	virtual EBeltUpgradeFamily GetFamily() const override;
	virtual bool CanClassify(const AActor* Actor) const override;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const override;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const override;
};

class FWireUpgradeAdapter final : public IBeltUpgradeAdapter
{
public:
	virtual EBeltUpgradeFamily GetFamily() const override;
	virtual bool CanClassify(const AActor* Actor) const override;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const override;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const override;
};

class FPowerPoleFamilyUpgradeAdapter final : public IBeltUpgradeAdapter
{
public:
	explicit FPowerPoleFamilyUpgradeAdapter(EBeltUpgradeFamily InFamily);

	virtual EBeltUpgradeFamily GetFamily() const override;
	virtual bool CanClassify(const AActor* Actor) const override;
	virtual FBeltUpgradePreviewRow BuildPreviewRow(AActor* Actor, const FBeltUpgradeRequest& Request) const override;
	virtual void AppendConnectedActors(AActor* Actor, TArray<AActor*>& OutActors) const override;

private:
	EBeltUpgradeFamily Family = EBeltUpgradeFamily::Unknown;
};

const TArray<const IBeltUpgradeAdapter*>& GetBeltUpgradeAdapters();
