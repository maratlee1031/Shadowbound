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
#include "net/Session.h"
#include "sound/SoundBook.h"
#include "story/Cutscene.h"
#include "story/FilmTask.h"
#include "story/Duels.h"
#include "story/Gauntlet.h"
#include "story/MatchTally.h"
#include "story/PlayerRecord.h"
#include "story/Trophies.h"
#include "story/Board.h"
#include "story/Friends.h"
#include "story/Speech.h"
#include "story/StoryBook.h"
#include "story/StoryProgress.h"
#include "story/Voices.h"
#include "util/Qr.h"
THIRD_PARTY_INCLUDES_END
#pragma pop_macro("verify")
#pragma pop_macro("check")
