/*****************************************************************************
The Dark Mod GPL Source Code

This file is part of the The Dark Mod Source Code, originally based
on the Doom 3 GPL Source Code as published in 2011.

The Dark Mod Source Code is free software: you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation, either version 3 of the License,
or (at your option) any later version. For details, see LICENSE.TXT.

Project: The Dark Mod (http://www.thedarkmod.com/)

******************************************************************************/

#ifndef __NIGHTGLASS_HUD_H__
#define __NIGHTGLASS_HUD_H__

class idCmdArgs;

/**
* Nightglass HUD view model.
*
* This is a read-only snapshot of the local player and mission state at the
* point the HUD is drawn.  The painter consumes this snapshot; it does not
* write gameplay state and the minimap never asks for hidden AI positions.
**/
struct NightglassSnapshot {
	struct KitEntry {
		idStr			name;
		int				count;
	};
	struct ObjectiveMarker {
		idStr			targetName;
		idVec3			location;
		bool			primary;
	};

	idStr				mission;
	idStr				mapName;
	idStr				location;
	idStr				objective;
	bool				hasObjective;
	bool				hasObjectiveLocation;
	idVec3				objectiveLocation;
	ObjectiveMarker		markers[8];
	int					markerCount;
	idVec3				origin;
	idAngles			viewAngles;
	int					health;
	int					maxHealth;
	float				lightgem;
	idStr				weapon;
	int					ammo;
	bool				weaponEquipped;
	KitEntry			kit[2];
	int					kitCount;
	int					timesSeen;
	unsigned int		playSeconds;
	bool				hasFrob;
	idStr				frobName;
	idStr				frobKey;
	bool				isGrabbing;
	idStr				grabName;
};

class NightglassHud {
public:
	static void			Draw( const NightglassSnapshot &snapshot );
};

void Cmd_NightglassState_f( const idCmdArgs &args );

#endif /* !__NIGHTGLASS_HUD_H__ */
