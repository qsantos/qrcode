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

#include "decoder.h"

#include <stdlib.h>

#include "blocks.h"
#include "bch.h"
#include "data.h"



// please, refer to DOCUMENTATION for technical details



static void check_finder(scanner_t* scanner, size_t i, size_t j)
{
	for (size_t ki = 0; ki < 7; ki++)
	for (size_t kj = 0; kj < 7; kj++)
		if (P(i+ki,j+kj) != pattern_finder[ki][kj])
		{
			fprintf(stderr, "Invalid finder at (%zu,%zu)\n", i, j);
			exit(1);
		}
}
// format and version information are stored twice: use whichever copy
// could be decoded, and return -1 if none could or if they disagree
static bch_t either_copy(bch_t copy1, bch_t copy2)
{
	if (copy1 < 0)
		return copy2;
	if (copy2 < 0)
		return copy1;
	return copy1 == copy2 ? copy1 : -1;
}

// read a value of n bits and check that it is at most max
static unsigned int get_value(scanner_t* scanner, size_t n, unsigned int max)
{
	unsigned int c = get_bits(scanner, n);
	if (c > max)
	{
		fprintf(stderr, "Invalid value '%u' in data\n", c);
		exit(1);
	}
	return c;
}

void qrc_decode(scanner_t* scanner)
{
	// size
	size_t s = scanner->s;

	// version (validated before reading any module)
	if (s < 21)
	{
		fprintf(stderr, "Image too small\n");
		exit(1);
	}
	size_t v = s - 17;
	if (v % 4 != 0)
	{
		fprintf(stderr, "Invalid image size\n");
		exit(1);
	}
	v /= 4;
	if (!(1 <= v && v <= 40))
	{
		fprintf(stderr, "Unsupported version '%zu'\n", v);
		exit(1);
	}
	scanner->v = v;

	// finders
	check_finder(scanner, 0, 0);
	check_finder(scanner, s-7, 0);
	check_finder(scanner, 0, s-7);

	// version information
	if (v >= 7)
	{
		bch_t version1 = 0;
		bch_t version2 = 0;
		for (int i = 5; i >= 0; i--)
			for (int j = 2; j >= 0; j--)
			{
				version1 = 2*version1 + P(i, s-11+j);
				version2 = 2*version2 + P(s-11+j, i);
			}
		version1 = bch_decode(bch_version_gen, version1 ^ bch_version_mask, 6);
		version2 = bch_decode(bch_version_gen, version2 ^ bch_version_mask, 6);

		bch_t version = either_copy(version1, version2);
		if (version < 0)
		{
			fprintf(stderr, "Version information corrupted\n");
			exit(1);
		}

		if (version != (bch_t) v)
		{
			fprintf(stderr, "Version information mismatches size\n");
			exit(1);
		}
	}


	// BEGIN format information

	// top-left
	bch_t format1 = 0;
	for (int i = 0; i <= 5; i++)
		format1 = 2*format1 + P(8,i);
	format1 = 2*format1 + P(8,7);
	format1 = 2*format1 + P(8,8);
	format1 = 2*format1 + P(7,8);
	for (int i = 5; i >= 0; i--)
		format1 = 2*format1 + P(i,8);
	format1 = bch_decode(bch_format_gen, format1 ^ bch_format_mask, 5);

	// bottom-left and top-right
	bch_t format2 = 0;
	for (int i = 1; i <= 7; i++)
		format2 = 2*format2 + P(s-i,8);
	for (int i = 8; i >= 1; i--)
		format2 = 2*format2 + P(8,s-i);
	format2 = bch_decode(bch_format_gen, format2 ^ bch_format_mask, 5);

	bch_t format = either_copy(format1, format2);
	if (format < 0)
	{
		fprintf(stderr, "Format information corrupted\n");
		exit(1);
	}

	// END format information


	scanner->m = format & 0x7; // mask
	scanner->c = code_to_ecl[format >> 3]; // Error Correction Level

	if (scanner->verbosity >= 1)
		printf("Version %zu-%c (mask %d)\n", v, "LMQH"[scanner->c], scanner->m);

	// decode data
	scanner->block_cur = 0;
	scanner->bits_left = 8 * data_codewords(v, scanner->c);
	while (1)
	{
		// the END marker can be omitted when there is no room left for it
		if (scanner->bits_left < 4)
			break;

		byte enc = get_bits(scanner, 4);
		if (enc == 0) // END
			break;
		if (enc != 1 && enc != 2 && enc != 4)
		{
			fprintf(stderr, "Unsupported encoding '%u'\n", enc);
			exit(1);
		}

		size_t len = get_bits(scanner, lenbits[enc][version_range[v]]);
		if (enc == 1) // numeric
		{
			for (; len>=3; len-=3)
			{
				unsigned int c = get_value(scanner, 10, 999);
				printf("%u", (c/100) % 10);
				printf("%u", (c/ 10) % 10);
				printf("%u", (c/  1) % 10);
			}
			if (len == 2)
			{
				unsigned int c = get_value(scanner, 7, 99);
				printf("%u", c/10);
				printf("%u", c%10);
			}
			else if (len == 1)
			{
				unsigned int c = get_value(scanner, 4, 9);
				printf("%u", c);
			}
		}
		else if (enc == 2) // alphanumeric
		{
			for (; len >= 2; len-=2)
			{
				unsigned int c = get_value(scanner, 11, 45*45 - 1);
				printf("%c", charset_alpha[c/45]);
				printf("%c", charset_alpha[c%45]);
			}
			if (len == 1)
			{
				unsigned int c = get_value(scanner, 6, 44);
				printf("%c", charset_alpha[c]);
			}
		}
		else // byte
		{
			for (size_t i = 0; i < len; i++)
			{
				byte c = get_bits(scanner, 8);
				printf("%c", c);
			}
		}
	}
	printf("\n");
}
