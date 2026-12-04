#include <hoedownmm/document.hpp>
#include <hoedownmm/html.hpp>

#include "buffer.hpp"

#include "common.hpp"
#include <ctime>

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
	size_t i;
	size_t e;

	/* usage */
	printf("Usage: %s [OPTION]... [FILE]\n\n", basename);

	/* description */
	printf("Process the Markdown in FILE (or standard input) and render it to standard output, using the Hoedown library. "
	       "Parsing and rendering can be customized through the options below. The default is to parse pure markdown and output HTML.\n\n");

	/* main options */
	printf("Main options:\n");
	print_option('n', "max-nesting=N", "Maximum level of block nesting parsed. Default is " str(DEF_MAX_NESTING) ".");
	print_option('t', "toc-level=N", "Maximum level for headers included in the TOC. Zero disables TOC (the default).");
	print_option(  0, "html", "Render HTML. The default.");
	print_option(  0, "html-toc", "Render the Table of Contents in HTML.");
	print_option('T', "time", "Show time spent in rendering.");
	print_option('i', "input-unit=N", "Reading block size. Default is " str(DEF_IUNIT) ".");
	print_option('o', "output-unit=N", "Writing block size. Default is " str(DEF_OUNIT) ".");
	print_option('h', "help", "Print this help text.");
	print_option('v', "version", "Print Hoedown version.");
	printf("\n");

	/* extensions */
	for (i = 0; i < count_of(categories_info); i++) {
		struct extension_category_info *category = categories_info+i;
		printf("%s (--%s%s):\n", category->label, category_prefix, category->option_name);
		for (e = 0; e < count_of(extensions_info); e++) {
			struct extension_info *extension = extensions_info+e;
			if (any(extension->flag & category->flags)) {
				print_option(  0, extension->option_name, extension->description);
			}
		}
		printf("\n");
	}

	/* html-specific */
	printf("HTML-specific options:\n");
	for (i = 0; i < count_of(html_flags_info); i++) {
		struct html_flag_info *html_flag = html_flags_info+i;
		print_option(  0, html_flag->option_name, html_flag->description);
	}
	printf("\n");

	/* ending */
	printf("Flags and extensions can be negated by prepending 'no' to them, as in '--no-tables', '--no-span' or '--no-escape'. "
	       "Options are processed in order, so in case of contradictory options the last specified stands.\n\n");

	printf("When FILE is '-', read standard input. If no FILE was given, read standard input. Use '--' to signal end of option parsing. "
	       "Exit status is 0 if no errors occurred, 1 with option parsing errors, 4 with memory allocation errors or 5 with I/O errors.\n\n");
}


/* OPTION PARSING */

struct option_data {
	char *basename;
	bool done;

	/* time reporting */
	bool show_time;

	/* I/O */
	size_t iunit;
	size_t ounit;
	const char *filename;

	/* renderer */
	enum renderer_type renderer;
	int toc_level;
	html_flags render_flags;

	/* parsing */
	extensions extension_flags;
	size_t max_nesting;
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

	fprintf(stderr, "Wrong option '-%c' found.\n", opt);
	return 0;
}

int
parse_category_option(char *opt, struct option_data *data)
{
	size_t i;
	const char *name = strprefix(opt, category_prefix);
	if (!name) return 0;

	for (i = 0; i < count_of(categories_info); i++) {
		struct extension_category_info *category = &categories_info[i];
		if (strcmp(name, category->option_name)==0) {
			data->extension_flags |= category->flags;
			return 1;
		}
	}

	return 0;
}

int
parse_flag_option(char *opt, struct option_data *data)
{
	size_t i;

	for (i = 0; i < count_of(extensions_info); i++) {
		struct extension_info *extension = &extensions_info[i];
		if (strcmp(opt, extension->option_name)==0) {
			data->extension_flags |= extension->flag;
			return 1;
		}
	}

	for (i = 0; i < count_of(html_flags_info); i++) {
		struct html_flag_info *html_flag = &html_flags_info[i];
		if (strcmp(opt, html_flag->option_name)==0) {
			data->render_flags |= html_flag->flag;
			return 1;
		}
	}

	return 0;
}

int
parse_negative_option(char *opt, struct option_data *data)
{
	size_t i;
	const char *name = strprefix(opt, negative_prefix);
	if (!name) return 0;

	for (i = 0; i < count_of(categories_info); i++) {
		struct extension_category_info *category = &categories_info[i];
		if (strcmp(name, category->option_name)==0) {
			data->extension_flags &= ~(category->flags);
			return 1;
		}
	}

	for (i = 0; i < count_of(extensions_info); i++) {
		struct extension_info *extension = &extensions_info[i];
		if (strcmp(name, extension->option_name)==0) {
			data->extension_flags &= ~(extension->flag);
			return 1;
		}
	}

	for (i = 0; i < count_of(html_flags_info); i++) {
		struct html_flag_info *html_flag = &html_flags_info[i];
		if (strcmp(name, html_flag->option_name)==0) {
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

	if (strcmp(opt, "help")==0) {
		print_help(data->basename);
		data->done = true;
		return 0;
	}

	if (strcmp(opt, "version")==0) {
		print_version();
		data->done = true;
		return 0;
	}

	if (strcmp(opt, "time")==0) {
		data->show_time = true;
		return 1;
	}

	/* FIXME: validation */

	if (strcmp(opt, "max-nesting")==0 && isNum) {
		data->max_nesting = num;
		return 2;
	}
	if (strcmp(opt, "toc-level")==0 && isNum) {
		data->toc_level = static_cast<int>(num);
		return 2;
	}
	if (strcmp(opt, "input-unit")==0 && isNum) {
		data->iunit = num;
		return 2;
	}
	if (strcmp(opt, "output-unit")==0 && isNum) {
		data->ounit = num;
		return 2;
	}

	if (strcmp(opt, "html")==0) {
		data->renderer = renderer_type::html;
		return 1;
	}
	if (strcmp(opt, "html-toc")==0) {
		data->renderer = renderer_type::html_toc;
		return 1;
	}

	if (parse_category_option(opt, data) || parse_flag_option(opt, data) || parse_negative_option(opt, data))
		return 1;

	fprintf(stderr, "Wrong option '--%s' found.\n", opt);
	return 0;
}

int
parse_argument(int argn, char *arg, bool is_forced, void *opaque)
{
	struct option_data *data = static_cast<struct option_data *>(opaque);

	if (argn == 0) {
		/* Input file */
		if (strcmp(arg, "-")!=0 || is_forced) data->filename = arg;
		return 1;
	}

	fprintf(stderr, "Too many arguments.\n");
	return 0;
}


static bool
buffer_putf(buffer *buf, FILE *file)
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
	clock_t t1, t2;
	FILE *file = stdin;
	buffer *ib, *ob;
	std::unique_ptr<renderer> renderer;
	document *document;

	/* Parse options */
	data.basename = argv[0];
	data.done = false;
	data.show_time = false;
	data.iunit = DEF_IUNIT;
	data.ounit = DEF_OUNIT;
	data.filename = NULL;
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
			fprintf(stderr, "Unable to open input file \"%s\": %s\n", data.filename, errno_message(message, sizeof message));
			return 5;
		}
	}

	/* Read everything */
	ib = buffer_new(data.iunit);

	if (buffer_putf(ib, file)) {
		fprintf(stderr, "I/O errors found while reading input.\n");
		return 5;
	}

	if (file != stdin) fclose(file);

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
	ob = buffer_new(data.ounit);
	document = document_new(std::move(renderer), data.extension_flags, data.max_nesting);

	t1 = clock();
	document_render(document, *ob, ib->data(), ib->size());
	t2 = clock();

	/* Cleanup */
	buffer_free(ib);
	document_free(document);

	/* Write the result to stdout */
	(void)fwrite(ob->data(), 1, ob->size(), stdout);
	buffer_free(ob);

	if (ferror(stdout)) {
		fprintf(stderr, "I/O errors found while writing output.\n");
		return 5;
	}

	/* Show rendering time */
	if (data.show_time) {
		double elapsed;

		if (t1 == ((clock_t) -1) || t2 == ((clock_t) -1)) {
			fprintf(stderr, "Failed to get the time.\n");
			return 1;
		}

		elapsed = (double)(t2 - t1) / CLOCKS_PER_SEC;
		if (elapsed < 1)
			fprintf(stderr, "Time spent on rendering: %7.2f ms.\n", elapsed*1e3);
		else
			fprintf(stderr, "Time spent on rendering: %6.3f s.\n", elapsed);
	}

	return 0;
}
