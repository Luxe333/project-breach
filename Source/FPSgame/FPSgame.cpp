#include "FPSgame.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogTac);
DEFINE_LOG_CATEGORY(LogTacWeapon);
DEFINE_LOG_CATEGORY(LogTacMatch);
DEFINE_LOG_CATEGORY(LogTacEconomy);
DEFINE_LOG_CATEGORY(LogTacNet);
DEFINE_LOG_CATEGORY(LogTacBot);

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FPSgame, "FPSgame");
