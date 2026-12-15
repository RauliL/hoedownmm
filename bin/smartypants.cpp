#include <hoedownmm/html.hpp>

#include "buffer.hpp"

#include "common.hpp"
/*#include <ctime>*/

using namespace hoedown;


/* FEATURES INFO / DEFAULTS */

#define DEF_IUNIT 1024
#define DEF_OUNIT 64


/* PRINT HELP */

void
print_help(const char *basename)
{
	/* usage */
	std::printf("Usage: %s [OPTION]... [FILE]\n\n", basename);

	/* description */
	std::printf("Apply SmartyPants smart punctuation to the HTML in FILE (or standard input), and output the resulting HTML to standard output.\n\n");

	/* main options */
	std::printf("Main options:\n");
	print_option('T', "time", "Show time spent in SmartyPants processing.");
	print_option('i', "input-unit=N", "Reading block size. Default is " str(DEF_IUNIT) ".");
	print_option('o', "output-unit=N", "Writing block size. Default is " str(DEF_OUNIT) ".");
	print_option('h', "help", "Print this help text.");
	print_option('v', "version", "Print Hoedown version.");
	std::printf("\n");

	/* ending */
	std::printf("Options are processed in order, so in case of contradictory options the last specified stands.\n\n");

	std::printf("When FILE is '-', read standard input. If no FILE was given, read standard input. Use '--' to signal end of option parsing. "
	       "Exit status is 0 if no errors occurred, 1 with option parsing errors, 4 with memory allocation errors or 5 with I/O errors.\n\n");
}


/* OPTION PARSING */

struct option_data {
	char *basename;
	bool done;

	/* time reporting */
	bool show_time;

	/* I/O */
	std::size_t iunit;
	std::size_t ounit;
	const char *filename;
};

int
parse_short_option(char opt, char *next, void *opaque)
{
	struct option_data *data = static_cast<struct option_data *>(opaque);
	long int num = 0;
	bool isNum = next ? parseint(next, &num) : false;

	if (opt == 'h') {
		print_help(data->basename);
		data->done = true;
		return 0;
	}

	if (opt == 'v') {
		print_version();
		data->done = true;
		return 0;
	}

	if (opt == 'T') {
		data->show_time = true;
		return 1;
	}

	/* options requiring value */
	/* FIXME: add validation */

	if (opt == 'i' && isNum) {
		data->iunit = num;
		return 2;
	}

	if (opt == 'o' && isNum) {
		data->ounit = num;
		return 2;
	}

	std::fprintf(stderr, "Wrong option '-%c' found.\n", opt);
	return 0;
}

int
parse_long_option(char *opt, char *next, void *opaque)
{
	struct option_data *data = static_cast<struct option_data *>(opaque);
	long int num = 0;
	bool isNum = next ? parseint(next, &num) : false;

	if (std::strcmp(opt, "help")==0) {
		print_help(data->basename);
		data->done = true;
		return 0;
	}

	if (std::strcmp(opt, "version")==0) {
		print_version();
		data->done = true;
		return 0;
	}

	if (std::strcmp(opt, "time")==0) {
		data->show_time = true;
		return 1;
	}

	/* FIXME: validation */

	if (std::strcmp(opt, "input-unit")==0 && isNum) {
		data->iunit = num;
		return 2;
	}
	if (std::strcmp(opt, "output-unit")==0 && isNum) {
		data->ounit = num;
		return 2;
	}

	std::fprintf(stderr, "Wrong option '--%s' found.\n", opt);
	return 0;
}

int
parse_argument(int argn, char *arg, bool is_forced, void *opaque)
{
	struct option_data *data = static_cast<struct option_data *>(opaque);

	if (argn == 0) {
		/* Input file */
		if (std::strcmp(arg, "-")!=0 || is_forced) data->filename = arg;
		return 1;
	}

	std::fprintf(stderr, "Too many arguments.\n");
	return 0;
}


/* MAIN LOGIC */

int
main(int argc, char **argv)
{
	struct option_data data;
	/*struct timespec start, end;*/
	std::FILE *file = stdin;

	/* Parse options */
	data.basename = argv[0];
	data.done = false;
	data.show_time = false;
	data.iunit = DEF_IUNIT;
	data.ounit = DEF_OUNIT;
	data.filename = nullptr;

	argc = parse_options(argc, argv, parse_short_option, parse_long_option, parse_argument, &data);
	if (data.done) return 0;
	if (!argc) return 1;

	/* Open input file, if needed */
	if (data.filename) {
		file = open_input(data.filename);
		if (!file) {
			char message[128];
			std::fprintf(stderr, "Unable to open input file \"%s\": %s\n", data.filename, errno_message(message, sizeof message));
			return 5;
		}
	}

	/* Read everything */
	buffer input;
	input.reserve(data.iunit);

	while (!std::feof(file)) {
		if (std::ferror(file)) {
			std::fprintf(stderr, "I/O errors found while reading input.\n");
			return 5;
		}
		const std::size_t before = input.size();
		input.resize(before + data.iunit);
		const std::size_t nread = std::fread(input.data() + before, 1, data.iunit, file);
		input.resize(before + nread);
	}

	if (file != stdin) std::fclose(file);

	/* Perform SmartyPants processing */
	buffer output;
	output.reserve(data.ounit);

	/*clock_gettime(CLOCK_MONOTONIC, &start);*/
	html_smartypants(&output, input.data(), input.size());
	/*clock_gettime(CLOCK_MONOTONIC, &end);*/

	/* Write the result to stdout */
	(void)std::fwrite(output.data(), 1, output.size(), stdout);

	/* Show rendering time */
	if (data.show_time) {
		/*TODO: enable this
		long long elapsed = (end.tv_sec - start.tv_sec)*1e9 + (end.tv_nsec - start.tv_nsec);
		if (elapsed < 1e9)
			fprintf(stderr, "Time spent on rendering: %.2f ms.\n", ((double)elapsed)/1e6);
		else
			fprintf(stderr, "Time spent on rendering: %.3f s.\n", ((double)elapsed)/1e9);
		*/
	}

	if (std::ferror(stdout)) {
		std::fprintf(stderr, "I/O errors found while writing output.\n");
		return 5;
	}

	return 0;
}
