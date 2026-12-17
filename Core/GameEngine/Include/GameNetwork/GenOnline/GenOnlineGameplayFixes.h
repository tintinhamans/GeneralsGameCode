#pragma once
#include "Lib/BaseType.h"

// The gameplay fixes a match can turn back to the original behavior. A match carries the fixes of its host in its game options and its replay.
// Each value is a bit of the game options, so a new fix goes at the end.
enum GenOnlineGameplayFix
{
	GenOnlineGameplayFix_BuildingResumptionDelay,
	GenOnlineGameplayFix_ChinookPassengerDumping,
	GenOnlineGameplayFix_BlackLotusCashHack,
	GenOnlineGameplayFix_NoXpFromFlameKills,
	GenOnlineGameplayFix_NoXpFromHelixAttachmentKills,
	GenOnlineGameplayFix_NoXpFromOclKills,
	GenOnlineGameplayFix_NoXpFromPoisonKills,
	GenOnlineGameplayFix_PrematureBattleBusDeath,
	GenOnlineGameplayFix_StructureStealthDuringRepair,
	GenOnlineGameplayFix_SnipingEmptyStingerSites,
	GenOnlineGameplayFix_NukeOuterRadiusSearch,
	GenOnlineGameplayFix_NukeOuterRadiusDamage,
	GenOnlineGameplayFix_RadarWarningSuppression,

	GenOnlineGameplayFix_Count
};

// TRUE when the running match keeps the original behavior of the fix, without a match the built in default of the fix applies.
Bool GenOnlineGameplayFixOriginal(GenOnlineGameplayFix fix);

// The built in defaults, a set bit keeps the original behavior of its fix.
UnsignedInt GenOnlineGameplayFixesDefault();

// The bits that belong to a fix, the others of a game option are dropped.
UnsignedInt GenOnlineGameplayFixesMask();

// The fixes a host gives its game, those of the service when it sent any and the built in defaults otherwise.
UnsignedInt GenOnlineGameplayFixesForHost();

// Takes the fixes of the service, an object of fix names with "original" or "fixed", and a fix it leaves out keeps its built in default.
void GenOnlineGameplayFixesSetFromService(const char *json);
