#include "Modules/ModuleManager.h"

#include "CoreGlobals.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDCookList.h"
#include "SDTextureLimits.h"
#include "SDTextureUse.h"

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
		if (IsRunningCookCommandlet() || FParse::Param(FCommandLine::Get(), TEXT("sdlimits")))
		{
			FSDTextureLimits::Register();
		}
#endif
#if !UE_BUILD_SHIPPING
		FSDTextureUse::Start();
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FShadowboundModule, Shadowbound, "Shadowbound");
