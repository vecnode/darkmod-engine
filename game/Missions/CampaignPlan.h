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
#ifndef __CAMPAIGN_PLAN_H__
#define __CAMPAIGN_PLAN_H__

#include <string>
#include <vector>

/*
 * The pure progression rules of a mission campaign.

 * A campaign is an ordered list of missions, each consisting of an ordered list
 * of map names, plus the index of the currently active mission. This type owns
 * no engine state, parses no files and touches no savegames: CMissionManager
 * keeps the I/O and the existing savegame field, and delegates the "which
 * mission is current / is there a next one" decisions to this value.

 * Keeping these rules free of idTech headers is what lets them be unit tested
 * without starting the renderer, audio or the filesystem.
 */
class CampaignPlan
{
public:
	typedef std::vector<std::string> MapList;

	// A non-empty mission list is what makes a mod a campaign. This matches the
	// old test "_mapSequence.Num() > 0" used throughout CMissionManager.
	bool IsCampaign() const { return !maps.empty(); }

	int MissionCount() const { return static_cast<int>( maps.size() ); }

	void Clear() { maps.clear(); currentIndex = 0; }

	// Grow (or shrink) to the requested number of missions. The map sequence
	// parser relies on the idList::SetNum behaviour: existing entries survive
	// and new entries are empty.
	void Resize( int missionCount ) { maps.resize( missionCount ); }

	void AppendMap( int missionIndex, const std::string &mapName )
	{
		maps[missionIndex].push_back( mapName );
	}

	const MapList &GetMaps( int missionIndex ) const { return maps[missionIndex]; }

	int CurrentIndex() const { return currentIndex; }
	void SetCurrentIndex( int index ) { currentIndex = index; }

	bool NextMissionAvailable() const
	{
		return IsCampaign() && currentIndex + 1 < MissionCount();
	}

	// Advances to the next mission when there is one. Returns false for a
	// non-campaign or for the final mission, exactly like the old method.
	bool ProceedToNextMission()
	{
		if ( !NextMissionAvailable() ) {
			return false;
		}
		++currentIndex;
		return true;
	}

	// Precondition matches the old code: the current mission of a campaign has
	// at least one map name (the sequence parser warns about empty missions but
	// does not remove them).
	const std::string &CurrentStartingMap() const
	{
		return maps[currentIndex].front();
	}

private:
	std::vector<MapList> maps;
	int currentIndex = 0;
};

#endif // __CAMPAIGN_PLAN_H__
