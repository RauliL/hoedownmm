/* runner.cpp - render the Markdown fixtures with the library */

#include <hoedownmm.hpp>
#include <hoedownmm/html.hpp>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <spawn.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
#include <vector>

extern char **environ;

using namespace hoedown;

namespace {

struct settings {
	bool toc = false;
	int toc_level = 0;
	html_flags render_flags = static_cast<html_flags>(0);
	extensions extension_flags = static_cast<extensions>(0);
	std::size_t max_nesting = 16;
};

struct test_case {
	std::string input;
	std::string output;
	std::vector<std::string> flags;
	bool skip = false;
	bool expect_failure = false;
};

struct named_extension {
	std::string_view name;
	extensions flag;
};

struct named_html_flag {
	std::string_view name;
	html_flags flag;
};

constexpr named_extension extension_options[] = {
	{"tables", extensions::tables},
	{"fenced-code", extensions::fenced_code},
	{"footnotes", extensions::footnotes},
	{"autolink", extensions::autolink},
	{"strikethrough", extensions::strikethrough},
	{"underline", extensions::underline},
	{"highlight", extensions::highlight},
	{"quote", extensions::quote},
	{"superscript", extensions::superscript},
	{"math", extensions::math},
	{"disable-intra-emphasis", extensions::no_intra_emphasis},
	{"space-headers", extensions::space_headers},
	{"math-explicit", extensions::math_explicit},
	{"disable-indented-code", extensions::disable_indented_code},
};

constexpr named_html_flag html_options[] = {
	{"skip-html", html_flags::skip_html},
	{"escape", html_flags::escape},
	{"hard-wrap", html_flags::hard_wrap},
};

[[noreturn]] void fail(const std::string &message)
{
	throw std::runtime_error(message);
}

std::optional<extensions> category_flag(std::string_view name)
{
	if (name == "block") return block;
	if (name == "span") return span;
	if (name == "flags") return other;
	if (name == "negative") return negative;
	return std::nullopt;
}

bool apply_option_name(settings &options, std::string_view name)
{
	if (name.starts_with("all-")) {
		auto flag = category_flag(name.substr(4));
		if (!flag) return false;
		options.extension_flags |= *flag;
		return true;
	}

	for (const auto &extension : extension_options) {
		if (name == extension.name) {
			options.extension_flags |= extension.flag;
			return true;
		}
	}

	for (const auto &html : html_options) {
		if (name == html.name) {
			options.render_flags |= html.flag;
			return true;
		}
	}

	if (name.starts_with("no-")) {
		auto rest = name.substr(3);
		if (auto flag = category_flag(rest)) {
			options.extension_flags &= ~*flag;
			return true;
		}
		for (const auto &extension : extension_options) {
			if (rest == extension.name) {
				options.extension_flags &= ~extension.flag;
				return true;
			}
		}
		for (const auto &html : html_options) {
			if (rest == html.name) {
				options.render_flags &= ~html.flag;
				return true;
			}
		}
	}

	return false;
}

long parse_long(const std::string &text)
{
	long value = 0;
	const char *begin = text.data();
	const char *end = begin + text.size();
	auto result = std::from_chars(begin, end, value);
	if (result.ec != std::errc() || result.ptr != end)
		fail("expected an integer, got '" + text + "'");
	return value;
}

void apply_flags(settings &options, const std::vector<std::string> &flags)
{
	for (std::size_t i = 0; i < flags.size(); ++i) {
		const std::string &arg = flags[i];
		if (arg == "--")
			continue;

		if (arg.starts_with("--")) {
			std::string name = arg.substr(2);
			std::optional<std::string> attached;
			if (auto eq = name.find('='); eq != std::string::npos) {
				attached = name.substr(eq + 1);
				name.resize(eq);
			}

			auto value_of = [&]() -> const std::string & {
				if (attached) return *attached;
				if (i + 1 >= flags.size())
					fail("option --" + name + " needs a value");
				return flags[++i];
			};

			if (name == "html-toc") {
				options.toc = true;
				continue;
			}
			if (name == "html") {
				options.toc = false;
				continue;
			}
			if (name == "toc-level") {
				options.toc_level = static_cast<int>(parse_long(value_of()));
				continue;
			}
			if (name == "max-nesting") {
				long value = parse_long(value_of());
				if (value < 0)
					fail("max-nesting must not be negative");
				options.max_nesting = static_cast<std::size_t>(value);
				continue;
			}
			if (name == "input-unit" || name == "output-unit") {
				(void)value_of();
				continue;
			}
			if (!apply_option_name(options, name))
				fail("unknown option --" + name);
			continue;
		}

		if (arg.starts_with('-') && arg.size() > 1) {
			for (std::size_t pos = 1; pos < arg.size(); ++pos) {
				char opt = arg[pos];
				if (opt != 't' && opt != 'n')
					fail(std::string("unknown option -") + opt);
				std::string value;
				if (pos + 1 < arg.size()) {
					value = arg.substr(pos + 1);
					pos = arg.size();
				} else if (i + 1 < flags.size()) {
					value = flags[++i];
				} else {
					fail(std::string("option -") + opt + " needs a value");
				}
				long number = parse_long(value);
				if (opt == 't')
					options.toc_level = static_cast<int>(number);
				else if (number < 0)
					fail("max-nesting must not be negative");
				else
					options.max_nesting = static_cast<std::size_t>(number);
			}
			continue;
		}

		fail("unexpected argument '" + arg + "'");
	}
}

std::string render_markdown(const std::string &markdown, const settings &options)
{
	buffer out;

	render(
		out,
		markdown,
		options.extension_flags,
		options.toc
			? make_toc_renderer(options.toc_level)
			: make_html_renderer(options.render_flags, options.toc_level),
		options.max_nesting
	);

	if (out.empty())
		return {};
	return std::string(reinterpret_cast<const char *>(out.data()), out.size());
}

std::string capture(const std::vector<std::string> &args)
{
	int out_pipe[2];
	if (pipe(out_pipe) != 0)
		fail(std::string("pipe failed: ") + std::strerror(errno));

	posix_spawn_file_actions_t actions;
	if (int rc = posix_spawn_file_actions_init(&actions); rc != 0)
		fail(std::string("posix_spawn_file_actions_init: ") + std::strerror(rc));
	if (int rc = posix_spawn_file_actions_adddup2(&actions, out_pipe[1], STDOUT_FILENO); rc != 0)
		fail(std::string("posix_spawn_file_actions_adddup2: ") + std::strerror(rc));
	if (int rc = posix_spawn_file_actions_addclose(&actions, out_pipe[0]); rc != 0)
		fail(std::string("posix_spawn_file_actions_addclose: ") + std::strerror(rc));
	if (int rc = posix_spawn_file_actions_addclose(&actions, out_pipe[1]); rc != 0)
		fail(std::string("posix_spawn_file_actions_addclose: ") + std::strerror(rc));

	std::vector<char *> argv;
	argv.reserve(args.size() + 1);
	for (const auto &arg : args)
		argv.push_back(const_cast<char *>(arg.c_str()));
	argv.push_back(nullptr);

	pid_t pid = 0;
	int rc = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
	posix_spawn_file_actions_destroy(&actions);
	close(out_pipe[1]);

	std::string output;
	char buf[8192];
	while (true) {
		ssize_t n = read(out_pipe[0], buf, sizeof buf);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (n == 0)
			break;
		output.append(buf, static_cast<std::size_t>(n));
	}
	close(out_pipe[0]);

	if (rc != 0)
		fail("failed to run " + args[0] + ": " + std::strerror(rc));

	int status = 0;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR)
			break;
	}
	return output;
}

/* tidy normalizes both sides the same way the previous runner compared them. */
std::string tidy(const std::filesystem::path &path)
{
	return capture({
		"tidy",
		"--show-body-only", "1",
		"--show-warnings", "0",
		"--quiet", "1",
		path.string(),
	});
}

std::string tidy_html(const std::string &html)
{
	auto path = std::filesystem::temp_directory_path() /
		("hoedownmm-" + std::to_string(static_cast<long long>(getpid())) + ".html");
	{
		std::ofstream out(path, std::ios::binary);
		if (!out)
			fail("unable to write " + path.string());
		out.write(html.data(), static_cast<std::streamsize>(html.size()));
		if (!out)
			fail("unable to write " + path.string());
	}
	struct remove_file {
		std::filesystem::path path;
		~remove_file()
		{
			std::error_code error;
			std::filesystem::remove(path, error);
		}
	} cleaner{path};
	return tidy(path);
}

std::string strip(std::string text)
{
	auto space = [](unsigned char c) {
		return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
	};
	while (!text.empty() && space(static_cast<unsigned char>(text.front())))
		text.erase(text.begin());
	while (!text.empty() && space(static_cast<unsigned char>(text.back())))
		text.pop_back();
	return text;
}

std::string read_file(const std::filesystem::path &path)
{
	std::ifstream in(path, std::ios::binary);
	if (!in)
		fail("unable to read " + path.string());
	return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::vector<std::string> split_lines(const std::string &text)
{
	std::vector<std::string> lines;
	std::size_t start = 0;
	while (start < text.size()) {
		auto end = text.find('\n', start);
		if (end == std::string::npos) {
			lines.push_back(text.substr(start));
			break;
		}
		auto length = end - start;
		if (length && text[end - 1] == '\r')
			--length;
		lines.emplace_back(text.substr(start, length));
		start = end + 1;
	}
	return lines;
}

struct edit {
	char kind;
	std::string line;
};

std::string unified_diff(const std::string &expected, const std::string &got)
{
	auto left = split_lines(expected);
	auto right = split_lines(got);
	const std::size_t rows = left.size() + 1;
	const std::size_t cols = right.size() + 1;
	std::vector<int> lcs(rows * cols);
	auto at = [&](std::size_t row, std::size_t col) -> int & {
		return lcs[row * cols + col];
	};
	for (std::size_t i = 1; i <= left.size(); ++i) {
		for (std::size_t j = 1; j <= right.size(); ++j) {
			if (left[i - 1] == right[j - 1])
				at(i, j) = at(i - 1, j - 1) + 1;
			else
				at(i, j) = std::max(at(i - 1, j), at(i, j - 1));
		}
	}

	std::vector<edit> reversed;
	std::size_t i = left.size();
	std::size_t j = right.size();
	while (i > 0 && j > 0) {
		if (left[i - 1] == right[j - 1]) {
			reversed.push_back({' ', left[i - 1]});
			--i;
			--j;
		} else if (at(i - 1, j) >= at(i, j - 1)) {
			reversed.push_back({'-', left[i - 1]});
			--i;
		} else {
			reversed.push_back({'+', right[j - 1]});
			--j;
		}
	}
	while (i > 0)
		reversed.push_back({'-', left[--i]});
	while (j > 0)
		reversed.push_back({'+', right[--j]});

	std::vector<edit> edits(reversed.rbegin(), reversed.rend());
	std::vector<int> old_at(edits.size() + 1);
	std::vector<int> new_at(edits.size() + 1);
	int old_line = 1;
	int new_line = 1;
	for (std::size_t k = 0; k < edits.size(); ++k) {
		old_at[k] = old_line;
		new_at[k] = new_line;
		if (edits[k].kind != '+')
			++old_line;
		if (edits[k].kind != '-')
			++new_line;
	}
	old_at.back() = old_line;
	new_at.back() = new_line;

	std::ostringstream out;
	out << "--- Expected\n+++ Got\n";
	constexpr std::size_t context = 3;
	for (std::size_t cursor = 0; cursor < edits.size();) {
		if (edits[cursor].kind == ' ') {
			++cursor;
			continue;
		}
		std::size_t begin = cursor > context ? cursor - context : 0;
		std::size_t end = cursor + 1;
		while (end < edits.size()) {
			if (edits[end].kind != ' ') {
				++end;
				continue;
			}
			std::size_t next = end;
			while (next < edits.size() && edits[next].kind == ' ')
				++next;
			if (next == edits.size() || next - end > context * 2)
				break;
			end = next + 1;
		}
		std::size_t trail = 0;
		while (end < edits.size() && edits[end].kind == ' ' && trail < context) {
			++end;
			++trail;
		}

		int old_start = old_at[begin];
		int new_start = new_at[begin];
		int old_count = old_at[end] - old_start;
		int new_count = new_at[end] - new_start;
		if (old_count == 0)
			old_start = 0;
		if (new_count == 0)
			new_start = 0;
		out << "@@ -" << old_start << ',' << old_count
			<< " +" << new_start << ',' << new_count << " @@\n";
		for (std::size_t k = begin; k < end; ++k)
			out << edits[k].kind << edits[k].line << '\n';
		cursor = end;
	}
	return out.str();
}

std::vector<test_case> load_tests()
{
	std::vector<test_case> tests;
	auto add = [&](std::string input, std::string output,
		       std::vector<std::string> flags = {}) {
		tests.push_back({
			std::move(input),
			std::move(output),
			std::move(flags),
		});
	};

	add("MarkdownTest_1.0.3/Tests/Amps and angle encoding.text",
	    "MarkdownTest_1.0.3/Tests/Amps and angle encoding.html");
	add("MarkdownTest_1.0.3/Tests/Auto links.text",
	    "MarkdownTest_1.0.3/Tests/Auto links.html");
	add("MarkdownTest_1.0.3/Tests/Backslash escapes.text",
	    "MarkdownTest_1.0.3/Tests/Backslash escapes.html");
	add("MarkdownTest_1.0.3/Tests/Blockquotes with code blocks.text",
	    "MarkdownTest_1.0.3/Tests/Blockquotes with code blocks.html");
	add("MarkdownTest_1.0.3/Tests/Code Blocks.text",
	    "MarkdownTest_1.0.3/Tests/Code Blocks.html");
	add("MarkdownTest_1.0.3/Tests/Code Spans.text",
	    "MarkdownTest_1.0.3/Tests/Code Spans.html");
	add("MarkdownTest_1.0.3/Tests/Hard-wrapped paragraphs with list-like lines.text",
	    "MarkdownTest_1.0.3/Tests/Hard-wrapped paragraphs with list-like lines.html");
	add("MarkdownTest_1.0.3/Tests/Horizontal rules.text",
	    "MarkdownTest_1.0.3/Tests/Horizontal rules.html");
	add("MarkdownTest_1.0.3/Tests/Inline HTML (Advanced).text",
	    "MarkdownTest_1.0.3/Tests/Inline HTML (Advanced).html");
	add("MarkdownTest_1.0.3/Tests/Inline HTML (Simple).text",
	    "MarkdownTest_1.0.3/Tests/Inline HTML (Simple).html");
	add("MarkdownTest_1.0.3/Tests/Inline HTML comments.text",
	    "MarkdownTest_1.0.3/Tests/Inline HTML comments.html");
	add("MarkdownTest_1.0.3/Tests/Links, inline style.text",
	    "MarkdownTest_1.0.3/Tests/Links, inline style.html");
	add("MarkdownTest_1.0.3/Tests/Links, reference style.text",
	    "MarkdownTest_1.0.3/Tests/Links, reference style.html");
	add("MarkdownTest_1.0.3/Tests/Links, shortcut references.text",
	    "MarkdownTest_1.0.3/Tests/Links, shortcut references.html");
	add("MarkdownTest_1.0.3/Tests/Literal quotes in titles.text",
	    "MarkdownTest_1.0.3/Tests/Literal quotes in titles.html");
	add("MarkdownTest_1.0.3/Tests/Markdown Documentation - Basics.text",
	    "MarkdownTest_1.0.3/Tests/Markdown Documentation - Basics.html");
	add("MarkdownTest_1.0.3/Tests/Markdown Documentation - Syntax.text",
	    "MarkdownTest_1.0.3/Tests/Markdown Documentation - Syntax.html");
	add("MarkdownTest_1.0.3/Tests/Nested blockquotes.text",
	    "MarkdownTest_1.0.3/Tests/Nested blockquotes.html");
	add("MarkdownTest_1.0.3/Tests/Ordered and unordered lists.text",
	    "MarkdownTest_1.0.3/Tests/Ordered and unordered lists.html");
	add("MarkdownTest_1.0.3/Tests/Strong and em together.text",
	    "MarkdownTest_1.0.3/Tests/Strong and em together.html");
	add("MarkdownTest_1.0.3/Tests/Tabs.text",
	    "MarkdownTest_1.0.3/Tests/Tabs.html");
	add("MarkdownTest_1.0.3/Tests/Tidyness.text",
	    "MarkdownTest_1.0.3/Tests/Tidyness.html");
	add("Tests/Escape character.text",
	    "Tests/Escape character.html");
	add("Tests/Formatting in Table of Contents.text",
	    "Tests/Formatting in Table of Contents.html",
	    {"--html-toc", "-t", "3"});
	add("Tests/CommentsInMiddleOfLine.text",
	    "Tests/CommentsInMiddleOfLine.html");
	add("Tests/Math.text",
	    "Tests/Math.html",
	    {"--math"});
	add("Tests/Underline.text",
	    "Tests/Underline.html",
	    {"--underline"});
	add("Tests/Table.text",
	    "Tests/Table.html",
	    {"--tables"});
	add("Tests/Images.text",
	    "Tests/Images.html");
	return tests;
}

} // namespace

int main()
{
	const std::filesystem::path root = HOEDOWN_TEST_DIR;
	std::vector<test_case> tests;
	try {
		tests = load_tests();
		(void)tidy_html("<p>ok</p>");
	} catch (const std::exception &error) {
		std::cerr << error.what() << '\n';
		return 1;
	}

	int failed = 0;
	int passed = 0;
	int skipped = 0;
	auto started = std::chrono::steady_clock::now();

	for (const auto &test : tests) {
		if (test.skip) {
			std::cout << 's';
			++skipped;
			continue;
		}

		bool mismatch = false;
		std::string detail;
		try {
			settings options;
			apply_flags(options, test.flags);
			auto rendered = render_markdown(read_file(root / test.input), options);
			auto got = strip(tidy_html(rendered));
			auto expected = strip(tidy(root / test.output));
			mismatch = got != expected;
			if (mismatch)
				detail = test.input + "\n" + unified_diff(expected, got);
		} catch (const std::exception &error) {
			mismatch = true;
			detail = test.input + "\n" + error.what();
		}

		bool ok = test.expect_failure ? mismatch : !mismatch;
		if (ok) {
			std::cout << (test.expect_failure ? 'x' : '.');
			++passed;
		} else {
			std::cout << (test.expect_failure ? 'u' : 'F');
			++failed;
			std::cout << '\n' << detail << '\n';
			if (test.expect_failure)
				std::cout << test.input << "\nunexpected success\n";
		}
		std::cout.flush();
	}

	auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - started);
	std::cout << "\n----------------------------------------------------------------------\n";
	std::cout << "Ran " << tests.size() << " tests in " << elapsed.count() << "s\n\n";
	if (failed == 0) {
		std::cout << "OK";
		if (skipped)
			std::cout << " (" << skipped << " skipped)";
		std::cout << '\n';
		return 0;
	}
	std::cout << "FAILED (" << failed << " failed";
	if (passed)
		std::cout << ", " << passed << " passed";
	if (skipped)
		std::cout << ", " << skipped << " skipped";
	std::cout << ")\n";
	return 1;
}
