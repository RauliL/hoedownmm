/* document.hpp - markdown document processor */

#pragma once

#include <hoedownmm/buffer.hpp>
#include <hoedownmm/extensions.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>


namespace hoedown {

/*************
 * CONSTANTS *
 *************/

enum class list_flags : unsigned {
	ordered = (1 << 0),
	block = (1 << 1),	/* <li> containing block data */
	end = (1 << 3)
};

enum class table_flags : unsigned {
	align_left = 1,
	align_right = 2,
	align_center = 3,
	align_mask = 3,
	header = 4
};

enum class autolink_type {
	none,		/* used internally when it is not an autolink*/
	normal,		/* normal http/https/ftp/mailto/etc link */
	email		/* e-mail link without explicit mailto: */
};

/* Constructs the parser recognizes only when the renderer enables them.
   A disabled construct is left as source text. */
enum class syntax : unsigned {
	emphasis = (1 << 0),
	double_emphasis = (1 << 1),
	triple_emphasis = (1 << 2),
	underline = (1 << 3),
	code_span = (1 << 4),
	line_break = (1 << 5),
	link = (1 << 6),
	image = (1 << 7),
	autolink = (1 << 8),
	raw_html = (1 << 9),
	superscript = (1 << 10),
	math = (1 << 11),
	footnote_ref = (1 << 12),
	footnotes = (1 << 13),
	html_block = (1 << 14)
};


/*********
 * TYPES *
 *********/

/* User renderers derive from this and override the nodes they emit.
   Span methods return false to reject that match and leave the source text.
   Block methods that are left untouched write nothing.
   text() and entity() copy their input. */
class renderer {
public:
	virtual ~renderer() = default;

	renderer(const renderer &) = delete;
	renderer &operator=(const renderer &) = delete;

	virtual syntax enabled() const = 0;

	virtual void block_code(buffer &/*out*/, std::span<const std::uint8_t> /*text*/, std::span<const std::uint8_t> /*lang*/) {}
	virtual void block_quote(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) {}
	virtual void header(buffer &/*out*/, std::span<const std::uint8_t> /*content*/, int /*level*/) {}
	virtual void rule(buffer &/*out*/) {}
	virtual void list(buffer &/*out*/, std::span<const std::uint8_t> /*content*/, list_flags /*flags*/) {}
	virtual void list_item(buffer &/*out*/, std::span<const std::uint8_t> /*content*/, list_flags /*flags*/) {}
	virtual void paragraph(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) {}
	virtual void table(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) {}
	virtual void table_header(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) {}
	virtual void table_body(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) {}
	virtual void table_row(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) {}
	virtual void table_cell(buffer &/*out*/, std::span<const std::uint8_t> /*content*/, table_flags /*flags*/) {}
	virtual void footnotes(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) {}
	virtual void footnote_definition(buffer &/*out*/, std::span<const std::uint8_t> /*content*/, unsigned int /*num*/) {}
	virtual void html_block(buffer &/*out*/, std::span<const std::uint8_t> /*text*/) {}

	virtual bool autolink(buffer &/*out*/, std::span<const std::uint8_t> /*link*/, autolink_type /*type*/) { return false; }
	virtual bool code_span(buffer &/*out*/, std::span<const std::uint8_t> /*text*/) { return false; }
	virtual bool double_emphasis(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool emphasis(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool underline(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool highlight(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool quote(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool image(buffer &/*out*/, std::span<const std::uint8_t> /*link*/, std::span<const std::uint8_t> /*title*/, std::span<const std::uint8_t> /*alt*/) { return false; }
	virtual bool line_break(buffer &/*out*/) { return false; }
	virtual bool link(buffer &/*out*/, std::span<const std::uint8_t> /*content*/, std::span<const std::uint8_t> /*url*/, std::span<const std::uint8_t> /*title*/) { return false; }
	virtual bool triple_emphasis(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool strikethrough(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool superscript(buffer &/*out*/, std::span<const std::uint8_t> /*content*/) { return false; }
	virtual bool footnote_ref(buffer &/*out*/, unsigned int /*num*/) { return false; }
	virtual bool math(buffer &/*out*/, std::span<const std::uint8_t> /*text*/, bool /*display*/) { return false; }
	virtual bool raw_html(buffer &/*out*/, std::span<const std::uint8_t> /*text*/) { return false; }

	virtual void entity(buffer &out, std::span<const std::uint8_t> text);
	virtual void text(buffer &out, std::span<const std::uint8_t> text);

	virtual void document_header(buffer &/*out*/) {}
	virtual void document_footer(buffer &/*out*/) {}

protected:
	renderer() = default;
};


class document {
public:
	document(std::unique_ptr<renderer> renderer, extensions extensions, std::size_t max_nesting);
	~document();

	document(document &&) noexcept;
	document &operator=(document &&) noexcept;

	document(const document &) = delete;
	document &operator=(const document &) = delete;

	void render(buffer &out, const std::uint8_t *data, std::size_t size);

	void render(buffer &out, std::string_view data)
	{
		render(out, reinterpret_cast<const std::uint8_t *>(data.data()), data.size());
	}

	/* Defined in the library. Callers only hold it through document. */
	struct impl;

private:
	std::unique_ptr<impl> impl_;
};

HOEDOWN_DEFINE_FLAG_OPERATORS(list_flags)
HOEDOWN_DEFINE_FLAG_OPERATORS(table_flags)
HOEDOWN_DEFINE_FLAG_OPERATORS(syntax)

} // namespace hoedown
