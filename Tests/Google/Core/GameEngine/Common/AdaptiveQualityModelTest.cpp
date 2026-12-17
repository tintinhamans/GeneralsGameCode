#include <gtest/gtest.h>

#include "Common/AdaptiveQualityModel.h"

static AdaptiveSecond Second(float p50Ms, float p95Ms, unsigned over, float deadlineMs)
{
	AdaptiveSecond s = {};
	s.frames = 60;
	s.over = over;
	s.p50Ms = p50Ms;
	s.p95Ms = p95Ms;
	s.meanMs = p50Ms;
	s.deadlineMs = deadlineMs;
	return s;
}

static int StepsDown(const AdaptiveSecond& s, int seconds)
{
	AdaptiveQualityModel model;
	int steps = 0;
	for (int t = 0; t < seconds; ++t)
	{
		if (model.onSecond(s, t) == AdaptiveQualityModel::DECISION_DOWN)
		{
			++steps;
		}
	}
	return steps;
}

TEST(AdaptiveQualityModel, AMedianUnderTheSyncedDeadlineKeepsTheLevel)
{
	// a 60 Hz display with vsync, every frame on time, as a player at 4K logged it
	EXPECT_EQ(0, StepsDown(Second(14.5f, 19.5f, 0, 25.0f), 60));
}

TEST(AdaptiveQualityModel, AMedianUnderTheCappedDeadlineKeepsTheLevel)
{
	// a 60 fps cap without vsync: 15 ms frames are on time, about 66 fps
	EXPECT_EQ(0, StepsDown(Second(15.0f, 16.0f, 0, 16.7f), 60));
}

TEST(AdaptiveQualityModel, AMedianOverOneFrameAtSixtyStillStepsDownWithoutACapOrSync)
{
	EXPECT_GT(StepsDown(Second(17.5f, 19.5f, 0, 15.0f), 60), 0);
}

TEST(AdaptiveQualityModel, AnUnknownDeadlineUsesOneFrameAtSixty)
{
	EXPECT_EQ(0, StepsDown(Second(15.0f, 16.0f, 0, 0.0f), 60));
	EXPECT_GT(StepsDown(Second(17.5f, 19.5f, 0, 0.0f), 60), 0);
}

TEST(AdaptiveQualityModel, AMedianOverTheSyncedDeadlineStillStepsDown)
{
	EXPECT_GT(StepsDown(Second(27.0f, 30.0f, 0, 25.0f), 60), 0);
}

TEST(AdaptiveQualityModel, TheMedianLimitIsTheDeadlineAndNeverUnderOneFrameAtSixty)
{
	EXPECT_DOUBLE_EQ(1000.0 / 60.0, AdaptiveQualityTuning::stepDownP50LimitMs(0.0));
	EXPECT_DOUBLE_EQ(1000.0 / 60.0, AdaptiveQualityTuning::stepDownP50LimitMs(15.0));
	EXPECT_DOUBLE_EQ(1000.0 / 60.0, AdaptiveQualityTuning::stepDownP50LimitMs(1000.0 / 60.0));
	EXPECT_DOUBLE_EQ(25.0, AdaptiveQualityTuning::stepDownP50LimitMs(25.0));
}

// Runs a spike until the model steps down, then the given second until it steps up, and returns the seconds that took or -1.
static int SecondsUntilStepUp(const AdaptiveSecond& spike, const AdaptiveSecond& after, int limit)
{
	AdaptiveQualityModel model;
	int t = 0;
	for (; t < 60 && model.level() == 0; ++t)
	{
		model.onSecond(spike, t);
	}
	if (model.level() == 0)
	{
		return -1;
	}
	const int start = t;
	for (; t < start + limit; ++t)
	{
		if (model.onSecond(after, t) == AdaptiveQualityModel::DECISION_UP)
		{
			return t - start;
		}
	}
	return -1;
}

TEST(AdaptiveQualityModel, ASavingInflatedByABattleEndingStillLetsTheLevelClimbBack)
{
	// the load falls from 30 ms to 9 ms while the saving is measured, so it is learned as about 20 ms
	const int seconds = SecondsUntilStepUp(Second(30.0f, 34.0f, 30, 15.0f), Second(7.0f, 8.0f, 0, 15.0f), 400);
	EXPECT_GE(seconds, 0);
	EXPECT_LE(seconds, 40);
}

TEST(AdaptiveQualityModel, ACappedPlayerWithHealthyFramesClimbsBack)
{
	// a 30 fps cap: frames of 16 ms are well inside the 33 ms deadline
	const int seconds = SecondsUntilStepUp(Second(40.0f, 44.0f, 30, 33.3f), Second(14.0f, 16.0f, 0, 33.3f), 400);
	EXPECT_GE(seconds, 0);
	EXPECT_LE(seconds, 40);
}

TEST(AdaptiveQualityModel, QuietFramesOverTheStepUpLimitAreRetriedAfterTwoMinutes)
{
	// on time and under the step down limit, but never under the step up limit
	const int seconds = SecondsUntilStepUp(Second(30.0f, 34.0f, 30, 15.0f), Second(11.0f, 12.8f, 0, 15.0f), 400);
	EXPECT_GE(seconds, 100);
	EXPECT_LE(seconds, 140);
}

TEST(AdaptiveQualityModel, FramesLateTooRarelyToStepDownAreRetriedAfterTwoMinutes)
{
	// 5 of 60 frames late: under the step down share, over the step up share
	const int seconds = SecondsUntilStepUp(Second(30.0f, 34.0f, 30, 15.0f), Second(12.0f, 20.0f, 5, 15.0f), 400);
	EXPECT_GE(seconds, 100);
	EXPECT_LE(seconds, 140);
}

TEST(AdaptiveQualityModel, FramesThatKeepMissingNeverClimbBack)
{
	EXPECT_EQ(-1, SecondsUntilStepUp(Second(30.0f, 34.0f, 30, 15.0f), Second(12.0f, 20.0f, 6, 15.0f), 400));
}
