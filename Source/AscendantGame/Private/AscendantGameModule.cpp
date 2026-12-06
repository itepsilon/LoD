#include "Modules/ModuleManager.h"
#include "AscendantLog.h"
#include "UI/BattleText.h"

DEFINE_LOG_CATEGORY(LogAscendant);

class FAscendantGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		BattleText::RegisterStringTable();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FAscendantGameModule, AscendantGame, "Ascendant");
