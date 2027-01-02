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
#version 330

in vec2 var_TexCoord;
out vec4 draw_Color;

uniform sampler2D u_currentColor;
uniform sampler2D u_depthTexture;
uniform sampler2D u_history;
uniform mat4 u_inverseViewProjection;
uniform mat4 u_previousViewProjection;
uniform vec2 u_resolution;
uniform float u_blendWeight;
uniform float u_historyValid;

// Camera-only TAA: reconstruct the current pixel's world position from depth
// and project it with the previous frame's (jittered) view-projection. There
// are no per-object motion vectors yet.
void main() {
	// gl_FragCoord and the FBO attachments share the lower-left origin, so
	// this is the UV of the pixel being shaded in render-resolution space.
	vec2 uv = gl_FragCoord.xy / u_resolution;
	vec4 current = texture( u_currentColor, uv );

	if ( u_historyValid < 0.5 ) {
		draw_Color = current;
		return;
	}

	float depth = texture( u_depthTexture, uv ).r;
	// The far plane is at infinity in this projection; do not reproject it.
	if ( depth > 0.99999 ) {
		draw_Color = current;
		return;
	}

	vec4 ndc = vec4( uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0 );
	vec4 world = u_inverseViewProjection * ndc;
	if ( abs( world.w ) < 1e-7 ) {
		draw_Color = current;
		return;
	}
	world /= world.w;

	vec4 previousClip = u_previousViewProjection * world;
	if ( previousClip.w <= 0.0 ) {
		draw_Color = current;
		return;
	}
	vec2 previousUv = previousClip.xy / previousClip.w * 0.5 + 0.5;
	if ( any( lessThan( previousUv, vec2( 0.0 ) ) ) || any( greaterThan( previousUv, vec2( 1.0 ) ) ) ) {
		draw_Color = current;
		return;
	}

	vec3 history = texture( u_history, previousUv ).rgb;

	// Clamp history to the current frame's 3x3 neighbourhood to reject stale
	// samples after a cut or when a moving object uncovers something.
	vec3 historyMin = current.rgb;
	vec3 historyMax = current.rgb;
	vec2 texel = 1.0 / u_resolution;
	for ( int y = -1; y <= 1; ++y ) {
		for ( int x = -1; x <= 1; ++x ) {
			if ( x == 0 && y == 0 ) {
				continue;
			}
			vec3 neighbour = texture( u_currentColor, uv + vec2( float( x ), float( y ) ) * texel ).rgb;
			historyMin = min( historyMin, neighbour );
			historyMax = max( historyMax, neighbour );
		}
	}
	history = clamp( history, historyMin, historyMax );

	vec3 result = mix( history, current.rgb, clamp( u_blendWeight, 0.0, 1.0 ) );
	draw_Color = vec4( result, current.a );
}
