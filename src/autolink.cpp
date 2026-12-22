#include "autolink.hpp"
#include "utils.hpp"

#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <string_view>

namespace hoedown {

bool
autolink_is_safe(const std::uint8_t *data, std::size_t size)
{
	static const std::size_t valid_uris_count = 6;
	static const char *valid_uris[] = {
		"http://", "https://", "/", "#", "ftp://", "mailto:"
	};
	static const std::size_t valid_uris_size[] = { 7, 8, 1, 1, 6, 7 };
	std::size_t i;

	for (i = 0; i < valid_uris_count; ++i) {
		std::size_t len = valid_uris_size[i];

		if (size > len &&
			utils::ascii_iequal(
				std::string_view(reinterpret_cast<const char *>(data), len),
				std::string_view(valid_uris[i], len)) &&
			utils::ascii_isalnum(data[len]))
			return true;
	}

	return false;
}

static std::size_t
autolink_delim(std::uint8_t *data, std::size_t link_end, std::size_t /*max_rewind*/, std::size_t /*size*/)
{
	std::uint8_t cclose, copen = 0;
	std::size_t i;

	for (i = 0; i < link_end; ++i)
		if (data[i] == '<') {
			link_end = i;
			break;
		}

	while (link_end > 0) {
		if (std::strchr("?!.,:", data[link_end - 1]))
			link_end--;

		else if (data[link_end - 1] == ';') {
			std::size_t new_end = link_end - 2;

			while (new_end > 0 && utils::ascii_isalpha(data[new_end]))
				new_end--;

			if (new_end < link_end - 2 && data[new_end] == '&')
				link_end = new_end;
			else
				link_end--;
		}
		else break;
	}

	if (link_end == 0)
		return 0;

	cclose = data[link_end - 1];

	switch (cclose) {
	case '"':	copen = '"'; break;
	case '\'':	copen = '\''; break;
	case ')':	copen = '('; break;
	case ']':	copen = '['; break;
	case '}':	copen = '{'; break;
	}

	if (copen != 0) {
		std::size_t closing = 0;
		std::size_t opening = 0;
		i = 0;

		/* Try to close the final punctuation sign in this same line;
		 * if we managed to close it outside of the URL, that means that it's
		 * not part of the URL. If it closes inside the URL, that means it
		 * is part of the URL.
		 *
		 * Examples:
		 *
		 *	foo http://www.pokemon.com/Pikachu_(Electric) bar
		 *		=> http://www.pokemon.com/Pikachu_(Electric)
		 *
		 *	foo (http://www.pokemon.com/Pikachu_(Electric)) bar
		 *		=> http://www.pokemon.com/Pikachu_(Electric)
		 *
		 *	foo http://www.pokemon.com/Pikachu_(Electric)) bar
		 *		=> http://www.pokemon.com/Pikachu_(Electric))
		 *
		 *	(foo http://www.pokemon.com/Pikachu_(Electric)) bar
		 *		=> foo http://www.pokemon.com/Pikachu_(Electric)
		 */

		while (i < link_end) {
			if (data[i] == copen)
				opening++;
			else if (data[i] == cclose)
				closing++;

			i++;
		}

		if (closing != opening)
			link_end--;
	}

	return link_end;
}

static std::size_t
check_domain(std::uint8_t *data, std::size_t size, bool allow_short)
{
	std::size_t i, np = 0;

	if (!utils::ascii_isalnum(data[0]))
		return 0;

	for (i = 1; i < size - 1; ++i) {
		if (std::strchr(".:", data[i])) np++;
		else if (!utils::ascii_isalnum(data[i]) && data[i] != '-') break;
	}

	if (allow_short) {
		/* We don't need a valid domain in the strict sense (with
		 * least one dot; so just make sure it's composed of valid
		 * domain characters and return the length of the the valid
		 * sequence. */
		return i;
	} else {
		/* a valid domain needs to have at least a dot.
		 * that's as far as we get */
		return np ? i : 0;
	}
}

std::size_t
autolink__www(
	std::size_t *rewind_p,
	buffer *link,
	std::uint8_t *data,
	std::size_t max_rewind,
	std::size_t size,
	autolink_flags /*flags*/)
{
	std::size_t link_end;

	if (max_rewind > 0 && !utils::ascii_ispunct(data[-1]) && !utils::ascii_isspace(data[-1]))
		return 0;

	if (size < 4 || std::memcmp(data, "www.", std::strlen("www.")) != 0)
		return 0;

	link_end = check_domain(data, size, false);

	if (link_end == 0)
		return 0;

	while (link_end < size && !utils::ascii_isspace(data[link_end]))
		link_end++;

	link_end = autolink_delim(data, link_end, max_rewind, size);

	if (link_end == 0)
		return 0;

	buffer_put(link, data, link_end);
	*rewind_p = 0;

	return (int)link_end;
}

std::size_t
autolink__email(
	std::size_t *rewind_p,
	buffer *link,
	std::uint8_t *data,
	std::size_t max_rewind,
	std::size_t size,
	autolink_flags /*flags*/)
{
	std::size_t link_end, rewind;
	int nb = 0, np = 0;

	for (rewind = 0; rewind < max_rewind; ++rewind) {
		std::uint8_t c = data[-1 - rewind];

		if (utils::ascii_isalnum(c))
			continue;

		if (std::strchr(".+-_", c))
			continue;

		break;
	}

	if (rewind == 0)
		return 0;

	for (link_end = 0; link_end < size; ++link_end) {
		std::uint8_t c = data[link_end];

		if (utils::ascii_isalnum(c))
			continue;

		if (c == '@')
			nb++;
		else if (c == '.' && link_end < size - 1)
			np++;
		else if (c != '-' && c != '_')
			break;
	}

	if (link_end < 2 || nb != 1 || np == 0 ||
		!utils::ascii_isalpha(data[link_end - 1]))
		return 0;

	link_end = autolink_delim(data, link_end, max_rewind, size);

	if (link_end == 0)
		return 0;

	buffer_put(link, data - rewind, link_end + rewind);
	*rewind_p = rewind;

	return link_end;
}

std::size_t
autolink__url(
	std::size_t *rewind_p,
	buffer *link,
	std::uint8_t *data,
	std::size_t max_rewind,
	std::size_t size,
	autolink_flags flags)
{
	std::size_t link_end, rewind = 0, domain_len;

	if (size < 4 || data[1] != '/' || data[2] != '/')
		return 0;

	while (rewind < max_rewind && utils::ascii_isalpha(data[-1 - rewind]))
		rewind++;

	if (!autolink_is_safe(data - rewind, size + rewind))
		return 0;

	link_end = std::strlen("://");

	domain_len = check_domain(
		data + link_end,
		size - link_end,
		any(flags & autolink_flags::short_domains));

	if (domain_len == 0)
		return 0;

	link_end += domain_len;
	while (link_end < size && !utils::ascii_isspace(data[link_end]))
		link_end++;

	link_end = autolink_delim(data, link_end, max_rewind, size);

	if (link_end == 0)
		return 0;

	buffer_put(link, data - rewind, link_end + rewind);
	*rewind_p = rewind;

	return link_end;
}

} // namespace hoedown
