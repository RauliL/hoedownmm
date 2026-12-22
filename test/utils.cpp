/* utils.cpp - unit tests for the internal ASCII helpers */

#include "utils.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void
expect(bool condition, std::string_view message)
{
	if (condition)
		return;

	std::cerr << "FAIL: " << message << '\n';
	++failures;
}

bool
expected_tolower(std::uint8_t c)
{
	return c >= 'A' && c <= 'Z';
}

bool
expected_isalpha(std::uint8_t c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool
expected_isdigit(std::uint8_t c)
{
	return c >= '0' && c <= '9';
}

bool
expected_isspace(std::uint8_t c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

bool
expected_ispunct(std::uint8_t c)
{
	return c >= 0x21 && c <= 0x7e && !expected_isalpha(c) && !expected_isdigit(c);
}

void
test_ascii_tolower()
{
	for (int i = 0; i <= 255; ++i) {
		auto c = static_cast<std::uint8_t>(i);
		auto got = hoedown::utils::ascii_tolower(c);
		auto want = expected_tolower(c)
			? static_cast<std::uint8_t>(c + ('a' - 'A'))
			: c;

		if (got != want) {
			expect(false, "ascii_tolower(" + std::to_string(i) + ")");
			return;
		}
	}

	expect(hoedown::utils::ascii_tolower('A') == 'a', "ascii_tolower('A')");
	expect(hoedown::utils::ascii_tolower('Z') == 'z', "ascii_tolower('Z')");
	expect(hoedown::utils::ascii_tolower('a') == 'a', "ascii_tolower('a')");
	expect(hoedown::utils::ascii_tolower('0') == '0', "ascii_tolower('0')");
	expect(hoedown::utils::ascii_tolower(0x80) == 0x80, "ascii_tolower(0x80)");
}

void
test_classifiers()
{
	for (int i = 0; i <= 255; ++i) {
		auto c = static_cast<std::uint8_t>(i);
		bool alpha = expected_isalpha(c);
		bool digit = expected_isdigit(c);

		if (hoedown::utils::ascii_isalpha(c) != alpha) {
			expect(false, "ascii_isalpha(" + std::to_string(i) + ")");
			return;
		}
		if (hoedown::utils::ascii_isdigit(c) != digit) {
			expect(false, "ascii_isdigit(" + std::to_string(i) + ")");
			return;
		}
		if (hoedown::utils::ascii_isalnum(c) != (alpha || digit)) {
			expect(false, "ascii_isalnum(" + std::to_string(i) + ")");
			return;
		}
		if (hoedown::utils::ascii_isspace(c) != expected_isspace(c)) {
			expect(false, "ascii_isspace(" + std::to_string(i) + ")");
			return;
		}
		if (hoedown::utils::ascii_ispunct(c) != expected_ispunct(c)) {
			expect(false, "ascii_ispunct(" + std::to_string(i) + ")");
			return;
		}
	}

	expect(hoedown::utils::ascii_isalpha('A'), "ascii_isalpha('A')");
	expect(hoedown::utils::ascii_isalpha('z'), "ascii_isalpha('z')");
	expect(!hoedown::utils::ascii_isalpha('0'), "ascii_isalpha('0') is false");
	expect(!hoedown::utils::ascii_isalpha(0xc4), "ascii_isalpha(0xc4) is false");

	expect(hoedown::utils::ascii_isdigit('0'), "ascii_isdigit('0')");
	expect(hoedown::utils::ascii_isdigit('9'), "ascii_isdigit('9')");
	expect(!hoedown::utils::ascii_isdigit('a'), "ascii_isdigit('a') is false");

	expect(hoedown::utils::ascii_isalnum('B'), "ascii_isalnum('B')");
	expect(hoedown::utils::ascii_isalnum('7'), "ascii_isalnum('7')");
	expect(!hoedown::utils::ascii_isalnum('_'), "ascii_isalnum('_') is false");

	expect(hoedown::utils::ascii_isspace(' '), "ascii_isspace(' ')");
	expect(hoedown::utils::ascii_isspace('\t'), "ascii_isspace('\\t')");
	expect(hoedown::utils::ascii_isspace('\n'), "ascii_isspace('\\n')");
	expect(!hoedown::utils::ascii_isspace('a'), "ascii_isspace('a') is false");
	expect(!hoedown::utils::ascii_isspace(0xa0), "ascii_isspace(0xa0) is false");

	expect(hoedown::utils::ascii_ispunct('!'), "ascii_ispunct('!')");
	expect(hoedown::utils::ascii_ispunct('~'), "ascii_ispunct('~')");
	expect(!hoedown::utils::ascii_ispunct(' '), "ascii_ispunct(' ') is false");
	expect(!hoedown::utils::ascii_ispunct('A'), "ascii_ispunct('A') is false");
	expect(!hoedown::utils::ascii_ispunct(0x7f), "ascii_ispunct(0x7f) is false");
}

void
test_ascii_iequal()
{
	using hoedown::utils::ascii_iequal;

	expect(ascii_iequal("", ""), "ascii_iequal empty strings");
	expect(ascii_iequal("div", "div"), "ascii_iequal identical");
	expect(ascii_iequal("DIV", "div"), "ascii_iequal uppercase");
	expect(ascii_iequal("DiV", "dIv"), "ascii_iequal mixed case");
	expect(ascii_iequal("mailto:", "MAILTO:"), "ascii_iequal mailto");
	expect(ascii_iequal("h1", "H1"), "ascii_iequal digit suffix");

	expect(!ascii_iequal("div", "span"), "ascii_iequal different words");
	expect(!ascii_iequal("div", "DIVX"), "ascii_iequal different lengths");
	expect(!ascii_iequal("div", ""), "ascii_iequal empty vs word");
	expect(!ascii_iequal("h1", "h2"), "ascii_iequal different digits");
	expect(!ascii_iequal("a-b", "a_b"), "ascii_iequal punctuation differs");

	const char high_a[] = {static_cast<char>(0xc4), '\0'};
	const char high_b[] = {static_cast<char>(0xe4), '\0'};
	expect(ascii_iequal(high_a, high_a), "ascii_iequal identical high bytes");
	expect(!ascii_iequal(high_a, high_b), "ascii_iequal does not fold high bytes");
}

} // namespace

int
main()
{
	test_ascii_tolower();
	test_classifiers();
	test_ascii_iequal();

	if (failures != 0) {
		std::cerr << failures << " check(s) failed\n";
		return 1;
	}

	std::cout << "OK\n";
	return 0;
}
