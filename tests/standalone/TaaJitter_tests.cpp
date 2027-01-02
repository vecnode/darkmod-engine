#include "doctest/doctest.h"
#include "TaaJitter.h"
#include <cmath>

// The TAA jitter is a Halton(2,3) sequence centred on zero, sampled over eight
// phases. These cases pin the sequence so a change to it is deliberate.

TEST_CASE( "TaaJitter: Halton base 2 sequence" )
{
	const float expected[] = { 0.5f, 0.25f, 0.75f, 0.125f, 0.625f, 0.375f, 0.875f, 0.0625f };
	for ( int i = 0; i < 8; ++i ) {
		CHECK( TaaHalton( i + 1, 2 ) == doctest::Approx( expected[i] ) );
	}
	CHECK( TaaHalton( 0, 2 ) == 0.0f );
}

TEST_CASE( "TaaJitter: Halton base 3 sequence" )
{
	const float expected[] = {
		1.0f / 3.0f, 2.0f / 3.0f, 1.0f / 9.0f, 4.0f / 9.0f,
		7.0f / 9.0f, 2.0f / 9.0f, 5.0f / 9.0f, 8.0f / 9.0f
	};
	for ( int i = 0; i < 8; ++i ) {
		CHECK( TaaHalton( i + 1, 3 ) == doctest::Approx( expected[i] ) );
	}
	CHECK( TaaHalton( 0, 3 ) == 0.0f );
}

TEST_CASE( "TaaJitter: eight centred phases stay in the pixel and are distinct" )
{
	for ( int phase = 0; phase < 8; ++phase ) {
		const float x = TaaHalton( phase + 1, 2 ) - 0.5f;
		const float y = TaaHalton( phase + 1, 3 ) - 0.5f;
		CHECK( x >= -0.5f );
		CHECK( x < 0.5f );
		CHECK( y >= -0.5f );
		CHECK( y < 0.5f );

		for ( int other = phase + 1; other < 8; ++other ) {
			const float ox = TaaHalton( other + 1, 2 );
			const float oy = TaaHalton( other + 1, 3 );
			const float dx = x - ( ox - 0.5f );
			const float dy = y - ( oy - 0.5f );
			const bool distinct = std::fabs( dx ) > 1e-6f || std::fabs( dy ) > 1e-6f;
			CHECK( distinct );
		}
	}
}
