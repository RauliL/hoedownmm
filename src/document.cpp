#include "autolink.hpp"
#include "document.hpp"
#include "buffer.hpp"
#include "utils.hpp"

#include <cassert>
#include <cstring>
#include <cstdio>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace hoedown {

#define BUFFER_BLOCK 0
#define BUFFER_SPAN 1


const char *find_block_tag(const char *str, unsigned int len);

/* char_trigger: function pointer to render active chars */
/*   returns the number of chars taken care of */
/*   data is the pointer of the beginning of the span */
/*   offset is the number of valid chars before data */
typedef std::size_t
(*char_trigger)(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);

static std::size_t char_emphasis(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_quote(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_linebreak(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_codespan(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_escape(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_entity(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_langle_tag(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_autolink_url(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_autolink_email(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_autolink_www(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_link(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_image(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_superscript(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);
static std::size_t char_math(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size);

enum class markdown_char : std::uint8_t {
	none = 0,
	emphasis,
	code_span,
	line_break,
	link,
	image,
	langle,
	escape,
	entity,
	autolink_url,
	autolink_email,
	autolink_www,
	superscript,
	quote,
	math
};

static char_trigger markdown_char_ptrs[] = {
	nullptr,
	&char_emphasis,
	&char_codespan,
	&char_linebreak,
	&char_link,
	&char_image,
	&char_langle_tag,
	&char_escape,
	&char_entity,
	&char_autolink_url,
	&char_autolink_email,
	&char_autolink_www,
	&char_superscript,
	&char_quote,
	&char_math
};

/***************************
 * HELPER FUNCTIONS *
 ***************************/

static buffer *
newbuf(document *doc, int type)
{
	static const std::size_t buf_size[2] = {256, 64};
	buffer_pool &pool = doc->work_bufs[type];

	if (pool.used < pool.items.size()) {
		buffer *work = pool.items[pool.used++].get();
		work->clear();
		return work;
	}

	auto work = std::make_unique<buffer>();
	work->reserve(buf_size[type]);
	buffer *ptr = work.get();
	pool.items.push_back(std::move(work));
	pool.used++;
	return ptr;
}

static void
popbuf(document *doc, int type)
{
	doc->work_bufs[type].used--;
}

static void
unscape_text(buffer *ob, std::span<const std::uint8_t> src)
{
	std::size_t i = 0, org;
	while (i < src.size()) {
		org = i;
		while (i < src.size() && src[i] != '\\')
			i++;

		if (i > org)
			buffer_put(ob, src.data() + org, i - org);

		if (i + 1 >= src.size())
			break;

		buffer_putc(ob, src[i + 1]);
		i += 2;
	}
}

static unsigned int
hash_link_ref(const std::uint8_t *link_ref, std::size_t length)
{
	std::size_t i;
	unsigned int hash = 0;

	for (i = 0; i < length; ++i)
		hash = utils::ascii_tolower(link_ref[i]) + (hash << 6) + (hash << 16) - hash;

	return hash;
}

static struct link_ref *
add_link_ref(
	struct link_ref **references,
	const std::uint8_t *name, std::size_t name_size)
{
	struct link_ref *ref = new link_ref{};

	ref->id = hash_link_ref(name, name_size);
	ref->next = references[ref->id % REF_TABLE_SIZE];

	references[ref->id % REF_TABLE_SIZE] = ref;
	return ref;
}

static link_ref *
find_link_ref(link_ref **references, std::uint8_t *name, std::size_t length)
{
	unsigned int hash = hash_link_ref(name, length);
	link_ref *ref = nullptr;

	ref = references[hash % REF_TABLE_SIZE];

	while (ref) {
		if (ref->id == hash)
			return ref;

		ref = ref->next;
	}

	return nullptr;
}

static void
free_link_refs(struct link_ref **references)
{
	std::size_t i;

	for (i = 0; i < REF_TABLE_SIZE; ++i) {
		struct link_ref *r = references[i];
		struct link_ref *next;

		while (r) {
			next = r->next;
			delete r;
			r = next;
		}

		references[i] = nullptr;
	}
}

static struct footnote_ref *
create_footnote_ref(struct footnote_list */*list*/, const std::uint8_t *name, std::size_t name_size)
{
	struct footnote_ref *ref = new footnote_ref{};

	ref->id = hash_link_ref(name, name_size);

	return ref;
}

static bool
add_footnote_ref(footnote_list *list, footnote_ref *ref)
{
	footnote_item *item = new footnote_item{};
	item->ref = ref;

	if (!list->head) {
		list->head = list->tail = item;
	} else {
		list->tail->next = item;
		list->tail = item;
	}
	list->count++;

	return true;
}

static footnote_ref *
find_footnote_ref(footnote_list *list, std::uint8_t *name, std::size_t length)
{
	unsigned int hash = hash_link_ref(name, length);
	footnote_item *item = nullptr;

	item = list->head;

	while (item) {
		if (item->ref->id == hash)
			return item->ref;
		item = item->next;
	}

	return nullptr;
}

static void
free_footnote_ref(footnote_ref *ref)
{
	delete ref;
}

static void
free_footnote_list(struct footnote_list *list, bool free_refs)
{
	struct footnote_item *item = list->head;
	struct footnote_item *next;

	while (item) {
		next = item->next;
		if (free_refs)
			free_footnote_ref(item->ref);
		delete item;
		item = next;
	}

	list->head = nullptr;
	list->tail = nullptr;
	list->count = 0;
}

static void
release_parse_data(document *doc)
{
	free_link_refs(doc->refs);
	free_footnote_list(&doc->footnotes_found, true);
	free_footnote_list(&doc->footnotes_used, false);
	doc->work_bufs[BUFFER_SPAN].used = 0;
	doc->work_bufs[BUFFER_BLOCK].used = 0;
	doc->in_link_body = false;
}

document::~document()
{
	release_parse_data(this);
}


/*
 * Check whether a char is a Markdown spacing char.

 * Right now we only consider spaces the actual
 * space and a newline: tabs and carriage returns
 * are filtered out during the preprocessing phase.
 *
 * If we wanted to actually be UTF-8 compliant, we
 * should instead extract an Unicode codepoint from
 * this character and check for space properties.
 */
static bool
_isspace(int c)
{
	return c == ' ' || c == '\n';
}

/* is_empty_all: verify that all the data is spacing */
static bool
is_empty_all(const std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0;
	while (i < size && _isspace(data[i])) i++;
	return i == size;
}

/*
 * Replace all spacing characters in data with spaces. As a special
 * case, this collapses a newline with the previous space, if possible.
 */
static void
replace_spacing(buffer *ob, const std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0, mark;
	buffer_grow(ob, size);
	while (1) {
		mark = i;
		while (i < size && data[i] != '\n') i++;
		buffer_put(ob, data + mark, i - mark);

		if (i >= size) break;

		if (!(i > 0 && data[i-1] == ' '))
			buffer_putc(ob, ' ');
		i++;
	}
}

/****************************
 * INLINE PARSING FUNCTIONS *
 ****************************/

/* is_mail_autolink • looks for the address part of a mail autolink and '>' */
/* this is less strict than the original markdown e-mail address matching */
static std::size_t
is_mail_autolink(std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0, nb = 0;

	/* address is assumed to be: [-@._a-zA-Z0-9]+ with exactly one '@' */
	for (i = 0; i < size; ++i) {
		if (utils::ascii_isalnum(data[i]))
			continue;

		switch (data[i]) {
			case '@':
				nb++;

			case '-':
			case '.':
			case '_':
				break;

			case '>':
				return (nb == 1) ? i + 1 : 0;

			default:
				return 0;
		}
	}

	return 0;
}

/* tag_length • returns the length of the given tag, or 0 is it's not valid */
static std::size_t
tag_length(std::uint8_t *data, std::size_t size, std::optional<autolink_type> &autolink)
{
	std::size_t i, j;

	/* a valid tag can't be shorter than 3 chars */
	if (size < 3) return 0;

	if (data[0] != '<') return 0;

        /* HTML comment, laxist form */
        if (size > 5 && data[1] == '!' && data[2] == '-' && data[3] == '-') {
		i = 5;

		while (i < size && !(data[i - 2] == '-' && data[i - 1] == '-' && data[i] == '>'))
			i++;

		i++;

		if (i <= size)
			return i;
        }

	/* begins with a '<' optionally followed by '/', followed by letter or number */
        i = (data[1] == '/') ? 2 : 1;

	if (!utils::ascii_isalnum(data[i]))
		return 0;

	/* scheme test */
	autolink = std::nullopt;

	/* try to find the beginning of an URI */
	while (i < size && (utils::ascii_isalnum(data[i]) || data[i] == '.' || data[i] == '+' || data[i] == '-'))
		i++;

	if (i > 1 && data[i] == '@') {
		if ((j = is_mail_autolink(data + i, size - i)) != 0) {
			autolink = autolink_type::email;
			return i + j;
		}
	}

	if (i > 2 && data[i] == ':') {
		autolink = autolink_type::normal;
		i++;
	}

	/* completing autolink test: no spacing or ' or " */
	if (i >= size)
		autolink = std::nullopt;

	else if (autolink) {
		j = i;

		while (i < size) {
			if (data[i] == '\\') i += 2;
			else if (data[i] == '>' || data[i] == '\'' ||
					data[i] == '"' || data[i] == ' ' || data[i] == '\n')
					break;
			else i++;
		}

		if (i >= size) return 0;
		if (i > j && data[i] == '>') return i + 1;
		/* one of the forbidden chars has been found */
		autolink = std::nullopt;
	}

	/* looking for something looking like a tag end */
	while (i < size && data[i] != '>') i++;
	if (i >= size) return 0;
	return i + 1;
}

/* parse_inline • parses inline markdown elements */
static void
parse_inline(buffer *ob, document *doc, std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0, end = 0, consumed = 0;
	std::uint8_t *active_char = doc->active_char;

	if (doc->work_bufs[BUFFER_SPAN].used +
		doc->work_bufs[BUFFER_BLOCK].used > doc->max_nesting)
		return;

	while (i < size) {
		/* copying inactive chars into the output */
		while (end < size && active_char[data[end]] == 0)
			end++;

		doc->md->text(*ob, std::span<const std::uint8_t>(data + i, end - i));

		if (end >= size) break;
		i = end;

		end = markdown_char_ptrs[ (int)active_char[data[end]] ](ob, doc, data + i, i - consumed, size - i);
		if (!end) /* no action from the callback */
			end = i + 1;
		else {
			i += end;
			end = i;
			consumed = i;
		}
	}
}

/* is_escaped • returns whether special char at data[loc] is escaped by '\\' */
static bool
is_escaped(std::uint8_t *data, std::size_t loc)
{
	std::size_t i = loc;
	while (i >= 1 && data[i - 1] == '\\')
		i--;

	/* odd numbers of backslashes escapes data[loc] */
	return (loc - i) % 2;
}

/* find_emph_char • looks for the next emph uint8_t, skipping other constructs */
static std::size_t
find_emph_char(std::uint8_t *data, std::size_t size, std::uint8_t c)
{
	std::size_t i = 0;

	while (i < size) {
		while (i < size && data[i] != c && data[i] != '[' && data[i] != '`')
			i++;

		if (i == size)
			return 0;

		/* not counting escaped chars */
		if (is_escaped(data, i)) {
			i++; continue;
		}

		if (data[i] == c)
			return i;

		/* skipping a codespan */
		if (data[i] == '`') {
			std::size_t span_nb = 0, bt;
			std::size_t tmp_i = 0;

			/* counting the number of opening backticks */
			while (i < size && data[i] == '`') {
				i++; span_nb++;
			}

			if (i >= size) return 0;

			/* finding the matching closing sequence */
			bt = 0;
			while (i < size && bt < span_nb) {
				if (!tmp_i && data[i] == c) tmp_i = i;
				if (data[i] == '`') bt++;
				else bt = 0;
				i++;
			}

			/* not a well-formed codespan; use found matching emph char */
			if (bt < span_nb && i >= size) return tmp_i;
		}
		/* skipping a link */
		else if (data[i] == '[') {
			std::size_t tmp_i = 0;
			std::uint8_t cc;

			i++;
			while (i < size && data[i] != ']') {
				if (!tmp_i && data[i] == c) tmp_i = i;
				i++;
			}

			i++;
			while (i < size && _isspace(data[i]))
				i++;

			if (i >= size)
				return tmp_i;

			switch (data[i]) {
			case '[':
				cc = ']'; break;

			case '(':
				cc = ')'; break;

			default:
				if (tmp_i)
					return tmp_i;
				else
					continue;
			}

			i++;
			while (i < size && data[i] != cc) {
				if (!tmp_i && data[i] == c) tmp_i = i;
				i++;
			}

			if (i >= size)
				return tmp_i;

			i++;
		}
	}

	return 0;
}

/* parse_emph1 • parsing single emphase */
/* closed by a symbol not preceded by spacing and not followed by symbol */
static std::size_t
parse_emph1(buffer *ob, document *doc, std::uint8_t *data, std::size_t size, std::uint8_t c)
{
	std::size_t i = 0, len;
	buffer *work = 0;
	int r;

	/* skipping one symbol if coming from emph3 */
	if (size > 1 && data[0] == c && data[1] == c) i = 1;

	while (i < size) {
		len = find_emph_char(data + i, size - i, c);
		if (!len) return 0;
		i += len;
		if (i >= size) return 0;

		if (data[i] == c && !_isspace(data[i - 1])) {

			if (any(doc->ext_flags & extensions::no_intra_emphasis)) {
				if (i + 1 < size && utils::ascii_isalnum(data[i + 1]))
					continue;
			}

			work = newbuf(doc, BUFFER_SPAN);
			parse_inline(work, doc, data, i);

			if (any(doc->ext_flags & extensions::underline) && c == '_')
				r = doc->md->underline(*ob, buffer_span(work));
			else
				r = doc->md->emphasis(*ob, buffer_span(work));

			popbuf(doc, BUFFER_SPAN);
			return r ? i + 1 : 0;
		}
	}

	return 0;
}

/* parse_emph2 • parsing single emphase */
static std::size_t
parse_emph2(buffer *ob, document *doc, std::uint8_t *data, std::size_t size, std::uint8_t c)
{
	std::size_t i = 0, len;
	buffer *work = 0;
	int r;

	while (i < size) {
		len = find_emph_char(data + i, size - i, c);
		if (!len) return 0;
		i += len;

		if (i + 1 < size && data[i] == c && data[i + 1] == c && i && !_isspace(data[i - 1])) {
			work = newbuf(doc, BUFFER_SPAN);
			parse_inline(work, doc, data, i);

			if (c == '~')
				r = doc->md->strikethrough(*ob, buffer_span(work));
			else if (c == '=')
				r = doc->md->highlight(*ob, buffer_span(work));
			else
				r = doc->md->double_emphasis(*ob, buffer_span(work));

			popbuf(doc, BUFFER_SPAN);
			return r ? i + 2 : 0;
		}
		i++;
	}
	return 0;
}

/* parse_emph3 • parsing single emphase */
/* finds the first closing tag, and delegates to the other emph */
static std::size_t
parse_emph3(buffer *ob, document *doc, std::uint8_t *data, std::size_t size, std::uint8_t c)
{
	std::size_t i = 0, len;
	int r;

	while (i < size) {
		len = find_emph_char(data + i, size - i, c);
		if (!len) return 0;
		i += len;

		/* skip spacing preceded symbols */
		if (data[i] != c || _isspace(data[i - 1]))
			continue;

		if (i + 2 < size && data[i + 1] == c && data[i + 2] == c && (any(doc->syntax_mask & syntax::triple_emphasis))) {
			/* triple symbol found */
			buffer *work = newbuf(doc, BUFFER_SPAN);

			parse_inline(work, doc, data, i);
			r = doc->md->triple_emphasis(*ob, buffer_span(work));
			popbuf(doc, BUFFER_SPAN);
			return r ? i + 3 : 0;

		} else if (i + 1 < size && data[i + 1] == c) {
			/* double symbol found, handing over to emph1 */
			len = parse_emph1(ob, doc, data - 2, size + 2, c);
			if (!len) return 0;
			else return len - 2;

		} else {
			/* single symbol found, handing over to emph2 */
			len = parse_emph2(ob, doc, data - 1, size + 1, c);
			if (!len) return 0;
			else return len - 1;
		}
	}
	return 0;
}

/* parse_math • parses a math span until the given ending delimiter */
static std::size_t
parse_math(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size, const char *end, std::size_t delimsz, bool displaymode)
{
	std::size_t i = delimsz;

	if (!(any(doc->syntax_mask & syntax::math)))
		return 0;

	/* find ending delimiter */
	while (1) {
		while (i < size && data[i] != (std::uint8_t)end[0])
			i++;

		if (i >= size)
			return 0;

		if (!is_escaped(data, i) && !(i + delimsz > size)
			&& std::memcmp(data + i, end, delimsz) == 0)
			break;

		i++;
	}

	/* prepare buffers */
	std::span<const std::uint8_t> text(data + delimsz, i - delimsz);

	/* if this is a $$ and MATH_EXPLICIT is not active,
	 * guess whether displaymode should be enabled from the context */
	i += delimsz;
	if (delimsz == 2 && !(any(doc->ext_flags & extensions::math_explicit)))
		displaymode = is_empty_all(data - offset, offset) && is_empty_all(data + i, size - i);

	/* call callback */
	if (doc->md->math(*ob, text, displaymode))
		return i;

	return 0;
}

/* char_emphasis • single and double emphasis parsing */
static std::size_t
char_emphasis(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size)
{
	std::uint8_t c = data[0];
	std::size_t ret;

	if (any(doc->ext_flags & extensions::no_intra_emphasis)) {
		if (offset > 0 && !_isspace(data[-1]) && data[-1] != '>' && data[-1] != '(')
			return 0;
	}

	if (size > 2 && data[1] != c) {
		/* spacing cannot follow an opening emphasis;
		 * strikethrough and highlight only takes two characters '~~' */
		if (c == '~' || c == '=' || _isspace(data[1]) || (ret = parse_emph1(ob, doc, data + 1, size - 1, c)) == 0)
			return 0;

		return ret + 1;
	}

	if (size > 3 && data[1] == c && data[2] != c) {
		if (_isspace(data[2]) || (ret = parse_emph2(ob, doc, data + 2, size - 2, c)) == 0)
			return 0;

		return ret + 2;
	}

	if (size > 4 && data[1] == c && data[2] == c && data[3] != c) {
		if (c == '~' || c == '=' || _isspace(data[3]) || (ret = parse_emph3(ob, doc, data + 3, size - 3, c)) == 0)
			return 0;

		return ret + 3;
	}

	return 0;
}


/* char_linebreak • '\n' preceded by two spaces (assuming linebreak != 0) */
static std::size_t
char_linebreak(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t /*size*/)
{
	if (offset < 2 || data[-1] != ' ' || data[-2] != ' ')
		return 0;

	/* removing the last space from ob and rendering */
	while (!ob->empty() && ob->back() == ' ')
		ob->pop_back();

	return doc->md->line_break(*ob) ? 1 : 0;
}


/* char_codespan • '`' parsing a code span (assuming codespan != 0) */
static std::size_t
char_codespan(buffer *ob, document *doc, std::uint8_t *data, std::size_t /*offset*/, std::size_t size)
{
	std::size_t end, nb = 0, i, f_begin, f_end;

	/* counting the number of backticks in the delimiter */
	while (nb < size && data[nb] == '`')
		nb++;

	/* finding the next delimiter */
	i = 0;
	for (end = nb; end < size && i < nb; end++) {
		if (data[end] == '`') i++;
		else i = 0;
	}

	if (i < nb && end >= size)
		return 0; /* no matching delimiter */

	/* trimming outside spaces */
	f_begin = nb;
	while (f_begin < end && data[f_begin] == ' ')
		f_begin++;

	f_end = end - nb;
	while (f_end > nb && data[f_end-1] == ' ')
		f_end--;

	/* real code span */
	if (f_begin < f_end) {
		if (!doc->md->code_span(*ob, std::span<const std::uint8_t>(data + f_begin, f_end - f_begin)))
			end = 0;
	} else {
		if (!doc->md->code_span(*ob, {}))
			end = 0;
	}

	return end;
}

/* char_quote • '"' parsing a quote */
static std::size_t
char_quote(buffer *ob, document *doc, std::uint8_t *data, std::size_t /*offset*/, std::size_t size)
{
	std::size_t end, nq = 0, i, f_begin, f_end;

	/* counting the number of quotes in the delimiter */
	while (nq < size && data[nq] == '"')
		nq++;

	/* finding the next delimiter */
	end = nq;
	while (1) {
		i = end;
		end += find_emph_char(data + end, size - end, '"');
		if (end == i) return 0;		/* no matching delimiter */
		i = end;
		while (end < size && data[end] == '"' && end - i < nq) end++;
		if (end - i >= nq) break;
	}

	/* trimming outside spaces */
	f_begin = nq;
	while (f_begin < end && data[f_begin] == ' ')
		f_begin++;

	f_end = end - nq;
	while (f_end > nq && data[f_end-1] == ' ')
		f_end--;

	/* real quote */
	if (f_begin < f_end) {
		buffer *work = newbuf(doc, BUFFER_SPAN);
		parse_inline(work, doc, data + f_begin, f_end - f_begin);

		if (!doc->md->quote(*ob, buffer_span(work)))
			end = 0;
		popbuf(doc, BUFFER_SPAN);
	} else {
		if (!doc->md->quote(*ob, {}))
			end = 0;
	}

	return end;
}


/* char_escape • '\\' backslash escape */
static std::size_t
char_escape(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size)
{
	static const char *escape_chars = "\\`*_{}[]()#+-.!:|&<>^~=\"$";
	std::size_t w;

	if (size > 1) {
		if (data[1] == '\\' && (any(doc->ext_flags & extensions::math)) &&
			size > 2 && (data[2] == '(' || data[2] == '[')) {
			const char *end = (data[2] == '[') ? "\\\\]" : "\\\\)";
			w = parse_math(ob, doc, data, offset, size, end, 3, data[2] == '[');
			if (w) return w;
		}

		if (!std::strchr(escape_chars, data[1]))
			return 0;

		doc->md->text(*ob, std::span<const std::uint8_t>(data + 1, 1));
	} else if (size == 1) {
		doc->md->text(*ob, std::span<const std::uint8_t>(data, 1));
	}

	return 2;
}

/* char_entity • '&' escaped when it doesn't belong to an entity */
/* valid entities are assumed to be anything matching &#?[A-Za-z0-9]+; */
static std::size_t
char_entity(buffer *ob, document *doc, std::uint8_t *data, std::size_t /*offset*/, std::size_t size)
{
	std::size_t end = 1;

	if (end < size && data[end] == '#')
		end++;

	while (end < size && utils::ascii_isalnum(data[end]))
		end++;

	if (end < size && data[end] == ';')
		end++; /* real entity */
	else
		return 0; /* lone '&' */

	doc->md->entity(*ob, std::span<const std::uint8_t>(data, end));

	return end;
}

/* char_langle_tag • '<' when tags or autolinks are allowed */
static std::size_t
char_langle_tag(buffer *ob, document *doc, std::uint8_t *data, std::size_t /*offset*/, std::size_t size)
{
	std::optional<autolink_type> altype;
	std::size_t end = tag_length(data, size, altype);
	bool ret = false;

	if (end > 2) {
		if ((any(doc->syntax_mask & syntax::autolink)) && altype) {
			buffer *u_link = newbuf(doc, BUFFER_SPAN);
			unscape_text(u_link, std::span<const std::uint8_t>(data + 1, end - 2));
			ret = doc->md->autolink(*ob, buffer_span(u_link), *altype);
			popbuf(doc, BUFFER_SPAN);
		}
		else if (any(doc->syntax_mask & syntax::raw_html))
			ret = doc->md->raw_html(*ob, std::span<const std::uint8_t>(data, end));
	}

	if (!ret) return 0;
	else return end;
}

static std::size_t
char_autolink_www(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size)
{
	buffer *link, *link_url, *link_text;
	std::size_t link_len, rewind;

	if (!(any(doc->syntax_mask & syntax::link)) || doc->in_link_body)
		return 0;

	link = newbuf(doc, BUFFER_SPAN);

	if ((link_len = autolink__www(&rewind, link, data, offset, size, autolink_flags::short_domains)) > 0) {
		link_url = newbuf(doc, BUFFER_SPAN);
		HOEDOWN_BUFPUTSL(link_url, "http://");
		buffer_put(link_url, link->data(), link->size());

		if (ob->size() > rewind)
			ob->resize(ob->size() - rewind);
		else
			ob->clear();

		link_text = newbuf(doc, BUFFER_SPAN);
		doc->md->text(*link_text, buffer_span(link));
		doc->md->link(*ob, buffer_span(link_text), buffer_span(link_url), {});
		popbuf(doc, BUFFER_SPAN);
		popbuf(doc, BUFFER_SPAN);
	}

	popbuf(doc, BUFFER_SPAN);
	return link_len;
}

static std::size_t
char_autolink_email(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size)
{
	buffer *link;
	std::size_t link_len, rewind;

	if (!(any(doc->syntax_mask & syntax::autolink)) || doc->in_link_body)
		return 0;

	link = newbuf(doc, BUFFER_SPAN);

	if ((link_len = autolink__email(&rewind, link, data, offset, size, static_cast<autolink_flags>(0))) > 0) {
		if (ob->size() > rewind)
			ob->resize(ob->size() - rewind);
		else
			ob->clear();

		doc->md->autolink(*ob, buffer_span(link), autolink_type::email);
	}

	popbuf(doc, BUFFER_SPAN);
	return link_len;
}

static std::size_t
char_autolink_url(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size)
{
	buffer *link;
	std::size_t link_len, rewind;

	if (!(any(doc->syntax_mask & syntax::autolink)) || doc->in_link_body)
		return 0;

	link = newbuf(doc, BUFFER_SPAN);

	if ((link_len = autolink__url(&rewind, link, data, offset, size, static_cast<autolink_flags>(0))) > 0) {
		if (ob->size() > rewind)
			ob->resize(ob->size() - rewind);
		else
			ob->clear();

		doc->md->autolink(*ob, buffer_span(link), autolink_type::normal);
	}

	popbuf(doc, BUFFER_SPAN);
	return link_len;
}

static std::size_t
char_image(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size) {
	std::size_t ret;

	if (size < 2 || data[1] != '[') return 0;

	ret = char_link(ob, doc, data + 1, offset + 1, size - 1);
	if (!ret) return 0;
	return ret + 1;
}

/* char_link • '[': parsing a link, a footnote or an image */
static std::size_t
char_link(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size)
{
	bool is_img = (offset && data[-1] == '!' && !is_escaped(data - offset, offset - 1));
	bool is_footnote = (any(doc->ext_flags & extensions::footnotes) && data[1] == '^');
	std::size_t i = 1, txt_e, link_b = 0, link_e = 0, title_b = 0, title_e = 0;
	buffer *content = nullptr;
	buffer *link = nullptr;
	buffer *title = nullptr;
	buffer *u_link = nullptr;
	std::size_t org_work_size = doc->work_bufs[BUFFER_SPAN].used;
	bool ret = false, in_title = false;
	int qtype = 0;

	/* checking whether the correct renderer exists */
	if ((is_footnote && !(any(doc->syntax_mask & syntax::footnote_ref))) || (is_img && !(any(doc->syntax_mask & syntax::image)))
		|| (!is_img && !is_footnote && !(any(doc->syntax_mask & syntax::link))))
		goto cleanup;

	/* looking for the matching closing bracket */
	i += find_emph_char(data + i, size - i, ']');
	txt_e = i;

	if (i < size && data[i] == ']') i++;
	else goto cleanup;

	/* footnote link */
	if (is_footnote) {
		struct footnote_ref *fr;

		if (txt_e < 3)
			goto cleanup;

		fr = find_footnote_ref(&doc->footnotes_found, data + 2, txt_e - 2);

		/* mark footnote used */
		if (fr && !fr->is_used) {
			if(!add_footnote_ref(&doc->footnotes_used, fr))
				goto cleanup;
			fr->is_used = true;
			fr->num = doc->footnotes_used.count;

			/* render */
			ret = doc->md->footnote_ref(*ob, fr->num);
		}

		goto cleanup;
	}

	/* skip any amount of spacing */
	/* (this is much more laxist than original markdown syntax) */
	while (i < size && _isspace(data[i]))
		i++;

	/* inline style link */
	if (i < size && data[i] == '(') {
		std::size_t nb_p;

		/* skipping initial spacing */
		i++;

		while (i < size && _isspace(data[i]))
			i++;

		link_b = i;

		/* looking for link end: ' " ) */
		/* Count the number of open parenthesis */
		nb_p = 0;

		while (i < size) {
			if (data[i] == '\\') i += 2;
			else if (data[i] == '(' && i != 0) {
				nb_p++; i++;
			}
			else if (data[i] == ')') {
				if (nb_p == 0)
					break;
				nb_p--;
				i++;
			} else if (i >= 1 && _isspace(data[i-1]) && (data[i] == '\'' || data[i] == '"')) break;
			else i++;
		}

		if (i >= size) goto cleanup;
		link_e = i;

		/* looking for title end if present */
		if (data[i] == '\'' || data[i] == '"') {
			qtype = data[i];
			in_title = true;
			i++;
			title_b = i;

			while (i < size) {
				if (data[i] == '\\') i += 2;
				else if (data[i] == qtype) {in_title = false; i++;}
				else if ((data[i] == ')') && !in_title) break;
				else i++;
			}

			if (i >= size) goto cleanup;

			/* skipping spacing after title */
			title_e = i - 1;
			while (title_e > title_b && _isspace(data[title_e]))
				title_e--;

			/* checking for closing quote presence */
			if (data[title_e] != '\'' &&  data[title_e] != '"') {
				title_b = title_e = 0;
				link_e = i;
			}
		}

		/* remove spacing at the end of the link */
		while (link_e > link_b && _isspace(data[link_e - 1]))
			link_e--;

		/* remove optional angle brackets around the link */
		if (data[link_b] == '<' && data[link_e - 1] == '>') {
			link_b++;
			link_e--;
		}

		/* building escaped link and title */
		if (link_e > link_b) {
			link = newbuf(doc, BUFFER_SPAN);
			buffer_put(link, data + link_b, link_e - link_b);
		}

		if (title_e > title_b) {
			title = newbuf(doc, BUFFER_SPAN);
			buffer_put(title, data + title_b, title_e - title_b);
		}

		i++;
	}

	/* reference style link */
	else if (i < size && data[i] == '[') {
		buffer *id = newbuf(doc, BUFFER_SPAN);
		struct link_ref *lr;

		/* looking for the id */
		i++;
		link_b = i;
		while (i < size && data[i] != ']') i++;
		if (i >= size) goto cleanup;
		link_e = i;

		/* finding the link_ref */
		if (link_b == link_e)
			replace_spacing(id, data + 1, txt_e - 1);
		else
			buffer_put(id, data + link_b, link_e - link_b);

		lr = find_link_ref(doc->refs, id->data(), id->size());
		if (!lr)
			goto cleanup;

		/* keeping link and title from link_ref */
		link = &lr->link;
		title = &lr->title;
		i++;
	}

	/* shortcut reference style link */
	else {
		buffer *id = newbuf(doc, BUFFER_SPAN);
		struct link_ref *lr;

		/* crafting the id */
		replace_spacing(id, data + 1, txt_e - 1);

		/* finding the link_ref */
		lr = find_link_ref(doc->refs, id->data(), id->size());
		if (!lr)
			goto cleanup;

		/* keeping link and title from link_ref */
		link = &lr->link;
		title = &lr->title;

		/* rewinding the spacing */
		i = txt_e + 1;
	}

	/* building content: img alt is kept, only link content is parsed */
	if (txt_e > 1) {
		content = newbuf(doc, BUFFER_SPAN);
		if (is_img) {
			buffer_put(content, data + 1, txt_e - 1);
		} else {
			/* disable autolinking when parsing inline the
			 * content of a link */
			doc->in_link_body = true;
			parse_inline(content, doc, data + 1, txt_e - 1);
			doc->in_link_body = false;
		}
	}

	if (link) {
		u_link = newbuf(doc, BUFFER_SPAN);
		unscape_text(u_link, buffer_span(link));
	}

	/* calling the relevant rendering function */
	if (is_img) {
		ret = doc->md->image(*ob, buffer_span(u_link), buffer_span(title), buffer_span(content));
	} else {
		ret = doc->md->link(*ob, buffer_span(content), buffer_span(u_link), buffer_span(title));
	}

	/* cleanup */
cleanup:
	doc->work_bufs[BUFFER_SPAN].used = org_work_size;
	return ret ? i : 0;
}

static std::size_t
char_superscript(buffer *ob, document *doc, std::uint8_t *data, std::size_t /*offset*/, std::size_t size)
{
	std::size_t sup_start, sup_len;
	buffer *sup;

	if (!(any(doc->syntax_mask & syntax::superscript)))
		return 0;

	if (size < 2)
		return 0;

	if (data[1] == '(') {
		sup_start = 2;
		sup_len = find_emph_char(data + 2, size - 2, ')') + 2;

		if (sup_len == size)
			return 0;
	} else {
		sup_start = sup_len = 1;

		while (sup_len < size && !_isspace(data[sup_len]))
			sup_len++;
	}

	if (sup_len - sup_start == 0)
		return (sup_start == 2) ? 3 : 0;

	sup = newbuf(doc, BUFFER_SPAN);
	parse_inline(sup, doc, data + sup_start, sup_len - sup_start);
	doc->md->superscript(*ob, buffer_span(sup));
	popbuf(doc, BUFFER_SPAN);

	return (sup_start == 2) ? sup_len + 1 : sup_len;
}

static std::size_t
char_math(buffer *ob, document *doc, std::uint8_t *data, std::size_t offset, std::size_t size)
{
	/* double dollar */
	if (size > 1 && data[1] == '$')
		return parse_math(ob, doc, data, offset, size, "$$", 2, true);

	/* single dollar allowed only with MATH_EXPLICIT flag */
	if (any(doc->ext_flags & extensions::math_explicit))
		return parse_math(ob, doc, data, offset, size, "$", 1, false);

	return 0;
}

/*********************************
 * BLOCK-LEVEL PARSING FUNCTIONS *
 *********************************/

/* is_empty • returns the line length when it is empty, 0 otherwise */
static std::size_t
is_empty(const std::uint8_t *data, std::size_t size)
{
	std::size_t i;

	for (i = 0; i < size && data[i] != '\n'; i++)
		if (data[i] != ' ')
			return 0;

	return i + 1;
}

/* is_hrule • returns whether a line is a horizontal rule */
static bool
is_hrule(std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0, n = 0;
	std::uint8_t c;

	/* skipping initial spaces */
	if (size < 3) return 0;
	if (data[0] == ' ') { i++;
	if (data[1] == ' ') { i++;
	if (data[2] == ' ') { i++; } } }

	/* looking at the hrule uint8_t */
	if (i + 2 >= size
	|| (data[i] != '*' && data[i] != '-' && data[i] != '_'))
		return 0;
	c = data[i];

	/* the whole line must be the char or space */
	while (i < size && data[i] != '\n') {
		if (data[i] == c) n++;
		else if (data[i] != ' ')
			return 0;

		i++;
	}

	return n >= 3;
}

/* check if a line is a code fence; return the
 * end of the code fence. if passed, width of
 * the fence rule and character will be returned */
static std::size_t
is_codefence(std::uint8_t *data, std::size_t size, std::size_t *width, std::uint8_t *chr)
{
	std::size_t i = 0, n = 1;
	std::uint8_t c;

	/* skipping initial spaces */
	if (size < 3)
		return 0;

	if (data[0] == ' ') { i++;
	if (data[1] == ' ') { i++;
	if (data[2] == ' ') { i++; } } }

	/* looking at the hrule uint8_t */
	c = data[i];
	if (i + 2 >= size || !(c=='~' || c=='`'))
		return 0;

	/* the fence must be that same character */
	while (++i < size && data[i] == c)
		++n;

	if (n < 3)
		return 0;

	if (width) *width = n;
	if (chr) *chr = c;
	return i;
}

/* expects single line, checks if it's a codefence and extracts language */
static std::size_t
parse_codefence(std::uint8_t *data, std::size_t size, std::span<const std::uint8_t> &lang, std::size_t *width, std::uint8_t *chr)
{
	std::size_t i, w, lang_start;

	i = w = is_codefence(data, size, width, chr);
	if (i == 0)
		return 0;

	while (i < size && _isspace(data[i]))
		i++;

	lang_start = i;

	while (i < size && !_isspace(data[i]))
		i++;

	lang = std::span<const std::uint8_t>(data + lang_start, i - lang_start);

	/* Avoid parsing a codespan as a fence */
	i = lang_start + 2;
	while (i < size && !(data[i] == *chr && data[i-1] == *chr && data[i-2] == *chr)) i++;
	if (i < size) return 0;

	return w;
}

/* is_atxheader • returns whether the line is a hash-prefixed header */
static bool
is_atxheader(document *doc, std::uint8_t *data, std::size_t size)
{
	if (data[0] != '#')
		return 0;

	if (any(doc->ext_flags & extensions::space_headers)) {
		std::size_t level = 0;

		while (level < size && level < 6 && data[level] == '#')
			level++;

		if (level < size && data[level] != ' ')
			return 0;
	}

	return 1;
}

/* is_headerline • returns whether the line is a setext-style hdr underline */
static int
is_headerline(std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0;

	/* test of level 1 header */
	if (data[i] == '=') {
		for (i = 1; i < size && data[i] == '='; i++);
		while (i < size && data[i] == ' ') i++;
		return (i >= size || data[i] == '\n') ? 1 : 0; }

	/* test of level 2 header */
	if (data[i] == '-') {
		for (i = 1; i < size && data[i] == '-'; i++);
		while (i < size && data[i] == ' ') i++;
		return (i >= size || data[i] == '\n') ? 2 : 0; }

	return 0;
}

static int
is_next_headerline(std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0;

	while (i < size && data[i] != '\n')
		i++;

	if (++i >= size)
		return 0;

	return is_headerline(data + i, size - i);
}

/* prefix_quote • returns blockquote prefix length */
static std::size_t
prefix_quote(std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0;
	if (i < size && data[i] == ' ') i++;
	if (i < size && data[i] == ' ') i++;
	if (i < size && data[i] == ' ') i++;

	if (i < size && data[i] == '>') {
		if (i + 1 < size && data[i + 1] == ' ')
			return i + 2;

		return i + 1;
	}

	return 0;
}

/* prefix_code • returns prefix length for block code*/
static std::size_t
prefix_code(std::uint8_t *data, std::size_t size)
{
	if (size > 3 && data[0] == ' ' && data[1] == ' '
		&& data[2] == ' ' && data[3] == ' ') return 4;

	return 0;
}

/* prefix_oli • returns ordered list item prefix */
static std::size_t
prefix_oli(std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0;

	if (i < size && data[i] == ' ') i++;
	if (i < size && data[i] == ' ') i++;
	if (i < size && data[i] == ' ') i++;

	if (i >= size || data[i] < '0' || data[i] > '9')
		return 0;

	while (i < size && data[i] >= '0' && data[i] <= '9')
		i++;

	if (i + 1 >= size || data[i] != '.' || data[i + 1] != ' ')
		return 0;

	if (is_next_headerline(data + i, size - i))
		return 0;

	return i + 2;
}

/* prefix_uli • returns ordered list item prefix */
static std::size_t
prefix_uli(std::uint8_t *data, std::size_t size)
{
	std::size_t i = 0;

	if (i < size && data[i] == ' ') i++;
	if (i < size && data[i] == ' ') i++;
	if (i < size && data[i] == ' ') i++;

	if (i + 1 >= size ||
		(data[i] != '*' && data[i] != '+' && data[i] != '-') ||
		data[i + 1] != ' ')
		return 0;

	if (is_next_headerline(data + i, size - i))
		return 0;

	return i + 2;
}


/* parse_block • parsing of one block, returning next uint8_t to parse */
static void parse_block(buffer *ob, document *doc,
			std::uint8_t *data, std::size_t size);


/* parse_blockquote • handles parsing of a blockquote fragment */
static std::size_t
parse_blockquote(buffer *ob, document *doc, std::uint8_t *data, std::size_t size)
{
	std::size_t beg, end = 0, pre, work_size = 0;
	std::uint8_t *work_data = 0;
	buffer *out = 0;

	out = newbuf(doc, BUFFER_BLOCK);
	beg = 0;
	while (beg < size) {
		for (end = beg + 1; end < size && data[end - 1] != '\n'; end++);

		pre = prefix_quote(data + beg, end - beg);

		if (pre)
			beg += pre; /* skipping prefix */

		/* empty line followed by non-quote line */
		else if (is_empty(data + beg, end - beg) &&
				(end >= size || (prefix_quote(data + end, size - end) == 0 &&
				!is_empty(data + end, size - end))))
			break;

		if (beg < end) { /* copy into the in-place working buffer */
			/* buffer_put(work, data + beg, end - beg); */
			if (!work_data)
				work_data = data + beg;
			else if (data + beg != work_data + work_size)
				std::memmove(work_data + work_size, data + beg, end - beg);
			work_size += end - beg;
		}
		beg = end;
	}

	parse_block(out, doc, work_data, work_size);
	doc->md->block_quote(*ob, buffer_span(out));
	popbuf(doc, BUFFER_BLOCK);
	return end;
}

static std::size_t
parse_htmlblock(buffer *ob, document *doc, std::uint8_t *data, std::size_t size, bool do_render);

/* parse_blockquote • handles parsing of a regular paragraph */
static std::size_t
parse_paragraph(buffer *ob, document *doc, std::uint8_t *data, std::size_t size)
{
	std::uint8_t *work_data = data;
	std::size_t work_size = 0;
	std::size_t i = 0, end = 0;
	int level = 0;

	while (i < size) {
		for (end = i + 1; end < size && data[end - 1] != '\n'; end++) /* empty */;

		if (is_empty(data + i, size - i))
			break;

		if ((level = is_headerline(data + i, size - i)) != 0)
			break;

		if (is_atxheader(doc, data + i, size - i) ||
			is_hrule(data + i, size - i) ||
			prefix_quote(data + i, size - i)) {
			end = i;
			break;
		}

		i = end;
	}

	work_size = i;
	while (work_size && data[work_size - 1] == '\n')
		work_size--;

	if (!level) {
		buffer *tmp = newbuf(doc, BUFFER_BLOCK);
		parse_inline(tmp, doc, work_data, work_size);
		doc->md->paragraph(*ob, buffer_span(tmp));
		popbuf(doc, BUFFER_BLOCK);
	} else {
		buffer *header_work;

		if (work_size) {
			std::size_t beg;
			i = work_size;
			work_size -= 1;

			while (work_size && data[work_size] != '\n')
				work_size -= 1;

			beg = work_size + 1;
			while (work_size && data[work_size - 1] == '\n')
				work_size -= 1;

			if (work_size > 0) {
				buffer *tmp = newbuf(doc, BUFFER_BLOCK);
				parse_inline(tmp, doc, work_data, work_size);

				doc->md->paragraph(*ob, buffer_span(tmp));

				popbuf(doc, BUFFER_BLOCK);
				work_data += beg;
				work_size = i - beg;
			}
			else work_size = i;
		}

		header_work = newbuf(doc, BUFFER_SPAN);
		parse_inline(header_work, doc, work_data, work_size);

		doc->md->header(*ob, buffer_span(header_work), (int)level);

		popbuf(doc, BUFFER_SPAN);
	}

	return end;
}

/* parse_fencedcode • handles parsing of a block-level code fragment */
static std::size_t
parse_fencedcode(buffer *ob, document *doc, std::uint8_t *data, std::size_t size)
{
	std::span<const std::uint8_t> text;
	std::span<const std::uint8_t> lang;
	std::size_t i = 0, text_start, line_start;
	std::size_t w, w2;
	std::size_t width, width2;
	std::uint8_t chr, chr2;

	/* parse codefence line */
	while (i < size && data[i] != '\n')
		i++;

	w = parse_codefence(data, i, lang, &width, &chr);
	if (!w)
		return 0;

	/* search for end */
	i++;
	text_start = i;
	while ((line_start = i) < size) {
		while (i < size && data[i] != '\n')
			i++;

		w2 = is_codefence(data + line_start, i - line_start, &width2, &chr2);
		if (w == w2 && width == width2 && chr == chr2 &&
		    is_empty(data + (line_start+w), i - (line_start+w)))
			break;

		i++;
	}

	text = std::span<const std::uint8_t>(data + text_start, line_start - text_start);

	doc->md->block_code(*ob, text, lang);

	return i;
}

static std::size_t
parse_blockcode(buffer *ob, document *doc, std::uint8_t *data, std::size_t size)
{
	std::size_t beg, end, pre;
	buffer *work = 0;

	work = newbuf(doc, BUFFER_BLOCK);

	beg = 0;
	while (beg < size) {
		for (end = beg + 1; end < size && data[end - 1] != '\n'; end++) {};
		pre = prefix_code(data + beg, end - beg);

		if (pre)
			beg += pre; /* skipping prefix */
		else if (!is_empty(data + beg, end - beg))
			/* non-empty non-prefixed line breaks the pre */
			break;

		if (beg < end) {
			/* verbatim copy to the working buffer,
				escaping entities */
			if (is_empty(data + beg, end - beg))
				buffer_putc(work, '\n');
			else buffer_put(work, data + beg, end - beg);
		}
		beg = end;
	}

	while (!work->empty() && work->back() == '\n')
		work->pop_back();

	buffer_putc(work, '\n');

	doc->md->block_code(*ob, buffer_span(work), {});

	popbuf(doc, BUFFER_BLOCK);
	return beg;
}

/* parse_listitem • parsing of a single list item */
/*	assuming initial prefix is already removed */
static std::size_t
parse_listitem(buffer *ob, document *doc, std::uint8_t *data, std::size_t size, list_flags *flags, bool &end_list)
{
	buffer *work = 0, *inter = 0;
	std::size_t beg = 0, end, pre, sublist = 0, orgpre = 0, i;
	bool in_empty = false, has_inside_empty = false, in_fence = false;

	/* keeping track of the first indentation prefix */
	while (orgpre < 3 && orgpre < size && data[orgpre] == ' ')
		orgpre++;

	beg = prefix_uli(data, size);
	if (!beg)
		beg = prefix_oli(data, size);

	if (!beg)
		return 0;

	/* skipping to the beginning of the following line */
	end = beg;
	while (end < size && data[end - 1] != '\n')
		end++;

	/* getting working buffers */
	work = newbuf(doc, BUFFER_SPAN);
	inter = newbuf(doc, BUFFER_SPAN);

	/* putting the first line into the working buffer */
	buffer_put(work, data + beg, end - beg);
	beg = end;

	/* process the following lines */
	while (beg < size) {
		std::size_t has_next_uli = 0, has_next_oli = 0;

		end++;

		while (end < size && data[end - 1] != '\n')
			end++;

		/* process an empty line */
		if (is_empty(data + beg, end - beg)) {
			in_empty = true;
			beg = end;
			continue;
		}

		/* calculating the indentation */
		i = 0;
		while (i < 4 && beg + i < end && data[beg + i] == ' ')
			i++;

		pre = i;

		if (any(doc->ext_flags & extensions::fenced_code)) {
			if (is_codefence(data + beg + i, end - beg - i, nullptr, nullptr))
				in_fence = !in_fence;
		}

		/* Only check for new list items if we are **not** inside
		 * a fenced code block */
		if (!in_fence) {
			has_next_uli = prefix_uli(data + beg + i, end - beg - i);
			has_next_oli = prefix_oli(data + beg + i, end - beg - i);
		}

		/* checking for a new item */
		if ((has_next_uli && !is_hrule(data + beg + i, end - beg - i)) || has_next_oli) {
			if (in_empty)
				has_inside_empty = true;

			/* the following item must have the same (or less) indentation */
			if (pre <= orgpre) {
				/* if the following item has different list type, we end this list */
				if (in_empty && (
					((any(*flags & list_flags::ordered)) && has_next_uli) ||
					(!(any(*flags & list_flags::ordered)) && has_next_oli)))
					end_list = true;

				break;
			}

			if (!sublist)
				sublist = work->size();
		}
		/* joining only indented stuff after empty lines;
		 * note that now we only require 1 space of indentation
		 * to continue a list */
		else if (in_empty && pre == 0) {
			end_list = true;
			break;
		}

		if (in_empty) {
			buffer_putc(work, '\n');
			has_inside_empty = true;
			in_empty = false;
		}

		/* adding the line without prefix into the working buffer */
		buffer_put(work, data + beg + i, end - beg - i);
		beg = end;
	}

	/* render of li contents */
	if (has_inside_empty)
		*flags |= list_flags::block;

	if (any(*flags & list_flags::block)) {
		/* intermediate render of block li */
		if (sublist && sublist < work->size()) {
			parse_block(inter, doc, work->data(), sublist);
			parse_block(inter, doc, work->data() + sublist, work->size() - sublist);
		}
		else
			parse_block(inter, doc, work->data(), work->size());
	} else {
		/* intermediate render of inline li */
		if (sublist && sublist < work->size()) {
			parse_inline(inter, doc, work->data(), sublist);
			parse_block(inter, doc, work->data() + sublist, work->size() - sublist);
		}
		else
			parse_inline(inter, doc, work->data(), work->size());
	}

	/* render of li itself */
	doc->md->list_item(*ob, buffer_span(inter), *flags);

	popbuf(doc, BUFFER_SPAN);
	popbuf(doc, BUFFER_SPAN);
	return beg;
}


/* parse_list • parsing ordered or unordered list block */
static std::size_t
parse_list(buffer *ob, document *doc, std::uint8_t *data, std::size_t size, list_flags flags)
{
	buffer *work = 0;
	std::size_t i = 0, j;

	work = newbuf(doc, BUFFER_BLOCK);
	bool end_list = false;

	while (i < size) {
		j = parse_listitem(work, doc, data + i, size - i, &flags, end_list);
		i += j;

		if (!j || end_list)
			break;
	}

	doc->md->list(*ob, buffer_span(work), flags);
	popbuf(doc, BUFFER_BLOCK);
	return i;
}

/* parse_atxheader • parsing of atx-style headers */
static std::size_t
parse_atxheader(buffer *ob, document *doc, std::uint8_t *data, std::size_t size)
{
	std::size_t level = 0;
	std::size_t i, end, skip;

	while (level < size && level < 6 && data[level] == '#')
		level++;

	for (i = level; i < size && data[i] == ' '; i++);

	for (end = i; end < size && data[end] != '\n'; end++);
	skip = end;

	while (end && data[end - 1] == '#')
		end--;

	while (end && data[end - 1] == ' ')
		end--;

	if (end > i) {
		buffer *work = newbuf(doc, BUFFER_SPAN);

		parse_inline(work, doc, data + i, end - i);

		doc->md->header(*ob, buffer_span(work), (int)level);

		popbuf(doc, BUFFER_SPAN);
	}

	return skip;
}

/* parse_footnote_def • parse a single footnote definition */
static void
parse_footnote_def(buffer *ob, document *doc, unsigned int num, std::uint8_t *data, std::size_t size)
{
	buffer *work = 0;
	work = newbuf(doc, BUFFER_SPAN);

	parse_block(work, doc, data, size);

	doc->md->footnote_definition(*ob, buffer_span(work), num);
	popbuf(doc, BUFFER_SPAN);
}

/* parse_footnote_list • render the contents of the footnotes */
static void
parse_footnote_list(buffer *ob, document *doc, struct footnote_list *footnotes)
{
	buffer *work = 0;
	struct footnote_item *item;
	struct footnote_ref *ref;

	if (footnotes->count == 0)
		return;

	work = newbuf(doc, BUFFER_BLOCK);

	item = footnotes->head;
	while (item) {
		ref = item->ref;
		parse_footnote_def(work, doc, ref->num, ref->contents.data(), ref->contents.size());
		item = item->next;
	}

	doc->md->footnotes(*ob, buffer_span(work));
	popbuf(doc, BUFFER_BLOCK);
}

/* htmlblock_is_end • check for end of HTML block : </tag>( *)\n */
/*	returns tag length on match, 0 otherwise */
/*	assumes data starts with "<" */
static std::size_t
htmlblock_is_end(
	const char *tag,
	std::size_t tag_len,
	document */*doc*/,
	std::uint8_t *data,
	std::size_t size)
{
	std::size_t i = tag_len + 3, w;

	/* try to match the end tag */
	/* note: we're not considering tags like "</tag >" which are still valid */
	if (i > size ||
		data[1] != '/' ||
		!utils::ascii_iequal(
			std::string_view(reinterpret_cast<const char *>(data + 2), tag_len),
			std::string_view(tag, tag_len)) ||
		data[tag_len + 2] != '>')
		return 0;

	/* rest of the line must be empty */
	if ((w = is_empty(data + i, size - i)) == 0 && i < size)
		return 0;

	return i + w;
}

/* htmlblock_find_end • try to find HTML block ending tag */
/*	returns the length on match, 0 otherwise */
static std::size_t
htmlblock_find_end(
	const char *tag,
	std::size_t tag_len,
	document *doc,
	std::uint8_t *data,
	std::size_t size)
{
	std::size_t i = 0, w;

	while (1) {
		while (i < size && data[i] != '<') i++;
		if (i >= size) return 0;

		w = htmlblock_is_end(tag, tag_len, doc, data + i, size - i);
		if (w) return i + w;
		i++;
	}
}

/* htmlblock_find_end_strict • try to find end of HTML block in strict mode */
/*	(it must be an unindented line, and have a blank line afterwads) */
/*	returns the length on match, 0 otherwise */
static std::size_t
htmlblock_find_end_strict(
	const char *tag,
	std::size_t tag_len,
	document *doc,
	std::uint8_t *data,
	std::size_t size)
{
	std::size_t i = 0, mark;

	while (1) {
		mark = i;
		while (i < size && data[i] != '\n') i++;
		if (i < size) i++;
		if (i == mark) return 0;

		if (data[mark] == ' ' && mark > 0) continue;
		mark += htmlblock_find_end(tag, tag_len, doc, data + mark, i - mark);
		if (mark == i && (is_empty(data + i, size - i) || i >= size)) break;
	}

	return i;
}

/* parse_htmlblock • parsing of inline HTML block */
static std::size_t
parse_htmlblock(buffer *ob, document *doc, std::uint8_t *data, std::size_t size, bool do_render)
{
	std::size_t work_size = 0;
	std::size_t i, j = 0, tag_len, tag_end;
	const char *curtag = nullptr;

	/* identification of the opening tag */
	if (size < 2 || data[0] != '<')
		return 0;

	i = 1;
	while (i < size && data[i] != '>' && data[i] != ' ')
		i++;

	if (i < size)
		curtag = find_block_tag((char *)data + 1, (int)i - 1);

	/* handling of special cases */
	if (!curtag) {

		/* HTML comment, laxist form */
		if (size > 5 && data[1] == '!' && data[2] == '-' && data[3] == '-') {
			i = 5;

			while (i < size && !(data[i - 2] == '-' && data[i - 1] == '-' && data[i] == '>'))
				i++;

			i++;

			if (i < size)
				j = is_empty(data + i, size - i);

			if (j) {
				work_size = i + j;
				if (do_render)
					doc->md->html_block(*ob, std::span<const std::uint8_t>(data, work_size));
				return work_size;
			}
		}

		/* HR, which is the only self-closing block tag considered */
		if (size > 4 && (data[1] == 'h' || data[1] == 'H') && (data[2] == 'r' || data[2] == 'R')) {
			i = 3;
			while (i < size && data[i] != '>')
				i++;

			if (i + 1 < size) {
				i++;
				j = is_empty(data + i, size - i);
				if (j) {
					work_size = i + j;
					if (do_render)
						doc->md->html_block(*ob, std::span<const std::uint8_t>(data, work_size));
					return work_size;
				}
			}
		}

		/* no special case recognised */
		return 0;
	}

	/* looking for a matching closing tag in strict mode */
	tag_len = std::strlen(curtag);
	tag_end = htmlblock_find_end_strict(curtag, tag_len, doc, data, size);

	/* if not found, trying a second pass looking for indented match */
	/* but not if tag is "ins" or "del" (following original Markdown.pl) */
	if (!tag_end && std::strcmp(curtag, "ins") != 0 && std::strcmp(curtag, "del") != 0)
		tag_end = htmlblock_find_end(curtag, tag_len, doc, data, size);

	if (!tag_end)
		return 0;

	/* the end of the block has been found */
	work_size = tag_end;
	if (do_render)
		doc->md->html_block(*ob, std::span<const std::uint8_t>(data, work_size));

	return tag_end;
}

static void
parse_table_row(
	buffer *ob,
	document *doc,
	std::uint8_t *data,
	std::size_t size,
	std::size_t columns,
	table_flags *col_data,
	table_flags header_flag)
{
	std::size_t i = 0, col, len;
	buffer *row_work = 0;

	row_work = newbuf(doc, BUFFER_SPAN);

	if (i < size && data[i] == '|')
		i++;

	for (col = 0; col < columns && i < size; ++col) {
		std::size_t cell_start, cell_end;
		buffer *cell_work;

		cell_work = newbuf(doc, BUFFER_SPAN);

		while (i < size && _isspace(data[i]))
			i++;

		cell_start = i;

		len = find_emph_char(data + i, size - i, '|');

		/* Two possibilities for len == 0:
		   1) No more pipe char found in the current line.
		   2) The next pipe is right after the current one, i.e. empty cell.
		   For case 1, we skip to the end of line; for case 2 we just continue.
		*/
		if (len == 0 && i < size && data[i] != '|')
			len = size - i;
		i += len;

		cell_end = i - 1;

		while (cell_end > cell_start && _isspace(data[cell_end]))
			cell_end--;

		parse_inline(cell_work, doc, data + cell_start, 1 + cell_end - cell_start);
		doc->md->table_cell(*row_work, buffer_span(cell_work), col_data[col] | header_flag);

		popbuf(doc, BUFFER_SPAN);
		i++;
	}

	for (; col < columns; ++col) {
		doc->md->table_cell(*row_work, {}, col_data[col] | header_flag);
	}

	doc->md->table_row(*ob, buffer_span(row_work));

	popbuf(doc, BUFFER_SPAN);
}

static std::size_t
parse_table_header(
	buffer *ob,
	document *doc,
	std::uint8_t *data,
	std::size_t size,
	std::size_t *columns,
	std::vector<table_flags> &column_data)
{
	int pipes;
	std::size_t i = 0, col, header_end, under_end;

	pipes = 0;
	while (i < size && data[i] != '\n')
		if (data[i++] == '|')
			pipes++;

	if (i == size || pipes == 0)
		return 0;

	header_end = i;

	while (header_end > 0 && _isspace(data[header_end - 1]))
		header_end--;

	if (data[0] == '|')
		pipes--;

	if (header_end && data[header_end - 1] == '|')
		pipes--;

	if (pipes < 0)
		return 0;

	*columns = pipes + 1;
	column_data.assign(*columns, static_cast<table_flags>(0));

	/* Parse the header underline */
	i++;
	if (i < size && data[i] == '|')
		i++;

	under_end = i;
	while (under_end < size && data[under_end] != '\n')
		under_end++;

	for (col = 0; col < *columns && i < under_end; ++col) {
		std::size_t dashes = 0;

		while (i < under_end && data[i] == ' ')
			i++;

		if (data[i] == ':') {
			i++; column_data[col] |= table_flags::align_left;
			dashes++;
		}

		while (i < under_end && data[i] == '-') {
			i++; dashes++;
		}

		if (i < under_end && data[i] == ':') {
			i++; column_data[col] |= table_flags::align_right;
			dashes++;
		}

		while (i < under_end && data[i] == ' ')
			i++;

		if (i < under_end && data[i] != '|' && data[i] != '+')
			break;

		if (dashes < 3)
			break;

		i++;
	}

	if (col < *columns)
		return 0;

	parse_table_row(
		ob, doc, data,
		header_end,
		*columns,
		column_data.data(),
		table_flags::header
	);

	return under_end + 1;
}

static std::size_t
parse_table(
	buffer *ob,
	document *doc,
	std::uint8_t *data,
	std::size_t size)
{
	std::size_t i;

	buffer *work = 0;
	buffer *header_work = 0;
	buffer *body_work = 0;

	std::size_t columns = 0;
	std::vector<table_flags> col_data;

	work = newbuf(doc, BUFFER_BLOCK);
	header_work = newbuf(doc, BUFFER_SPAN);
	body_work = newbuf(doc, BUFFER_BLOCK);

	i = parse_table_header(header_work, doc, data, size, &columns, col_data);
	if (i > 0) {

		while (i < size) {
			std::size_t row_start;
			int pipes = 0;

			row_start = i;

			while (i < size && data[i] != '\n')
				if (data[i++] == '|')
					pipes++;

			if (pipes == 0 || i == size) {
				i = row_start;
				break;
			}

			parse_table_row(
				body_work,
				doc,
				data + row_start,
				i - row_start,
				columns,
				col_data.data(), static_cast<table_flags>(0)
			);

			i++;
		}

		doc->md->table_header(*work, buffer_span(header_work));
		doc->md->table_body(*work, buffer_span(body_work));
		doc->md->table(*ob, buffer_span(work));
	}

	popbuf(doc, BUFFER_SPAN);
	popbuf(doc, BUFFER_BLOCK);
	popbuf(doc, BUFFER_BLOCK);
	return i;
}

/* parse_block • parsing of one block, returning next uint8_t to parse */
static void
parse_block(buffer *ob, document *doc, std::uint8_t *data, std::size_t size)
{
	std::size_t beg, end, i;
	std::uint8_t *txt_data;
	beg = 0;

	if (doc->work_bufs[BUFFER_SPAN].used +
		doc->work_bufs[BUFFER_BLOCK].used > doc->max_nesting)
		return;

	while (beg < size) {
		txt_data = data + beg;
		end = size - beg;

		if (is_atxheader(doc, txt_data, end))
			beg += parse_atxheader(ob, doc, txt_data, end);

		else if (data[beg] == '<' && (any(doc->syntax_mask & syntax::html_block)) &&
				(i = parse_htmlblock(ob, doc, txt_data, end, true)) != 0)
			beg += i;

		else if ((i = is_empty(txt_data, end)) != 0)
			beg += i;

		else if (is_hrule(txt_data, end)) {
			doc->md->rule(*ob);

			while (beg < size && data[beg] != '\n')
				beg++;

			beg++;
		}

		else if (any(doc->ext_flags & extensions::fenced_code) &&
			(i = parse_fencedcode(ob, doc, txt_data, end)) != 0)
			beg += i;

		else if (any(doc->ext_flags & extensions::tables) &&
			(i = parse_table(ob, doc, txt_data, end)) != 0)
			beg += i;

		else if (prefix_quote(txt_data, end))
			beg += parse_blockquote(ob, doc, txt_data, end);

		else if (!(any(doc->ext_flags & extensions::disable_indented_code)) && prefix_code(txt_data, end))
			beg += parse_blockcode(ob, doc, txt_data, end);

		else if (prefix_uli(txt_data, end))
			beg += parse_list(ob, doc, txt_data, end, static_cast<list_flags>(0));

		else if (prefix_oli(txt_data, end))
			beg += parse_list(ob, doc, txt_data, end, list_flags::ordered);

		else
			beg += parse_paragraph(ob, doc, txt_data, end);
	}
}



/*********************
 * REFERENCE PARSING *
 *********************/

/* is_footnote • returns whether a line is a footnote definition or not */
static bool
is_footnote(const std::uint8_t *data, std::size_t beg, std::size_t end, std::size_t *last, struct footnote_list *list)
{
	std::size_t i = 0;
	buffer contents;
	std::size_t ind = 0;
	bool in_empty = false;
	std::size_t start = 0;

	std::size_t id_offset, id_end;

	/* up to 3 optional leading spaces */
	if (beg + 3 >= end) return 0;
	if (data[beg] == ' ') { i = 1;
	if (data[beg + 1] == ' ') { i = 2;
	if (data[beg + 2] == ' ') { i = 3;
	if (data[beg + 3] == ' ') return 0; } } }
	i += beg;

	/* id part: caret followed by anything between brackets */
	if (data[i] != '[') return 0;
	i++;
	if (i >= end || data[i] != '^') return 0;
	i++;
	id_offset = i;
	while (i < end && data[i] != '\n' && data[i] != '\r' && data[i] != ']')
		i++;
	if (i >= end || data[i] != ']') return 0;
	id_end = i;

	/* spacer: colon (space | tab)* newline? (space | tab)* */
	i++;
	if (i >= end || data[i] != ':') return 0;
	i++;

	/* getting content buffer */
	contents.reserve(64);

	start = i;

	/* process lines similar to a list item */
	while (i < end) {
		while (i < end && data[i] != '\n' && data[i] != '\r') i++;

		/* process an empty line */
		if (is_empty(data + start, i - start)) {
			in_empty = true;
			if (i < end && (data[i] == '\n' || data[i] == '\r')) {
				i++;
				if (i < end && data[i] == '\n' && data[i - 1] == '\r') i++;
			}
			start = i;
			continue;
		}

		/* calculating the indentation */
		ind = 0;
		while (ind < 4 && start + ind < end && data[start + ind] == ' ')
			ind++;

		/* joining only indented stuff after empty lines;
		 * note that now we only require 1 space of indentation
		 * to continue, just like lists */
		if (ind == 0) {
			if (start == id_end + 2 && data[start] == '\t') {}
			else break;
		}
		else if (in_empty) {
			buffer_putc(&contents, '\n');
		}

		in_empty = false;

		/* adding the line into the content buffer */
		buffer_put(&contents, data + start + ind, i - start - ind);
		/* add carriage return */
		if (i < end) {
			buffer_putc(&contents, '\n');
			if (i < end && (data[i] == '\n' || data[i] == '\r')) {
				i++;
				if (i < end && data[i] == '\n' && data[i - 1] == '\r') i++;
			}
		}
		start = i;
	}

	if (last)
		*last = start;

	if (list) {
		struct footnote_ref *ref;
		ref = create_footnote_ref(list, data + id_offset, id_end - id_offset);
		ref->contents = std::move(contents);
		if (!add_footnote_ref(list, ref)) {
			free_footnote_ref(ref);
			return 0;
		}
	}

	return 1;
}

/* is_ref • returns whether a line is a reference or not */
static bool
is_ref(const std::uint8_t *data, std::size_t beg, std::size_t end, std::size_t *last, struct link_ref **refs)
{
/*	int n; */
	std::size_t i = 0;
	std::size_t id_offset, id_end;
	std::size_t link_offset, link_end;
	std::size_t title_offset, title_end;
	std::size_t line_end;

	/* up to 3 optional leading spaces */
	if (beg + 3 >= end) return 0;
	if (data[beg] == ' ') { i = 1;
	if (data[beg + 1] == ' ') { i = 2;
	if (data[beg + 2] == ' ') { i = 3;
	if (data[beg + 3] == ' ') return 0; } } }
	i += beg;

	/* id part: anything but a newline between brackets */
	if (data[i] != '[') return 0;
	i++;
	id_offset = i;
	while (i < end && data[i] != '\n' && data[i] != '\r' && data[i] != ']')
		i++;
	if (i >= end || data[i] != ']') return 0;
	id_end = i;

	/* spacer: colon (space | tab)* newline? (space | tab)* */
	i++;
	if (i >= end || data[i] != ':') return 0;
	i++;
	while (i < end && data[i] == ' ') i++;
	if (i < end && (data[i] == '\n' || data[i] == '\r')) {
		i++;
		if (i < end && data[i] == '\r' && data[i - 1] == '\n') i++; }
	while (i < end && data[i] == ' ') i++;
	if (i >= end) return 0;

	/* link: spacing-free sequence, optionally between angle brackets */
	if (data[i] == '<')
		i++;

	link_offset = i;

	while (i < end && data[i] != ' ' && data[i] != '\n' && data[i] != '\r')
		i++;

	if (data[i - 1] == '>') link_end = i - 1;
	else link_end = i;

	/* optional spacer: (space | tab)* (newline | '\'' | '"' | '(' ) */
	while (i < end && data[i] == ' ') i++;
	if (i < end && data[i] != '\n' && data[i] != '\r'
			&& data[i] != '\'' && data[i] != '"' && data[i] != '(')
		return 0;
	line_end = 0;
	/* computing end-of-line */
	if (i >= end || data[i] == '\r' || data[i] == '\n') line_end = i;
	if (i + 1 < end && data[i] == '\n' && data[i + 1] == '\r')
		line_end = i + 1;

	/* optional (space|tab)* spacer after a newline */
	if (line_end) {
		i = line_end + 1;
		while (i < end && data[i] == ' ') i++; }

	/* optional title: any non-newline sequence enclosed in '"()
					alone on its line */
	title_offset = title_end = 0;
	if (i + 1 < end
	&& (data[i] == '\'' || data[i] == '"' || data[i] == '(')) {
		i++;
		title_offset = i;
		/* looking for EOL */
		while (i < end && data[i] != '\n' && data[i] != '\r') i++;
		if (i + 1 < end && data[i] == '\n' && data[i + 1] == '\r')
			title_end = i + 1;
		else	title_end = i;
		/* stepping back */
		i -= 1;
		while (i > title_offset && data[i] == ' ')
			i -= 1;
		if (i > title_offset
		&& (data[i] == '\'' || data[i] == '"' || data[i] == ')')) {
			line_end = title_end;
			title_end = i; } }

	if (!line_end || link_end == link_offset)
		return 0; /* garbage after the link empty link */

	/* a valid ref has been found, filling-in return structures */
	if (last)
		*last = line_end;

	if (refs) {
		struct link_ref *ref;

		ref = add_link_ref(refs, data + id_offset, id_end - id_offset);
		if (!ref)
			return 0;

		ref->link.assign(data + link_offset, data + link_end);

		if (title_end > title_offset)
			ref->title.assign(data + title_offset, data + title_end);
	}

	return 1;
}

static void expand_tabs(buffer *ob, const std::uint8_t *line, std::size_t size)
{
	/* This code makes two assumptions:
	 * - Input is valid UTF-8.  (Any byte with top two bits 10 is skipped,
	 *   whether or not it is a valid UTF-8 continuation byte.)
	 * - Input contains no combining characters.  (Combining characters
	 *   should be skipped but are not.)
	 */
	std::size_t  i = 0, tab = 0;

	while (i < size) {
		std::size_t org = i;

		while (i < size && line[i] != '\t') {
			/* ignore UTF-8 continuation bytes */
			if ((line[i] & 0xc0) != 0x80)
				tab++;
			i++;
		}

		if (i > org)
			buffer_put(ob, line + org, i - org);

		if (i >= size)
			break;

		do {
			buffer_putc(ob, ' '); tab++;
		} while (tab % 4);

		i++;
	}
}

/**********************
 * EXPORTED FUNCTIONS *
 **********************/

void
renderer::entity(buffer &out, std::span<const std::uint8_t> text)
{
	if (!text.empty())
		buffer_put(&out, text.data(), text.size());
}

void
renderer::text(buffer &out, std::span<const std::uint8_t> text)
{
	if (!text.empty())
		buffer_put(&out, text.data(), text.size());
}

document::document(
	std::unique_ptr<renderer> renderer,
	extensions extensions,
	std::size_t max_nesting)
{
	assert(max_nesting > 0 && renderer);

	document *doc = this;
	doc->syntax_mask = renderer->enabled();
	doc->md = std::move(renderer);

	std::memset(doc->active_char, 0x0, 256);

	if (any(extensions & extensions::underline) && any(doc->syntax_mask & syntax::underline)) {
		doc->active_char['_'] = static_cast<std::uint8_t>(markdown_char::emphasis);
	}

	if (any(doc->syntax_mask & (syntax::emphasis | syntax::double_emphasis | syntax::triple_emphasis))) {
		doc->active_char['*'] = static_cast<std::uint8_t>(markdown_char::emphasis);
		doc->active_char['_'] = static_cast<std::uint8_t>(markdown_char::emphasis);
		if (any(extensions & extensions::strikethrough))
			doc->active_char['~'] = static_cast<std::uint8_t>(markdown_char::emphasis);
		if (any(extensions & extensions::highlight))
			doc->active_char['='] = static_cast<std::uint8_t>(markdown_char::emphasis);
	}

	if (any(doc->syntax_mask & syntax::code_span))
		doc->active_char['`'] = static_cast<std::uint8_t>(markdown_char::code_span);

	if (any(doc->syntax_mask & syntax::line_break))
		doc->active_char['\n'] = static_cast<std::uint8_t>(markdown_char::line_break);

	if (any(doc->syntax_mask & (syntax::image | syntax::link | syntax::footnotes | syntax::footnote_ref))) {
		doc->active_char['['] = static_cast<std::uint8_t>(markdown_char::link);
		doc->active_char['!'] = static_cast<std::uint8_t>(markdown_char::image);
	}

	doc->active_char['<'] = static_cast<std::uint8_t>(markdown_char::langle);
	doc->active_char['\\'] = static_cast<std::uint8_t>(markdown_char::escape);
	doc->active_char['&'] = static_cast<std::uint8_t>(markdown_char::entity);

	if (any(extensions & extensions::autolink)) {
		doc->active_char[':'] = static_cast<std::uint8_t>(markdown_char::autolink_url);
		doc->active_char['@'] = static_cast<std::uint8_t>(markdown_char::autolink_email);
		doc->active_char['w'] = static_cast<std::uint8_t>(markdown_char::autolink_www);
	}

	if (any(extensions & extensions::superscript))
		doc->active_char['^'] = static_cast<std::uint8_t>(markdown_char::superscript);

	if (any(extensions & extensions::quote))
		doc->active_char['"'] = static_cast<std::uint8_t>(markdown_char::quote);

	if (any(extensions & extensions::math))
		doc->active_char['$'] = static_cast<std::uint8_t>(markdown_char::math);

	/* Extension data */
	doc->ext_flags = extensions;
	doc->max_nesting = max_nesting;
	doc->in_link_body = false;
}

void
document::render(buffer &ob, const std::uint8_t *data, std::size_t size)
{
	document *doc = this;
	static const std::uint8_t UTF8_BOM[] = {0xEF, 0xBB, 0xBF};

	buffer text;
	std::size_t beg, end;

	int footnotes_enabled;

	text.reserve(size < 64 ? 64 : size);
	release_parse_data(doc);

	footnotes_enabled = any(doc->ext_flags & extensions::footnotes);

	/* first pass: looking for references, copying everything else */
	beg = 0;

	/* Skip a possible UTF-8 BOM, even though the Unicode standard
	 * discourages having these in UTF-8 documents */
	if (size >= 3 && std::memcmp(data, UTF8_BOM, 3) == 0)
		beg += 3;

	while (beg < size) /* iterating over lines */
		if (footnotes_enabled && is_footnote(data, beg, size, &end, &doc->footnotes_found))
			beg = end;
		else if (is_ref(data, beg, size, &end, doc->refs))
			beg = end;
		else { /* skipping to the next line */
			end = beg;
			while (end < size && data[end] != '\n' && data[end] != '\r')
				end++;

			/* adding the line body if present */
			if (end > beg)
				expand_tabs(&text, data + beg, end - beg);

			while (end < size && (data[end] == '\n' || data[end] == '\r')) {
				/* add one \n per newline */
				if (data[end] == '\n' || (end + 1 < size && data[end + 1] != '\n'))
					buffer_putc(&text, '\n');
				end++;
			}

			beg = end;
		}

	/* pre-grow the output buffer to minimize allocations */
	buffer_grow(&ob, text.size() + (text.size() >> 1));

	/* second pass: actual rendering */
	doc->md->document_header(ob);

	if (text.size()) {
		/* adding a final newline if not already present */
		if (text.data()[text.size() - 1] != '\n' && text.data()[text.size() - 1] != '\r')
			buffer_putc(&text, '\n');

		parse_block(&ob, doc, text.data(), text.size());
	}

	/* footnotes */
	if (footnotes_enabled)
		parse_footnote_list(&ob, doc, &doc->footnotes_used);

	doc->md->document_footer(ob);

	/* clean-up */
	release_parse_data(doc);

	assert(doc->work_bufs[BUFFER_SPAN].used == 0);
	assert(doc->work_bufs[BUFFER_BLOCK].used == 0);
}

} // namespace hoedown
