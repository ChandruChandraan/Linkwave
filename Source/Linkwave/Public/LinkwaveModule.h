#pragma once

#include "Modules/ModuleManager.h"

class FLinkwaveModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
