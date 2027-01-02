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
#include "precompiled.h"
#pragma hdrstop

#include "renderer/backend/stages/TaaStage.h"
#include "renderer/tr_local.h"
#include "renderer/backend/GLSLProgramManager.h"
#include "renderer/backend/GLSLProgram.h"
#include "renderer/backend/GLSLUniforms.h"
#include "renderer/backend/FrameBuffer.h"
#include "renderer/backend/FrameBufferManager.h"
#include "renderer/resources/Image.h"

idCVar r_taa( "r_taa", "0", CVAR_RENDERER | CVAR_BOOL,
	"Enable experimental temporal anti-aliasing for the main view (camera-only reprojection, no per-object motion vectors). Not archived: set it with +set or the console." );
idCVar r_taaBlend( "r_taaBlend", "0.1", CVAR_RENDERER | CVAR_FLOAT | CVAR_ARCHIVE,
	"TAA current-frame weight: 0.1 keeps 90% history, 1.0 is no temporal blending." );

namespace {
	struct TaaUniforms : GLSLUniformGroup {
		UNIFORM_GROUP_DEF( TaaUniforms )

		DEFINE_UNIFORM( sampler, currentColor )
		DEFINE_UNIFORM( sampler, depthTexture )
		DEFINE_UNIFORM( sampler, history )
		DEFINE_UNIFORM( mat4, inverseViewProjection )
		DEFINE_UNIFORM( mat4, previousViewProjection )
		DEFINE_UNIFORM( vec2, resolution )
		DEFINE_UNIFORM( float, blendWeight )
		DEFINE_UNIFORM( float, historyValid )
	};

	void CreateHistoryFbo( FrameBuffer *fbo, idImageScratch *image ) {
		int width = frameBuffers->renderWidth;
		int height = frameBuffers->renderHeight;
		fbo->Init( width, height );
		image->GenerateAttachment( width, height, frameBuffers->colorFormat, GL_LINEAR );
		fbo->AddColorRenderTexture( 0, image );
	}
}

TaaStage taaStageImpl;
TaaStage *taa = &taaStageImpl;

void TaaStage::Init() {
	for ( int i = 0; i < 2; ++i ) {
		historyImage[i] = globalImages->ImageScratch( idStr( "_taaHistory" ) + i );
		historyFbo[i] = frameBuffers->CreateFromGenerator( idStr( "taa_history" ) + i,
				[this, i]( FrameBuffer *fbo ) { CreateHistoryFbo( fbo, historyImage[i] ); } );
	}
	shader = programManager->LoadFromFiles( "taa", "fullscreen_tri.vert.glsl", "stages/taa/taa.frag.glsl" );
	historyWidth = 0;
	historyHeight = 0;
	historyValid = false;
	hasPreviousViewProjection = false;
	readIndex = 0;
}

void TaaStage::Shutdown() {
	for ( int i = 0; i < 2; ++i ) {
		if ( historyFbo[i] != nullptr ) {
			historyFbo[i]->Destroy();
			historyFbo[i] = nullptr;
		}
		if ( historyImage[i] != nullptr ) {
			historyImage[i]->PurgeImage();
			historyImage[i] = nullptr;
		}
	}
	historyValid = false;
	hasPreviousViewProjection = false;
}

void TaaStage::InvalidateHistory() {
	historyValid = false;
	hasPreviousViewProjection = false;
}

void TaaStage::OnMainViewDrawn( const viewDef_s *viewDef ) {
	// Leave history intact when the pass is simply disabled so that toggling
	// r_taa off and on does not blend an old scene into the new one.
	if ( !r_taa.GetBool() ) {
		historyValid = false;
		hasPreviousViewProjection = false;
		return;
	}

	if ( viewDef == nullptr || viewDef->isSubview || viewDef->IsLightGem() ||
			viewDef->renderView.viewType != RVT_WORLD || viewDef->viewEntitys == nullptr ) {
		return;
	}

	// The multisampled primary's depth attachment has not been validated as a
	// blit source for this path. MSAA already anti-aliases; do not run both.
	if ( r_multiSamples.GetInteger() > 1 ) {
		InvalidateHistory();
		return;
	}

	const int width = frameBuffers->renderWidth;
	const int height = frameBuffers->renderHeight;
	if ( width <= 0 || height <= 0 || shader == nullptr || historyFbo[0] == nullptr ) {
		return;
	}

	if ( width != historyWidth || height != historyHeight ) {
		// The generator reads frameBuffers->renderWidth/Height, so destroying
		// the FBOs makes the next bind recreate them at the new size.
		historyFbo[0]->Destroy();
		historyFbo[1]->Destroy();
		historyWidth = width;
		historyHeight = height;
		InvalidateHistory();
	}

	idRenderMatrix inverseViewProjection;
	if ( !idRenderMatrix::Inverse( viewDef->worldSpace.mvp, inverseViewProjection ) ) {
		InvalidateHistory();
		return;
	}

	const bool useHistory = historyValid && hasPreviousViewProjection;
	const int writeIndex = 1 - readIndex;

	// Snapshot the main view into the resolve textures: color becomes the TAA
	// input, depth is read by the shader. The primary itself is then the output.
	frameBuffers->primaryFbo->BlitTo( frameBuffers->resolveFbo, GL_COLOR_BUFFER_BIT, GL_NEAREST );
	frameBuffers->primaryFbo->BlitTo( frameBuffers->resolveFbo, GL_DEPTH_BUFFER_BIT, GL_NEAREST );

	FrameBuffer *primary = frameBuffers->primaryFbo;
	primary->Bind();
	GL_ViewportRelative( 0, 0, 1, 1 );
	GL_ScissorRelative( 0, 0, 1, 1 );

	GL_State( GLS_DEPTHMASK );
	qglDisable( GL_DEPTH_TEST );

	shader->Activate();
	TaaUniforms *uniforms = shader->GetUniformGroup<TaaUniforms>();

	GL_SelectTexture( 0 );
	globalImages->currentRenderImage->Bind();
	uniforms->currentColor.Set( 0 );

	GL_SelectTexture( 1 );
	globalImages->currentDepthImage->Bind();
	uniforms->depthTexture.Set( 1 );

	GL_SelectTexture( 2 );
	historyImage[readIndex]->Bind();
	uniforms->history.Set( 2 );

	uniforms->inverseViewProjection.Set( inverseViewProjection );
	uniforms->previousViewProjection.Set( previousViewProjection );
	uniforms->resolution.Set( (float)width, (float)height );
	uniforms->blendWeight.Set( r_taaBlend.GetFloat() );
	uniforms->historyValid.Set( useHistory ? 1.0f : 0.0f );

	RB_DrawFullScreenTri();

	qglEnable( GL_DEPTH_TEST );
	GL_SelectTexture( 0 );

	// The blended result lives in primary now. Refresh currentRenderImage (so
	// later post-processing reads what will actually be displayed) and copy it
	// into the spare history texture for the next frame.
	primary->BlitTo( frameBuffers->resolveFbo, GL_COLOR_BUFFER_BIT, GL_NEAREST );
	frameBuffers->resolveFbo->BlitTo( historyFbo[writeIndex], GL_COLOR_BUFFER_BIT, GL_NEAREST );

	frameBuffers->currentRenderFbo->Bind();

	readIndex = writeIndex;
	historyValid = true;
	previousViewProjection = viewDef->worldSpace.mvp;
	hasPreviousViewProjection = true;
}
