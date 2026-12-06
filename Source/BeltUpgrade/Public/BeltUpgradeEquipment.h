#pragma once

#include "CoreMinimal.h"
#include "BeltUpgradeTypes.h"
#include "Equipment/FGEquipment.h"
#include "Input/Reply.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "BeltUpgradeEquipment.generated.h"

class AFGBuildable;
class AFGCharacterPlayer;
class UBeltUpgradeMassUpgradePopup;
class UFGItemDescriptor;
class UPointLightComponent;
class USkeletalMeshComponent;
struct FBeltUpgradeComboBoxItem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FBeltUpgradeSetProductionInfos,
	const FBeltUpgradeProductionInfoSet&,
	ProductionInfo,
	EBeltUpgradeProductionInfoIntent,
	Intent);

UCLASS()
class BELTUPGRADE_API UBeltUpgradeEquipmentDescriptor : public UFGEquipmentDescriptor
{
	GENERATED_BODY()

public:
	UBeltUpgradeEquipmentDescriptor();
};

UCLASS()
class BELTUPGRADE_API ABeltUpgradeEquipment : public AFGEquipment
{
	GENERATED_BODY()

	friend class UBeltUpgradeMassUpgradePopup;

public:
	ABeltUpgradeEquipment();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Equip(AFGCharacterPlayer* Character) override;
	virtual void UnEquip() override;
	virtual void SetEquipmentVisibility_Implementation(bool bNewEquipmentVisible) override;

	UPROPERTY(BlueprintAssignable, Category = "BeltUpgrade")
	FBeltUpgradeSetProductionInfos OnSetProductionInfos;

	UPROPERTY(BlueprintReadWrite, Category = "BeltUpgrade")
	AFGBuildable* targetBuildable = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "BeltUpgrade")
	bool bUseBlueprintMassUpgradePopupEvents = false;

	UFUNCTION(BlueprintCallable, Category = "BeltUpgrade")
	void SetProductionInfos(const FBeltUpgradeProductionInfoSet& ProductionInfo, EBeltUpgradeProductionInfoIntent Intent);

	UFUNCTION(BlueprintImplementableEvent, Category = "BeltUpgrade")
	void ShowConveyorPopupWidget();

	UFUNCTION(BlueprintImplementableEvent, Category = "BeltUpgrade")
	void ShowPipelinePopupWidget();

	UFUNCTION(BlueprintImplementableEvent, Category = "BeltUpgrade")
	void ShowPowerPolePopupWidget();

	UFUNCTION(BlueprintImplementableEvent, Category = "BeltUpgrade")
	void setBuildDescriptor(TSubclassOf<UFGItemDescriptor> buildDescriptor);

protected:
	virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action, EDefaultEquipmentActionEvent ActionEvent) override;

private:
	void UpdateTarget();
	void SetTarget(AFGBuildable* NewTarget);
	void SetTargetLightEnabled(bool bEnabled);
	void ShowTargetOutline(AFGCharacterPlayer* Character, AActor* Actor);
	void HideTargetOutline(AFGCharacterPlayer* Character);
	bool IsUpgradePopupOpen() const;
	void PrimaryFirePressed();
	void SecondaryFirePressed();
	void ShowUpgradePopup();
	bool ShowMassUpgradePopupWidget(EBeltUpgradeFamily Family, const TArray<FBeltUpgradeComboBoxItem>& Options, const FText& SourceAmountLabel, const FText& TargetAmountLabel, const FText& RefundLabel, const FText& InitialStatus);
	void CloseUpgradePopup();
	FReply SelectTargetRecipe(TSubclassOf<UFGRecipe> TargetRecipe);
	FReply PreviewSelectedRecipe(EBeltUpgradeScope Scope);
	FReply UpgradeSelectedRecipe();
	FReply UpgradeSelectedRequest(const FBeltUpgradeRequest& Request);
	FReply PreviewTargetRecipe(TSubclassOf<UFGRecipe> TargetRecipe, EBeltUpgradeScope Scope);
	FReply UpgradeSingleTargetRecipe(TSubclassOf<UFGRecipe> TargetRecipe);
	FBeltUpgradeRequest MakeRequest(TSubclassOf<UFGRecipe> TargetRecipe, EBeltUpgradeScope Scope) const;
	FText MakePlanSummary(const FBeltUpgradePlan& Plan, const FText& Prefix) const;
	bool CanTargetRecipeChangeTarget(TSubclassOf<UFGRecipe> TargetRecipe) const;
	bool CanCommitSelectedFamily() const;
	void SetPopupStatus(const FText& Status) const;
	void SendLocalStatusMessage(const FString& Message) const;

	static EBeltUpgradeFamily ClassifyBuildable(const AFGBuildable* Buildable);
	static bool IsSupportedTarget(const AFGBuildable* Buildable);

	UPROPERTY()
	AActor* OutlinedActor = nullptr;

	UPROPERTY(VisibleDefaultsOnly, Category = "BeltUpgrade")
	USkeletalMeshComponent* EquipmentMesh = nullptr;

	UPROPERTY(VisibleDefaultsOnly, Category = "BeltUpgrade")
	UPointLightComponent* TargetPointLight = nullptr;

	UPROPERTY()
	TObjectPtr<UBeltUpgradeMassUpgradePopup> ActivePopupUserWidget = nullptr;

	TSubclassOf<UFGRecipe> SelectedPopupRecipe = nullptr;
};
