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

#include <stdlib.h>
#include <string.h>

#include "pbm.h"
#include "encoder.h"
#include "decoder.h"



// please, refer to DOCUMENTATION for technical details



static char* readfile(FILE* f)
{
	size_t n = 0;
	size_t a = 1024;
	char* ret = NULL;
	while (1)
	{
		// Not a memory leak if realloc fails since we just terminate
		// cppcheck-suppress memleakOnRealloc
		ret = realloc(ret, a);
		if (ret == NULL)
		{
			fprintf(stderr, "Could not allocate memory\n");
			exit(1);
		}
		n += fread(ret + n, 1, a - 1 - n, f); // keep room for the final '\0'
		if (n < a - 1)
			break;
		a *= 2;
	}
	if (ferror(f))
	{
		fprintf(stderr, "Could not read file\n");
		exit(1);
	}
	ret[n] = '\0';
	if (strlen(ret) != n)
	{
		fprintf(stderr, "Cannot encode NUL characters\n");
		exit(1);
	}
	return ret;
}
static void usage(char* name)
{
	fprintf(stderr,
		"Usage: %s [option]... action [--] [data]\n"
		"QR-Code decoder\n"
		"\n"
		"  -V, --version       display the version of this program\n"
		"  -h, --help          print this help\n"
		"\n"
		"  -e, --encode        encode to QR-code (data is a string)\n"
		"  -f, --encfile       encode to QR-code (data is a file)\n"
		"  -d, --decode        decode from QR-code (data is a file)\n"
		"  -n, --use-netpbm    use the netpbm representation instead of ascii characters\n"
		"\n"
		"  -v  --verbose  increase verbosity\n"
		, name);
}
int main(int argc, char** argv)
{
	scanner_t scanner = { 0 };

	int curarg = 1;
	int action = 0; // 1 = encode string, 2 = encode file, 3 = decode file
	const char* data = NULL;
	int end_of_options = 0;
	while (curarg < argc)
	{
		const char* arg = argv[curarg++];

		if (end_of_options || arg[0] != '-')
		{
			if (data != NULL)
			{
				fprintf(stderr, "Too many arguments\n");
				usage(argv[0]);
				exit(1);
			}
			data = arg;
		}
		else if (strcmp(arg, "--") == 0)
		{
			end_of_options = 1;
		}
		else if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0)
		{
			usage(argv[0]);
			exit(0);
		}
		else if (strcmp(arg, "--version") == 0 || strcmp(arg, "-V") == 0)
		{
			fprintf(stderr, "qrdecoder version 0.1\n");
			fprintf(stderr, "Compiled on %s at %s\n", __DATE__, __TIME__);
			exit(0);
		}
		else if (strcmp(arg, "--verbose") == 0 || strcmp(arg, "-v") == 0)
		{
			scanner.verbosity = 1;
		}
		else if (strcmp(arg, "--use-netpbm") == 0 || strcmp(arg, "-n") == 0)
		{
			scanner.use_netpbm = 1;
		}
		else if (strcmp(arg, "--encode") == 0 || strcmp(arg, "-e") == 0)
		{
			action = 1;
		}
		else if (strcmp(arg, "--encfile") == 0 || strcmp(arg, "-f") == 0)
		{
			action = 2;
		}
		else if (strcmp(arg, "--decode") == 0 || strcmp(arg, "-d") == 0)
		{
			action = 3;
		}
		else
		{
			fprintf(stderr, "Unknown option '%s'\n", arg);
			usage(argv[0]);
			exit(1);
		}
	}

	if (action == 0)
	{
		fprintf(stderr, "No action specified\n");
		exit(1);
	}
	else if (action == 1) // encode
	{
		if (data == NULL) {
			fprintf(stderr, "--encode requires data to be passed as an argument\n");
			usage(argv[0]);
			exit(1);
		}
		qrc_encode(&scanner, data);
	}
	else if (action == 2) // encfile
	{
		FILE* f = data ? fopen(data, "r") : stdin;
		if (!f)
		{
			fprintf(stderr, "Could not read file '%s'\n", data);
			exit(1);
		}
		char* str = readfile(f);
		if (f != stdin)
			fclose(f);
		qrc_encode(&scanner, str);
		free(str);
	}
	else if (action == 3) // decode
	{
		FILE* f = data ? fopen(data, "r") : stdin;
		if (!f)
		{
			fprintf(stderr, "Could not open file '%s'\n", data);
			exit(1);
		}
		load_pbm(&scanner, f);
		if (f != stdin)
			fclose(f);
		qrc_decode(&scanner);
	}

	free(scanner.d);
	return 0;
}
