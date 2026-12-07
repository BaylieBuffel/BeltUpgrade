#include "BeltUpgradeEquipment.h"

#include "BeltUpgrade.h"
#include "BeltUpgradeExecutor.h"
#include "BeltUpgradeMassUpgradePopup.h"
#include "BeltUpgradePlanner.h"
#include "BeltUpgradeSelectionLibrary.h"
#include "BeltUpgradeWidgetPopupHelper.h"
#include "Animation/AimOffsetBlendSpace.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "Buildables/FGBuildableConveyorLift.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildablePipelinePump.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGBuildableWire.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "FGCategory.h"
#include "FGCharacterPlayer.h"
#include "FGItemCategory.h"
#include "FGOutlineComponent.h"
#include "FGPlayerController.h"
#include "FGRecipeManager.h"
#include "GameFramework/PlayerController.h"
#include "Input/Reply.h"
#include "Materials/MaterialInterface.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "Blueprint/UserWidget.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "BeltUpgradeEquipment"

namespace
{
FText MakeTargetAmountLabel(const AFGBuildable* Buildable)
{
	if (!IsValid(Buildable))
	{
		return LOCTEXT("InvalidBuildableAmount", "Invalid");
	}

	float LengthCentimeters = 0.0f;
	if (const AFGBuildableConveyorBase* Conveyor = Cast<AFGBuildableConveyorBase>(Buildable))
	{
		if (IsValid(Conveyor))
		{
			LengthCentimeters = Conveyor->GetLength();
		}
	}
	else if (const AFGBuildablePipeline* Pipeline = Cast<AFGBuildablePipeline>(Buildable))
	{
		if (IsValid(Pipeline))
		{
			LengthCentimeters = Pipeline->GetLength();
		}
	}
	else if (const AFGBuildableWire* Wire = Cast<AFGBuildableWire>(Buildable))
	{
		if (IsValid(Wire))
		{
			LengthCentimeters = Wire->GetLength();
		}
	}

	if (LengthCentimeters <= 0.0f)
	{
		return LOCTEXT("SingleBuildableAmount", "1");
	}

	const int32 Meters = FMath::Max(1, FMath::RoundToInt(LengthCentimeters / 100.0f));
	return FText::Format(LOCTEXT("AmountMeters", "{0} m"), FText::AsNumber(Meters));
}

FText MakeRefundLabel(const AFGBuildable* Buildable)
{
	if (!IsValid(Buildable))
	{
		return LOCTEXT("NoRefund", "Refund\n-");
	}

	TSubclassOf<UFGRecipe> BuiltWithRecipe = Buildable->GetBuiltWithRecipe();
	if (!BuiltWithRecipe)
	{
		return LOCTEXT("NoRefund", "Refund\n-");
	}

	TArray<FItemAmount> Ingredients = UFGRecipe::GetIngredients(Buildable, BuiltWithRecipe);
	if (Ingredients.Num() == 0)
	{
		return LOCTEXT("NoRefundIngredients", "Refund\n-");
	}

	if (!Ingredients[0].ItemClass)
	{
		return LOCTEXT("NoRefundIngredients", "Refund\n-");
	}

	const int32 Multiplier = UBeltUpgradeSelectionLibrary::GetBuildableCostMultiplier(Buildable);
	TArray<FString> Parts;
	for (const FItemAmount& Ingredient : Ingredients)
	{
		if (Ingredient.ItemClass && Ingredient.Amount > 0)
		{
			Parts.Add(FString::Printf(TEXT("%d %s"),
				Ingredient.Amount * Multiplier,
				*UFGItemDescriptor::GetItemName(Ingredient.ItemClass).ToString()));
		}
	}

	if (Parts.Num() == 0)
	{
		return LOCTEXT("NoRefundIngredients", "Refund\n-");
	}

	return FText::Format(LOCTEXT("RefundItems", "Refund\n{0}"), FText::FromString(FString::Join(Parts, TEXT(", "))));
}

}

UBeltUpgradeEquipmentDescriptor::UBeltUpgradeEquipmentDescriptor()
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = LOCTEXT("ToolName", "Belt Upgrade Tool");
	mAbbreviatedDisplayName = LOCTEXT("ToolShortName", "Belt Upgrade");
	mDescription = LOCTEXT("ToolDescription", "Upgrades a connected run of conveyor belts to another mark, crossing splitters and mergers. Charges the vanilla material cost and refunds the old belts.");
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_ONE;
	// Native descriptor CDOs do not get the Blueprint asset PostLoad cache refresh before inventory checks.
	mCachedStackSize = 1;
	mCanBeDiscarded = true;
	mRememberPickUp = false;
	mEquipmentClass = ABeltUpgradeEquipment::StaticClass();

	static ConstructorHelpers::FClassFinder<UFGItemCategory> HandsCategory(
		TEXT("/Game/FactoryGame/Resource/ItemCategories/Cat_Hands"));
	if (HandsCategory.Succeeded())
	{
		mCategory = HandsCategory.Class;
	}

	static ConstructorHelpers::FObjectFinder<UTexture2D> SmallIcon(
		TEXT("/BeltUpgrade/Icons/MassUpgrade-icon-64.MassUpgrade-icon-64"));
	if (SmallIcon.Succeeded())
	{
		mSmallIcon = SmallIcon.Object;
	}

	static ConstructorHelpers::FObjectFinder<UTexture2D> BigIcon(
		TEXT("/BeltUpgrade/Icons/MassUpgrade-icon-256.MassUpgrade-icon-256"));
	if (BigIcon.Succeeded())
	{
		mPersistentBigIcon = BigIcon.Object;
	}
}

ABeltUpgradeEquipment::ABeltUpgradeEquipment()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	mEquipmentSlot = EEquipmentSlot::ES_ARMS;
	mArmAnimation = EArmEquipment::AE_Generic1Hand;
	mAttachSocket = TEXT("hand_rSocket");
	mNeedsDefaultEquipmentMappingContext = true;
	mDefaultEquipmentActions =
		static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire) |
		static_cast<uint8>(EDefaultEquipmentAction::SecondaryFire);

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));
	SceneRoot->SetMobility(EComponentMobility::Movable);
	SetRootComponent(SceneRoot);

	EquipmentMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CrystalScanner_skl"));
	EquipmentMesh->SetMobility(EComponentMobility::Movable);
	EquipmentMesh->SetupAttachment(SceneRoot);
	EquipmentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EquipmentMesh->SetGenerateOverlapEvents(false);
	EquipmentMesh->SetRelativeLocation(FVector::ZeroVector);
	EquipmentMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	EquipmentMesh->SetRelativeScale3D(FVector(1.0f));
	EquipmentMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ScannerMesh(
		TEXT("/BeltUpgrade/Equipment/CrystalScanner_skl_V1.CrystalScanner_skl_V1"));
	if (ScannerMesh.Succeeded())
	{
		EquipmentMesh->SetSkeletalMesh(ScannerMesh.Object);
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> LegacyScannerMesh(
			TEXT("/Game/FactoryGame/Equipment/ObjectScanner/Mesh/SK_ObjectScanner_01.SK_ObjectScanner_01"));
		if (LegacyScannerMesh.Succeeded())
		{
			EquipmentMesh->SetSkeletalMesh(LegacyScannerMesh.Object);
		}
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BodyMaterial(
		TEXT("/Game/FactoryGame/Equipment/ObjectScanner/Material/MI_ObjectScanner_01.MI_ObjectScanner_01"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ScreenMaterial(
		TEXT("/Game/FactoryGame/Interface/UI/Material/Material_UI_ObjectScanner.Material_UI_ObjectScanner"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlassMaterial(
		TEXT("/Game/FactoryGame/Equipment/ObjectScanner/Material/MI_GlassBuilding_Inst.MI_GlassBuilding_Inst"));
	if (BodyMaterial.Succeeded())
	{
		EquipmentMesh->SetMaterial(0, BodyMaterial.Object);
	}
	if (ScreenMaterial.Succeeded())
	{
		EquipmentMesh->SetMaterial(1, ScreenMaterial.Object);
	}
	if (GlassMaterial.Succeeded())
	{
		EquipmentMesh->SetMaterial(2, GlassMaterial.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FirstPersonBodyMaterial(
		TEXT("/Game/FactoryGame/Equipment/ObjectScanner/Material/MI_ObjectScanner_01_1p.MI_ObjectScanner_01_1p"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FirstPersonScreenMaterial(
		TEXT("/Game/FactoryGame/Interface/UI/Material/Material_UI_ObjectScanner_Inst_1p.Material_UI_ObjectScanner_Inst_1p"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FirstPersonGlassMaterial(
		TEXT("/Game/FactoryGame/Equipment/ObjectScanner/Material/MI_GlassBuilding_Inst_1p.MI_GlassBuilding_Inst_1p"));

	FFirstPersonMaterialArray FirstPersonMaterials;
	if (FirstPersonBodyMaterial.Succeeded())
	{
		FirstPersonMaterials.FirstPersonMaterials.Add(FirstPersonBodyMaterial.Object);
	}
	if (FirstPersonScreenMaterial.Succeeded())
	{
		FirstPersonMaterials.FirstPersonMaterials.Add(FirstPersonScreenMaterial.Object);
	}
	if (FirstPersonGlassMaterial.Succeeded())
	{
		FirstPersonMaterials.FirstPersonMaterials.Add(FirstPersonGlassMaterial.Object);
	}
	if (FirstPersonMaterials.FirstPersonMaterials.Num() == 3)
	{
		mComponentNameToFirstPersonMaterials.Add(EquipmentMesh->GetFName(), FirstPersonMaterials);
	}
	else
	{
		UE_LOG(LogBeltUpgrade, Warning, TEXT("BeltUpgrade equipment first-person material remap is incomplete for %s."), *EquipmentMesh->GetName());
	}

	static ConstructorHelpers::FObjectFinder<UAnimMontage> EquipMontage1P(
		TEXT("/Game/FactoryGame/Character/Player/Animation/FirstPerson/ObjectScannerEquip_01_Montage.ObjectScannerEquip_01_Montage"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> EquipMontage3P(
		TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/ObjectScannerEquip_01_Montage.ObjectScannerEquip_01_Montage"));
	FFGWeightedEquipmentMontage EquipMontage;
	EquipMontage.Weight = 1.0f;
	if (EquipMontage1P.Succeeded())
	{
		EquipMontage.Montage_1P = EquipMontage1P.Object;
	}
	if (EquipMontage3P.Succeeded())
	{
		EquipMontage.Montage_3P = EquipMontage3P.Object;
	}
	if (EquipMontage.Montage_1P || EquipMontage.Montage_3P)
	{
		mEquipMontage.Montages.Add(EquipMontage);
	}
	else
	{
		UE_LOG(LogBeltUpgrade, Warning, TEXT("BeltUpgrade equipment equip montages were not found."));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdlePose1P(
		TEXT("/Game/FactoryGame/Character/Player/Animation/FirstPerson/ObjectScannerIdle_01.ObjectScannerIdle_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdlePose3P(
		TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/ObjectScannerIdle_01.ObjectScannerIdle_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchPose3P(
		TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/CrouchMedkitPose_01.CrouchMedkitPose_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SlidePose3P(
		TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/SlideMedkitPose_01.SlideMedkitPose_01"));
	static ConstructorHelpers::FObjectFinder<UAimOffsetBlendSpace> AttachmentIdleAO(
		TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/Idle_AO.Idle_AO"));
	if (IdlePose1P.Succeeded())
	{
		mIdlePoseAnimation = IdlePose1P.Object;
	}
	if (IdlePose3P.Succeeded())
	{
		mIdlePoseAnimation3p = IdlePose3P.Object;
	}
	if (CrouchPose3P.Succeeded())
	{
		mCrouchPoseAnimation3p = CrouchPose3P.Object;
	}
	if (SlidePose3P.Succeeded())
	{
		mSlidePoseAnimation3p = SlidePose3P.Object;
	}
	if (AttachmentIdleAO.Succeeded())
	{
		mAttachmentIdleAO = AttachmentIdleAO.Object;
	}

	TargetPointLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TargetPointLight"));
	TargetPointLight->SetupAttachment(EquipmentMesh);
	TargetPointLight->SetIntensity(0.0f);
	TargetPointLight->SetLightColor(FLinearColor::Green);
	TargetPointLight->SetAttenuationRadius(250.0f);
	TargetPointLight->SetVisibility(false, true);
}

void ABeltUpgradeEquipment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsEquipped() || !IsLocalInstigator())
	{
		return;
	}

	if (IsUpgradePopupOpen())
	{
		return;
	}

	UpdateTarget();
}

void ABeltUpgradeEquipment::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseUpgradePopup();
	Super::EndPlay(EndPlayReason);
}

void ABeltUpgradeEquipment::Equip(AFGCharacterPlayer* Character)
{
	Super::Equip(Character);
	if (EquipmentMesh)
	{
		UE_LOG(LogBeltUpgrade, Display, TEXT("BeltUpgrade tool equipped: mesh=%s component=%s socket=%s armMode=%d visible=%s relative=%s/%s/%s world=%s extent=%s firstPersonMaterials=%d equipMontages=%d"),
			*GetNameSafe(EquipmentMesh->GetSkeletalMeshAsset()),
			*EquipmentMesh->GetName(),
			*mAttachSocket.ToString(),
			static_cast<int32>(mArmAnimation),
			EquipmentMesh->IsVisible() ? TEXT("true") : TEXT("false"),
			*EquipmentMesh->GetRelativeLocation().ToString(),
			*EquipmentMesh->GetRelativeRotation().ToString(),
			*EquipmentMesh->GetRelativeScale3D().ToString(),
			*EquipmentMesh->GetComponentLocation().ToString(),
			*EquipmentMesh->Bounds.BoxExtent.ToString(),
			mComponentNameToFirstPersonMaterials.Contains(EquipmentMesh->GetFName()) ? mComponentNameToFirstPersonMaterials[EquipmentMesh->GetFName()].FirstPersonMaterials.Num() : 0,
			mEquipMontage.Montages.Num());
	}
	UpdateTarget();
}

void ABeltUpgradeEquipment::UnEquip()
{
	CloseUpgradePopup();
	HideTargetOutline(GetInstigatorCharacter());
	SetTargetLightEnabled(false);
	targetBuildable = nullptr;
	Super::UnEquip();
}

void ABeltUpgradeEquipment::SetEquipmentVisibility_Implementation(bool bNewEquipmentVisible)
{
	Super::SetEquipmentVisibility_Implementation(bNewEquipmentVisible);

	if (TargetPointLight)
	{
		const bool bTargetLightVisible = bNewEquipmentVisible && targetBuildable != nullptr;
		TargetPointLight->SetIntensity(bTargetLightVisible ? 50.0f : 0.0f);
		TargetPointLight->SetVisibility(bTargetLightVisible, true);
	}
}

void ABeltUpgradeEquipment::SetProductionInfos(const FBeltUpgradeProductionInfoSet& ProductionInfo, EBeltUpgradeProductionInfoIntent Intent)
{
	OnSetProductionInfos.Broadcast(ProductionInfo, Intent);
}

void ABeltUpgradeEquipment::HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action, EDefaultEquipmentActionEvent ActionEvent)
{
	Super::HandleDefaultEquipmentActionEvent(Action, ActionEvent);

	if (Action == EDefaultEquipmentAction::PrimaryFire && ActionEvent == EDefaultEquipmentActionEvent::Pressed)
	{
		PrimaryFirePressed();
	}
	else if (Action == EDefaultEquipmentAction::SecondaryFire && ActionEvent == EDefaultEquipmentActionEvent::Pressed)
	{
		SecondaryFirePressed();
	}
}

void ABeltUpgradeEquipment::UpdateTarget()
{
	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	AFGPlayerController* PlayerController = Character ? Cast<AFGPlayerController>(Character->GetController()) : nullptr;
	if (!PlayerController || !PlayerController->PlayerCameraManager)
	{
		SetTarget(nullptr);
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BeltUpgradeToolTrace), false);
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(Character);

	FHitResult Hit;
	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * 5000.0f;
	GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams);

	AFGBuildable* HitBuildable = Cast<AFGBuildable>(Hit.GetActor());
	SetTarget(IsSupportedTarget(HitBuildable) ? HitBuildable : nullptr);
}

void ABeltUpgradeEquipment::SetTarget(AFGBuildable* NewTarget)
{
	if (targetBuildable == NewTarget)
	{
		return;
	}

	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	HideTargetOutline(Character);

	targetBuildable = NewTarget;
	if (targetBuildable)
	{
		ShowTargetOutline(Character, targetBuildable);
		setBuildDescriptor(targetBuildable->GetBuiltWithDescriptor());
	}
	SetTargetLightEnabled(targetBuildable != nullptr);
}

void ABeltUpgradeEquipment::SetTargetLightEnabled(bool bEnabled)
{
	if (TargetPointLight)
	{
		TargetPointLight->SetIntensity(bEnabled ? 50.0f : 0.0f);
		TargetPointLight->SetVisibility(bEnabled, true);
	}
}

void ABeltUpgradeEquipment::ShowTargetOutline(AFGCharacterPlayer* Character, AActor* Actor)
{
	if (Character && Actor && Character->GetOutline())
	{
		Character->GetOutline()->ShowOutline(Actor, EOutlineColor::OC_USABLE);
		OutlinedActor = Actor;
	}
}

void ABeltUpgradeEquipment::HideTargetOutline(AFGCharacterPlayer* Character)
{
	if (Character && OutlinedActor && Character->GetOutline())
	{
		Character->GetOutline()->HideOutline(OutlinedActor);
	}
	OutlinedActor = nullptr;
}

void ABeltUpgradeEquipment::PrimaryFirePressed()
{
	if (IsUpgradePopupOpen())
	{
		return;
	}

	if (!targetBuildable)
	{
		SendLocalStatusMessage(TEXT("Belt Upgrade: aim at a conveyor belt first."));
		return;
	}

	ShowUpgradePopup();
}

void ABeltUpgradeEquipment::SecondaryFirePressed()
{
}

bool ABeltUpgradeEquipment::IsUpgradePopupOpen() const
{
	return ActivePopupUserWidget != nullptr;
}

void ABeltUpgradeEquipment::ShowUpgradePopup()
{
	if (!targetBuildable)
	{
		SendLocalStatusMessage(TEXT("Belt Upgrade: aim at a conveyor belt first."));
		return;
	}

	if (!GEngine || !GEngine->GameViewport)
	{
		SendLocalStatusMessage(TEXT("BeltUpgrade: game viewport is not available for the popup."));
		return;
	}

	CloseUpgradePopup();

	const EBeltUpgradeFamily Family = ClassifyBuildable(targetBuildable);
	if (Family != EBeltUpgradeFamily::ConveyorBelt)
	{
		SendLocalStatusMessage(TEXT("Belt Upgrade: only conveyor belts can be upgraded."));
		return;
	}

	if (bUseBlueprintMassUpgradePopupEvents)
	{
		switch (Family)
		{
		case EBeltUpgradeFamily::ConveyorBelt:
		case EBeltUpgradeFamily::ConveyorLift:
		case EBeltUpgradeFamily::Storage:
			ShowConveyorPopupWidget();
			return;
		case EBeltUpgradeFamily::Pipeline:
		case EBeltUpgradeFamily::PipelinePump:
			ShowPipelinePopupWidget();
			return;
		case EBeltUpgradeFamily::Wire:
		case EBeltUpgradeFamily::PowerPole:
		case EBeltUpgradeFamily::PowerPoleWall:
		case EBeltUpgradeFamily::PowerPoleWallDouble:
		case EBeltUpgradeFamily::PowerTower:
			ShowPowerPolePopupWidget();
			return;
		case EBeltUpgradeFamily::Unknown:
		default:
			break;
		}
	}

	const float SourceSortValue = UBeltUpgradeWidgetPopupHelper::GetBuildableSortValue(targetBuildable->GetClass());
	const TArray<FBeltUpgradeComboBoxItem> Options = UBeltUpgradeWidgetPopupHelper::GetRecipeOptionsByFamily(this, Family);
	const FText SourceRateLabel = UBeltUpgradeWidgetPopupHelper::MakeAmountLabel(SourceSortValue, Family);
	const FText AmountLabel = MakeTargetAmountLabel(targetBuildable);
	const FText RefundLabel = MakeRefundLabel(targetBuildable);

	SelectedPopupRecipe = nullptr;
	bool bHasDifferentOption = false;
	for (const FBeltUpgradeComboBoxItem& Option : Options)
	{
		if (CanTargetRecipeChangeTarget(Option.Recipe))
		{
			bHasDifferentOption = true;
		}
	}
	if (Options.Num() > 0)
	{
		const float CurrentAmount = SourceSortValue;
		const UClass* CurrentClass = targetBuildable ? targetBuildable->GetClass() : nullptr;
		const FBeltUpgradeComboBoxItem* HighestHigherOption = nullptr;
		const FBeltUpgradeComboBoxItem* FirstDifferentOption = nullptr;
		const FBeltUpgradeComboBoxItem* CurrentOption = nullptr;
		for (const FBeltUpgradeComboBoxItem& Option : Options)
		{
			const bool bIsCurrentOption = CurrentClass && Option.BuildableClass.Get() == CurrentClass;
			if (bIsCurrentOption)
			{
				CurrentOption = &Option;
			}
			else if (!FirstDifferentOption)
			{
				FirstDifferentOption = &Option;
			}

			if (!bIsCurrentOption && Option.Amount > CurrentAmount)
			{
				if (!HighestHigherOption || Option.Amount > HighestHigherOption->Amount)
				{
					HighestHigherOption = &Option;
				}
			}
		}

		SelectedPopupRecipe = HighestHigherOption
			? HighestHigherOption->Recipe
			: FirstDifferentOption
				? FirstDifferentOption->Recipe
				: CurrentOption
					? CurrentOption->Recipe
					: Options[0].Recipe;
	}

	const FText InitialStatus = Options.Num() == 0
		? LOCTEXT("NoTypesStatus", "No buildable logistics recipes are unlocked for this target type.")
		: bHasDifferentOption
			? LOCTEXT("PopupInitialStatus", "Choose a belt mark, then upgrade the connected run.")
			: LOCTEXT("PopupMaxStatus", "This target has no different unlocked type in this family. The list is shown for reference.");

	if (ShowMassUpgradePopupWidget(Family, Options, SourceRateLabel, AmountLabel, RefundLabel, InitialStatus))
	{
		SendLocalStatusMessage(FString::Printf(TEXT("Belt Upgrade: opened the upgrade menu for %s."), *GetNameSafe(targetBuildable)));
		return;
	}

	SendLocalStatusMessage(TEXT("Belt Upgrade: failed to create the upgrade menu."));
}

bool ABeltUpgradeEquipment::ShowMassUpgradePopupWidget(
	EBeltUpgradeFamily Family,
	const TArray<FBeltUpgradeComboBoxItem>& Options,
	const FText& SourceAmountLabel,
	const FText& TargetAmountLabel,
	const FText& RefundLabel,
	const FText& InitialStatus)
{
	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	APlayerController* PlayerController = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!PlayerController)
	{
		UE_LOG(LogBeltUpgrade, Warning, TEXT("Belt Upgrade popup: player controller unavailable."));
		return false;
	}

	UBeltUpgradeMassUpgradePopup* Popup = CreateWidget<UBeltUpgradeMassUpgradePopup>(PlayerController, UBeltUpgradeMassUpgradePopup::StaticClass());
	if (!Popup)
	{
		UE_LOG(LogBeltUpgrade, Warning, TEXT("Belt Upgrade popup: native widget could not be created."));
		return false;
	}

	Popup->Configure(this, targetBuildable, Family, Options, SelectedPopupRecipe, SourceAmountLabel, TargetAmountLabel, RefundLabel, InitialStatus);
	Popup->AddToViewport(80);
	ActivePopupUserWidget = Popup;
	UE_LOG(LogBeltUpgrade, Display, TEXT("Belt Upgrade popup opened: family=%d options=%d target=%s"),
		static_cast<int32>(Family),
		Options.Num(),
		*GetNameSafe(targetBuildable));

	PlayerController->bShowMouseCursor = true;
	PlayerController->bEnableClickEvents = true;
	PlayerController->bEnableMouseOverEvents = true;

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Popup->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(InputMode);

	return true;
}

void ABeltUpgradeEquipment::CloseUpgradePopup()
{
	if (ActivePopupUserWidget)
	{
		ActivePopupUserWidget->RemoveFromParent();
		ActivePopupUserWidget = nullptr;
	}

	SelectedPopupRecipe = nullptr;

	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	APlayerController* PlayerController = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (PlayerController)
	{
		PlayerController->bShowMouseCursor = false;
		PlayerController->SetInputMode(FInputModeGameOnly());
	}
}

FReply ABeltUpgradeEquipment::SelectTargetRecipe(TSubclassOf<UFGRecipe> TargetRecipe)
{
	SelectedPopupRecipe = TargetRecipe;
	if (!SelectedPopupRecipe)
	{
		SetPopupStatus(LOCTEXT("RecipeSelectionMissing", "No target type is selected."));
		return FReply::Handled();
	}

	const FText RecipeName = UFGRecipe::GetRecipeName(SelectedPopupRecipe);
	if (CanTargetRecipeChangeTarget(SelectedPopupRecipe))
	{
		if (CanCommitSelectedFamily())
		{
			SetPopupStatus(FText::Format(LOCTEXT("RecipeSelectedCanChange", "Selected {0}. Preview first, then upgrade the connected line."), RecipeName));
		}
		else
		{
			SetPopupStatus(FText::Format(LOCTEXT("RecipeSelectedPreviewOnly", "Selected {0}. Preview is available; this target family is not commit-enabled yet."), RecipeName));
		}
	}
	else
	{
		SetPopupStatus(FText::Format(LOCTEXT("RecipeSelectedSame", "Selected {0}. This is already the targeted type, so Upgrade is blocked."), RecipeName));
	}
	return FReply::Handled();
}

FReply ABeltUpgradeEquipment::PreviewSelectedRecipe(EBeltUpgradeScope Scope)
{
	if (!SelectedPopupRecipe)
	{
		SetPopupStatus(LOCTEXT("PreviewNoSelection", "Select a target type before previewing."));
		return FReply::Handled();
	}
	return PreviewTargetRecipe(SelectedPopupRecipe, Scope);
}

FReply ABeltUpgradeEquipment::UpgradeSelectedRecipe()
{
	UE_LOG(LogBeltUpgrade, Display, TEXT("BeltUpgrade upgrade button pressed: target=%s selectedRecipe=%s canChange=%s canCommit=%s popupOpen=%s"),
		*GetNameSafe(targetBuildable),
		*GetNameSafe(SelectedPopupRecipe.Get()),
		CanTargetRecipeChangeTarget(SelectedPopupRecipe) ? TEXT("true") : TEXT("false"),
		CanCommitSelectedFamily() ? TEXT("true") : TEXT("false"),
		IsUpgradePopupOpen() ? TEXT("true") : TEXT("false"));

	if (!SelectedPopupRecipe)
	{
		SetPopupStatus(LOCTEXT("UpgradeNoSelection", "Select a target type before upgrading."));
		UE_LOG(LogBeltUpgrade, Warning, TEXT("BeltUpgrade upgrade blocked: no selected recipe."));
		return FReply::Handled();
	}

	if (!CanTargetRecipeChangeTarget(SelectedPopupRecipe))
	{
		SetPopupStatus(LOCTEXT("UpgradeSameType", "Upgrade blocked: select a type that differs from the targeted segment."));
		UE_LOG(LogBeltUpgrade, Warning, TEXT("BeltUpgrade upgrade blocked: selected recipe does not change the target class."));
		return FReply::Handled();
	}

	if (!CanCommitSelectedFamily())
	{
		SetPopupStatus(LOCTEXT("UpgradeFamilyPreviewOnly", "Upgrade blocked for this family. Preview remains safe."));
		UE_LOG(LogBeltUpgrade, Warning, TEXT("BeltUpgrade upgrade blocked: family is not commit-enabled for target=%s."), *GetNameSafe(targetBuildable));
		return FReply::Handled();
	}

	FBeltUpgradeRequest Request = MakeRequest(SelectedPopupRecipe, EBeltUpgradeScope::ConnectedNetwork);
	Request.MaxOperations = 1000;
	return UpgradeSelectedRequest(Request);
}

FReply ABeltUpgradeEquipment::PreviewTargetRecipe(TSubclassOf<UFGRecipe> TargetRecipe, EBeltUpgradeScope Scope)
{
	if (!targetBuildable || !TargetRecipe)
	{
		SetPopupStatus(LOCTEXT("PreviewMissingTarget", "Preview failed: target or recipe is no longer valid."));
		return FReply::Handled();
	}

	const FBeltUpgradeRequest Request = MakeRequest(TargetRecipe, Scope);
	const FBeltUpgradePlan Plan = UBeltUpgradePlanner::BuildPlan(this, targetBuildable, Request);
	const FText Prefix = Scope == EBeltUpgradeScope::Single
		? LOCTEXT("PreviewSinglePrefix", "Single preview")
		: LOCTEXT("PreviewRunPrefix", "Connected-run preview");
	const FText Summary = MakePlanSummary(Plan, Prefix);
	SetPopupStatus(Summary);
	SendLocalStatusMessage(Summary.ToString());
	return FReply::Handled();
}

FReply ABeltUpgradeEquipment::UpgradeSingleTargetRecipe(TSubclassOf<UFGRecipe> TargetRecipe)
{
	if (!targetBuildable || !TargetRecipe)
	{
		SetPopupStatus(LOCTEXT("UpgradeMissingTarget", "Upgrade failed: target or recipe is no longer valid."));
		return FReply::Handled();
	}

	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	if (!Character)
	{
		SetPopupStatus(LOCTEXT("UpgradeMissingCharacter", "Upgrade failed: player character is unavailable."));
		return FReply::Handled();
	}

	FBeltUpgradeRequest Request = MakeRequest(TargetRecipe, EBeltUpgradeScope::ConnectedNetwork);
	Request.MaxOperations = 1000;
	return UpgradeSelectedRequest(Request);
}

FReply ABeltUpgradeEquipment::UpgradeSelectedRequest(const FBeltUpgradeRequest& Request)
{
	if (!targetBuildable)
	{
		SetPopupStatus(LOCTEXT("UpgradeMissingTargetRequest", "Upgrade failed: target is no longer valid."));
		return FReply::Handled();
	}

	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	if (!Character)
	{
		SetPopupStatus(LOCTEXT("UpgradeMissingCharacterRequest", "Upgrade failed: player character is unavailable."));
		return FReply::Handled();
	}

	FBeltUpgradePlan Plan = UBeltUpgradePlanner::BuildPlan(this, targetBuildable, Request);
	UE_LOG(LogBeltUpgrade, Display, TEXT("BeltUpgrade connected upgrade plan: rows=%d eligible=%d skipped=%d failed=%d target=%s family=%d recipe=%s pipeRecipe=%s pumpRecipe=%s allowPipes=%s allowPumps=%s"),
		Plan.Rows.Num(),
		Plan.EligibleCount,
		Plan.SkippedCount,
		Plan.FailedCount,
		*GetNameSafe(targetBuildable),
		static_cast<int32>(Request.Family),
		*GetNameSafe(Request.TargetRecipe.Get()),
		*GetNameSafe(Request.TargetPipelineRecipe.Get()),
		*GetNameSafe(Request.TargetPipelinePumpRecipe.Get()),
		Request.bAllowPipelines ? TEXT("true") : TEXT("false"),
		Request.bAllowPipelinePumps ? TEXT("true") : TEXT("false"));
	if (!Plan.HasEligibleRows())
	{
		const FText Summary = MakePlanSummary(Plan, LOCTEXT("UpgradeNotEligiblePrefix", "Upgrade not eligible"));
		SetPopupStatus(Summary);
		SendLocalStatusMessage(Summary.ToString());
		return FReply::Handled();
	}

	FBeltUpgradeCommitOptions Options;
	Options.bDryRun = false;
	Options.ExecutionProfile = Request.ExecutionProfile;
	Options.bAcknowledgeLocalSaveBackup = true;
	Options.bAllowUnverifiedWorldMutation = true;
	Options.bUseDimensionalDepot = Request.bUseDimensionalDepot;
	Options.MaxOperationsPerCall = Request.MaxOperations;

	const FBeltUpgradeCommitReport Report = UBeltUpgradeExecutor::CommitPlan(this, Character, Plan, Options);
	for (const FText& Message : Report.Messages)
	{
		UE_LOG(LogBeltUpgrade, Display, TEXT("Commit message: %s"), *Message.ToString());
	}

	FText FirstFailure = FText::GetEmpty();
	for (const FBeltUpgradePreviewRow& Row : Plan.Rows)
	{
		if (Row.Status == EBeltUpgradeRowStatus::Failed && !Row.StatusText.IsEmpty())
		{
			FirstFailure = Row.StatusText;
			break;
		}
	}

	FText Summary;
	if (Report.CommittedCount == 0 && Report.AttemptedCount == 0 && Report.Messages.Num() > 0)
	{
		// Preflight blocks (for example "not enough materials for the whole
		// run") never attempt a row, so surface the actual reason instead of
		// the generic attempted/committed counters.
		Summary = FText::Format(LOCTEXT("CommitReportBlocked", "Upgrade blocked: {0}"), Report.Messages.Last());
	}
	else if (Report.CommittedCount == 0 && Report.FailedCount > 0 && !FirstFailure.IsEmpty())
	{
		Summary = FText::Format(
			LOCTEXT("CommitReportNoChangesWithFailure", "Upgrade line: no world changes; attempted {0}, failed {1}, skipped {2}. First failure: {3}"),
			FText::AsNumber(Report.AttemptedCount),
			FText::AsNumber(Report.FailedCount),
			FText::AsNumber(Report.SkippedCount),
			FirstFailure);
	}
	else
	{
		Summary = FText::Format(
			LOCTEXT("CommitReportSummary", "Upgrade line: attempted {0}, committed {1}, failed {2}, skipped {3}."),
			FText::AsNumber(Report.AttemptedCount),
			FText::AsNumber(Report.CommittedCount),
			FText::AsNumber(Report.FailedCount),
			FText::AsNumber(Report.SkippedCount));
	}
	SetPopupStatus(Summary);
	SendLocalStatusMessage(Summary.ToString());

	if (Report.bCommittedWorldChanges)
	{
		HideTargetOutline(Character);
		targetBuildable = nullptr;
		UpdateTarget();
	}

	return FReply::Handled();
}

FBeltUpgradeRequest ABeltUpgradeEquipment::MakeRequest(TSubclassOf<UFGRecipe> TargetRecipe, EBeltUpgradeScope Scope) const
{
	FBeltUpgradeRequest Request;
	Request.Family = EBeltUpgradeFamily::ConveyorBelt;
	Request.Scope = Scope;
	Request.TargetRecipe = TargetRecipe;
	Request.TargetConveyorBeltRecipe = TargetRecipe;

	Request.MaxOperations = Scope == EBeltUpgradeScope::Single ? 1 : 1000;
	Request.ExecutionProfile = EBeltUpgradeExecutionProfile::ReleaseCandidate;
	Request.CostPolicy = EBeltUpgradeCostPolicy::VerifiedVanillaCost;
	Request.bAllowConnectedScope = Scope != EBeltUpgradeScope::Single;
	Request.bCrossConveyorAttachments = true;
	Request.bUseDimensionalDepot = true;
	Request.bAllowConveyorBelts = true;
	Request.bAllowConveyorLifts = false;
	Request.bAllowPipelines = false;
	Request.bAllowStorage = false;
	Request.bAllowPipelinePumps = false;
	Request.bAllowPower = false;
	Request.bAllowWire = false;
	Request.bAllowPowerPole = false;
	Request.bAllowPowerPoleWall = false;
	Request.bAllowPowerPoleWallDouble = false;
	Request.bAllowPowerTower = false;
	Request.bEstimateCosts = true;
	return Request;
}

FText ABeltUpgradeEquipment::MakePlanSummary(const FBeltUpgradePlan& Plan, const FText& Prefix) const
{
	FString Detail;
	if (Plan.Warnings.Num() > 0)
	{
		Detail = Plan.Warnings[0].ToString();
	}
	else if (Plan.Rows.Num() > 0 && !Plan.HasEligibleRows())
	{
		Detail = Plan.Rows[0].StatusText.ToString();
	}
	else if (Plan.Rows.Num() > 0)
	{
		Detail = Plan.Rows[0].StatusText.ToString();
	}

	const FString Summary = FString::Printf(
		TEXT("%s: %d eligible, %d skipped, %d failed. %s"),
		*Prefix.ToString(),
		Plan.EligibleCount,
		Plan.SkippedCount,
		Plan.FailedCount,
		*Detail);
	return FText::FromString(Summary.TrimEnd());
}

bool ABeltUpgradeEquipment::CanTargetRecipeChangeTarget(TSubclassOf<UFGRecipe> TargetRecipe) const
{
	if (!targetBuildable || !TargetRecipe)
	{
		return false;
	}

	const TArray<FItemAmount> Products = UFGRecipe::GetProducts(TargetRecipe);
	if (Products.Num() == 0 || !Products[0].ItemClass || !Products[0].ItemClass->IsChildOf(UFGBuildingDescriptor::StaticClass()))
	{
		return false;
	}

	const TSubclassOf<UFGBuildingDescriptor> BuildDescriptor(Products[0].ItemClass.Get());
	const TSubclassOf<AFGBuildable> TargetBuildableClass = UFGBuildingDescriptor::GetBuildableClass(BuildDescriptor);
	return TargetBuildableClass &&
		UBeltUpgradeWidgetPopupHelper::ClassifyBuildableClass(TargetBuildableClass) == ClassifyBuildable(targetBuildable) &&
		TargetBuildableClass.Get() != targetBuildable->GetClass();
}

bool ABeltUpgradeEquipment::CanCommitSelectedFamily() const
{
	return ClassifyBuildable(targetBuildable) == EBeltUpgradeFamily::ConveyorBelt;
}

void ABeltUpgradeEquipment::SetPopupStatus(const FText& Status) const
{
	if (ActivePopupUserWidget)
	{
		ActivePopupUserWidget->SetStatusText(Status);
	}
}

void ABeltUpgradeEquipment::SendLocalStatusMessage(const FString& Message) const
{
	if (GEngine && IsLocalInstigator())
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.0f, FColor::Green, Message);
	}
	UE_LOG(LogBeltUpgrade, Display, TEXT("%s"), *Message);
}

EBeltUpgradeFamily ABeltUpgradeEquipment::ClassifyBuildable(const AFGBuildable* Buildable)
{
	return IsValid(Buildable)
		? UBeltUpgradeWidgetPopupHelper::ClassifyBuildableClass(Buildable->GetClass())
		: EBeltUpgradeFamily::Unknown;
}

bool ABeltUpgradeEquipment::IsSupportedTarget(const AFGBuildable* Buildable)
{
	return IsValid(Buildable) && Buildable->IsA<AFGBuildableConveyorBelt>();
}

#undef LOCTEXT_NAMESPACE
