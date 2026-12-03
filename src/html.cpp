#include "html.hpp"

#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cctype>

#include "escape.hpp"

namespace hoedown {

#define USE_XHTML(opt) (opt->flags & HOEDOWN_HTML_USE_XHTML)

html_tag
html_is_tag(const uint8_t *data, size_t size, const char *tagname)
{
	size_t i;
	bool closed = false;

	if (size < 3 || data[0] != '<')
		return HOEDOWN_HTML_TAG_NONE;

	i = 1;

	if (data[i] == '/') {
		closed = true;
		i++;
	}

	for (; i < size; ++i, ++tagname) {
		if (*tagname == 0)
			break;

		if (data[i] != *tagname)
			return HOEDOWN_HTML_TAG_NONE;
	}

	if (i == size)
		return HOEDOWN_HTML_TAG_NONE;

	if (isspace(data[i]) || data[i] == '>')
		return closed ? HOEDOWN_HTML_TAG_CLOSE : HOEDOWN_HTML_TAG_OPEN;

	return HOEDOWN_HTML_TAG_NONE;
}

/********************
 * GENERIC RENDERER *
 ********************/
static bool
rndr_autolink(buffer *ob, std::span<const uint8_t> link, autolink_type type, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);

	if (link.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<a href=\"");
	if (type == HOEDOWN_AUTOLINK_EMAIL)
		HOEDOWN_BUFPUTSL(ob, "mailto:");
	escape_href(ob, link.data(), link.size());

	if (state->link_attributes) {
		buffer_putc(ob, '\"');
		state->link_attributes(ob, link, data);
		buffer_putc(ob, '>');
	} else {
		HOEDOWN_BUFPUTSL(ob, "\">");
	}

	/*
	 * Pretty printing: if we get an email address as
	 * an actual URI, e.g. `mailto:foo@bar.com`, we don't
	 * want to print the `mailto:` prefix
	 */
	if (link.size() >= 7 && std::memcmp(link.data(), "mailto:", 7) == 0) {
		escape_html(ob, link.data() + 7, link.size() - 7, false);
	} else {
		escape_html(ob, link.data(), link.size(), false);
	}

	HOEDOWN_BUFPUTSL(ob, "</a>");

	return true;
}

static void
rndr_blockcode(buffer *ob, std::span<const uint8_t> text, std::span<const uint8_t> lang, const renderer_data */*data*/)
{
	if (ob->size()) buffer_putc(ob, '\n');

	if (!lang.empty()) {
		HOEDOWN_BUFPUTSL(ob, "<pre><code class=\"language-");
		escape_html(ob, lang.data(), lang.size(), false);
		HOEDOWN_BUFPUTSL(ob, "\">");
	} else {
		HOEDOWN_BUFPUTSL(ob, "<pre><code>");
	}

	if (!text.empty())
		escape_html(ob, text.data(), text.size(), false);

	HOEDOWN_BUFPUTSL(ob, "</code></pre>\n");
}

static void
rndr_blockquote(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (ob->size()) buffer_putc(ob, '\n');
	HOEDOWN_BUFPUTSL(ob, "<blockquote>\n");
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</blockquote>\n");
}

static bool
rndr_codespan(buffer *ob, std::span<const uint8_t> text, const renderer_data */*data*/)
{
	HOEDOWN_BUFPUTSL(ob, "<code>");
	if (!text.empty()) escape_html(ob, text.data(), text.size(), false);
	HOEDOWN_BUFPUTSL(ob, "</code>");
	return true;
}

static bool
rndr_strikethrough(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<del>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</del>");
	return true;
}

static bool
rndr_double_emphasis(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<strong>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</strong>");

	return true;
}

static bool
rndr_emphasis(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty()) return false;
	HOEDOWN_BUFPUTSL(ob, "<em>");
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</em>");
	return true;
}

static bool
rndr_underline(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<u>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</u>");

	return true;
}

static bool
rndr_highlight(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<mark>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</mark>");

	return true;
}

static bool
rndr_quote(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<q>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</q>");

	return true;
}

static bool
rndr_linebreak(buffer *ob, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);
	buffer_puts(ob, USE_XHTML(state) ? "<br/>\n" : "<br>\n");
	return true;
}

static void
rndr_header(buffer *ob, std::span<const uint8_t> content, int level, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);

	if (ob->size())
		buffer_putc(ob, '\n');

	if (level <= state->toc_data.nesting_level)
		buffer_printf(ob, "<h%d id=\"toc_%d\">", level, state->toc_data.header_count++);
	else
		buffer_printf(ob, "<h%d>", level);

	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	buffer_printf(ob, "</h%d>\n", level);
}

static bool
rndr_link(buffer *ob, std::span<const uint8_t> content, std::span<const uint8_t> link, std::span<const uint8_t> title, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);

	HOEDOWN_BUFPUTSL(ob, "<a href=\"");

	if (!link.empty())
		escape_href(ob, link.data(), link.size());

	if (!title.empty()) {
		HOEDOWN_BUFPUTSL(ob, "\" title=\"");
		escape_html(ob, title.data(), title.size(), false);
	}

	if (state->link_attributes) {
		buffer_putc(ob, '\"');
		state->link_attributes(ob, link, data);
		buffer_putc(ob, '>');
	} else {
		HOEDOWN_BUFPUTSL(ob, "\">");
	}

	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</a>");
	return true;
}

static void
rndr_list(buffer *ob, std::span<const uint8_t> content, list_flags flags, const renderer_data */*data*/)
{
	if (ob->size()) buffer_putc(ob, '\n');
	buffer_put(ob, (const uint8_t *)(flags & HOEDOWN_LIST_ORDERED ? "<ol>\n" : "<ul>\n"), 5);
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	buffer_put(ob, (const uint8_t *)(flags & HOEDOWN_LIST_ORDERED ? "</ol>\n" : "</ul>\n"), 6);
}

static void
rndr_listitem(buffer *ob, std::span<const uint8_t> content, list_flags /*flags*/, const renderer_data */*data*/)
{
	HOEDOWN_BUFPUTSL(ob, "<li>");
	if (!content.empty()) {
		size_t size = content.size();
		while (size && content.data()[size - 1] == '\n')
			size--;

		buffer_put(ob, content.data(), size);
	}
	HOEDOWN_BUFPUTSL(ob, "</li>\n");
}

static void
rndr_paragraph(buffer *ob, std::span<const uint8_t> content, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);
	size_t i = 0;

	if (ob->size()) buffer_putc(ob, '\n');

	if (content.empty())
		return;

	while (i < content.size() && isspace(content.data()[i])) i++;

	if (i == content.size())
		return;

	HOEDOWN_BUFPUTSL(ob, "<p>");
	if (state->flags & HOEDOWN_HTML_HARD_WRAP) {
		size_t org;
		while (i < content.size()) {
			org = i;
			while (i < content.size() && content.data()[i] != '\n')
				i++;

			if (i > org)
				buffer_put(ob, content.data() + org, i - org);

			/*
			 * do not insert a line break if this newline
			 * is the last character on the paragraph
			 */
			if (i >= content.size() - 1)
				break;

			rndr_linebreak(ob, data);
			i++;
		}
	} else {
		buffer_put(ob, content.data() + i, content.size() - i);
	}
	HOEDOWN_BUFPUTSL(ob, "</p>\n");
}

static void
rndr_raw_block(buffer *ob, std::span<const uint8_t> text, const renderer_data */*data*/)
{
	size_t org, sz;

	if (text.empty())
		return;

	/* FIXME: Do we *really* need to trim the HTML? How does that make a difference? */
	sz = text.size();
	while (sz > 0 && text.data()[sz - 1] == '\n')
		sz--;

	org = 0;
	while (org < sz && text.data()[org] == '\n')
		org++;

	if (org >= sz)
		return;

	if (ob->size())
		buffer_putc(ob, '\n');

	buffer_put(ob, text.data() + org, sz - org);
	buffer_putc(ob, '\n');
}

static bool
rndr_triple_emphasis(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty()) return false;
	HOEDOWN_BUFPUTSL(ob, "<strong><em>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</em></strong>");
	return true;
}

static void
rndr_hrule(buffer *ob, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);
	if (ob->size()) buffer_putc(ob, '\n');
	buffer_puts(ob, USE_XHTML(state) ? "<hr/>\n" : "<hr>\n");
}

static bool
rndr_image(buffer *ob, std::span<const uint8_t> link, std::span<const uint8_t> title, std::span<const uint8_t> alt, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);
	if (link.empty()) return false;

	HOEDOWN_BUFPUTSL(ob, "<img src=\"");
	escape_href(ob, link.data(), link.size());
	HOEDOWN_BUFPUTSL(ob, "\" alt=\"");

	if (!alt.empty())
		escape_html(ob, alt.data(), alt.size(), false);

	if (!title.empty()) {
		HOEDOWN_BUFPUTSL(ob, "\" title=\"");
		escape_html(ob, title.data(), title.size(), false); }

	buffer_puts(ob, USE_XHTML(state) ? "\"/>" : "\">");
	return true;
}

static bool
rndr_raw_html(buffer *ob, std::span<const uint8_t> text, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);

	/* ESCAPE overrides SKIP_HTML. It doesn't look to see if
	 * there are any valid tags, just escapes all of them. */
	if((state->flags & HOEDOWN_HTML_ESCAPE) != 0) {
		escape_html(ob, text.data(), text.size(), false);
		return true;
	}

	if ((state->flags & HOEDOWN_HTML_SKIP_HTML) != 0)
		return true;

	buffer_put(ob, text.data(), text.size());
	return true;
}

static void
rndr_table(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
    if (ob->size()) buffer_putc(ob, '\n');
    HOEDOWN_BUFPUTSL(ob, "<table>\n");
    buffer_put(ob, content.data(), content.size());
    HOEDOWN_BUFPUTSL(ob, "</table>\n");
}

static void
rndr_table_header(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
    if (ob->size()) buffer_putc(ob, '\n');
    HOEDOWN_BUFPUTSL(ob, "<thead>\n");
    buffer_put(ob, content.data(), content.size());
    HOEDOWN_BUFPUTSL(ob, "</thead>\n");
}

static void
rndr_table_body(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
    if (ob->size()) buffer_putc(ob, '\n');
    HOEDOWN_BUFPUTSL(ob, "<tbody>\n");
    buffer_put(ob, content.data(), content.size());
    HOEDOWN_BUFPUTSL(ob, "</tbody>\n");
}

static void
rndr_tablerow(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	HOEDOWN_BUFPUTSL(ob, "<tr>\n");
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</tr>\n");
}

static void
rndr_tablecell(buffer *ob, std::span<const uint8_t> content, table_flags flags, const renderer_data */*data*/)
{
	if (flags & HOEDOWN_TABLE_HEADER) {
		HOEDOWN_BUFPUTSL(ob, "<th");
	} else {
		HOEDOWN_BUFPUTSL(ob, "<td");
	}

	switch (flags & HOEDOWN_TABLE_ALIGNMASK) {
	case HOEDOWN_TABLE_ALIGN_CENTER:
		HOEDOWN_BUFPUTSL(ob, " style=\"text-align: center\">");
		break;

	case HOEDOWN_TABLE_ALIGN_LEFT:
		HOEDOWN_BUFPUTSL(ob, " style=\"text-align: left\">");
		break;

	case HOEDOWN_TABLE_ALIGN_RIGHT:
		HOEDOWN_BUFPUTSL(ob, " style=\"text-align: right\">");
		break;

	default:
		HOEDOWN_BUFPUTSL(ob, ">");
	}

	if (!content.empty())
		buffer_put(ob, content.data(), content.size());

	if (flags & HOEDOWN_TABLE_HEADER) {
		HOEDOWN_BUFPUTSL(ob, "</th>\n");
	} else {
		HOEDOWN_BUFPUTSL(ob, "</td>\n");
	}
}

static bool
rndr_superscript(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (content.empty()) return false;
	HOEDOWN_BUFPUTSL(ob, "<sup>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</sup>");
	return true;
}

static void
rndr_normal_text(buffer *ob, std::span<const uint8_t> content, const renderer_data */*data*/)
{
	if (!content.empty())
		escape_html(ob, content.data(), content.size(), false);
}

static void
rndr_footnotes(buffer *ob, std::span<const uint8_t> content, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);

	if (ob->size()) buffer_putc(ob, '\n');
	HOEDOWN_BUFPUTSL(ob, "<div class=\"footnotes\">\n");
	buffer_puts(ob, USE_XHTML(state) ? "<hr/>\n" : "<hr>\n");
	HOEDOWN_BUFPUTSL(ob, "<ol>\n");

	if (!content.empty()) buffer_put(ob, content.data(), content.size());

	HOEDOWN_BUFPUTSL(ob, "\n</ol>\n</div>\n");
}

static void
rndr_footnote_def(buffer *ob, std::span<const uint8_t> content, unsigned int num, const renderer_data */*data*/)
{
	size_t i = 0;
	bool pfound = false;

	/* insert anchor at the end of first paragraph block */
	if (!content.empty()) {
		while ((i+3) < content.size()) {
			if (content.data()[i++] != '<') continue;
			if (content.data()[i++] != '/') continue;
			if (content.data()[i++] != 'p' && content.data()[i] != 'P') continue;
			if (content.data()[i] != '>') continue;
			i -= 3;
			pfound = true;
			break;
		}
	}

	buffer_printf(ob, "\n<li id=\"fn%d\">\n", num);
	if (pfound) {
		buffer_put(ob, content.data(), i);
		buffer_printf(ob, "&nbsp;<a href=\"#fnref%d\" rev=\"footnote\">&#8617;</a>", num);
		buffer_put(ob, content.data() + i, content.size() - i);
	} else if (!content.empty()) {
		buffer_put(ob, content.data(), content.size());
	}
	HOEDOWN_BUFPUTSL(ob, "</li>\n");
}

static bool
rndr_footnote_ref(buffer *ob, unsigned int num, const renderer_data */*data*/)
{
	buffer_printf(ob, "<sup id=\"fnref%d\"><a href=\"#fn%d\" rel=\"footnote\">%d</a></sup>", num, num, num);
	return true;
}

static bool
rndr_math(buffer *ob, std::span<const uint8_t> text, bool displaymode, const renderer_data */*data*/)
{
	buffer_put(ob, (const uint8_t *)(displaymode ? "\\[" : "\\("), 2);
	escape_html(ob, text.data(), text.size(), false);
	buffer_put(ob, (const uint8_t *)(displaymode ? "\\]" : "\\)"), 2);
	return true;
}

static void
toc_header(buffer *ob, std::span<const uint8_t> content, int level, const renderer_data *data)
{
	html_renderer_state *state = static_cast<html_renderer_state *>(data->opaque);

	if (level <= state->toc_data.nesting_level) {
		/* set the level offset if this is the first header
		 * we're parsing for the document */
		if (state->toc_data.current_level == 0)
			state->toc_data.level_offset = level - 1;

		level -= state->toc_data.level_offset;

		if (level > state->toc_data.current_level) {
			while (level > state->toc_data.current_level) {
				HOEDOWN_BUFPUTSL(ob, "<ul>\n<li>\n");
				state->toc_data.current_level++;
			}
		} else if (level < state->toc_data.current_level) {
			HOEDOWN_BUFPUTSL(ob, "</li>\n");
			while (level < state->toc_data.current_level) {
				HOEDOWN_BUFPUTSL(ob, "</ul>\n</li>\n");
				state->toc_data.current_level--;
			}
			HOEDOWN_BUFPUTSL(ob,"<li>\n");
		} else {
			HOEDOWN_BUFPUTSL(ob,"</li>\n<li>\n");
		}

		buffer_printf(ob, "<a href=\"#toc_%d\">", state->toc_data.header_count++);
		if (!content.empty()) buffer_put(ob, content.data(), content.size());
		HOEDOWN_BUFPUTSL(ob, "</a>\n");
	}
}

static bool
toc_link(buffer *ob, std::span<const uint8_t> content, std::span<const uint8_t> /*link*/, std::span<const uint8_t> /*title*/, const renderer_data */*data*/)
{
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	return true;
}

static void
toc_finalize(buffer *ob, bool inline_render, const renderer_data *data)
{
	html_renderer_state *state;

	if (inline_render)
		return;

	state = static_cast<html_renderer_state *>(data->opaque);

	while (state->toc_data.current_level > 0) {
		HOEDOWN_BUFPUTSL(ob, "</li>\n</ul>\n");
		state->toc_data.current_level--;
	}

	state->toc_data.header_count = 0;
}

renderer *
html_toc_renderer_new(int nesting_level)
{
	static const renderer cb_default = {
		NULL,

		NULL,
		NULL,
		toc_header,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,

		NULL,
		rndr_codespan,
		rndr_double_emphasis,
		rndr_emphasis,
		rndr_underline,
		rndr_highlight,
		rndr_quote,
		NULL,
		NULL,
		toc_link,
		rndr_triple_emphasis,
		rndr_strikethrough,
		rndr_superscript,
		NULL,
		NULL,
		NULL,

		NULL,
		rndr_normal_text,

		NULL,
		toc_finalize
	};

	html_renderer_state *state;
	renderer *renderer;

	/* Prepare the state pointer */
	state = new html_renderer_state{};

	state->toc_data.nesting_level = nesting_level;

	/* Prepare the renderer */
	renderer = new hoedown::renderer(cb_default);

	renderer->opaque = state;
	return renderer;
}

renderer *
html_renderer_new(html_flags render_flags, int nesting_level)
{
	static const renderer cb_default = {
		NULL,

		rndr_blockcode,
		rndr_blockquote,
		rndr_header,
		rndr_hrule,
		rndr_list,
		rndr_listitem,
		rndr_paragraph,
		rndr_table,
		rndr_table_header,
		rndr_table_body,
		rndr_tablerow,
		rndr_tablecell,
		rndr_footnotes,
		rndr_footnote_def,
		rndr_raw_block,

		rndr_autolink,
		rndr_codespan,
		rndr_double_emphasis,
		rndr_emphasis,
		rndr_underline,
		rndr_highlight,
		rndr_quote,
		rndr_image,
		rndr_linebreak,
		rndr_link,
		rndr_triple_emphasis,
		rndr_strikethrough,
		rndr_superscript,
		rndr_footnote_ref,
		rndr_math,
		rndr_raw_html,

		NULL,
		rndr_normal_text,

		NULL,
		NULL
	};

	html_renderer_state *state;
	renderer *renderer;

	/* Prepare the state pointer */
	state = new html_renderer_state{};

	state->flags = render_flags;
	state->toc_data.nesting_level = nesting_level;

	/* Prepare the renderer */
	renderer = new hoedown::renderer(cb_default);

	if (render_flags & HOEDOWN_HTML_SKIP_HTML || render_flags & HOEDOWN_HTML_ESCAPE)
		renderer->blockhtml = NULL;

	renderer->opaque = state;
	return renderer;
}

void
html_renderer_free(renderer *renderer)
{
	delete static_cast<html_renderer_state *>(renderer->opaque);
	delete renderer;
}

} // namespace hoedown
