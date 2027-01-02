/* darkmod_image_diff: compare two JPEG screenshots with tolerance.
 *
 * Usage:
 *   darkmod_image_diff BASELINE CANDIDATE [--max-mae=2.0]
 *                       [--max-bad-fraction=0.01] [--pixel-threshold=16]
 *
 * Exit codes: 0 accepted, 1 difference over tolerance, 2 usage/read/format error.
 * This is a small standalone program: it links only libjpeg and its source
 * lives under tests/golden, which is not part of the engine target.
 *
 * It is written in C because the bundled libjpeg headers only expose their
 * prototypes when the including translation unit is not compiled with a
 * zero-argument declaration from the bundled configuration.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>

typedef struct image_s {
	int width;
	int height;
	unsigned char *rgb;
} Image;

static int LoadJpeg( const char *path, Image *image, char *error, size_t errorSize ) {
	FILE *file;
	struct jpeg_decompress_struct info;
	struct jpeg_error_mgr errorManager;
	unsigned char *row;
	JSAMPROW rowPointer;

	image->width = 0;
	image->height = 0;
	image->rgb = NULL;

	file = fopen( path, "rb" );
	if ( !file ) {
		snprintf( error, errorSize, "cannot open %s", path );
		return 0;
	}

	info.err = jpeg_std_error( &errorManager );
	jpeg_create_decompress( &info );
	jpeg_stdio_src( &info, file );

	if ( jpeg_read_header( &info, TRUE ) != JPEG_HEADER_OK ) {
		jpeg_destroy_decompress( &info );
		fclose( file );
		snprintf( error, errorSize, "not a JPEG: %s", path );
		return 0;
	}

	info.out_color_space = JCS_RGB;
	jpeg_start_decompress( &info );

	image->width = (int)info.output_width;
	image->height = (int)info.output_height;
	image->rgb = (unsigned char *)malloc( (size_t)image->width * image->height * 3 );
	row = (unsigned char *)malloc( (size_t)image->width * 3 );
	if ( !image->rgb || !row ) {
		free( row );
		free( image->rgb );
		image->rgb = NULL;
		jpeg_destroy_decompress( &info );
		fclose( file );
		snprintf( error, errorSize, "out of memory reading %s", path );
		return 0;
	}

	while ( info.output_scanline < info.output_height ) {
		rowPointer = row;
		jpeg_read_scanlines( &info, &rowPointer, 1 );
		memcpy( image->rgb + (size_t)( info.output_scanline - 1 ) * image->width * 3,
				row, (size_t)image->width * 3 );
	}

	free( row );
	jpeg_finish_decompress( &info );
	jpeg_destroy_decompress( &info );
	fclose( file );
	return 1;
}

static int ParseFloat( const char *text, double *value ) {
	char *end = NULL;
	*value = strtod( text, &end );
	return end != text && end && *end == '\0' && isfinite( *value );
}

static void Usage( void ) {
	fprintf( stderr,
		"usage: darkmod_image_diff BASELINE CANDIDATE [--max-mae=2.0] "
		"[--max-bad-fraction=0.01] [--pixel-threshold=16]\n" );
}

int main( int argc, char **argv ) {
	const char *baselinePath;
	const char *candidatePath;
	double maxMeanAbsoluteError = 2.0;
	double maxBadFraction = 0.01;
	int pixelThreshold = 16;
	Image baseline, candidate;
	char error[512];
	double meanAbsoluteError, badFraction;
	unsigned long long absSum = 0;
	unsigned long long badPixels = 0;
	size_t pixelCount, i;
	int maxChannelDifference = 0;
	int accepted;
	int arg;

	if ( argc == 2 && ( strcmp( argv[1], "--help" ) == 0 || strcmp( argv[1], "-h" ) == 0 ) ) {
		Usage();
		return 0;
	}
	if ( argc < 3 ) {
		Usage();
		return 2;
	}

	baselinePath = argv[1];
	candidatePath = argv[2];

	for ( arg = 3; arg < argc; ++arg ) {
		double value = 0.0;
		if ( strncmp( argv[arg], "--max-mae=", 10 ) == 0 && ParseFloat( argv[arg] + 10, &value ) ) {
			maxMeanAbsoluteError = value;
		} else if ( strncmp( argv[arg], "--max-bad-fraction=", 19 ) == 0 && ParseFloat( argv[arg] + 19, &value ) ) {
			maxBadFraction = value;
		} else if ( strncmp( argv[arg], "--pixel-threshold=", 18 ) == 0 && ParseFloat( argv[arg] + 18, &value ) ) {
			pixelThreshold = (int)value;
		} else {
			fprintf( stderr, "darkmod_image_diff: bad argument '%s'\n", argv[arg] );
			Usage();
			return 2;
		}
	}

	if ( !LoadJpeg( baselinePath, &baseline, error, sizeof( error ) ) ) {
		fprintf( stderr, "darkmod_image_diff: %s\n", error );
		return 2;
	}
	if ( !LoadJpeg( candidatePath, &candidate, error, sizeof( error ) ) ) {
		fprintf( stderr, "darkmod_image_diff: %s\n", error );
		free( baseline.rgb );
		return 2;
	}

	if ( baseline.width != candidate.width || baseline.height != candidate.height ) {
		fprintf( stderr,
			"darkmod_image_diff: size mismatch: baseline %dx%d, candidate %dx%d\n",
			baseline.width, baseline.height, candidate.width, candidate.height );
		free( baseline.rgb );
		free( candidate.rgb );
		return 2;
	}

	pixelCount = (size_t)baseline.width * baseline.height;
	for ( i = 0; i < pixelCount; ++i ) {
		int pixelMax = 0;
		int channel;
		for ( channel = 0; channel < 3; ++channel ) {
			const int a = baseline.rgb[i * 3 + channel];
			const int b = candidate.rgb[i * 3 + channel];
			const int difference = a > b ? a - b : b - a;
			absSum += difference;
			if ( difference > pixelMax ) {
				pixelMax = difference;
			}
		}
		if ( pixelMax > maxChannelDifference ) {
			maxChannelDifference = pixelMax;
		}
		if ( pixelMax > pixelThreshold ) {
			++badPixels;
		}
	}

	meanAbsoluteError = (double)absSum / ( (double)pixelCount * 3.0 );
	badFraction = (double)badPixels / (double)pixelCount;
	accepted = meanAbsoluteError <= maxMeanAbsoluteError && badFraction <= maxBadFraction;

	free( baseline.rgb );
	free( candidate.rgb );

	printf(
		"darkmod_image_diff: %dx%d  MAE %.4f (limit %.4f)  "
		"pixels over %d: %.4f%% (limit %.4f%%)  max channel diff %d\n",
		baseline.width, baseline.height, meanAbsoluteError, maxMeanAbsoluteError,
		pixelThreshold, badFraction * 100.0, maxBadFraction * 100.0, maxChannelDifference
	);
	printf( "darkmod_image_diff: %s\n", accepted ? "ACCEPT" : "REJECT" );
	return accepted ? 0 : 1;
}
