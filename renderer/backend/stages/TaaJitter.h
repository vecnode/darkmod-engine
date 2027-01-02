#pragma once

// Low-discrepancy subpixel jitter used by TAA for the main view.
// Returns the radix-base Van der Corput value of index in [0, 1).
// Kept header-only and engine-free so it can be unit tested standalone.
inline float TaaHalton( int index, int base ) {
	float result = 0.0f;
	float fraction = 1.0f;
	while ( index > 0 ) {
		fraction /= base;
		result += fraction * ( index % base );
		index /= base;
	}
	return result;
}
