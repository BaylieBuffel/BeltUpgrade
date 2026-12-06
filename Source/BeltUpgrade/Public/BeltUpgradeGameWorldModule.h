#pragma once

#include "CoreMinimal.h"
#include "Command/ChatCommandInstance.h"
#include "Module/GameWorldModule.h"
#include "BeltUpgradeGameWorldModule.generated.h"

class AFGPlayerController;
class UCommandSender;

UCLASS()
class BELTUPGRADE_API UBeltUpgradeGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()

public:
	UBeltUpgradeGameWorldModule();

	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

	static bool GiveToolToPlayerController(AFGPlayerController* Controller, FText& OutMessage);
	static bool UnlockToolForPlayerController(AFGPlayerController* Controller, FText& OutMessage);

private:
	void GiveToolToExistingPlayers();
	void ScheduleGiveToolRetry(float DelaySeconds);
};

UCLASS()
class BELTUPGRADE_API ABeltUpgradeGiveToolCommand : public AChatCommandInstance
{
	GENERATED_BODY()

public:
	ABeltUpgradeGiveToolCommand();

	virtual EExecutionStatus ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};
