#include <hoedownmm.hpp>

#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <format>
#include <iterator>
#include <memory>

#include "buffer.hpp"
#include "escape.hpp"
#include "html_internal.hpp"
#include "utils.hpp"

namespace hoedown {

struct html_renderer::impl {
	bool emit_blocks = true;
	html_flags flags{};
	int header_count = 0;
	int current_level = 0;
	int level_offset = 0;
	int nesting_level = 0;
};

class toc_renderer : public html_renderer {
public:
	explicit toc_renderer(int nesting_level);

	syntax enabled() const override;

	void header(buffer &out, std::span<const std::uint8_t> content, int level) override;
	bool link(buffer &out, std::span<const std::uint8_t> content, std::span<const std::uint8_t> url, std::span<const std::uint8_t> title) override;
	void document_footer(buffer &out) override;
};

html_tag
html_is_tag(const std::uint8_t *data, std::size_t size, const char *tagname)
{
	std::size_t i;
	bool closed = false;

	if (size < 3 || data[0] != '<')
		return html_tag::none;

	i = 1;

	if (data[i] == '/') {
		closed = true;
		i++;
	}

	for (; i < size; ++i, ++tagname) {
		if (*tagname == 0)
			break;

		if (data[i] != *tagname)
			return html_tag::none;
	}

	if (i == size)
		return html_tag::none;

	if (utils::ascii_isspace(data[i]) || data[i] == '>')
		return closed ? html_tag::close : html_tag::open;

	return html_tag::none;
}

/********************
 * GENERIC RENDERER *
 ********************/
bool
html_renderer::autolink(buffer &out, std::span<const std::uint8_t> link, autolink_type type)
{
	buffer *ob = &out;


	if (link.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<a href=\"");
	if (type == autolink_type::email)
		HOEDOWN_BUFPUTSL(ob, "mailto:");
	escape_href(ob, link.data(), link.size());

	buffer_putc(ob, '"');
	link_attributes(*ob, link);
	buffer_putc(ob, '>');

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

void
html_renderer::block_code(buffer &out, std::span<const std::uint8_t> text, std::span<const std::uint8_t> lang)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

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

void
html_renderer::block_quote(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	if (ob->size()) buffer_putc(ob, '\n');
	HOEDOWN_BUFPUTSL(ob, "<blockquote>\n");
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</blockquote>\n");
}

bool
html_renderer::code_span(buffer &out, std::span<const std::uint8_t> text)
{
	buffer *ob = &out;

	HOEDOWN_BUFPUTSL(ob, "<code>");
	if (!text.empty()) escape_html(ob, text.data(), text.size(), false);
	HOEDOWN_BUFPUTSL(ob, "</code>");
	return true;
}

bool
html_renderer::strikethrough(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<del>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</del>");
	return true;
}

bool
html_renderer::double_emphasis(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<strong>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</strong>");

	return true;
}

bool
html_renderer::emphasis(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty()) return false;
	HOEDOWN_BUFPUTSL(ob, "<em>");
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</em>");
	return true;
}

bool
html_renderer::underline(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<u>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</u>");

	return true;
}

bool
html_renderer::highlight(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<mark>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</mark>");

	return true;
}

bool
html_renderer::quote(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty())
		return false;

	HOEDOWN_BUFPUTSL(ob, "<q>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</q>");

	return true;
}

bool
html_renderer::line_break(buffer &out)
{
	buffer *ob = &out;

	HOEDOWN_BUFPUTSL(ob, "<br>\n");
	return true;
}

void
html_renderer::header(buffer &out, std::span<const std::uint8_t> content, int level)
{
	buffer *ob = &out;


	if (ob->size())
		buffer_putc(ob, '\n');

	if (level <= impl_->nesting_level)
		std::format_to(std::back_inserter(*ob), "<h{} id=\"toc_{}\">", level, impl_->header_count++);
	else
		std::format_to(std::back_inserter(*ob), "<h{}>", level);

	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	std::format_to(std::back_inserter(*ob), "</h{}>\n", level);
}

bool
html_renderer::link(buffer &out, std::span<const std::uint8_t> content, std::span<const std::uint8_t> link, std::span<const std::uint8_t> title)
{
	buffer *ob = &out;


	HOEDOWN_BUFPUTSL(ob, "<a href=\"");

	if (!link.empty())
		escape_href(ob, link.data(), link.size());

	if (!title.empty()) {
		HOEDOWN_BUFPUTSL(ob, "\" title=\"");
		escape_html(ob, title.data(), title.size(), false);
	}

	buffer_putc(ob, '"');
	link_attributes(*ob, link);
	buffer_putc(ob, '>');

	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</a>");
	return true;
}

void
html_renderer::list(buffer &out, std::span<const std::uint8_t> content, list_flags flags)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	if (ob->size()) buffer_putc(ob, '\n');
	buffer_put(ob, (const std::uint8_t *)(any(flags & list_flags::ordered) ? "<ol>\n" : "<ul>\n"), 5);
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	buffer_put(ob, (const std::uint8_t *)(any(flags & list_flags::ordered) ? "</ol>\n" : "</ul>\n"), 6);
}

void
html_renderer::list_item(buffer &out, std::span<const std::uint8_t> content, list_flags /*flags*/)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	HOEDOWN_BUFPUTSL(ob, "<li>");
	if (!content.empty()) {
		std::size_t size = content.size();
		while (size && content.data()[size - 1] == '\n')
			size--;

		buffer_put(ob, content.data(), size);
	}
	HOEDOWN_BUFPUTSL(ob, "</li>\n");
}

void
html_renderer::paragraph(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	std::size_t i = 0;

	if (ob->size()) buffer_putc(ob, '\n');

	if (content.empty())
		return;

	while (i < content.size() && utils::ascii_isspace(content.data()[i])) i++;

	if (i == content.size())
		return;

	HOEDOWN_BUFPUTSL(ob, "<p>");
	if (any(impl_->flags & html_flags::hard_wrap)) {
		std::size_t org;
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

			line_break(out);
			i++;
		}
	} else {
		buffer_put(ob, content.data() + i, content.size() - i);
	}
	HOEDOWN_BUFPUTSL(ob, "</p>\n");
}

void
html_renderer::html_block(buffer &out, std::span<const std::uint8_t> text)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	std::size_t org, sz;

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

bool
html_renderer::triple_emphasis(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty()) return false;
	HOEDOWN_BUFPUTSL(ob, "<strong><em>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</em></strong>");
	return true;
}

void
html_renderer::rule(buffer &out)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	if (ob->size()) buffer_putc(ob, '\n');
	HOEDOWN_BUFPUTSL(ob, "<hr>\n");
}

bool
html_renderer::image(buffer &out, std::span<const std::uint8_t> link, std::span<const std::uint8_t> title, std::span<const std::uint8_t> alt)
{
	buffer *ob = &out;

	if (link.empty()) return false;

	HOEDOWN_BUFPUTSL(ob, "<img src=\"");
	escape_href(ob, link.data(), link.size());
	HOEDOWN_BUFPUTSL(ob, "\" alt=\"");

	if (!alt.empty())
		escape_html(ob, alt.data(), alt.size(), false);

	if (!title.empty()) {
		HOEDOWN_BUFPUTSL(ob, "\" title=\"");
		escape_html(ob, title.data(), title.size(), false); }

	HOEDOWN_BUFPUTSL(ob, "\">");
	return true;
}

bool
html_renderer::raw_html(buffer &out, std::span<const std::uint8_t> text)
{
	buffer *ob = &out;


	/* ESCAPE overrides SKIP_HTML. It doesn't look to see if
	 * there are any valid tags, just escapes all of them. */
	if (any(impl_->flags & html_flags::escape)) {
		escape_html(ob, text.data(), text.size(), false);
		return true;
	}

	if (any(impl_->flags & html_flags::skip_html))
		return true;

	buffer_put(ob, text.data(), text.size());
	return true;
}

void
html_renderer::table(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

    if (ob->size()) buffer_putc(ob, '\n');
    HOEDOWN_BUFPUTSL(ob, "<table>\n");
    buffer_put(ob, content.data(), content.size());
    HOEDOWN_BUFPUTSL(ob, "</table>\n");
}

void
html_renderer::table_header(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

    if (ob->size()) buffer_putc(ob, '\n');
    HOEDOWN_BUFPUTSL(ob, "<thead>\n");
    buffer_put(ob, content.data(), content.size());
    HOEDOWN_BUFPUTSL(ob, "</thead>\n");
}

void
html_renderer::table_body(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

    if (ob->size()) buffer_putc(ob, '\n');
    HOEDOWN_BUFPUTSL(ob, "<tbody>\n");
    buffer_put(ob, content.data(), content.size());
    HOEDOWN_BUFPUTSL(ob, "</tbody>\n");
}

void
html_renderer::table_row(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	HOEDOWN_BUFPUTSL(ob, "<tr>\n");
	if (!content.empty()) buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</tr>\n");
}

void
html_renderer::table_cell(buffer &out, std::span<const std::uint8_t> content, table_flags flags)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	if (any(flags & table_flags::header)) {
		HOEDOWN_BUFPUTSL(ob, "<th");
	} else {
		HOEDOWN_BUFPUTSL(ob, "<td");
	}

	switch (flags & table_flags::align_mask) {
	case table_flags::align_center:
		HOEDOWN_BUFPUTSL(ob, " style=\"text-align: center\">");
		break;

	case table_flags::align_left:
		HOEDOWN_BUFPUTSL(ob, " style=\"text-align: left\">");
		break;

	case table_flags::align_right:
		HOEDOWN_BUFPUTSL(ob, " style=\"text-align: right\">");
		break;

	default:
		HOEDOWN_BUFPUTSL(ob, ">");
	}

	if (!content.empty())
		buffer_put(ob, content.data(), content.size());

	if (any(flags & table_flags::header)) {
		HOEDOWN_BUFPUTSL(ob, "</th>\n");
	} else {
		HOEDOWN_BUFPUTSL(ob, "</td>\n");
	}
}

bool
html_renderer::superscript(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (content.empty()) return false;
	HOEDOWN_BUFPUTSL(ob, "<sup>");
	buffer_put(ob, content.data(), content.size());
	HOEDOWN_BUFPUTSL(ob, "</sup>");
	return true;
}

void
html_renderer::text(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;

	if (!content.empty())
		escape_html(ob, content.data(), content.size(), false);
}

void
html_renderer::footnotes(buffer &out, std::span<const std::uint8_t> content)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;


	if (ob->size()) buffer_putc(ob, '\n');
	HOEDOWN_BUFPUTSL(ob, "<div class=\"footnotes\">\n");
	HOEDOWN_BUFPUTSL(ob, "<hr>\n");
	HOEDOWN_BUFPUTSL(ob, "<ol>\n");

	if (!content.empty()) buffer_put(ob, content.data(), content.size());

	HOEDOWN_BUFPUTSL(ob, "\n</ol>\n</div>\n");
}

void
html_renderer::footnote_definition(buffer &out, std::span<const std::uint8_t> content, unsigned int num)
{
	buffer *ob = &out;
	if (!impl_->emit_blocks) return;

	std::size_t i = 0;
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

	std::format_to(std::back_inserter(*ob), "\n<li id=\"fn{}\">\n", num);
	if (pfound) {
		buffer_put(ob, content.data(), i);
		std::format_to(std::back_inserter(*ob), "&nbsp;<a href=\"#fnref{}\" rev=\"footnote\">&#8617;</a>", num);
		buffer_put(ob, content.data() + i, content.size() - i);
	} else if (!content.empty()) {
		buffer_put(ob, content.data(), content.size());
	}
	HOEDOWN_BUFPUTSL(ob, "</li>\n");
}

bool
html_renderer::footnote_ref(buffer &out, unsigned int num)
{
	buffer *ob = &out;

	std::format_to(std::back_inserter(*ob), "<sup id=\"fnref{}\"><a href=\"#fn{}\" rel=\"footnote\">{}</a></sup>", num, num, num);
	return true;
}

bool
html_renderer::math(buffer &out, std::span<const std::uint8_t> text, bool displaymode)
{
	buffer *ob = &out;

	buffer_put(ob, (const std::uint8_t *)(displaymode ? "\\[" : "\\("), 2);
	escape_html(ob, text.data(), text.size(), false);
	buffer_put(ob, (const std::uint8_t *)(displaymode ? "\\]" : "\\)"), 2);
	return true;
}


syntax
html_renderer::enabled() const
{
	syntax mask =
		syntax::emphasis |
		syntax::double_emphasis |
		syntax::triple_emphasis |
		syntax::underline |
		syntax::code_span |
		syntax::line_break |
		syntax::link |
		syntax::image |
		syntax::autolink |
		syntax::raw_html |
		syntax::superscript |
		syntax::math |
		syntax::footnote_ref |
		syntax::footnotes |
		syntax::html_block;

	if ((any(impl_->flags & html_flags::skip_html)) || (any(impl_->flags & html_flags::escape)))
		mask &= ~syntax::html_block;

	return mask;
}

html_renderer::html_renderer(html_flags flags, int nesting_level)
	: impl_(std::make_unique<impl>())
{
	impl_->flags = flags;
	impl_->nesting_level = nesting_level;
}

html_renderer::~html_renderer() = default;

syntax
toc_renderer::enabled() const
{
	return syntax::emphasis |
		syntax::double_emphasis |
		syntax::triple_emphasis |
		syntax::underline |
		syntax::code_span |
		syntax::link |
		syntax::superscript;
}

toc_renderer::toc_renderer(int nesting_level)
	: html_renderer(static_cast<html_flags>(0), nesting_level)
{
	impl_->emit_blocks = false;
}

std::unique_ptr<renderer>
make_html_renderer(html_flags flags, int nesting_level)
{
	return std::make_unique<html_renderer>(flags, nesting_level);
}

std::unique_ptr<renderer>
make_toc_renderer(int nesting_level)
{
	return std::make_unique<toc_renderer>(nesting_level);
}

void
toc_renderer::header(buffer &out, std::span<const std::uint8_t> content, int level)
{
	buffer *ob = &out;

	if (level <= impl_->nesting_level) {
		if (impl_->current_level == 0)
			impl_->level_offset = level - 1;

		level -= impl_->level_offset;

		if (level > impl_->current_level) {
			while (level > impl_->current_level) {
				HOEDOWN_BUFPUTSL(ob, "<ul>\n<li>\n");
				impl_->current_level++;
			}
		} else if (level < impl_->current_level) {
			HOEDOWN_BUFPUTSL(ob, "</li>\n");
			while (level < impl_->current_level) {
				HOEDOWN_BUFPUTSL(ob, "</ul>\n</li>\n");
				impl_->current_level--;
			}
			HOEDOWN_BUFPUTSL(ob, "<li>\n");
		} else {
			HOEDOWN_BUFPUTSL(ob, "</li>\n<li>\n");
		}

		std::format_to(std::back_inserter(*ob), "<a href=\"#toc_{}\">", impl_->header_count++);
		if (!content.empty()) buffer_put(ob, content.data(), content.size());
		HOEDOWN_BUFPUTSL(ob, "</a>\n");
	}
}

bool
toc_renderer::link(buffer &out, std::span<const std::uint8_t> content, std::span<const std::uint8_t> /*url*/, std::span<const std::uint8_t> /*title*/)
{
	if (!content.empty()) buffer_put(&out, content.data(), content.size());
	return true;
}

void
toc_renderer::document_footer(buffer &out)
{
	buffer *ob = &out;

	while (impl_->current_level > 0) {
		HOEDOWN_BUFPUTSL(ob, "</li>\n</ul>\n");
		impl_->current_level--;
	}

	impl_->header_count = 0;
}

} // namespace hoedown
