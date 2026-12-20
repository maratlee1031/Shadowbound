#include "Modules/ModuleManager.h"

#include "CoreGlobals.h"
#include "SDCookList.h"

// The game's module: when it is loaded to make a package, it says what the package must have in it.
class FShadowboundModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if WITH_EDITOR
		if (IsRunningCookCommandlet())
		{
			FSDCookList::Register();
		}
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FShadowboundModule, Shadowbound, "Shadowbound");
