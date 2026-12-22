#include <hoedownmm.hpp>

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <optional>
#include <streambuf>

static constexpr std::size_t DEF_IUNIT = 1024;
static constexpr std::size_t DEF_OUNIT = 64;
static constexpr int DEF_MAX_NESTING = 16;

static const char *category_prefix = "all-";
static const char *negative_prefix = "no-";

enum class renderer_type {
  html,
  html_toc
};

template <
  typename T,
  typename = typename std::enable_if<std::is_enum<T>::value>::type
>
struct info {
  T flag;
  const char *option_name;
  const char *description;
};

static std::filesystem::path executable;
static bool done = false;

// time reporting
static bool show_time = false;

// I/O
static std::size_t iunit = DEF_IUNIT;
static std::size_t ounit = DEF_OUNIT;
static std::optional<std::filesystem::path> filename;

// renderer
static bool use_toc = false;
static int toc_level = 0;
static hoedown::html_flags render_flags =
  static_cast<hoedown::html_flags>(0);

// parsing
static hoedown::extensions extension_flags =
  static_cast<hoedown::extensions>(0);
static std::size_t max_nesting = DEF_MAX_NESTING;

static int parse_short_option(char, char *);
static int parse_long_option(char *, char *);
static int parse_argument(int, char *, bool);

static bool
parseint(const char *string, long *result)
{
  char *end;

  errno = 0;
  *result = std::strtol(string, &end, 10);

  return !(*end || errno);
}

// MSVC deprecates strerror, and this build treats that warning as an error.
static const char *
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

static const char *
strprefix(const char *str, const char *prefix)
{
  while (*prefix) {
    if (!(*str && *str == *prefix)) {
      return nullptr;
    }
    prefix++;
    str++;
  }

  return str;
}

static void
print_option(
  const std::optional<char> &short_opt,
  const char *long_opt,
  std::string_view description
)
{
  if (short_opt)
    std::cout << std::format("  -{}, ", *short_opt);
  else
    std::cout << "      ";

  std::cout << std::format("--{:<13}  {}", long_opt, description)
    << std::endl;
}

static void
print_version()
{
  std::cout << std::format("Built with Hoedown {}.", hoedown::version)
    << std::endl;
}

static int
parse_options(int argc, char **argv)
{
  int result;
  int i = 1, regular_args = 0;

  // Parse options mixed with arguments
  while (i < argc) {
    char *arg = argv[i];

    if (arg[0] == '-' && arg[1]) {
      char *next_arg = (i+1 < argc) ? argv[i+1] : nullptr;

      if (arg[1] == '-' && !arg[2]) {
        // '--' signals end of options
        i++;
        break;
      }

      if (arg[1] == '-') {
        // Long option
        result = parse_long_option(arg + 2, next_arg);
        if (!result) return 0;
        i += result;
      } else {
        // Sequence of short options
        std::size_t pos;
        for (pos = 1; arg[pos]; pos++) {
          char *next = (arg[pos+1]) ? arg + pos+1 : next_arg;
          result = parse_short_option(arg[pos], next);
          if (!result) return 0;
          if (result == 2) {
            if (next == next_arg) i++;
            break;
          }
        }
        i++;
      }
    } else {
      // Argument
      result = parse_argument(regular_args++, arg, false);
      if (!result) return 0;
      i++;
    }
  }

  // Parse rest as forced arguments
  while (i < argc) {
    result = parse_argument(regular_args++, argv[i], true);
    if (!result) return 0;
    i++;
  }

  return 1;
}

// FEATURES INFO / DEFAULTS

static const std::vector<info<hoedown::extensions>> categories_info = {
  {hoedown::block, "block", "Block extensions"},
  {hoedown::span, "span", "Span extensions"},
  {hoedown::other, "flags", "Other flags"},
  {hoedown::negative, "negative", "Negative flags"},
};

static const std::vector<info<hoedown::extensions>> extensions_info = {
  {
    hoedown::extensions::tables,
    "tables",
    "Parse PHP-Markdown style tables."
  },
  {
    hoedown::extensions::fenced_code,
    "fenced-code",
    "Parse fenced code blocks."
  },
  {hoedown::extensions::footnotes, "footnotes", "Parse footnotes."},

  {
    hoedown::extensions::autolink,
    "autolink",
    "Automatically turn safe URLs into links."
  },
  {
    hoedown::extensions::strikethrough,
    "strikethrough",
    "Parse ~~stikethrough~~ spans."
  },
  {
    hoedown::extensions::underline,
    "underline",
    "Parse _underline_ instead of emphasis."
  },
  {
    hoedown::extensions::highlight,
    "highlight",
    "Parse ==highlight== spans."
  },
  {
    hoedown::extensions::quote,
    "quote",
    "Render \"quotes\" as <q>quotes</q>."
  },
  {
    hoedown::extensions::superscript,
    "superscript",
    "Parse super^script."
  },
  {
    hoedown::extensions::math,
    "math",
    "Parse TeX $$math$$ syntax, Kramdown style."
  },

  {
    hoedown::extensions::no_intra_emphasis,
    "disable-intra-emphasis",
    "Disable emphasis_between_words."
  },
  {
    hoedown::extensions::space_headers,
    "space-headers",
    "Require a space after '#' in headers."
  },
  {
    hoedown::extensions::math_explicit,
    "math-explicit",
    "Instead of guessing by context, parse $inline math$ and "
    "$$always block math$$ (requires --math)."
  },

  {
    hoedown::extensions::disable_indented_code,
    "disable-indented-code",
    "Don't parse indented code blocks."
  },
};

static const std::vector<info<hoedown::html_flags>> html_flags_info = {
  {hoedown::html_flags::skip_html, "skip-html", "Strip all HTML tags."},
  {hoedown::html_flags::escape, "escape", "Escape all HTML."},
  {
    hoedown::html_flags::hard_wrap,
    "hard-wrap",
    "Render each linebreak as <br>."
  },
};


// PRINT HELP

static void
print_help()
{
  // usage
  // path::c_str() is wchar_t* on Windows, which a narrow std::format cannot use.
  std::cout << std::format(
    "Usage: {} [OPTION]... [FILE]",
    executable.string()
  ) << std::endl << std::endl;

  // description
  std::cout
    << "Process the Markdown in FILE (or standard input) and "
    << "render it to standard output, using the Hoedown library. "
    << "Parsing and rendering can be customized through the "
    << "options below. The default is to parse pure markdown and "
    << "output HTML."
    << std::endl
    << std::endl;

  // main options
  std::cout << "Main options:" << std::endl;
  print_option(
    'n',
    "max-nesting=N",
    std::format(
      "Maximum level of block nesting parsed. Default is {}.",
      DEF_MAX_NESTING
    )
  );
  print_option(
    't',
    "toc-level=N",
    "Maximum level for headers included in the TOC. Zero disables "
    "TOC (the default)."
  );
  print_option(std::nullopt, "html", "Render HTML. The default.");
  print_option(
    std::nullopt,
    "html-toc",
    "Render the Table of Contents in HTML."
  );
  print_option('T', "time", "Show time spent in rendering.");
  print_option(
    'i',
    "input-unit=N",
    std::format("Reading block size. Default is {}.", DEF_IUNIT)
  );
  print_option(
    'o',
    "output-unit=N",
    std::format("Writing block size. Default is {}.", DEF_OUNIT)
  );
  print_option('h', "help", "Print this help text.");
  print_option('v', "version", "Print Hoedown version.");
  std::cout << std::endl;

  // extensions
  for (const auto &category : categories_info) {
    std::cout << std::format(
      "{} (--{}{}):",
      category.description,
      category_prefix,
      category.option_name
    ) << std::endl;
    for (const auto &extension : extensions_info) {
      if (any(extension.flag & category.flag)) {
        print_option(
          std::nullopt,
          extension.option_name,
          extension.description
        );
      }
    }
    std::cout << std::endl;
  }

  // html-specific
  std::cout << "HTML-specific options:" << std::endl;
  for (const auto &html_flag : html_flags_info) {
    print_option(
      std::nullopt,
      html_flag.option_name,
      html_flag.description
    );
  }
  std::cout << std::endl;

  // ending
  std::cout
    << "Flags and extensions can be negated by prepending 'no' to "
    << "them, as in '--no-tables', '--no-span' or '--no-escape'. "
    << "Options are processed in order, so in case of contradictory "
    << "options the last specified stands."
    << std::endl
    << std::endl;

  std::cout
    << "When FILE is '-', read standard input. If no FILE was given, "
    << "read standard input. Use '--' to signal end of option "
    << "parsing. Exit status is 0 if no errors occurred, 1 with "
    << "option parsing errors, 4 with memory allocation errors or 5 "
    << "with I/O errors."
    << std::endl
    << std::endl;
}


// OPTION PARSING

static int
parse_short_option(char opt, char *next)
{
  long int num = 0;
  bool isNum = next ? parseint(next, &num) : false;

  if (opt == 'h') {
    print_help();
    done = true;
    return 0;
  }

  if (opt == 'v') {
    print_version();
    done = true;
    return 0;
  }

  if (opt == 'T') {
    show_time = true;
    return 1;
  }

  // options requiring value
  // FIXME: add validation

  if (opt == 'n' && isNum) {
    max_nesting = num;
    return 2;
  }

  if (opt == 't' && isNum) {
    toc_level = static_cast<int>(num);
    return 2;
  }

  if (opt == 'i' && isNum) {
    iunit = num;
    return 2;
  }

  if (opt == 'o' && isNum) {
    ounit = num;
    return 2;
  }

  std::cerr << std::format("Wrong option '-{}' found.", opt)
    << std::endl;
  return 0;
}

static bool
parse_category_option(char *opt)
{
  const auto name = strprefix(opt, category_prefix);

  if (!name) {
    return false;
  }

  for (const auto &category : categories_info) {
    if (!std::strcmp(name, category.option_name)) {
      extension_flags |= category.flag;
      return true;
    }
  }

  return false;
}

static bool
parse_flag_option(char *opt)
{
  for (const auto &extension : extensions_info) {
    if (!std::strcmp(opt, extension.option_name)) {
      extension_flags |= extension.flag;
      return true;
    }
  }

  for (const auto &html_flag : html_flags_info) {
    if (!std::strcmp(opt, html_flag.option_name)) {
      render_flags |= html_flag.flag;
      return true;
    }
  }

  return false;
}

static bool
parse_negative_option(char *opt)
{
  const auto name = strprefix(opt, negative_prefix);

  if (!name) {
    return false;
  }

  for (const auto &category : categories_info) {
    if (!std::strcmp(name, category.option_name)) {
      extension_flags &= ~(category.flag);
      return true;
    }
  }

  for (const auto &extension : extensions_info) {
    if (!std::strcmp(name, extension.option_name)) {
      extension_flags &= ~(extension.flag);
      return true;
    }
  }

  for (const auto &html_flag : html_flags_info) {
    if (!std::strcmp(name, html_flag.option_name)) {
      render_flags &= ~(html_flag.flag);
      return true;
    }
  }

  return false;
}

static int
parse_long_option(char *opt, char *next)
{
  long int num = 0;
  bool isNum = next ? parseint(next, &num) : false;

  if (!std::strcmp(opt, "help")) {
    print_help();
    done = true;
    return 0;
  }

  if (!std::strcmp(opt, "version")) {
    print_version();
    done = true;
    return 0;
  }

  if (!std::strcmp(opt, "time")) {
    show_time = true;
    return 1;
  }

  // FIXME: validation

  if (!std::strcmp(opt, "max-nesting") && isNum) {
    max_nesting = num;
    return 2;
  }
  if (!std::strcmp(opt, "toc-level") && isNum) {
    toc_level = static_cast<int>(num);
    return 2;
  }
  if (!std::strcmp(opt, "input-unit") && isNum) {
    iunit = num;
    return 2;
  }
  if (!std::strcmp(opt, "output-unit") && isNum) {
    ounit = num;
    return 2;
  }

  if (!std::strcmp(opt, "html")) {
    use_toc = false;
    return 1;
  }
  if (!std::strcmp(opt, "html-toc")) {
    use_toc = true;
    return 1;
  }

  if (
    parse_category_option(opt) ||
    parse_flag_option(opt) ||
    parse_negative_option(opt)
  )
    return 1;

  std::cerr << std::format("Wrong option '--{}' found.", opt)
    << std::endl;
  return 0;
}

static int
parse_argument(int argn, char *arg, bool is_forced)
{
  if (argn == 0) {
    // Input file
    if (std::strcmp(arg, "-") || is_forced) {
      filename = arg;
    }
    return 1;
  }

  std::cerr << "Too many arguments." << std::endl;

  return 0;
}


// Read a C++ stream buffer in blocks so file and stdin input share one path.
static bool
buffer_putf(hoedown::buffer &buf, std::streambuf *source)
{
  std::istream input(source);
  std::uint8_t tmp[4096];

  while (input) {
    input.read(reinterpret_cast<char *>(tmp), sizeof(tmp));
    const auto n = input.gcount();
    if (n > 0)
      buf.insert(std::end(buf), tmp, tmp + n);
  }

  return input.bad();
}


// MAIN LOGIC

int
main(int argc, char **argv)
{
  std::filebuf file_buffer;
  std::streambuf *source = std::cin.rdbuf();
  std::unique_ptr<hoedown::renderer> renderer;

  // Parse options
  executable = argv[0];

  argc = parse_options(argc, argv);
  if (done) return EXIT_SUCCESS;
  if (!argc) return EXIT_FAILURE;

  // Open input file, if needed
  if (filename) {
    if (!file_buffer.open(*filename, std::ios::in)) {
      char message[128];
      // path::c_str() is wchar_t* on Windows, which a narrow std::format cannot use.
      std::cerr << std::format(
        "Unable to open input file \"{}\": {}",
        filename->string(),
        errno_message(message, sizeof(message))
      ) << std::endl;
      return EXIT_FAILURE;
    }
    source = &file_buffer;
  }

  // Read everything
  hoedown::buffer input;
  input.reserve(iunit);

  if (buffer_putf(input, source)) {
    std::cerr << "I/O errors found while reading input." << std::endl;
    return EXIT_FAILURE;
  }

  // Create the renderer
  if (use_toc) {
    renderer = hoedown::make_toc_renderer(toc_level);
  } else {
    renderer = std::make_unique<hoedown::html_renderer>(
      render_flags,
      toc_level
    );
  }

  // Perform Markdown rendering
  hoedown::buffer output;
  output.reserve(ounit);

  auto started = std::chrono::steady_clock::now();
  hoedown::render(
    output,
    input,
    extension_flags,
    std::move(renderer),
    max_nesting
  );
  auto elapsed = std::chrono::duration<double>(
    std::chrono::steady_clock::now() - started
  );

  // Write the result to stdout
  (void)std::fwrite(output.data(), 1, output.size(), stdout);

  if (std::ferror(stdout)) {
    std::cerr << "I/O errors found while writing output." << std::endl;
    return EXIT_FAILURE;
  }

  // Show rendering time
  if (show_time) {
    const auto seconds = elapsed.count();

    if (seconds < 1)
      std::cerr << std::format(
        "Time spent on rendering: {:>7.2f} ms.",
        seconds*1e3
      ) << std::endl;
    else
      std::cerr << std::format(
        "Time spent on rendering: {:>6.3f} s.",
        seconds
      ) << std::endl;
  }

  return EXIT_SUCCESS;
}
