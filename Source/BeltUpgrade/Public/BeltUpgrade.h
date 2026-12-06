#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogBeltUpgrade, Log, All);

class FDelegateHandle;

class FBeltUpgradeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	FDelegateHandle ChainPostLoadProcessEventHookHandle;
};
