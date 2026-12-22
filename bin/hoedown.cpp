#include "document.hpp"
#include <hoedownmm.hpp>

#include "buffer.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>

#define str(x) __str(x)
#define __str(x) #x

#define count_of(arr) (sizeof(arr)/sizeof(0[arr]))

const char *
errno_message(char *buffer, std::size_t size)
{
#ifdef _MSC_VER
	if (strerror_s(buffer, size, errno) != 0)
		return "Unknown error";
	return buffer;
#else
	(void)buffer;
	(void)size;
	return std::strerror(errno);
#endif
}

std::FILE *
open_input(const char *filename)
{
#ifdef _MSC_VER
	std::FILE *file = nullptr;
	if (fopen_s(&file, filename, "r") != 0)
		return nullptr;
	return file;
#else
	return std::fopen(filename, "r");
#endif
}

bool
parseint(const char *string, long *result)
{
	char *end;
	errno = 0;
	*result = std::strtol(string, &end, 10);
	return !(*end || errno);
}

const char *
strprefix(const char *str, const char *prefix)
{
	while (*prefix) {
		if (!(*str && *str == *prefix)) return 0;
		prefix++; str++;
	}
	return str;
}

void
print_option(char short_opt, const char *long_opt, const char *description)
{
	if (short_opt)
		std::printf("  -%c, ", short_opt);
	else
		std::printf("      ");

	std::printf("--%-13s  %s\n", long_opt, description);
}

void
print_version()
{
    std::cout << "Built with Hoedown " << hoedown::version << "." << std::endl;
}

int
parse_options(
	int argc, char **argv,
	int(*parse_short_option)(char opt, char *next, void *opaque),
	int(*parse_long_option)(char *opt, char *next, void *opaque),
	int(*parse_argument)(int argn, char *arg, bool is_forced, void *opaque),
	void *opaque)
{
	int result;
	int i = 1, regular_args = 0;

	/* Parse options mixed with arguments */
	while (i < argc) {
		char *arg = argv[i];

		if (arg[0] == '-' && arg[1]) {
			char *next_arg = (i+1 < argc) ? argv[i+1] : nullptr;

			if (arg[1] == '-' && !arg[2]) {
				/* '--' signals end of options */
				i++;
				break;
			}

			if (arg[1] == '-') {
				/* Long option */
				result = parse_long_option(arg + 2, next_arg, opaque);
				if (!result) return 0;
				i += result;
			} else {
				/* Sequence of short options */
				std::size_t pos;
				for (pos = 1; arg[pos]; pos++) {
					char *next = (arg[pos+1]) ? arg + pos+1 : next_arg;
					result = parse_short_option(arg[pos], next, opaque);
					if (!result) return 0;
					if (result == 2) {
						if (next == next_arg) i++;
						break;
					}
				}
				i++;
			}
		} else {
			/* Argument */
			result = parse_argument(regular_args++, arg, 0, opaque);
			if (!result) return 0;
			i++;
		}
	}

	/* Parse rest as forced arguments */
	while (i < argc) {
		result = parse_argument(regular_args++, argv[i], 1, opaque);
		if (!result) return 0;
		i++;
	}

	return 1;
}

using namespace hoedown;


/* FEATURES INFO / DEFAULTS */

enum class renderer_type {
	html,
	html_toc
};

struct extension_category_info {
	extensions flags;
	const char *option_name;
	const char *label;
};

struct extension_info {
	extensions flag;
	const char *option_name;
	const char *description;
};

struct html_flag_info {
	html_flags flag;
	const char *option_name;
	const char *description;
};

static struct extension_category_info categories_info[] = {
	{block, "block", "Block extensions"},
	{span, "span", "Span extensions"},
	{other, "flags", "Other flags"},
	{negative, "negative", "Negative flags"},
};

static struct extension_info extensions_info[] = {
	{extensions::tables, "tables", "Parse PHP-Markdown style tables."},
	{extensions::fenced_code, "fenced-code", "Parse fenced code blocks."},
	{extensions::footnotes, "footnotes", "Parse footnotes."},

	{extensions::autolink, "autolink", "Automatically turn safe URLs into links."},
	{extensions::strikethrough, "strikethrough", "Parse ~~stikethrough~~ spans."},
	{extensions::underline, "underline", "Parse _underline_ instead of emphasis."},
	{extensions::highlight, "highlight", "Parse ==highlight== spans."},
	{extensions::quote, "quote", "Render \"quotes\" as <q>quotes</q>."},
	{extensions::superscript, "superscript", "Parse super^script."},
	{extensions::math, "math", "Parse TeX $$math$$ syntax, Kramdown style."},

	{extensions::no_intra_emphasis, "disable-intra-emphasis", "Disable emphasis_between_words."},
	{extensions::space_headers, "space-headers", "Require a space after '#' in headers."},
	{extensions::math_explicit, "math-explicit", "Instead of guessing by context, parse $inline math$ and $$always block math$$ (requires --math)."},

	{extensions::disable_indented_code, "disable-indented-code", "Don't parse indented code blocks."},
};

static struct html_flag_info html_flags_info[] = {
	{html_flags::skip_html, "skip-html", "Strip all HTML tags."},
	{html_flags::escape, "escape", "Escape all HTML."},
	{html_flags::hard_wrap, "hard-wrap", "Render each linebreak as <br>."},
};

static const char *category_prefix = "all-";
static const char *negative_prefix = "no-";

#define DEF_IUNIT 1024
#define DEF_OUNIT 64
#define DEF_MAX_NESTING 16


/* PRINT HELP */

void
print_help(const char *basename)
{
	std::size_t i;
	std::size_t e;

	/* usage */
	std::printf("Usage: %s [OPTION]... [FILE]\n\n", basename);

	/* description */
	std::printf("Process the Markdown in FILE (or standard input) and render it to standard output, using the Hoedown library. "
	       "Parsing and rendering can be customized through the options below. The default is to parse pure markdown and output HTML.\n\n");

	/* main options */
	std::printf("Main options:\n");
	print_option('n', "max-nesting=N", "Maximum level of block nesting parsed. Default is " str(DEF_MAX_NESTING) ".");
	print_option('t', "toc-level=N", "Maximum level for headers included in the TOC. Zero disables TOC (the default).");
	print_option(  0, "html", "Render HTML. The default.");
	print_option(  0, "html-toc", "Render the Table of Contents in HTML.");
	print_option('T', "time", "Show time spent in rendering.");
	print_option('i', "input-unit=N", "Reading block size. Default is " str(DEF_IUNIT) ".");
	print_option('o', "output-unit=N", "Writing block size. Default is " str(DEF_OUNIT) ".");
	print_option('h', "help", "Print this help text.");
	print_option('v', "version", "Print Hoedown version.");
	std::printf("\n");

	/* extensions */
	for (i = 0; i < count_of(categories_info); i++) {
		struct extension_category_info *category = categories_info+i;
		std::printf("%s (--%s%s):\n", category->label, category_prefix, category->option_name);
		for (e = 0; e < count_of(extensions_info); e++) {
			struct extension_info *extension = extensions_info+e;
			if (any(extension->flag & category->flags)) {
				print_option(  0, extension->option_name, extension->description);
			}
		}
		std::printf("\n");
	}

	/* html-specific */
	std::printf("HTML-specific options:\n");
	for (i = 0; i < count_of(html_flags_info); i++) {
		struct html_flag_info *html_flag = html_flags_info+i;
		print_option(  0, html_flag->option_name, html_flag->description);
	}
	std::printf("\n");

	/* ending */
	std::printf("Flags and extensions can be negated by prepending 'no' to them, as in '--no-tables', '--no-span' or '--no-escape'. "
	       "Options are processed in order, so in case of contradictory options the last specified stands.\n\n");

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

	/* renderer */
	enum renderer_type renderer;
	int toc_level;
	html_flags render_flags;

	/* parsing */
	extensions extension_flags;
	std::size_t max_nesting;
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

	if (opt == 'n' && isNum) {
		data->max_nesting = num;
		return 2;
	}

	if (opt == 't' && isNum) {
		data->toc_level = static_cast<int>(num);
		return 2;
	}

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
parse_category_option(char *opt, struct option_data *data)
{
	std::size_t i;
	const char *name = strprefix(opt, category_prefix);
	if (!name) return 0;

	for (i = 0; i < count_of(categories_info); i++) {
		struct extension_category_info *category = &categories_info[i];
		if (std::strcmp(name, category->option_name)==0) {
			data->extension_flags |= category->flags;
			return 1;
		}
	}

	return 0;
}

int
parse_flag_option(char *opt, struct option_data *data)
{
	std::size_t i;

	for (i = 0; i < count_of(extensions_info); i++) {
		struct extension_info *extension = &extensions_info[i];
		if (std::strcmp(opt, extension->option_name)==0) {
			data->extension_flags |= extension->flag;
			return 1;
		}
	}

	for (i = 0; i < count_of(html_flags_info); i++) {
		struct html_flag_info *html_flag = &html_flags_info[i];
		if (std::strcmp(opt, html_flag->option_name)==0) {
			data->render_flags |= html_flag->flag;
			return 1;
		}
	}

	return 0;
}

int
parse_negative_option(char *opt, struct option_data *data)
{
	std::size_t i;
	const char *name = strprefix(opt, negative_prefix);
	if (!name) return 0;

	for (i = 0; i < count_of(categories_info); i++) {
		struct extension_category_info *category = &categories_info[i];
		if (std::strcmp(name, category->option_name)==0) {
			data->extension_flags &= ~(category->flags);
			return 1;
		}
	}

	for (i = 0; i < count_of(extensions_info); i++) {
		struct extension_info *extension = &extensions_info[i];
		if (std::strcmp(name, extension->option_name)==0) {
			data->extension_flags &= ~(extension->flag);
			return 1;
		}
	}

	for (i = 0; i < count_of(html_flags_info); i++) {
		struct html_flag_info *html_flag = &html_flags_info[i];
		if (std::strcmp(name, html_flag->option_name)==0) {
			data->render_flags &= ~(html_flag->flag);
			return 1;
		}
	}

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

	if (std::strcmp(opt, "max-nesting")==0 && isNum) {
		data->max_nesting = num;
		return 2;
	}
	if (std::strcmp(opt, "toc-level")==0 && isNum) {
		data->toc_level = static_cast<int>(num);
		return 2;
	}
	if (std::strcmp(opt, "input-unit")==0 && isNum) {
		data->iunit = num;
		return 2;
	}
	if (std::strcmp(opt, "output-unit")==0 && isNum) {
		data->ounit = num;
		return 2;
	}

	if (std::strcmp(opt, "html")==0) {
		data->renderer = renderer_type::html;
		return 1;
	}
	if (std::strcmp(opt, "html-toc")==0) {
		data->renderer = renderer_type::html_toc;
		return 1;
	}

	if (parse_category_option(opt, data) || parse_flag_option(opt, data) || parse_negative_option(opt, data))
		return 1;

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


static bool
buffer_putf(buffer *buf, std::FILE *file)
{
	std::uint8_t tmp[4096];

	while (!(std::feof(file) || std::ferror(file))) {
		std::size_t n = std::fread(tmp, 1, sizeof(tmp), file);
		if (n)
			buf->insert(buf->end(), tmp, tmp + n);
		if (n < sizeof(tmp))
			break;
	}

	return std::ferror(file);
}


/* MAIN LOGIC */

int
main(int argc, char **argv)
{
	struct option_data data;
	std::clock_t t1, t2;
	std::FILE *file = stdin;
	std::unique_ptr<renderer> renderer;

	/* Parse options */
	data.basename = argv[0];
	data.done = false;
	data.show_time = false;
	data.iunit = DEF_IUNIT;
	data.ounit = DEF_OUNIT;
	data.filename = nullptr;
	data.renderer = renderer_type::html;
	data.toc_level = 0;
	data.render_flags = static_cast<html_flags>(0);
	data.extension_flags = static_cast<extensions>(0);
	data.max_nesting = DEF_MAX_NESTING;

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

	if (buffer_putf(&input, file)) {
		std::fprintf(stderr, "I/O errors found while reading input.\n");
		return 5;
	}

	if (file != stdin) std::fclose(file);

	/* Create the renderer */
	switch (data.renderer) {
		case renderer_type::html:
			renderer = std::make_unique<html_renderer>(data.render_flags, data.toc_level);
			break;
		case renderer_type::html_toc:
			renderer = make_toc_renderer(data.toc_level);
			break;
	};

	/* Perform Markdown rendering */
	buffer output;
	output.reserve(data.ounit);
	document doc(std::move(renderer), data.extension_flags, data.max_nesting);

	t1 = std::clock();
	doc.render(output, input.data(), input.size());
	t2 = std::clock();

	/* Write the result to stdout */
	(void)std::fwrite(output.data(), 1, output.size(), stdout);

	if (std::ferror(stdout)) {
		std::fprintf(stderr, "I/O errors found while writing output.\n");
		return 5;
	}

	/* Show rendering time */
	if (data.show_time) {
		double elapsed;

		if (t1 == ((std::clock_t) -1) || t2 == ((std::clock_t) -1)) {
			std::fprintf(stderr, "Failed to get the time.\n");
			return 1;
		}

		elapsed = (double)(t2 - t1) / CLOCKS_PER_SEC;
		if (elapsed < 1)
			std::fprintf(stderr, "Time spent on rendering: %7.2f ms.\n", elapsed*1e3);
		else
			std::fprintf(stderr, "Time spent on rendering: %6.3f s.\n", elapsed);
	}

	return 0;
}
