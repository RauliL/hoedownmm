/* utils.hpp - small helpers used inside the library */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace hoedown::utils {

/* ASCII case fold. Bypasses locale-aware std::tolower. */
inline std::uint8_t
ascii_tolower(std::uint8_t c)
{
	if (c >= 'A' && c <= 'Z')
		return static_cast<std::uint8_t>(c + ('a' - 'A'));
	return c;
}

/* ASCII letter test. Bypasses locale-aware std::isalpha. */
inline bool
ascii_isalpha(std::uint8_t c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

/* ASCII digit test. Bypasses locale-aware std::isdigit. */
inline bool
ascii_isdigit(std::uint8_t c)
{
	return c >= '0' && c <= '9';
}

/* ASCII letter or digit test. Bypasses locale-aware std::isalnum. */
inline bool
ascii_isalnum(std::uint8_t c)
{
	return ascii_isalpha(c) || ascii_isdigit(c);
}

/* ASCII whitespace test. Bypasses locale-aware std::isspace. */
inline bool
ascii_isspace(std::uint8_t c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

/* ASCII punctuation test. Bypasses locale-aware std::ispunct. */
inline bool
ascii_ispunct(std::uint8_t c)
{
	return c >= 0x21 && c <= 0x7e && !ascii_isalnum(c);
}

/* ASCII case-insensitive equality. Bypasses locale-aware case folding. */
inline bool
ascii_iequal(std::string_view a, std::string_view b)
{
	if (a.size() != b.size())
		return false;

	for (std::size_t i = 0; i < a.size(); ++i) {
		if (ascii_tolower(static_cast<std::uint8_t>(a[i])) !=
			ascii_tolower(static_cast<std::uint8_t>(b[i])))
			return false;
	}

	return true;
}

} // namespace hoedown::utils
