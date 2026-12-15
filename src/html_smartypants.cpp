#include <hoedownmm/html.hpp>

#include "buffer.hpp"
#include "html_internal.hpp"

#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cctype>

namespace hoedown {

struct smartypants_data {
	bool in_squote;
	bool in_dquote;
};

static std::size_t smartypants_cb__ltag(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__dquote(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__amp(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__period(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__number(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__dash(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__parens(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__squote(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__backtick(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);
static std::size_t smartypants_cb__escape(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size);

static std::size_t (*smartypants_cb_ptrs[])
	(buffer *, struct smartypants_data *, std::uint8_t, const std::uint8_t *, std::size_t) =
{
	nullptr,				/* 0 */
	smartypants_cb__dash,	/* 1 */
	smartypants_cb__parens,	/* 2 */
	smartypants_cb__squote, /* 3 */
	smartypants_cb__dquote, /* 4 */
	smartypants_cb__amp,	/* 5 */
	smartypants_cb__period,	/* 6 */
	smartypants_cb__number,	/* 7 */
	smartypants_cb__ltag,	/* 8 */
	smartypants_cb__backtick, /* 9 */
	smartypants_cb__escape, /* 10 */
};

static const std::uint8_t smartypants_cb_chars[UINT8_MAX+1] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 4, 0, 0, 0, 5, 3, 2, 0, 0, 0, 0, 1, 6, 0,
	0, 7, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0,
	9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

static bool
word_boundary(std::uint8_t c)
{
	return c == 0 || std::isspace(c) || std::ispunct(c);
}

/*
	If 'text' begins with any kind of single quote (e.g. "'" or "&apos;" etc.),
	returns the length of the sequence of characters that makes up the single-
	quote.  Otherwise, returns zero.
*/
static std::size_t
squote_len(const std::uint8_t *text, std::size_t size)
{
	static const char* single_quote_list[] = { "'", "&#39;", "&#x27;", "&apos;", nullptr };
	const char* const* p;

	for (p = single_quote_list; *p; ++p) {
		std::size_t len = std::strlen(*p);
		if (size >= len && std::memcmp(text, *p, len) == 0) {
			return len;
		}
	}

	return 0;
}

/* Converts " or ' at very beginning or end of a word to left or right quote */
static bool
smartypants_quotes(buffer *ob, std::uint8_t previous_char, std::uint8_t next_char, std::uint8_t quote, bool *is_open)
{
	char ent[8];

	if (*is_open && !word_boundary(next_char))
		return false;

	if (!(*is_open) && !word_boundary(previous_char))
		return false;

	std::snprintf(ent, sizeof(ent), "&%c%cquo;", (*is_open) ? 'r' : 'l', quote);
	*is_open = !(*is_open);
	buffer_puts(ob, ent);
	return true;
}

/*
	Converts ' to left or right single quote; but the initial ' might be in
	different forms, e.g. &apos; or &#39; or &#x27;.
	'squote_text' points to the original single quote, and 'squote_size' is its length.
	'text' points at the last character of the single-quote, e.g. ' or ;
*/
static std::size_t
smartypants_squote(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size,
				   const std::uint8_t *squote_text, std::size_t squote_size)
{
	if (size >= 2) {
		auto t1 = static_cast<std::uint8_t>(std::tolower(text[1]));
		std::size_t next_squote_len = squote_len(text+1, size-1);

		/* convert '' to &ldquo; or &rdquo; */
		if (next_squote_len > 0) {
			std::uint8_t next_char = (size > 1+next_squote_len) ? text[1+next_squote_len] : 0;
			if (smartypants_quotes(ob, previous_char, next_char, 'd', &smrt->in_dquote))
				return next_squote_len;
		}

		/* Tom's, isn't, I'm, I'd */
		if ((t1 == 's' || t1 == 't' || t1 == 'm' || t1 == 'd') &&
			(size == 3 || word_boundary(text[2]))) {
			HOEDOWN_BUFPUTSL(ob, "&rsquo;");
			return 0;
		}

		/* you're, you'll, you've */
		if (size >= 3) {
			auto t2 = static_cast<std::uint8_t>(std::tolower(text[2]));

			if (((t1 == 'r' && t2 == 'e') ||
				(t1 == 'l' && t2 == 'l') ||
				(t1 == 'v' && t2 == 'e')) &&
				(size == 4 || word_boundary(text[3]))) {
				HOEDOWN_BUFPUTSL(ob, "&rsquo;");
				return 0;
			}
		}
	}

	if (smartypants_quotes(ob, previous_char, size > 0 ? text[1] : 0, 's', &smrt->in_squote))
		return 0;

	buffer_put(ob, squote_text, squote_size);
	return 0;
}

/* Converts ' to left or right single quote. */
static std::size_t
smartypants_cb__squote(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size)
{
	return smartypants_squote(ob, smrt, previous_char, text, size, text, 1);
}

/* Converts (c), (r), (tm) */
static std::size_t
smartypants_cb__parens(buffer *ob, struct smartypants_data */*smrt*/, std::uint8_t /*previous_char*/, const std::uint8_t *text, std::size_t size)
{
	if (size >= 3) {
		auto t1 = static_cast<std::uint8_t>(std::tolower(text[1]));
		auto t2 = static_cast<std::uint8_t>(std::tolower(text[2]));

		if (t1 == 'c' && t2 == ')') {
			HOEDOWN_BUFPUTSL(ob, "&copy;");
			return 2;
		}

		if (t1 == 'r' && t2 == ')') {
			HOEDOWN_BUFPUTSL(ob, "&reg;");
			return 2;
		}

		if (size >= 4 && t1 == 't' && t2 == 'm' && text[3] == ')') {
			HOEDOWN_BUFPUTSL(ob, "&trade;");
			return 3;
		}
	}

	buffer_putc(ob, text[0]);
	return 0;
}

/* Converts "--" to em-dash, etc. */
static std::size_t
smartypants_cb__dash(buffer *ob, struct smartypants_data */*smrt*/, std::uint8_t /*previous_char*/, const std::uint8_t *text, std::size_t size)
{
	if (size >= 3 && text[1] == '-' && text[2] == '-') {
		HOEDOWN_BUFPUTSL(ob, "&mdash;");
		return 2;
	}

	if (size >= 2 && text[1] == '-') {
		HOEDOWN_BUFPUTSL(ob, "&ndash;");
		return 1;
	}

	buffer_putc(ob, text[0]);
	return 0;
}

/* Converts &quot; etc. */
static std::size_t
smartypants_cb__amp(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size)
{
	std::size_t len;
	if (size >= 6 && std::memcmp(text, "&quot;", 6) == 0) {
		if (smartypants_quotes(ob, previous_char, size >= 7 ? text[6] : 0, 'd', &smrt->in_dquote))
			return 5;
	}

	len = squote_len(text, size);
	if (len > 0) {
		return (len-1) + smartypants_squote(ob, smrt, previous_char, text+(len-1), size-(len-1), text, len);
	}

	if (size >= 4 && std::memcmp(text, "&#0;", 4) == 0)
		return 3;

	buffer_putc(ob, '&');
	return 0;
}

/* Converts "..." to ellipsis */
static std::size_t
smartypants_cb__period(buffer *ob, struct smartypants_data */*smrt*/, std::uint8_t /*previous_char*/, const std::uint8_t *text, std::size_t size)
{
	if (size >= 3 && text[1] == '.' && text[2] == '.') {
		HOEDOWN_BUFPUTSL(ob, "&hellip;");
		return 2;
	}

	if (size >= 5 && text[1] == ' ' && text[2] == '.' && text[3] == ' ' && text[4] == '.') {
		HOEDOWN_BUFPUTSL(ob, "&hellip;");
		return 4;
	}

	buffer_putc(ob, text[0]);
	return 0;
}

/* Converts `` to opening double quote */
static std::size_t
smartypants_cb__backtick(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size)
{
	if (size >= 2 && text[1] == '`') {
		if (smartypants_quotes(ob, previous_char, size >= 3 ? text[2] : 0, 'd', &smrt->in_dquote))
			return 1;
	}

	buffer_putc(ob, text[0]);
	return 0;
}

/* Converts 1/2, 1/4, 3/4 */
static std::size_t
smartypants_cb__number(buffer *ob, struct smartypants_data */*smrt*/, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size)
{
	if (word_boundary(previous_char) && size >= 3) {
		if (text[0] == '1' && text[1] == '/' && text[2] == '2') {
			if (size == 3 || word_boundary(text[3])) {
				HOEDOWN_BUFPUTSL(ob, "&frac12;");
				return 2;
			}
		}

		if (text[0] == '1' && text[1] == '/' && text[2] == '4') {
			if (size == 3 || word_boundary(text[3]) ||
				(size >= 5 && std::tolower(text[3]) == 't' && std::tolower(text[4]) == 'h')) {
				HOEDOWN_BUFPUTSL(ob, "&frac14;");
				return 2;
			}
		}

		if (text[0] == '3' && text[1] == '/' && text[2] == '4') {
			if (size == 3 || word_boundary(text[3]) ||
				(size >= 6 && std::tolower(text[3]) == 't' && std::tolower(text[4]) == 'h' && std::tolower(text[5]) == 's')) {
				HOEDOWN_BUFPUTSL(ob, "&frac34;");
				return 2;
			}
		}
	}

	buffer_putc(ob, text[0]);
	return 0;
}

/* Converts " to left or right double quote */
static std::size_t
smartypants_cb__dquote(buffer *ob, struct smartypants_data *smrt, std::uint8_t previous_char, const std::uint8_t *text, std::size_t size)
{
	if (!smartypants_quotes(ob, previous_char, size > 0 ? text[1] : 0, 'd', &smrt->in_dquote))
		HOEDOWN_BUFPUTSL(ob, "&quot;");

	return 0;
}

static std::size_t
smartypants_cb__ltag(buffer *ob, struct smartypants_data */*smrt*/, std::uint8_t /*previous_char*/, const std::uint8_t *text, std::size_t size)
{
	static const char *skip_tags[] = {
	  "pre", "code", "var", "samp", "kbd", "math", "script", "style"
	};
	static const std::size_t skip_tags_count = 8;

	std::size_t tag, i = 0;

	/* This is a comment. Copy everything verbatim until --> or EOF is seen. */
	if (i + 4 < size && std::memcmp(text + i, "<!--", 4) == 0) {
		i += 4;
		while (i + 3 < size && std::memcmp(text + i, "-->",  3) != 0)
			i++;
		i += 3;
		buffer_put(ob, text, i + 1);
		return i;
	}

	while (i < size && text[i] != '>')
		i++;

	for (tag = 0; tag < skip_tags_count; ++tag) {
		if (html_is_tag(text, size, skip_tags[tag]) == html_tag::open)
			break;
	}

	if (tag < skip_tags_count) {
		for (;;) {
			while (i < size && text[i] != '<')
				i++;

			if (i == size)
				break;

			if (html_is_tag(text + i, size - i, skip_tags[tag]) == html_tag::close)
				break;

			i++;
		}

		while (i < size && text[i] != '>')
			i++;
	}

	buffer_put(ob, text, i + 1);
	return i;
}

static std::size_t
smartypants_cb__escape(buffer *ob, struct smartypants_data */*smrt*/, std::uint8_t /*previous_char*/, const std::uint8_t *text, std::size_t size)
{
	if (size < 2)
		return 0;

	switch (text[1]) {
	case '\\':
	case '"':
	case '\'':
	case '.':
	case '-':
	case '`':
		buffer_putc(ob, text[1]);
		return 1;

	default:
		buffer_putc(ob, '\\');
		return 0;
	}
}

#if 0
static struct {
    std::uint8_t c0;
    const std::uint8_t *pattern;
    const std::uint8_t *entity;
    int skip;
} smartypants_subs[] = {
    { '\'', "'s>",      "&rsquo;",  0 },
    { '\'', "'t>",      "&rsquo;",  0 },
    { '\'', "'re>",     "&rsquo;",  0 },
    { '\'', "'ll>",     "&rsquo;",  0 },
    { '\'', "'ve>",     "&rsquo;",  0 },
    { '\'', "'m>",      "&rsquo;",  0 },
    { '\'', "'d>",      "&rsquo;",  0 },
    { '-',  "--",       "&mdash;",  1 },
    { '-',  "<->",      "&ndash;",  0 },
    { '.',  "...",      "&hellip;", 2 },
    { '.',  ". . .",    "&hellip;", 4 },
    { '(',  "(c)",      "&copy;",   2 },
    { '(',  "(r)",      "&reg;",    2 },
    { '(',  "(tm)",     "&trade;",  3 },
    { '3',  "<3/4>",    "&frac34;", 2 },
    { '3',  "<3/4ths>", "&frac34;", 2 },
    { '1',  "<1/2>",    "&frac12;", 2 },
    { '1',  "<1/4>",    "&frac14;", 2 },
    { '1',  "<1/4th>",  "&frac14;", 2 },
    { '&',  "&#0;",      0,       3 },
};
#endif

void
html_smartypants(buffer *ob, const std::uint8_t *text, std::size_t size)
{
	std::size_t i;
	struct smartypants_data smrt = {false, false};

	if (!text)
		return;

	buffer_grow(ob, size);

	for (i = 0; i < size; ++i) {
		std::size_t org;
		std::uint8_t action = 0;

		org = i;
		while (i < size && (action = smartypants_cb_chars[text[i]]) == 0)
			i++;

		if (i > org)
			buffer_put(ob, text + org, i - org);

		if (i < size) {
			i += smartypants_cb_ptrs[(int)action]
				(ob, &smrt, i ? text[i - 1] : 0, text + i, size - i);
		}
	}
}

} // namespace hoedown
