/* html.hpp - HTML renderer */

#pragma once

#include <hoedownmm/document.hpp>

#include <memory>


namespace hoedown {

enum class html_flags : unsigned {
	skip_html = (1 << 0),
	escape = (1 << 1),
	hard_wrap = (1 << 2),
	use_xhtml = (1 << 3)
};

class html_renderer : public renderer {
public:
	html_renderer(html_flags flags, int nesting_level);
	~html_renderer() override;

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

private:
	friend class toc_renderer;

	struct impl;
	std::unique_ptr<impl> impl_;
};

/* make_toc_renderer: renderer that emits a table of contents */
std::unique_ptr<renderer> make_toc_renderer(int nesting_level);

/* html_smartypants: process an HTML snippet using SmartyPants for smart punctuation */
void html_smartypants(buffer *ob, const std::uint8_t *data, std::size_t size);


// int and unsigned overloads are both required. An int parameter is not
// selected for an unsigned operand, and unsigned is not selected for an int literal.
#define HOEDOWN_DEFINE_FLAG_OPERATORS(Enum) \
	constexpr Enum operator|(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
	} \
	constexpr Enum operator&(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
	} \
	constexpr Enum operator~(Enum a) { \
		return static_cast<Enum>(~static_cast<unsigned>(a)); \
	} \
	constexpr Enum &operator|=(Enum &a, Enum b) { return a = a | b; } \
	constexpr Enum &operator&=(Enum &a, Enum b) { return a = a & b; } \
	constexpr Enum &operator|=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
		return a; \
	} \
	constexpr Enum &operator&=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
		return a; \
	} \
	constexpr Enum &operator|=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | b); \
		return a; \
	} \
	constexpr Enum &operator&=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & b); \
		return a; \
	} \
	constexpr bool any(Enum value) { \
		return static_cast<unsigned>(value) != 0; \
	}

HOEDOWN_DEFINE_FLAG_OPERATORS(html_flags)
#undef HOEDOWN_DEFINE_FLAG_OPERATORS

} // namespace hoedown
