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

#include "bch.h"

static int leading_bit(unsigned int x);
static int hamming_weight(bch_t code);

static int leading_bit(unsigned int x)
{
	if (x == 0)
		return -1;
	return 31 - __builtin_clz(x);
}

bch_t bch_check(bch_t g, bch_t code)
{
	if (code == 0)
		return 0;
	int ncode = leading_bit(code);
	int ngen  = leading_bit(g);
	bch_t mask = 1 << ncode;
	for (int i = ncode-ngen; i >= 0; i--, mask >>= 1)
		if (code & mask)
			code ^= g << i;
	return code;
}

bch_t bch_encode(bch_t g, bch_t code)
{
	int ngen  = leading_bit(g);
	code <<= ngen;
	return code ^ bch_check(g, code);
}

static int hamming_weight(bch_t code)
{
	return __builtin_popcount(code);
}

// return the value of n_bits bits whose code word differs from code by at
// most 3 bits, or -1 if there is none; there cannot be two such values
// since any two code words differ by at least 7 bits (format information)
// or 8 bits (version information)
bch_t bch_decode(bch_t g, bch_t code, int n_bits)
{
	for (bch_t v = 0; v < (1 << n_bits); v++)
		if (hamming_weight(code ^ bch_encode(g, v)) <= 3)
			return v;
	return -1;
}
