#include "BeltUpgradeGameWorldModule.h"

#include "BeltUpgrade.h"
#include "BeltUpgradeContent.h"
#include "BeltUpgradeEquipment.h"
#include "Command/CommandSender.h"
#include "Engine/World.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FGInventoryComponentEquipment.h"
#include "FGPlayerController.h"
#include "FGSchematicManager.h"
#include "Resources/FGItemDescriptor.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "BeltUpgradeGameWorldModule"

namespace
{
	bool TryAddToolStackToInventory(UFGInventoryComponent* Inventory, TSubclassOf<UFGItemDescriptor> ToolDescriptor, const TCHAR* TargetName)
	{
		if (!Inventory)
		{
			UE_LOG(LogBeltUpgrade, Warning, TEXT("TryAddToolStackToInventory: Inventory is null for target=%s"), TargetName);
			return false;
		}

		if (!ToolDescriptor)
		{
			UE_LOG(LogBeltUpgrade, Error, TEXT("TryAddToolStackToInventory: ToolDescriptor is null for target=%s"), TargetName);
			return false;
		}

		const int32 BeforeCount = Inventory->GetNumItems(ToolDescriptor);
		const FInventoryStack ToolStack(1, ToolDescriptor);
		const bool bItemAllowed = Inventory->IsItemAllowed(ToolDescriptor);
		const bool bHasSpace = Inventory->HasEnoughSpaceForStack(ToolStack);
		const int32 Added = Inventory->AddStack(ToolStack, true);
		const int32 AfterCount = Inventory->GetNumItems(ToolDescriptor);

		UE_LOG(
			LogBeltUpgrade,
			Display,
			TEXT("GiveTool target=%s itemAllowed=%s hasSpace=%s before=%d addStackReturn=%d after=%d inventory=%s"),
			TargetName,
			bItemAllowed ? TEXT("true") : TEXT("false"),
			bHasSpace ? TEXT("true") : TEXT("false"),
			BeforeCount,
			Added,
			AfterCount,
			*GetNameSafe(Inventory));

		return Added > 0 || AfterCount > BeforeCount || AfterCount > 0;
	}
}

UBeltUpgradeGameWorldModule::UBeltUpgradeGameWorldModule()
{
	bRootModule = true;
	mSchematics.Add(UBeltUpgradeToolSchematic::StaticClass());
	mChatCommands.Add(ABeltUpgradeGiveToolCommand::StaticClass());
}

void UBeltUpgradeGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	Super::DispatchLifecycleEvent(Phase);

	// Content is registered by UGameWorldModule during INITIALIZATION via mSchematics.
	// The player-facing path is research/milestone unlock -> Equipment Workshop craft -> normal inventory -> hand slot.
}

bool UBeltUpgradeGameWorldModule::GiveToolToPlayerController(AFGPlayerController* Controller, FText& OutMessage)
{
	if (!IsValid(Controller))
	{
		OutMessage = LOCTEXT("MissingController", "BeltUpgrade: no player controller is available.");
		return false;
	}

	AFGCharacterPlayer* Character = Cast<AFGCharacterPlayer>(Controller->GetControlledCharacter());
	if (!IsValid(Character))
	{
		Character = Cast<AFGCharacterPlayer>(Controller->GetPawn());
	}
	if (!IsValid(Character) || !Character->GetInventory())
	{
		OutMessage = LOCTEXT("MissingCharacter", "BeltUpgrade: no player character inventory is available yet.");
		return false;
	}

	TSubclassOf<UFGItemDescriptor> ToolDescriptor = UBeltUpgradeEquipmentDescriptor::StaticClass();
	const bool bHasInInventory = Character->GetInventory()->GetNumItems(ToolDescriptor) > 0;
	UFGInventoryComponentEquipment* ArmSlot = Character->GetEquipmentSlot(EEquipmentSlot::ES_ARMS);
	const bool bHasInArmSlot = ArmSlot && ArmSlot->GetNumItems(ToolDescriptor) > 0;

	if (bHasInInventory || bHasInArmSlot)
	{
		OutMessage = LOCTEXT("AlreadyHasTool", "BeltUpgrade: tool is already in your inventory or arm equipment slot.");
		return true;
	}

	UE_LOG(
		LogBeltUpgrade,
		Display,
		TEXT("GiveTool requested controller=%s character=%s inventory=%s armSlot=%s"),
		*GetNameSafe(Controller),
		*GetNameSafe(Character),
		*GetNameSafe(Character->GetInventory()),
		*GetNameSafe(ArmSlot));

	if (TryAddToolStackToInventory(Character->GetInventory(), ToolDescriptor, TEXT("inventory")))
	{
		OutMessage = LOCTEXT("ToolGiven", "BeltUpgrade: tool added to normal inventory. Move it to a hand slot to equip it.");
		return true;
	}

	if (TryAddToolStackToInventory(ArmSlot, ToolDescriptor, TEXT("arms")))
	{
		const int32 SlotIndex = ArmSlot->FindFirstIndexWithItemType(ToolDescriptor);
		if (SlotIndex >= 0)
		{
			ArmSlot->SetActiveEquipmentIndex(SlotIndex);
		}
		OutMessage = LOCTEXT("ToolAddedToArms", "BeltUpgrade: tool added to your hand equipment slot.");
		return true;
	}

	OutMessage = LOCTEXT("ToolGiveFailed", "BeltUpgrade: normal inventory and hand equipment slot had no room for the tool.");
	return false;
}

bool UBeltUpgradeGameWorldModule::UnlockToolForPlayerController(AFGPlayerController* Controller, FText& OutMessage)
{
	if (!IsValid(Controller))
	{
		OutMessage = LOCTEXT("UnlockMissingController", "BeltUpgrade: no player controller is available.");
		return false;
	}

	UWorld* World = Controller->GetWorld();
	AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(World);
	if (!SchematicManager)
	{
		OutMessage = LOCTEXT("UnlockMissingSchematicManager", "BeltUpgrade: schematic manager is not available yet.");
		return false;
	}

	AFGCharacterPlayer* Character = Cast<AFGCharacterPlayer>(Controller->GetControlledCharacter());
	if (!IsValid(Character))
	{
		Character = Cast<AFGCharacterPlayer>(Controller->GetPawn());
	}

	TSubclassOf<UFGSchematic> ToolSchematic = UBeltUpgradeToolSchematic::StaticClass();
	if (SchematicManager->IsSchematicPurchased(ToolSchematic, Controller))
	{
		OutMessage = LOCTEXT("UnlockAlreadyPurchased", "BeltUpgrade: tool schematic is already unlocked.");
		return true;
	}

	SchematicManager->GiveAccessToSchematic(ToolSchematic, Character, ESchematicUnlockFlags::Force);
	OutMessage = LOCTEXT("UnlockGranted", "BeltUpgrade: tool schematic unlocked. Craft it in the Equipment Workshop.");
	return true;
}

void UBeltUpgradeGameWorldModule::GiveToolToExistingPlayers()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		FText Message;
		GiveToolToPlayerController(Cast<AFGPlayerController>(It->Get()), Message);
	}
}

void UBeltUpgradeGameWorldModule::ScheduleGiveToolRetry(float DelaySeconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FTimerHandle TimerHandle;
	World->GetTimerManager().SetTimer(
		TimerHandle,
		FTimerDelegate::CreateUObject(this, &UBeltUpgradeGameWorldModule::GiveToolToExistingPlayers),
		DelaySeconds,
		false);
}

ABeltUpgradeGiveToolCommand::ABeltUpgradeGiveToolCommand()
{
	bOnlyUsableByPlayer = true;
	MinNumberOfArguments = 0;
	CommandName = TEXT("beltupgrade");
	Aliases.Add(TEXT("beltup"));
	Usage = LOCTEXT("GiveToolUsage", "/beltupgrade unlock - unlock the Belt Upgrade Tool recipe. /beltupgrade give - add the tool to your inventory.");
}

EExecutionStatus ABeltUpgradeGiveToolCommand::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	if (Arguments.Num() == 0)
	{
		PrintCommandUsage(Sender);
		return EExecutionStatus::COMPLETED;
	}

	const FString& Action = Arguments[0];
	FText Message;
	bool bSucceeded = false;
	if (Action.Equals(TEXT("unlock"), ESearchCase::IgnoreCase))
	{
		bSucceeded = UBeltUpgradeGameWorldModule::UnlockToolForPlayerController(Sender ? Sender->GetPlayer() : nullptr, Message);
	}
	else if (Action.Equals(TEXT("give"), ESearchCase::IgnoreCase))
	{
		bSucceeded = UBeltUpgradeGameWorldModule::GiveToolToPlayerController(Sender ? Sender->GetPlayer() : nullptr, Message);
	}
	else
	{
		PrintCommandUsage(Sender);
		return EExecutionStatus::BAD_ARGUMENTS;
	}

	if (Sender)
	{
		Sender->SendChatMessage(Message.ToString(), bSucceeded ? FLinearColor::Green : FLinearColor::Red);
	}
	return bSucceeded ? EExecutionStatus::COMPLETED : EExecutionStatus::UNCOMPLETED;
}

#undef LOCTEXT_NAMESPACE
