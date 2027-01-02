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
#pragma once

#include "idlib/geometry/RenderMatrix.h"

class FrameBuffer;
class GLSLProgram;
class idImageScratch;
struct viewDef_s;

extern idCVar r_taa;
extern idCVar r_taaBlend;

/*
 * Experimental temporal anti-aliasing for the main 3D view.
 *
 * The first implementation is camera-only: reprojection uses the current
 * depth buffer and the previous frame's world-to-clip matrix. There are no
 * per-object motion vectors yet, so moving characters can ghost. Disabled by
 * default and skipped when MSAA is enabled (the depth resolve has not been
 * validated for multisampled primaries).
 *
 * The pass runs at the end of RenderBackend::DrawView for the main view:
 * primary color+depth are copied into resolveFbo, the blend writes the result
 * into primaryFbo, and the result is copied back to resolveFbo/history so the
 * normal LeavePrimary and tonemap paths see it.
 */
class TaaStage {
public:
	void Init();
	void Shutdown();

	// Called by FrameBufferManager::PurgeAll when the FBOs are recreated.
	void InvalidateHistory();

	// Called at the end of RenderBackend::DrawView. Returns immediately for
	// subviews, lightgem views and 2D views.
	void OnMainViewDrawn( const viewDef_s *viewDef );

private:
	FrameBuffer *historyFbo[2] = { nullptr, nullptr };
	idImageScratch *historyImage[2] = { nullptr, nullptr };
	GLSLProgram *shader = nullptr;

	// Index of the history texture holding the previous frame's result.
	int readIndex = 0;
	bool historyValid = false;
	int historyWidth = 0;
	int historyHeight = 0;

	idRenderMatrix previousViewProjection;
	bool hasPreviousViewProjection = false;
};

extern TaaStage *taa;
