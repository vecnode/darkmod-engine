/*****************************************************************************
The Dark Mod GPL Source Code

This file is part of the The Dark Mod Source Code, originally based
on the Doom 3 GPL Source Code as published in 2011.

The Dark Mod Source Code is free software: you can redistribute it and/or
modify it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

The Dark Mod Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with The Dark Mod Source Code.  If not, see <http://www.gnu.org/licenses/>.

Project: The Dark Mod (http://www.thedarkmod.com/)

******************************************************************************/
#include "doctest/doctest.h"
#include "CampaignPlan.h"

// These cases pin the campaign progression rules that used to live inline in
// CMissionManager. They need no filesystem, renderer, or game startup.

TEST_CASE( "CampaignPlan: a mod without a map sequence is not a campaign" )
{
	CampaignPlan plan;

	CHECK_FALSE( plan.IsCampaign() );
	CHECK_EQ( plan.MissionCount(), 0 );
	CHECK_EQ( plan.CurrentIndex(), 0 );
	CHECK_FALSE( plan.NextMissionAvailable() );
	CHECK_FALSE( plan.ProceedToNextMission() );
	CHECK_EQ( plan.CurrentIndex(), 0 );
}

TEST_CASE( "CampaignPlan: missions advance in order until the last one" )
{
	CampaignPlan plan;
	plan.Resize( 3 );
	plan.AppendMap( 0, "first_mission" );
	plan.AppendMap( 0, "first_mission_part2" );
	plan.AppendMap( 1, "second_mission" );
	plan.AppendMap( 2, "third_mission" );

	CHECK( plan.IsCampaign() );
	CHECK_EQ( plan.MissionCount(), 3 );
	CHECK_EQ( plan.CurrentIndex(), 0 );
	CHECK_EQ( plan.CurrentStartingMap(), "first_mission" );
	CHECK_EQ( plan.GetMaps( 0 ).size(), 2u );

	CHECK( plan.NextMissionAvailable() );
	CHECK( plan.ProceedToNextMission() );
	CHECK_EQ( plan.CurrentIndex(), 1 );
	CHECK_EQ( plan.CurrentStartingMap(), "second_mission" );

	// A campaign mission can consist of several maps; its starting map is
	// always the first one.
	CHECK_EQ( plan.GetMaps( 0 )[1], "first_mission_part2" );

	CHECK( plan.ProceedToNextMission() );
	CHECK_EQ( plan.CurrentIndex(), 2 );
	CHECK_EQ( plan.CurrentStartingMap(), "third_mission" );

	// At the end the index stays put and progression reports failure.
	CHECK_FALSE( plan.NextMissionAvailable() );
	CHECK_FALSE( plan.ProceedToNextMission() );
	CHECK_EQ( plan.CurrentIndex(), 2 );
}

TEST_CASE( "CampaignPlan: resizing keeps maps already parsed for earlier missions" )
{
	CampaignPlan plan;
	plan.Resize( 1 );
	plan.AppendMap( 0, "mission_one" );

	// The parser grows the sequence when it meets a later "Mission N:" block.
	plan.Resize( 2 );

	CHECK_EQ( plan.MissionCount(), 2 );
	CHECK_EQ( plan.GetMaps( 0 ).size(), 1u );
	CHECK_EQ( plan.GetMaps( 0 )[0], "mission_one" );
	CHECK( plan.GetMaps( 1 ).empty() );
}

TEST_CASE( "CampaignPlan: SetCurrentIndex restores a saved mission position" )
{
	CampaignPlan plan;
	plan.Resize( 2 );
	plan.AppendMap( 0, "mission_one" );
	plan.AppendMap( 1, "mission_two" );

	plan.SetCurrentIndex( 1 );
	CHECK_EQ( plan.CurrentIndex(), 1 );
	CHECK_EQ( plan.CurrentStartingMap(), "mission_two" );
	CHECK_FALSE( plan.NextMissionAvailable() );
}

TEST_CASE( "CampaignPlan: Clear drops the sequence and resets the index" )
{
	CampaignPlan plan;
	plan.Resize( 2 );
	plan.AppendMap( 0, "mission_one" );
	plan.AppendMap( 1, "mission_two" );
	plan.SetCurrentIndex( 1 );

	plan.Clear();

	CHECK_FALSE( plan.IsCampaign() );
	CHECK_EQ( plan.MissionCount(), 0 );
	CHECK_EQ( plan.CurrentIndex(), 0 );
}
