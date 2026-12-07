/*\
 *  Yes, This Is Another Barcode Reader
 *  Copyright (C) 2013 Quentin SANTOS
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
\*/

#include "pbm.h"

#include <ctype.h>
#include <stdlib.h>



// please, refer to DOCUMENTATION for technical details



// the largest QR-code (version 40) is 177 modules wide
#define MAX_SIZE 177

static void fail(const char* msg)
{
	fprintf(stderr, "%s\n", msg);
	exit(1);
}

// return the next character that is not whitespace or part of a comment
static int next_token_char(FILE* f)
{
	while (1)
	{
		int c = fgetc(f);
		if (c == '#') // skip comments
			while (c != '\n' && c != EOF)
				c = fgetc(f);
		if (c == EOF)
			fail("Unexpected end of file");
		if (!isspace(c))
			return c;
	}
}

// read the width or the height of the image
static size_t read_size(FILE* f)
{
	int c = next_token_char(f);
	if (!isdigit(c))
		fail("Expected a number in PBM header");

	size_t res = 0;
	while (isdigit(c))
	{
		res = 10*res + (c - '0');
		if (res > MAX_SIZE)
			fail("Image too large");
		c = fgetc(f);
	}
	// the single whitespace character after the number has been consumed
	return res;
}

// read a pixel of a plain PBM file (P1); whitespace between pixels is optional
static byte read_plain_pixel(FILE* f)
{
	int c = next_token_char(f);
	if (c != '0' && c != '1')
		fail("Expected 0 or 1 for a pixel");
	return c - '0';
}

// read a pixel of a raw PBM file (P4)
static byte read_raw_pixel(FILE* f, byte* buf, size_t* buf_avail)
{
	if (!*buf_avail)
	{
		if (fread(buf, 1, 1, f) != 1)
			fail(feof(f) ? "Unexpected end of file" : "Error reading file");
		*buf_avail = 8;
	}
	return (*buf >> (--(*buf_avail))) & 1;
}

void load_pbm(scanner_t* scanner, FILE* f)
{
	if (fgetc(f) != 'P')
		fail("Not a PBM file");
	int format = fgetc(f); // reads format (1-6)

	size_t w = read_size(f);
	size_t h = read_size(f);

	if (w != h)
	{
		fprintf(stderr, "I only handle square images\n");
		exit(1);
	}

	byte* d = (byte*) malloc(sizeof(byte) * w*h);
	if (!d)
	{
		fprintf(stderr, "Could not allocate memory\n");
		exit(1);
	}

	scanner->d = d;
	scanner->s = w;

	if (format == '1')
	{
		for (size_t i = 0; i < h; i++)
		for (size_t j = 0; j < w; j++)
			P(i, j) = read_plain_pixel(f);
	}
	else if (format == '4')
	{
		byte buf = 0;
		size_t buf_avail = 0;
		for (size_t i = 0; i < h; i++)
		{
			for (size_t j = 0; j < w; j++)
				P(i, j) = read_raw_pixel(f, &buf, &buf_avail);
			buf_avail = 0;
		}
	}
	else
	{
		fprintf(stderr, "Unsupported format '%c'\n", format);
		exit(1);
	}
}
