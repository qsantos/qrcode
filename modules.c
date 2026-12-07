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

#include "modules.h"

#include <stdlib.h>
#include <string.h>

#include "data.h"



// please, refer to DOCUMENTATION for technical details



static int is_data(scanner_t* scanner, byte i, byte j);

static int is_data(scanner_t* scanner, byte i, byte j)
{
	size_t s = scanner->s;

	// finders and format information
	if (i <= 8   && j <= 8) return 0; // top-left
	if (i <= 8 && j >= s-8) return 0; // top-right
	if (j <= 8 && i >= s-8) return 0; // bottom-left

	if (scanner->v >= 7)
	{
		// version information
		if (i < 6 && j >= s-11) return 0; // top-right
		if (j < 6 && i >= s-11) return 0; // bottom-left
	}

	// timings
	if (i == 6) return 0;
	if (j == 6) return 0;

	// alignments
	if (i <= 8 && j >= s-10) return 1;
	if (j <= 8 && i >= s-10) return 1;
	int coll_x = 0;
	for (const byte* a = pattern_alignment_pos[scanner->v]; *a && !coll_x; a++)
		coll_x = (*a-2 <= i && i <= *a+2);
	int coll_y = 0;
	for (const byte* a = pattern_alignment_pos[scanner->v]; *a && !coll_y; a++)
		coll_y = (*a-2 <= j && j <= *a+2);

	return !(coll_x && coll_y);
}

void next_bit(scanner_t* scanner)
{
	size_t i = scanner->i;
	size_t j = scanner->j;

	// next bit
	do
	{
		if ((j/2) % 2 == 0)
		{
			if (j % 2 == (j<6) || i >= scanner->s-1)
			{
				j--;
			}
			else
			{
				i++;
				j++;
			}
		}
		else
		{
			if (j % 2 == (j<6) || i == 0)
			{
				j--;
			}
			else
			{
				i--;
				j++;
			}
		}
	}
	while (!is_data(scanner,i,j));

	scanner->i = i;
	scanner->j = j;
}

void skip_bits(scanner_t* scanner, size_t n)
{
	while (n--)
		next_bit(scanner);
}

byte mask(byte m, size_t i, size_t j)
{
	switch (m)
	{
	case 0: return 0 == (i+j)%2;
	case 1: return 0 == i%2;
	case 2: return 0 == j%3;
	case 3: return 0 == (i+j)%3;
	case 4: return 0 == (i/2+j/3)%2;
	case 5: return 0 == (i*j)%2 + (i*j)%3;
	case 6: return 0 == ((i*j)%2+(i*j)%3)%2;
	case 7: return 0 == ((i*j)%3+(i+j)%2)%2;
	default: return 0;
	}
}

byte mask_if_content(scanner_t* scanner, byte m, size_t i, size_t j)
{
	byte bit = P(i,j);
	if (is_data(scanner, i, j))
		bit ^= mask(m, i, j);
	return bit;
}
// whether the modules from..to-1 of a line are all light
// (modules outside the symbol are light)
static int all_light(const byte* line, int s, int from, int to)
{
	for (int k = from; k < to; k++)
		if (0 <= k && k < s && line[k])
			return 0;
	return 1;
}

// penalty of a single row or column, for rules N_1 and N_3
static int line_penalty(const byte* line, int s)
{
	int score = 0;

	// N_1: 3 for each run of 5 modules of the same color,
	// plus 1 for each additional module
	int run = 1;
	for (int k = 1; k <= s; k++)
	{
		if (k < s && line[k] == line[k-1])
		{
			run++;
			continue;
		}
		if (run >= 5)
			score += 3 + (run - 5);
		run = 1;
	}

	// N_3: 40 for each 1:1:3:1:1 pattern (like in finder patterns)
	// preceded or followed by 4 light modules
	static const byte pattern[7] = { 1,0,1,1,1,0,1 };
	for (int k = 0; k + 7 <= s; k++)
	{
		if (memcmp(line + k, pattern, 7) != 0)
			continue;
		if (all_light(line, s, k - 4, k))
			score += 40;
		if (all_light(line, s, k + 7, k + 11))
			score += 40;
	}

	return score;
}

#define B(i,j) mask_if_content(scanner, m, i, j)
int mask_grade(scanner_t* scanner, byte m)
{
	size_t s = scanner->s;
	int score = 0;

	// N_1 and N_3
	byte line[177];
	for (size_t i = 0; i < s; i++)
	{
		// row
		for (size_t j = 0; j < s; j++)
			line[j] = B(i,j);
		score += line_penalty(line, s);

		// column
		for (size_t j = 0; j < s; j++)
			line[j] = B(j,i);
		score += line_penalty(line, s);
	}

	// N_2
	// just adding 3 for each 2x2 block (with overlap)
	for (size_t i = 0; i < s-1; i++)
		for (size_t j = 0; j < s-1; j++)
		{
			byte bit00 = B(i+0,j+0);
			byte bit01 = B(i+0,j+1);
			byte bit10 = B(i+1,j+0);
			byte bit11 = B(i+1,j+1);
			if (bit00 == bit01 && bit10 == bit11 && bit00 == bit10)
				score += 3;
		}

	// N_4
	// 10 for each full 5% of deviation from 50% of dark modules
	int n_dark = 0;
	for (size_t i = 0; i < s; i++)
		for (size_t j = 0; j < s; j++)
			if (B(i,j))
				n_dark++;
	int n_total = s*s;
	score += 10 * (abs(20*n_dark - 10*n_total) / n_total);

	return score;
}

void mask_apply(scanner_t* scanner, byte m)
{
	size_t s = scanner->s;
	for (size_t i = 0; i < s; i++)
		for (size_t j = 0; j < s; j++)
			if (is_data(scanner, i, j))
				P(i,j) ^= mask(m, i, j);
}

byte get_codeword(scanner_t* scanner)
{
	byte res = 0;
	byte m = scanner->m;
	for (int i = 0; i < 8; i++)
	{
		size_t i = scanner->i;
		size_t j = scanner->j;

		res *= 2;
		res += P(i,j) ^ mask(m, i, j);
		next_bit(scanner);
	}

	return res;
}

void put_codeword(scanner_t* scanner, byte w)
{
	for (int i = 7; i >= 0; i--)
	{
		byte bit = (w>>i) & 1;

		P(scanner->i, scanner->j) = bit;
		next_bit(scanner);
	}
}
