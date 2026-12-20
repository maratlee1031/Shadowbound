#pragma once

// The combat core is plain C++ that doesn't know Unreal. Unreal's headers define macros such as
// check() that would rewrite the core's own names, so they are set aside while its headers are read.
#pragma push_macro("check")
#pragma push_macro("verify")
#undef check
#undef verify
THIRD_PARTY_INCLUDES_START
#include "fight/CpuController.h"
#include "fight/Fight.h"
#include "fight/KombatData.h"
#include "fight/MoveGuide.h"
THIRD_PARTY_INCLUDES_END
#pragma pop_macro("verify")
#pragma pop_macro("check")
