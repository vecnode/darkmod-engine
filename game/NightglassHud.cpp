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

#include "precompiled.h"
#pragma hdrstop

#include "NightglassHud.h"
#include "Player.h"
#include "Game_local.h"
#include "gamesys/SysCvar.h"
#include "Inventory/Inventory.h"
#include "Inventory/Category.h"
#include "Inventory/WeaponItem.h"
#include "Missions/MissionManager.h"
#include "Missions/ModInfo.h"
#include "Objectives/MissionData.h"
#include "Objectives/Objective.h"
#include "ai/AAS.h"
#include "Grabber.h"
#include "../framework/KeyInput.h"

#include <string>
#include <unordered_set>
#include <vector>

namespace {

// The design is authored at 1920x1080.  idTech's 2D API takes 640x480 virtual
// coordinates, so every design coordinate is converted through these factors.
const float DESIGN_TO_VIRTUAL_X = 640.0f / 1920.0f;
const float DESIGN_TO_VIRTUAL_Y = 480.0f / 1080.0f;

const float RADAR_CENTER_X = 211.0f;
const float RADAR_CENTER_Y = 872.0f;
const float RADAR_RADIUS = 137.0f;
// The edge set is built for the whole mission and cached.  This is only the
// radius of that full map that the circular display shows around the player.
const float RADAR_RANGE = 900.0f;
const int RADAR_EDGE_LIMIT = 32768;

struct RadarEdge {
	idVec3 a;
	idVec3 b;
};

bool g_nightglassFontsInitialised = false;
bool g_nightglassFontsReady = false;
fontInfoEx_t g_nightglassDisplayFont;
fontInfoEx_t g_nightglassBodyFont;
const idMaterial *g_nightglassWhite = NULL;

idList<RadarEdge> g_radarEdges;
idStr g_radarEdgesMap;
bool g_radarEdgesInitialised = false;
int g_lastRadarArea = 0;
int g_lastRadarEdgeCount = 0;
int g_lastRadarReturnedCount = 0;

static inline idVec4 Rgb( int r, int g, int b, float a = 1.0f ) {
	return idVec4( r / 255.0f, g / 255.0f, b / 255.0f, a );
}

static inline idVec4 Paper( float a = 1.0f ) { return Rgb( 237, 240, 232, a ); }
static inline idVec4 Muted( float a = 1.0f ) { return Rgb( 166, 182, 176, a ); }
static inline idVec4 Brass( float a = 1.0f ) { return Rgb( 214, 160, 75, a ); }
static inline idVec4 BrassHi( float a = 1.0f ) { return Rgb( 242, 199, 125, a ); }
static inline idVec4 Verdigris( float a = 1.0f ) { return Rgb( 100, 194, 179, a ); }
static inline idVec4 Alert( float a = 1.0f ) { return Rgb( 226, 105, 90, a ); }
static inline idVec4 Night( float a = 1.0f ) { return Rgb( 4, 9, 11, a ); }
static inline idVec4 DeepWater( float a = 1.0f ) { return Rgb( 7, 19, 22, a ); }

static inline idVec2 ToVirtual( const idVec2 &p ) {
	return idVec2( p.x * DESIGN_TO_VIRTUAL_X, p.y * DESIGN_TO_VIRTUAL_Y );
}

static inline void SetColor( const idVec4 &color ) {
	renderSystem->SetColor4( color.x, color.y, color.z, color.w );
}

static void Rect( float x, float y, float w, float h, const idVec4 &color ) {
	if ( w <= 0.0f || h <= 0.0f || !g_nightglassWhite ) {
		return;
	}
	SetColor( color );
	renderSystem->DrawStretchPic(
		x * DESIGN_TO_VIRTUAL_X, y * DESIGN_TO_VIRTUAL_Y,
		w * DESIGN_TO_VIRTUAL_X, h * DESIGN_TO_VIRTUAL_Y,
		0.0f, 0.0f, 1.0f, 1.0f, g_nightglassWhite
	);
}

static void FrameRect( float x, float y, float w, float h, float thickness, const idVec4 &color ) {
	Rect( x, y, w, thickness, color );
	Rect( x, y + h - thickness, w, thickness, color );
	Rect( x, y, thickness, h, color );
	Rect( x + w - thickness, y, thickness, h, color );
}

static void Tri( const idVec2 &a, const idVec2 &b, const idVec2 &c ) {
	if ( !g_nightglassWhite ) {
		return;
	}
	const idVec2 uv( 0.5f, 0.5f );
	renderSystem->DrawStretchTri( ToVirtual( a ), ToVirtual( b ), ToVirtual( c ), uv, uv, uv, g_nightglassWhite );
}

static void Line( const idVec2 &a, const idVec2 &b, float thickness, const idVec4 &color ) {
	idVec2 dir = b - a;
	float length = dir.Length();
	if ( length < 1e-4f ) {
		return;
	}
	dir /= length;
	const idVec2 normal( -dir.y * thickness * 0.5f, dir.x * thickness * 0.5f );
	SetColor( color );
	Tri( a + normal, b + normal, b - normal );
	Tri( a + normal, b - normal, a - normal );
}

static void FillCircle( float cx, float cy, float radius, const idVec4 &color, int segments = 48 ) {
	SetColor( color );
	idVec2 previous( cx + radius, cy );
	for ( int i = 1; i <= segments; i++ ) {
		const float angle = ( float )i * 2.0f * idMath::PI / ( float )segments;
		const idVec2 next( cx + idMath::Cos( angle ) * radius, cy + idMath::Sin( angle ) * radius );
		// DrawStretchTri flips winding; use the order that survives GUI culling.
		Tri( idVec2( cx, cy ), next, previous );
		previous = next;
	}
}

static void Ring( float cx, float cy, float radius, float thickness, const idVec4 &color, int segments = 64 ) {
	idVec2 previous( cx + radius, cy );
	for ( int i = 1; i <= segments; i++ ) {
		const float angle = ( float )i * 2.0f * idMath::PI / ( float )segments;
		const idVec2 next( cx + idMath::Cos( angle ) * radius, cy + idMath::Sin( angle ) * radius );
		Line( previous, next, thickness, color );
		previous = next;
	}
}

static void Arc( float cx, float cy, float radius, float startDeg, float endDeg, float thickness, const idVec4 &color, int segments = 20 ) {
	idVec2 previous;
	for ( int i = 0; i <= segments; i++ ) {
		const float t = ( float )i / ( float )segments;
		const float angle = DEG2RAD( startDeg + ( endDeg - startDeg ) * t );
		const idVec2 point( cx + idMath::Cos( angle ) * radius, cy + idMath::Sin( angle ) * radius );
		if ( i > 0 ) {
			Line( previous, point, thickness, color );
		}
		previous = point;
	}
}

static void DottedRing( float cx, float cy, float radius, int count, float dotSize, const idVec4 &color ) {
	for ( int i = 0; i < count; i++ ) {
		const float angle = ( float )i * 2.0f * idMath::PI / ( float )count;
		Rect(
			cx + idMath::Cos( angle ) * radius - dotSize * 0.5f,
			cy + idMath::Sin( angle ) * radius - dotSize * 0.5f,
			dotSize, dotSize, color
		);
	}
}

static void Diamond( float cx, float cy, float halfSize, const idVec4 &color, bool filled, float thickness = 1.0f ) {
	const idVec2 top( cx, cy - halfSize );
	const idVec2 right( cx + halfSize, cy );
	const idVec2 bottom( cx, cy + halfSize );
	const idVec2 left( cx - halfSize, cy );
	if ( filled ) {
		SetColor( color );
		Tri( top, bottom, right );
		Tri( top, left, bottom );
	} else {
		Line( top, right, thickness, color );
		Line( right, bottom, thickness, color );
		Line( bottom, left, thickness, color );
		Line( left, top, thickness, color );
	}
}

static float TextWidth( const fontInfo_t &font, float baseEm, float emPx, const char *text ) {
	if ( !text ) {
		return 0.0f;
	}
	const float scale = emPx / baseEm;
	float width = 0.0f;
	for ( const unsigned char *p = ( const unsigned char * )text; *p; p++ ) {
		const unsigned char ch = ( *p >= 32 && *p <= 126 ) ? *p : ( unsigned char )'?';
		width += font.glyphs[ch].xSkip * scale;
	}
	return width;
}

static void DrawText( const fontInfo_t &font, float baseEm, float emPx, float x, float baseline,
	const char *text, const idVec4 &color, int alignment = 0 ) {
	if ( !g_nightglassFontsReady || !text || !*text ) {
		return;
	}
	const float width = TextWidth( font, baseEm, emPx, text );
	if ( alignment == 1 ) {
		x -= width;
	} else if ( alignment == 2 ) {
		x -= width * 0.5f;
	}

	const float scale = emPx / baseEm;
	SetColor( color );
	for ( const unsigned char *p = ( const unsigned char * )text; *p; p++ ) {
		const unsigned char ch = ( *p >= 32 && *p <= 126 ) ? *p : ( unsigned char )'?';
		const glyphInfo_t &glyph = font.glyphs[ch];
		if ( glyph.imageWidth <= 0.0f || glyph.imageHeight <= 0.0f || !glyph.glyph ) {
			x += glyph.xSkip * scale;
			continue;
		}
		const float gx = x + glyph.pitch * scale;
		const float gy = baseline + glyph.top * scale;
		renderSystem->DrawStretchPic(
			gx * DESIGN_TO_VIRTUAL_X, gy * DESIGN_TO_VIRTUAL_Y,
			glyph.imageWidth * scale * DESIGN_TO_VIRTUAL_X,
			glyph.imageHeight * scale * DESIGN_TO_VIRTUAL_Y,
			glyph.s, glyph.t, glyph.s2, glyph.t2, glyph.glyph
		);
		x += glyph.xSkip * scale;
	}
}

static void DrawLabel( const fontInfo_t &font, float baseEm, float emPx, float x, float baseline,
	const char *text, const idVec4 &color, int alignment = 0 ) {
	DrawText( font, baseEm, emPx, x, baseline, text, color, alignment );
}

static void DrawFittedLabel( const fontInfo_t &font, float baseEm, float maxEmPx, float minEmPx,
	float x, float baseline, const char *text, const idVec4 &color, int alignment, float maxWidth ) {
	float emPx = maxEmPx;
	while ( emPx > minEmPx && TextWidth( font, baseEm, emPx, text ) > maxWidth ) {
		emPx -= 0.5f;
	}
	DrawLabel( font, baseEm, emPx, x, baseline, text, color, alignment );
}

static std::vector<std::string> WrapText( const fontInfo_t &font, float baseEm, float emPx, float maxWidth, const char *text, int maxLines ) {
	std::vector<std::string> lines;
	if ( !text ) {
		return lines;
	}

	std::string current;
	const char *p = text;
	while ( *p && ( int )lines.size() < maxLines ) {
		while ( *p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' ) {
			p++;
		}
		if ( !*p ) {
			break;
		}
		const char *wordStart = p;
		while ( *p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' ) {
			p++;
		}
		std::string word( wordStart, p - wordStart );
		std::string candidate = current.empty() ? word : current + " " + word;
		if ( !current.empty() && TextWidth( font, baseEm, emPx, candidate.c_str() ) > maxWidth ) {
			lines.push_back( current );
			current = word;
		} else {
			current = candidate;
		}
	}
	if ( !current.empty() && ( int )lines.size() < maxLines ) {
		lines.push_back( current );
	}
	return lines;
}

static idStr Upper( const idStr &value ) {
	idStr result = value;
	result.ToUpper();
	return result;
}

static idStr StripObjectiveMarkup( const idStr &value ) {
	idStr result = value;
	result.Replace( "\n", " " );
	result.Replace( "\r", " " );
	result.Replace( "\t", " " );
	return result;
}

static idStr FormatClock( unsigned int seconds ) {
	char buffer[32];
	if ( seconds >= 3600 ) {
		sprintf( buffer, "%02u:%02u:%02u", seconds / 3600, ( seconds % 3600 ) / 60, seconds % 60 );
	} else {
		sprintf( buffer, "%02u:%02u", seconds / 60, seconds % 60 );
	}
	return idStr( buffer );
}

static void InitPainter() {
	if ( g_nightglassFontsInitialised ) {
		return;
	}
	g_nightglassFontsInitialised = true;
	g_nightglassWhite = declManager->FindMaterial( "_white" );
	fontParameters_t params;
	g_nightglassFontsReady =
		renderSystem->RegisterFont( "nightglass_fonts/barlow_display", params, g_nightglassDisplayFont ) &&
		renderSystem->RegisterFont( "nightglass_fonts/barlow_body", params, g_nightglassBodyFont );
	if ( !g_nightglassFontsReady ) {
		common->Warning( "Nightglass HUD fonts could not be loaded; text will be omitted." );
	}
}

/**
* Build the radar's AAS wall-edge cache for the entire mission, once per map.
*
* Player origin and heading are deliberately not inputs to this function: the
* same full-map edge set is reused everywhere.  Only the radar transform and
* the circular display clip are allowed to depend on the player's position.
* GetWallEdges returns floor-plan boundaries, never the AI list.
**/
static void RefreshRadarEdges( const idStr &mapName ) {
	g_radarEdges.Clear();
	g_radarEdgesMap = mapName;
	g_lastRadarArea = 0;
	g_lastRadarEdgeCount = 0;
	g_lastRadarReturnedCount = 0;

	idAAS *aas = gameLocal.GetAAS( "aas32" );
	if ( !aas ) {
		return;
	}
	const int numAreas = aas->GetNumAreas();
	if ( numAreas <= 0 ) {
		return;
	}

	// Use TFL_WALK for boundaries only.  With this flag GetWallEdges treats
	// walkable links as passages and leaves doors, ledges and jump edges in the
	// outline, which is what makes the map read as rooms and streets.  Asking
	// each area for its own bounds keeps each call local and, because every
	// area is visited, still builds the complete mission-wide edge set.
	const int localEdgeLimit = 2048;
	std::vector<int> localEdges( localEdgeLimit );
	std::unordered_set<int> seenEdges;
	int rawEdgeCount = 0;
	for ( int areaIndex = 1; areaIndex < numAreas && g_radarEdges.Num() < RADAR_EDGE_LIMIT; areaIndex++ ) {
		const idBounds areaBounds = aas->GetAreaBounds( areaIndex );
		if ( areaBounds[0].x > areaBounds[1].x || areaBounds[0].y > areaBounds[1].y || areaBounds[0].z > areaBounds[1].z ) {
			continue;
		}
		g_lastRadarArea = areaIndex;
		const int count = aas->GetWallEdges( areaIndex, areaBounds, TFL_WALK, localEdges.data(), localEdgeLimit );
		rawEdgeCount += count;
		for ( int i = 0; i < count && g_radarEdges.Num() < RADAR_EDGE_LIMIT; i++ ) {
			const int edgeNumber = abs( localEdges[i] );
			if ( !seenEdges.insert( edgeNumber ).second ) {
				continue;
			}
			RadarEdge edge;
			aas->GetEdge( edgeNumber, edge.a, edge.b );
			g_radarEdges.Append( edge );
		}
	}
	g_lastRadarReturnedCount = rawEdgeCount;
	g_lastRadarEdgeCount = g_radarEdges.Num();
}

static idVec2 WorldToRadar( const idVec3 &world, const NightglassSnapshot &snapshot, float *distanceOut = NULL ) {
	const float yaw = DEG2RAD( snapshot.viewAngles.yaw );
	const float sinYaw = idMath::Sin( yaw );
	const float cosYaw = idMath::Cos( yaw );
	const float dx = world.x - snapshot.origin.x;
	const float dy = world.y - snapshot.origin.y;
	const float length = idMath::Sqrt( dx * dx + dy * dy );
	if ( distanceOut ) {
		*distanceOut = length;
	}
	return idVec2( dx * sinYaw - dy * cosYaw, -( dx * cosYaw + dy * sinYaw ) );
}

static idVec2 DirectionToRadar( float dx, float dy, float yawDegrees ) {
	const float yaw = DEG2RAD( yawDegrees );
	const float sinYaw = idMath::Sin( yaw );
	const float cosYaw = idMath::Cos( yaw );
	return idVec2( dx * sinYaw - dy * cosYaw, -( dx * cosYaw + dy * sinYaw ) );
}

// Clip a radar-space segment to the circular face.  Street walls are often
// long edges whose two endpoints both lie outside the radar; discarding those
// would leave the middle of the minimap empty even though the wall crosses it.
static bool ClipSegmentToCircle( const idVec2 &a, const idVec2 &b, float radius, idVec2 &outA, idVec2 &outB ) {
	const idVec2 delta = b - a;
	const float qa = delta.x * delta.x + delta.y * delta.y;
	const float radiusSquared = radius * radius;
	if ( qa < 1e-6f ) {
		if ( a.x * a.x + a.y * a.y > radiusSquared ) {
			return false;
		}
		outA = outB = a;
		return true;
	}
	const float qb = 2.0f * ( a.x * delta.x + a.y * delta.y );
	const float qc = a.x * a.x + a.y * a.y - radiusSquared;
	const float discriminant = qb * qb - 4.0f * qa * qc;
	if ( discriminant < 0.0f ) {
		return false;
	}
	const float root = idMath::Sqrt( discriminant );
	const float t0 = ( -qb - root ) / ( 2.0f * qa );
	const float t1 = ( -qb + root ) / ( 2.0f * qa );
	const float tStart = Max( t0, 0.0f );
	const float tEnd = Min( t1, 1.0f );
	if ( tStart > tEnd ) {
		return false;
	}
	outA = a + delta * tStart;
	outB = a + delta * tEnd;
	return true;
}

static void DrawCompass( const NightglassSnapshot &snapshot ) {
	struct CompassLabel {
		const char *text;
		float dx;
		float dy;
		bool major;
	};
	static const CompassLabel labels[] = {
		{ "N", 0.0f, 1.0f, true },
		{ "E", 1.0f, 0.0f, false },
		{ "S", 0.0f, -1.0f, false },
		{ "W", -1.0f, 0.0f, false },
	};

	for ( int i = 0; i < 4; i++ ) {
		const idVec2 dir = DirectionToRadar( labels[i].dx, labels[i].dy, snapshot.viewAngles.yaw );
		const idVec2 outer( RADAR_CENTER_X + dir.x * 144.0f, RADAR_CENTER_Y + dir.y * 144.0f );
		const idVec2 inner( RADAR_CENTER_X + dir.x * 136.0f, RADAR_CENTER_Y + dir.y * 136.0f );
		Line( inner, outer, 1.3f, Rgb( 237, 240, 232, labels[i].major ? 0.55f : 0.22f ) );
		const idVec2 labelPos( RADAR_CENTER_X + dir.x * 125.0f, RADAR_CENTER_Y + dir.y * 125.0f );
		DrawText(
			g_nightglassBodyFont.fontInfoSmall, 12.0f, 10.5f,
			labelPos.x, labelPos.y + 3.5f, labels[i].text,
			labels[i].major ? BrassHi( 0.96f ) : Muted( 0.8f ), 2
		);
	}
}

static void DrawRadar( const NightglassSnapshot &snapshot ) {
	const float cx = RADAR_CENTER_X;
	const float cy = RADAR_CENTER_Y;

	FillCircle( cx, cy, 150.0f, Night( 0.82f ), 64 );
	Ring( cx, cy, 147.0f, 1.2f, Brass( 0.42f ), 72 );
	DottedRing( cx, cy, 144.0f, 56, 2.2f, Brass( 0.55f ) );
	FillCircle( cx, cy, 137.0f, Rgb( 7, 21, 24, 0.94f ), 64 );
	Ring( cx, cy, 137.0f, 1.5f, Paper( 0.38f ), 72 );

	// Fine range rings and heading spokes.
	Ring( cx, cy, 92.0f, 0.9f, Paper( 0.11f ), 48 );
	Ring( cx, cy, 47.0f, 0.9f, Paper( 0.11f ), 40 );
	for ( int i = 0; i < 4; i++ ) {
		const float angle = DEG2RAD( 45.0f + 90.0f * i );
		const idVec2 dir = DirectionToRadar( idMath::Cos( angle ), idMath::Sin( angle ), snapshot.viewAngles.yaw );
		Line( idVec2( cx, cy ), idVec2( cx + dir.x * 134.0f, cy + dir.y * 134.0f ), 0.9f, Paper( 0.055f ) );
	}

	// The edge cache is mission-wide and depends only on the map.  Moving or
	// turning changes the transform and the clipped window, never the cache.
	if ( !g_radarEdgesInitialised || snapshot.mapName != g_radarEdgesMap ) {
		g_radarEdgesInitialised = true;
		RefreshRadarEdges( snapshot.mapName );
	}

	const float scale = RADAR_RADIUS / RADAR_RANGE;
	const float clipRadius = RADAR_RADIUS - 2.0f;
	for ( int i = 0; i < g_radarEdges.Num(); i++ ) {
		const RadarEdge &edge = g_radarEdges[i];
		const idVec2 a = WorldToRadar( edge.a, snapshot );
		const idVec2 b = WorldToRadar( edge.b, snapshot );
		idVec2 clippedA;
		idVec2 clippedB;
		if ( !ClipSegmentToCircle( a * scale, b * scale, clipRadius, clippedA, clippedB ) ) {
			continue;
		}
		const idVec2 start( cx + clippedA.x, cy + clippedA.y );
		const idVec2 end( cx + clippedB.x, cy + clippedB.y );
		Line( start, end, 1.65f, Paper( 0.76f ) );
	}

	float primaryDistance = -1.0f;
	for ( int i = 0; i < snapshot.markerCount; i++ ) {
		const NightglassSnapshot::ObjectiveMarker &objective = snapshot.markers[i];
		float distance = 0.0f;
		const idVec2 relative = WorldToRadar( objective.location, snapshot, &distance );
		if ( distance <= 1.0f ) {
			continue;
		}
		if ( objective.primary ) {
			primaryDistance = distance;
		}
		const idVec2 direction = relative / distance;
		const float markerRadius = Min( distance, RADAR_RANGE ) * scale;
		const idVec2 pos( cx + direction.x * markerRadius, cy + direction.y * markerRadius );
		if ( objective.primary ) {
			// Primary objective: a solid brass diamond on a dark border so the
			// interior reads clearly over the white floor-plan lines.
			// Off-radar objectives stay on the rim but point outward.
			Ring( pos.x, pos.y, 17.0f, 1.5f, BrassHi( 0.50f ), 28 );
			Diamond( pos.x, pos.y, 13.0f, Night( 0.92f ), true );
			Diamond( pos.x, pos.y, 10.0f, BrassHi( 1.0f ), true );
			if ( distance > RADAR_RANGE ) {
				const idVec2 tip = pos + direction * 13.0f;
				const idVec2 base = pos + direction * 3.0f;
				const idVec2 side( -direction.y * 5.0f, direction.x * 5.0f );
				SetColor( BrassHi( 0.96f ) );
				Tri( tip, base - side, base + side );
			}
		} else {
			// Any other visible, active objective with a known target: solid
			// brass fill with a dark keyline and a slightly smaller footprint.
			Diamond( pos.x, pos.y, 10.0f, Night( 0.92f ), true );
			Diamond( pos.x, pos.y, 7.2f, Brass( 1.0f ), true );
		}
	}

	// Noise footprint rings (a reading of the local indicator, never a guard
	// reveal) and the fixed heading arrow.
	DottedRing( cx, cy, 28.0f, 21, 1.8f, Verdigris( 0.45f ) );
	Ring( cx, cy, 38.0f, 0.9f, Verdigris( 0.14f ), 36 );

	SetColor( Night( 0.88f ) );
	Tri( idVec2( cx, cy - 16.0f ), idVec2( cx - 10.0f, cy + 10.0f ), idVec2( cx, cy + 5.0f ) );
	Tri( idVec2( cx, cy - 16.0f ), idVec2( cx, cy + 5.0f ), idVec2( cx + 10.0f, cy + 10.0f ) );
	SetColor( BrassHi( 1.0f ) );
	Tri( idVec2( cx, cy - 13.0f ), idVec2( cx - 8.0f, cy + 8.0f ), idVec2( cx, cy + 4.0f ) );
	Tri( idVec2( cx, cy - 13.0f ), idVec2( cx, cy + 4.0f ), idVec2( cx + 8.0f, cy + 8.0f ) );

	DrawCompass( snapshot );

	// Legend.
	Rect( 49.0f, 1030.0f, 325.0f, 44.0f, Night( 0.64f ) );
	Line( idVec2( 58.0f, 1031.0f ), idVec2( 366.0f, 1031.0f ), 1.2f, Paper( 0.22f ) );
	if ( snapshot.markerCount > 0 ) {
		Diamond( 67.0f, 1054.0f, 6.0f, BrassHi( 1.0f ), true );
		const char *label = snapshot.markerCount > 1 ? "OBJECTIVES" : "PRIMARY OBJECTIVE";
		DrawLabel( g_nightglassDisplayFont.fontInfoSmall, 12.0f, 23.0f, 83.0f, 1062.0f, label, Paper( 0.98f ) );
		if ( primaryDistance >= 0.0f ) {
			idStr distanceText;
			if ( snapshot.markerCount > 1 ) {
				sprintf( distanceText, "%d MARKED / %d u", snapshot.markerCount, ( int )primaryDistance );
			} else {
				sprintf( distanceText, "%d u", ( int )primaryDistance );
			}
			DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.0f, 366.0f, 1062.0f, distanceText.c_str(), Muted( 0.98f ), 1 );
		} else {
			idStr countText;
			sprintf( countText, "%d MARKED", snapshot.markerCount );
			DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.0f, 366.0f, 1062.0f, countText.c_str(), Muted( 0.98f ), 1 );
		}
	} else if ( snapshot.hasObjective ) {
		DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.0f, 83.0f, 1062.0f, "OBJECTIVE - NO MAP TARGET", Muted( 0.94f ) );
	}
	if ( !snapshot.hasObjective && snapshot.markerCount == 0 ) {
		DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.0f, 83.0f, 1062.0f, "NO ACTIVE OBJECTIVE", Muted( 0.94f ) );
		}
}

static void DrawVisibility( const NightglassSnapshot &snapshot ) {
	const float light = idMath::ClampFloat( 0.0f, 1.0f, snapshot.lightgem );
	const int exposure = idMath::ClampInt( 0, 100, idMath::FtoiRound( light * 100.0f ) );
	const char *label = "HIDDEN IN SHADOW";
	idVec4 labelColor = Verdigris( 1.0f );
	if ( exposure > 60 ) {
		label = "STANDING IN LIGHT";
		labelColor = BrassHi( 1.0f );
	} else if ( exposure > 25 ) {
		label = "HALF IN LIGHT";
		labelColor = Paper( 0.96f );
	}

	Rect( 62.0f, 648.0f, 304.0f, 57.0f, Night( 0.80f ) );
	FrameRect( 62.0f, 648.0f, 304.0f, 57.0f, 1.2f, Verdigris( 0.34f ) );
	Rect( 62.0f, 648.0f, 3.5f, 57.0f, Verdigris( 0.92f ) );

	// Compact eye/lens gauge.  Height and width are separate because the
	// 640x480 virtual canvas is stretched across a 16:9 framebuffer.
	const float ex = 89.0f;
	const float ey = 676.5f;
	Ring( ex, ey, 19.0f, 1.3f, Verdigris( 0.34f ), 28 );
	Arc( ex, ey, 17.0f, 205.0f, 335.0f, 2.0f, Verdigris( 0.90f ), 16 );
	Arc( ex, ey, 17.0f, 25.0f, 155.0f, 2.0f, Paper( 0.80f ), 16 );
	FillCircle( ex, ey, 4.1f, Verdigris( 1.0f ), 16 );

	DrawLabel( g_nightglassDisplayFont.fontInfoMedium, 24.0f, 22.0f, 120.0f, 677.0f, label, labelColor );
	idStr detail;
	sprintf( detail, "LIGHT EXPOSURE %02d%%", exposure );
	DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.0f, 120.0f, 696.5f, detail.c_str(), Muted( 0.98f ) );
}

static void DrawLoadout( const NightglassSnapshot &snapshot ) {
	const float right = 1864.0f;
	const idVec4 healthColor = snapshot.health <= 30 ? Alert( 1.0f ) : Verdigris( 1.0f );

	// Match the top-right panel's 408x82 footprint and edge treatment.
	Rect( 1484.0f, 936.0f, 408.0f, 100.0f, Night( 0.72f ) );
	Rect( 1484.0f, 936.0f, 408.0f, 1.2f, Paper( 0.20f ) );
	Rect( 1888.0f, 936.0f, 4.0f, 100.0f, healthColor );

	// Condition/health at the far right.
	DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 12.5f, right, 981.0f, "CONDITION", Muted( 0.98f ), 1 );
	idStr healthText;
	sprintf( healthText, "%d", snapshot.health );
	DrawLabel( g_nightglassDisplayFont.fontInfoLarge, 48.0f, 29.0f, right, 1015.0f, healthText.c_str(), Paper( 0.98f ), 1 );
	const float healthLeft = 1778.0f;
	Rect( healthLeft, 1024.0f, 86.0f, 3.5f, Paper( 0.18f ) );
	const float healthFraction = snapshot.maxHealth > 0 ? idMath::ClampFloat( 0.0f, 1.0f, snapshot.health / ( float )snapshot.maxHealth ) : 0.0f;
	Rect( healthLeft, 1024.0f, 86.0f * healthFraction, 3.5f, healthColor );

	// Real kit items get a narrow middle column so the whole plate stays the
	// same size as the status panel at the top right.
	const float kitRight = 1770.0f;
	const float kitMaxWidth = 78.0f;
	for ( int i = 0; i < snapshot.kitCount && i < 2; i++ ) {
		idStr line = Upper( snapshot.kit[i].name );
		idStr count;
		sprintf( count, " x%d", snapshot.kit[i].count );
		line += count;
		DrawFittedLabel( g_nightglassDisplayFont.fontInfoSmall, 12.0f, 12.5f, 8.5f,
			kitRight, 982.0f + i * 18.0f, line.c_str(), Muted( 0.96f ), 1, kitMaxWidth );
	}

	// The equipped item and a small generic silhouette.
	const float boxX = 1500.0f;
	const float boxY = 972.0f;
	Rect( boxX, boxY, 44.0f, 44.0f, Night( 0.72f ) );
	FrameRect( boxX, boxY, 44.0f, 44.0f, 1.0f, Paper( 0.30f ) );
	Line( idVec2( boxX + 13.0f, boxY + 32.0f ), idVec2( boxX + 29.0f, boxY + 12.0f ), 2.8f, Paper( 0.96f ) );
	Line( idVec2( boxX + 24.0f, boxY + 18.0f ), idVec2( boxX + 33.0f, boxY + 25.0f ), 2.0f, Brass( 0.96f ) );
	Line( idVec2( boxX + 11.0f, boxY + 32.0f ), idVec2( boxX + 18.0f, boxY + 36.0f ), 1.8f, Muted( 0.80f ) );

	DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 12.5f, boxX + 56.0f, 982.0f, "EQUIPPED", Muted( 0.98f ) );
	idStr equipped = snapshot.weapon;
	if ( snapshot.ammo >= 0 ) {
		idStr ammo;
		sprintf( ammo, "  x%d", snapshot.ammo );
		equipped += ammo;
	}
	equipped = Upper( equipped );
	float equippedSize = 28.0f;
	const float equippedMaxWidth = ( snapshot.kitCount > 0 ? kitRight - kitMaxWidth - 10.0f : kitRight - 6.0f ) - ( boxX + 56.0f );
	while ( equippedSize > 19.0f && TextWidth( g_nightglassDisplayFont.fontInfoLarge, 48.0f, equippedSize, equipped.c_str() ) > equippedMaxWidth ) {
		equippedSize -= 1.0f;
	}
	DrawLabel( g_nightglassDisplayFont.fontInfoLarge, 48.0f, equippedSize, boxX + 56.0f, 1015.0f, equipped.c_str(), Paper( 0.98f ) );
}

static void DrawObjective( const NightglassSnapshot &snapshot ) {
	std::vector<std::string> lines;
	if ( snapshot.hasObjective ) {
		lines = WrapText( g_nightglassDisplayFont.fontInfoLarge, 48.0f, 33.0f, 600.0f, snapshot.objective.c_str(), 3 );
	}
	const float objectiveLines = ( float )lines.size();
	const float panelHeight = snapshot.hasObjective ? 91.0f + 36.0f * objectiveLines : 62.0f;

	// Top-left instrument plate.  The navy scrim is what keeps the mission
	// title and objective readable over both lantern-lit stone and deep shadow.
	Rect( 32.0f, 30.0f, 752.0f, panelHeight, Night( 0.72f ) );
	Rect( 32.0f, 30.0f, 752.0f, 1.2f, Paper( 0.20f ) );
	Rect( 32.0f, 30.0f, 4.0f, panelHeight, Brass( 0.88f ) );

	idStr heading = snapshot.mission;
	if ( heading.IsEmpty() ) {
		heading = snapshot.mapName;
	}
	heading = Upper( heading );
	if ( !snapshot.location.IsEmpty() ) {
		heading += "   /   ";
		heading += Upper( snapshot.location );
	}
	Diamond( 62.0f, 57.0f, 4.5f, BrassHi( 0.98f ), true );
	DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 15.0f, 80.0f, 67.0f, heading.c_str(), Muted( 0.98f ) );

	if ( snapshot.hasObjective ) {
		const float cx = 83.0f;
		const float cy = 122.0f;
		Diamond( cx, cy, 28.0f, Night( 0.72f ), true );
		Diamond( cx, cy, 28.0f, Brass( 0.74f ), false, 1.4f );
		Diamond( cx, cy, 7.0f, BrassHi( 0.98f ), true );

		DrawLabel( g_nightglassDisplayFont.fontInfoMedium, 24.0f, 18.0f, 127.0f, 103.0f, "PRIMARY OBJECTIVE", BrassHi( 0.98f ) );
		for ( size_t i = 0; i < lines.size(); i++ ) {
			DrawLabel(
				g_nightglassDisplayFont.fontInfoLarge, 48.0f, 33.0f,
				127.0f, 142.0f + 36.0f * ( float )i, lines[i].c_str(), Paper( 0.99f )
			);
		}
	}
}

} // namespace

NightglassSnapshot idPlayer::CaptureNightglassSnapshot() {
	NightglassSnapshot snapshot;
	snapshot.mission = "";
	snapshot.mapName = gameLocal.GetMapName();
	snapshot.location = "";
	snapshot.objective = "";
	snapshot.hasObjective = false;
	snapshot.hasObjectiveLocation = false;
	snapshot.objectiveLocation.Zero();
	snapshot.markerCount = 0;
	snapshot.origin = GetPhysics()->GetOrigin();
	snapshot.viewAngles = viewAngles;
	snapshot.health = health;
	snapshot.maxHealth = maxHealth;

	float light = m_fBlendColVal;
	if ( light > 1.0f ) {
		light /= 100.0f;
	}
	snapshot.lightgem = idMath::ClampFloat( 0.0f, 1.0f, light );

	snapshot.weapon = "Unwielded";
	snapshot.ammo = -1;
	snapshot.weaponEquipped = false;
	snapshot.kitCount = 0;
	snapshot.timesSeen = 0;
	snapshot.playSeconds = 0;
	snapshot.hasFrob = false;
	snapshot.frobName = "";
	snapshot.frobKey = "";
	snapshot.isGrabbing = false;
	snapshot.grabName = "";

	if ( gameLocal.m_MissionManager ) {
		CModInfoPtr modInfo = gameLocal.m_MissionManager->GetCurrentModInfo();
		if ( modInfo ) {
			snapshot.mission = modInfo->displayName;
			if ( snapshot.mission.IsEmpty() ) {
				snapshot.mission = modInfo->modName;
			}
		}
	}

	if ( hud ) {
		idStr location = hud->State().GetString( "location" );
		if ( !location.IsEmpty() && location.Icmp( "Undefined" ) != 0 ) {
			const char *translated = common->Translate( location.c_str() );
			snapshot.location = translated ? translated : "";
		}
	}

	if ( gameLocal.m_MissionData ) {
		snapshot.timesSeen = gameLocal.m_MissionData->GetNumberTimesPlayerSeen();
		snapshot.playSeconds = gameLocal.m_GamePlayTimer.GetTimeInSeconds();

		const CObjective *primary = NULL;
		const CObjective *fallback = NULL;
		const int numObjectives = gameLocal.m_MissionData->GetNumObjectives();
		for ( int i = 0; i < numObjectives; i++ ) {
			const CObjective *objective = gameLocal.m_MissionData->GetObjective( i );
			if ( !objective || !objective->IsVisible() || !objective->IsApplicable() || objective->GetState() != STATE_INCOMPLETE ) {
				continue;
			}
			if ( objective->IsMandatory() ) {
				primary = objective;
				break;
			}
			if ( !fallback ) {
				fallback = objective;
			}
		}
		if ( !primary ) {
			primary = fallback;
		}
		if ( primary ) {
			snapshot.hasObjective = true;
			const char *translated = common->Translate( primary->GetText().c_str() );
			snapshot.objective = StripObjectiveMarkup( translated ? translated : primary->GetText() );
		}

		// The radar carries every visible, appliable, active objective that
		// names a known location target.  Only information the mission's own
		// objective system is already showing is plotted.
		for ( int i = 0; i < numObjectives && snapshot.markerCount < 8; i++ ) {
			const CObjective *objective = gameLocal.m_MissionData->GetObjective( i );
			if ( !objective || !objective->IsVisible() || !objective->IsApplicable() || objective->GetState() != STATE_INCOMPLETE ) {
				continue;
			}
			idStr targetName;
			if ( !objective->GetLocationTarget( targetName ) ) {
				continue;
			}
			bool duplicate = false;
			for ( int k = 0; k < snapshot.markerCount; k++ ) {
				if ( snapshot.markers[k].targetName == targetName ) {
					duplicate = true;
					break;
				}
			}
			if ( duplicate ) {
				continue;
			}
			idEntity *target = gameLocal.FindEntity( targetName.c_str() );
			if ( !target || !target->GetPhysics() ) {
				continue;
			}
			NightglassSnapshot::ObjectiveMarker &marker = snapshot.markers[snapshot.markerCount++];
			marker.targetName = targetName;
			marker.location = target->GetPhysics()->GetOrigin();
			marker.primary = ( objective == primary );
			if ( marker.primary ) {
					snapshot.hasObjectiveLocation = true;
				snapshot.objectiveLocation = marker.location;
			}
		}
	}

	CInventoryWeaponItemPtr currentWeapon = GetCurrentWeaponItem();
	if ( currentWeapon && currentWeapon->GetWeaponIndex() > 0 ) {
		const char *translated = common->Translate( currentWeapon->GetName().c_str() );
		snapshot.weapon = translated ? translated : currentWeapon->GetName();
		snapshot.weaponEquipped = true;
		snapshot.ammo = currentWeapon->NeedsAmmo() ? currentWeapon->GetAmmo() : -1;
	}

	const CInventoryPtr &inventory = Inventory();
	if ( inventory ) {
		for ( int c = 0; c < inventory->GetNumCategories() && snapshot.kitCount < 2; c++ ) {
			const CInventoryCategoryPtr category = inventory->GetCategory( c );
			if ( !category || category->GetName() == TDM_PLAYER_WEAPON_CATEGORY ) {
				continue;
			}
			for ( int i = 0; i < category->GetNumItems() && snapshot.kitCount < 2; i++ ) {
				const CInventoryItemPtr item = category->GetItem( i );
				if ( !item || item == currentWeapon || !item->IsStackable() || item->GetCount() <= 0 ) {
					continue;
				}
				const CInventoryItem::ItemType type = item->GetType();
				if ( type == CInventoryItem::IT_WEAPON || type == CInventoryItem::IT_DUMMY || type == CInventoryItem::IT_LOOT_INFO || type == CInventoryItem::IT_LOOT ) {
					continue;
				}
				const char *translated = common->Translate( item->GetName().c_str() );
				const idStr name = translated ? translated : item->GetName();
				bool alreadyListed = false;
				for ( int k = 0; k < snapshot.kitCount; k++ ) {
					if ( snapshot.kit[k].name == name ) {
						alreadyListed = true;
						break;
					}
				}
				if ( alreadyListed ) {
					continue;
				}
				snapshot.kit[snapshot.kitCount].name = name;
				snapshot.kit[snapshot.kitCount].count = item->GetCount();
				snapshot.kitCount++;
			}
		}
	}

	idEntity *frob = m_FrobEntity.GetEntity();
	if ( frob ) {
		snapshot.hasFrob = true;
		idStr frobName;
		if ( frob->spawnArgs.GetString( "inv_name", "", frobName ) && !frobName.IsEmpty() ) {
			const char *translated = common->Translate( frobName.c_str() );
			snapshot.frobName = translated ? translated : frobName;
		}

		// Read the player's actual binding for the frob action instead of
		// hard-coding a key in the HUD.  Mouse buttons get a compact label.
		const idStr frobCommand = va( "_impulse%d", IMPULSE_FROB );
		for ( int key = 0; key < 256; key++ ) {
			const char *binding = idKeyInput::GetBinding( key );
			if ( !binding || idStr::Icmp( binding, frobCommand.c_str() ) != 0 ) {
				continue;
			}
			if ( key == K_MOUSE1 ) {
				snapshot.frobKey = "LEFT MOUSE";
			} else if ( key == K_MOUSE2 ) {
				snapshot.frobKey = "RIGHT MOUSE";
			} else if ( key == K_MOUSE3 ) {
				snapshot.frobKey = "MIDDLE MOUSE";
			} else if ( key == K_MWHEELUP ) {
				snapshot.frobKey = "WHEEL UP";
			} else if ( key == K_MWHEELDOWN ) {
				snapshot.frobKey = "WHEEL DOWN";
			} else {
				snapshot.frobKey = idKeyInput::KeyNumToString( key, false );
				snapshot.frobKey.ToUpper();
			}
			break;
		}
	}

	CGrabber *grabber = gameLocal.m_Grabber;
	idEntity *grabbed = grabber ? grabber->GetSelected() : NULL;
	snapshot.isGrabbing = grabbed != NULL || m_bGrabberActive;
	if ( grabbed ) {
		idStr grabLabel;
		if ( grabbed->spawnArgs.GetString( "inv_name", "", grabLabel ) && !grabLabel.IsEmpty() ) {
			const char *translated = common->Translate( grabLabel.c_str() );
			snapshot.grabName = translated ? translated : grabLabel;
		} else {
			snapshot.grabName = "OBJECT";
		}
	}
	return snapshot;
}

void idPlayer::DrawNightglassHud() {
	const NightglassSnapshot snapshot = CaptureNightglassSnapshot();
	NightglassHud::Draw( snapshot );
}

void idPlayer::DumpNightglassState() {
	const NightglassSnapshot snapshot = CaptureNightglassSnapshot();
	idStr target = snapshot.hasObjectiveLocation ? "yes" : "no";
	idStr position;
	sprintf( position, "%.2f %.2f %.2f yaw %.2f", snapshot.origin.x, snapshot.origin.y, snapshot.origin.z, snapshot.viewAngles.yaw );
	common->Printf(
		"nightglass_state mission=\"%s\" map=\"%s\" objective=\"%s\" target=%s markers=%d pos=\"%s\" health=%d/%d light=%.3f weapon=\"%s\" ammo=%d kit=%d seen=%d time=%u\n",
		snapshot.mission.c_str(), snapshot.mapName.c_str(), snapshot.objective.c_str(), target.c_str(),
		snapshot.markerCount, position.c_str(), snapshot.health, snapshot.maxHealth, snapshot.lightgem,
		snapshot.weapon.c_str(), snapshot.ammo, snapshot.kitCount, snapshot.timesSeen, snapshot.playSeconds
	);
	common->Printf( "nightglass_hud visible=%d\n", g_showHud.GetBool() ? 1 : 0 );
	if ( snapshot.hasFrob ) {
		common->Printf( "nightglass_frob key=\"%s\" name=\"%s\"\n", snapshot.frobKey.c_str(), snapshot.frobName.c_str() );
	}
	common->Printf( "nightglass_grab grabbing=%d name=\"%s\"\n", snapshot.isGrabbing ? 1 : 0, snapshot.grabName.c_str() );
	for ( int i = 0; i < snapshot.markerCount; i++ ) {
		common->Printf( "nightglass_marker[%d] target=\"%s\" primary=%d pos=\"%.2f %.2f %.2f\"\n",
			i, snapshot.markers[i].targetName.c_str(), snapshot.markers[i].primary ? 1 : 0,
			snapshot.markers[i].location.x, snapshot.markers[i].location.y, snapshot.markers[i].location.z );
	}
	for ( int i = 0; i < snapshot.kitCount; i++ ) {
		common->Printf( "nightglass_kit[%d]=\"%s\" count=%d\n", i, snapshot.kit[i].name.c_str(), snapshot.kit[i].count );
	}
	if ( snapshot.kitCount == 0 ) {
		const CInventoryPtr &inventory = Inventory();
		if ( inventory ) {
			for ( int c = 0; c < inventory->GetNumCategories(); c++ ) {
				const CInventoryCategoryPtr category = inventory->GetCategory( c );
				if ( !category ) {
					continue;
				}
				for ( int i = 0; i < category->GetNumItems(); i++ ) {
					const CInventoryItemPtr item = category->GetItem( i );
					if ( item ) {
						common->Printf( "nightglass_inventory cat=\"%s\" item=\"%s\" type=%d count=%d stackable=%d\n",
							category->GetName().c_str(), item->GetName().c_str(), ( int )item->GetType(), item->GetCount(), item->IsStackable() ? 1 : 0 );
					}
				}
			}
		}
	}
	common->Printf( "nightglass_radar areas=%d returned=%d drawn=%d\n", g_lastRadarArea, g_lastRadarReturnedCount, g_lastRadarEdgeCount );
}

void NightglassHud::Draw( const NightglassSnapshot &snapshot ) {
	InitPainter();
	if ( !g_nightglassWhite ) {
		return;
	}

	DrawObjective( snapshot );

	// Top-right consequence and mission clock, both from live mission data.
	const bool unseen = snapshot.timesSeen == 0;
	const idStr clock = FormatClock( snapshot.playSeconds );
	Rect( 1484.0f, 30.0f, 408.0f, 100.0f, Night( 0.72f ) );
	Rect( 1484.0f, 30.0f, 408.0f, 1.2f, Paper( 0.20f ) );
	Rect( 1888.0f, 30.0f, 4.0f, 100.0f, unseen ? Verdigris( 0.88f ) : Alert( 0.90f ) );
	DrawLabel( g_nightglassDisplayFont.fontInfoLarge, 48.0f, 30.0f, 1864.0f, 69.0f, clock.c_str(), Paper( 0.99f ), 1 );
	const float clockWidth = TextWidth( g_nightglassDisplayFont.fontInfoLarge, 48.0f, 30.0f, clock.c_str() );
	DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.0f, 1864.0f - clockWidth - 15.0f, 64.0f, "MISSION TIME", Muted( 0.98f ), 1 );
	DrawLabel(
		g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.5f, 1864.0f, 92.0f,
		unseen ? "UNDETECTED  /  NO ONE HAS SEEN YOU" : "SEEN  /  YOU HAVE BEEN SEEN",
		unseen ? Verdigris( 0.98f ) : Alert( 0.98f ), 1
	);
	idStr grabLine = snapshot.isGrabbing ? "GRABBING" : "NOT GRABBING";
	if ( snapshot.isGrabbing && !snapshot.grabName.IsEmpty() ) {
		grabLine += "  /  ";
		grabLine += Upper( snapshot.grabName );
	}
	DrawFittedLabel(
		g_nightglassBodyFont.fontInfoMedium, 24.0f, 14.5f, 10.0f, 1864.0f, 115.0f,
		grabLine.c_str(), snapshot.isGrabbing ? BrassHi( 0.98f ) : Muted( 0.92f ), 1, 380.0f
	);

	DrawVisibility( snapshot );
	DrawRadar( snapshot );
	DrawLoadout( snapshot );

	// Reticle: four quiet ticks and a small centre.
	Rect( 958.0f, 538.0f, 4.0f, 4.0f, Paper( 0.70f ) );
	Rect( 936.0f, 539.25f, 14.0f, 1.5f, Paper( 0.23f ) );
	Rect( 970.0f, 539.25f, 14.0f, 1.5f, Paper( 0.23f ) );
	Rect( 959.25f, 517.0f, 1.5f, 14.0f, Paper( 0.23f ) );
	Rect( 959.25f, 549.0f, 1.5f, 14.0f, Paper( 0.23f ) );

	if ( snapshot.hasFrob ) {
		idStr keyLabel = snapshot.frobKey.IsEmpty() ? "FROB" : snapshot.frobKey;
		keyLabel.ToUpper();
		idStr action = "INTERACT";
		if ( !snapshot.frobName.IsEmpty() ) {
			action += "  -  ";
			action += snapshot.frobName;
		}

		const float keyFont = 15.5f;
		const float actionFont = 15.5f;
		const float keyWidth = Max( 36.0f, TextWidth( g_nightglassDisplayFont.fontInfoMedium, 24.0f, keyFont, keyLabel.c_str() ) + 22.0f );
		const float keyHeight = 30.0f;
		const float actionWidth = TextWidth( g_nightglassBodyFont.fontInfoMedium, 24.0f, actionFont, action.c_str() );
		const float gap = 13.0f;
		const float totalWidth = keyWidth + gap + actionWidth;
		const float x = 960.0f - totalWidth * 0.5f;
		const float y = 568.0f;

		Rect( x - 12.0f, y - 6.0f, totalWidth + 24.0f, keyHeight + 12.0f, Night( 0.78f ) );
		Rect( x - 12.0f, y - 6.0f, 3.0f, keyHeight + 12.0f, BrassHi( 0.86f ) );
		Rect( x, y, keyWidth, keyHeight, Rgb( 17, 36, 40, 1.0f ) );
		FrameRect( x, y, keyWidth, keyHeight, 1.4f, BrassHi( 0.96f ) );
		DrawLabel( g_nightglassDisplayFont.fontInfoMedium, 24.0f, keyFont, x + keyWidth * 0.5f, y + 21.0f, keyLabel.c_str(), Paper( 1.0f ), 2 );
		DrawLabel( g_nightglassBodyFont.fontInfoMedium, 24.0f, actionFont, x + keyWidth + gap, y + 20.0f, action.c_str(), Paper( 0.98f ) );
	}
}

void Cmd_NightglassState_f( const idCmdArgs &args ) {
	idPlayer *player = gameLocal.GetLocalPlayer();
	if ( !player ) {
		common->Printf( "nightglass_state: no local player\n" );
		return;
	}
	player->DumpNightglassState();
}
