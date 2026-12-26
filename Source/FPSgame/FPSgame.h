#pragma once

#include "CoreMinimal.h"

// One log category per system so a server log can be filtered by concern.
FPSGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTac, Log, All);
FPSGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTacWeapon, Log, All);
FPSGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTacMatch, Log, All);
FPSGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTacEconomy, Log, All);
FPSGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTacNet, Log, All);
FPSGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTacBot, Log, All);
