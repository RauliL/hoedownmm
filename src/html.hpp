/* html.hpp - HTML renderer and utilities */

#pragma once

#include "document.hpp"
#include "buffer.hpp"


namespace hoedown {

/*************
 * CONSTANTS *
 *************/

enum html_flags {
	HOEDOWN_HTML_SKIP_HTML = (1 << 0),
	HOEDOWN_HTML_ESCAPE = (1 << 1),
	HOEDOWN_HTML_HARD_WRAP = (1 << 2),
	HOEDOWN_HTML_USE_XHTML = (1 << 3)
};

enum html_tag {
	HOEDOWN_HTML_TAG_NONE = 0,
	HOEDOWN_HTML_TAG_OPEN,
	HOEDOWN_HTML_TAG_CLOSE
};


/*********
 * TYPES *
 *********/

class html_renderer : public renderer {
public:
	html_renderer(html_flags flags, int nesting_level);

	syntax enabled() const override;

	void block_code(buffer &out, std::span<const std::uint8_t> text, std::span<const std::uint8_t> lang) override;
	void block_quote(buffer &out, std::span<const std::uint8_t> content) override;
	void header(buffer &out, std::span<const std::uint8_t> content, int level) override;
	void rule(buffer &out) override;
	void list(buffer &out, std::span<const std::uint8_t> content, list_flags flags) override;
	void list_item(buffer &out, std::span<const std::uint8_t> content, list_flags flags) override;
	void paragraph(buffer &out, std::span<const std::uint8_t> content) override;
	void table(buffer &out, std::span<const std::uint8_t> content) override;
	void table_header(buffer &out, std::span<const std::uint8_t> content) override;
	void table_body(buffer &out, std::span<const std::uint8_t> content) override;
	void table_row(buffer &out, std::span<const std::uint8_t> content) override;
	void table_cell(buffer &out, std::span<const std::uint8_t> content, table_flags flags) override;
	void footnotes(buffer &out, std::span<const std::uint8_t> content) override;
	void footnote_definition(buffer &out, std::span<const std::uint8_t> content, unsigned int num) override;
	void html_block(buffer &out, std::span<const std::uint8_t> text) override;

	bool autolink(buffer &out, std::span<const std::uint8_t> link, autolink_type type) override;
	bool code_span(buffer &out, std::span<const std::uint8_t> text) override;
	bool double_emphasis(buffer &out, std::span<const std::uint8_t> content) override;
	bool emphasis(buffer &out, std::span<const std::uint8_t> content) override;
	bool underline(buffer &out, std::span<const std::uint8_t> content) override;
	bool highlight(buffer &out, std::span<const std::uint8_t> content) override;
	bool quote(buffer &out, std::span<const std::uint8_t> content) override;
	bool image(buffer &out, std::span<const std::uint8_t> link, std::span<const std::uint8_t> title, std::span<const std::uint8_t> alt) override;
	bool line_break(buffer &out) override;
	bool link(buffer &out, std::span<const std::uint8_t> content, std::span<const std::uint8_t> url, std::span<const std::uint8_t> title) override;
	bool triple_emphasis(buffer &out, std::span<const std::uint8_t> content) override;
	bool strikethrough(buffer &out, std::span<const std::uint8_t> content) override;
	bool superscript(buffer &out, std::span<const std::uint8_t> content) override;
	bool footnote_ref(buffer &out, unsigned int num) override;
	bool math(buffer &out, std::span<const std::uint8_t> text, bool display) override;
	bool raw_html(buffer &out, std::span<const std::uint8_t> text) override;

	void text(buffer &out, std::span<const std::uint8_t> text) override;

protected:
	/* Called while an anchor tag is open, after the href quote and before '>'. */
	virtual void link_attributes(buffer &/*out*/, std::span<const std::uint8_t> /*url*/) {}

	bool xhtml() const { return (flags_ & HOEDOWN_HTML_USE_XHTML) != 0; }

	bool emit_blocks_ = true;
	html_flags flags_{};
	int header_count_ = 0;
	int current_level_ = 0;
	int level_offset_ = 0;
	int nesting_level_ = 0;
};

class toc_renderer : public html_renderer {
public:
	explicit toc_renderer(int nesting_level);

	syntax enabled() const override;

	void header(buffer &out, std::span<const std::uint8_t> content, int level) override;
	bool link(buffer &out, std::span<const std::uint8_t> content, std::span<const std::uint8_t> url, std::span<const std::uint8_t> title) override;
	void document_footer(buffer &out) override;
};


/*************
 * FUNCTIONS *
 *************/

/* html_smartypants: process an HTML snippet using SmartyPants for smart punctuation */
void html_smartypants(buffer *ob, const uint8_t *data, size_t size);

/* html_is_tag: checks if data starts with a specific tag, returns the tag type or NONE */
html_tag html_is_tag(const uint8_t *data, size_t size, const char *tagname);


// int and unsigned overloads are both required. An int parameter is not
// selected for an unsigned operand, and unsigned is not selected for an int literal.
#define HOEDOWN_DEFINE_FLAG_OPERATORS(Enum) \
	inline Enum operator|(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
	} \
	inline Enum operator&(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
	} \
	inline Enum operator~(Enum a) { \
		return static_cast<Enum>(~static_cast<unsigned>(a)); \
	} \
	inline Enum &operator|=(Enum &a, Enum b) { return a = a | b; } \
	inline Enum &operator&=(Enum &a, Enum b) { return a = a & b; } \
	inline Enum &operator|=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
		return a; \
	} \
	inline Enum &operator&=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
		return a; \
	} \
	inline Enum &operator|=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | b); \
		return a; \
	} \
	inline Enum &operator&=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & b); \
		return a; \
	}

HOEDOWN_DEFINE_FLAG_OPERATORS(html_flags)
#undef HOEDOWN_DEFINE_FLAG_OPERATORS

} // namespace hoedown
