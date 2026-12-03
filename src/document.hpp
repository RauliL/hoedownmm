/* document.hpp - generic markdown parser */

#pragma once

#include "buffer.hpp"
#include "autolink.hpp"

#include <memory>


namespace hoedown {

/*************
 * CONSTANTS *
 *************/

enum extensions {
	/* block-level extensions */
	HOEDOWN_EXT_TABLES = (1 << 0),
	HOEDOWN_EXT_FENCED_CODE = (1 << 1),
	HOEDOWN_EXT_FOOTNOTES = (1 << 2),

	/* span-level extensions */
	HOEDOWN_EXT_AUTOLINK = (1 << 3),
	HOEDOWN_EXT_STRIKETHROUGH = (1 << 4),
	HOEDOWN_EXT_UNDERLINE = (1 << 5),
	HOEDOWN_EXT_HIGHLIGHT = (1 << 6),
	HOEDOWN_EXT_QUOTE = (1 << 7),
	HOEDOWN_EXT_SUPERSCRIPT = (1 << 8),
	HOEDOWN_EXT_MATH = (1 << 9),

	/* other flags */
	HOEDOWN_EXT_NO_INTRA_EMPHASIS = (1 << 11),
	HOEDOWN_EXT_SPACE_HEADERS = (1 << 12),
	HOEDOWN_EXT_MATH_EXPLICIT = (1 << 13),

	/* negative flags */
	HOEDOWN_EXT_DISABLE_INDENTED_CODE = (1 << 14)
};

#define HOEDOWN_EXT_BLOCK (\
	HOEDOWN_EXT_TABLES |\
	HOEDOWN_EXT_FENCED_CODE |\
	HOEDOWN_EXT_FOOTNOTES )

#define HOEDOWN_EXT_SPAN (\
	HOEDOWN_EXT_AUTOLINK |\
	HOEDOWN_EXT_STRIKETHROUGH |\
	HOEDOWN_EXT_UNDERLINE |\
	HOEDOWN_EXT_HIGHLIGHT |\
	HOEDOWN_EXT_QUOTE |\
	HOEDOWN_EXT_SUPERSCRIPT |\
	HOEDOWN_EXT_MATH )

#define HOEDOWN_EXT_FLAGS (\
	HOEDOWN_EXT_NO_INTRA_EMPHASIS |\
	HOEDOWN_EXT_SPACE_HEADERS |\
	HOEDOWN_EXT_MATH_EXPLICIT )

#define HOEDOWN_EXT_NEGATIVE (\
	HOEDOWN_EXT_DISABLE_INDENTED_CODE )

enum list_flags {
	HOEDOWN_LIST_ORDERED = (1 << 0),
	HOEDOWN_LI_BLOCK = (1 << 1)	/* <li> containing block data */
};

enum table_flags {
	HOEDOWN_TABLE_ALIGN_LEFT = 1,
	HOEDOWN_TABLE_ALIGN_RIGHT = 2,
	HOEDOWN_TABLE_ALIGN_CENTER = 3,
	HOEDOWN_TABLE_ALIGNMASK = 3,
	HOEDOWN_TABLE_HEADER = 4
};

enum autolink_type {
	HOEDOWN_AUTOLINK_NONE,		/* used internally when it is not an autolink*/
	HOEDOWN_AUTOLINK_NORMAL,	/* normal http/http/ftp/mailto/etc link */
	HOEDOWN_AUTOLINK_EMAIL		/* e-mail link without explit mailto: */
};

/* Constructs the parser recognizes only when the renderer enables them.
   A disabled construct is left as source text. */
enum syntax {
	HOEDOWN_SYNTAX_EMPHASIS = (1 << 0),
	HOEDOWN_SYNTAX_DOUBLE_EMPHASIS = (1 << 1),
	HOEDOWN_SYNTAX_TRIPLE_EMPHASIS = (1 << 2),
	HOEDOWN_SYNTAX_UNDERLINE = (1 << 3),
	HOEDOWN_SYNTAX_CODESPAN = (1 << 4),
	HOEDOWN_SYNTAX_LINEBREAK = (1 << 5),
	HOEDOWN_SYNTAX_LINK = (1 << 6),
	HOEDOWN_SYNTAX_IMAGE = (1 << 7),
	HOEDOWN_SYNTAX_AUTOLINK = (1 << 8),
	HOEDOWN_SYNTAX_RAW_HTML = (1 << 9),
	HOEDOWN_SYNTAX_SUPERSCRIPT = (1 << 10),
	HOEDOWN_SYNTAX_MATH = (1 << 11),
	HOEDOWN_SYNTAX_FOOTNOTE_REF = (1 << 12),
	HOEDOWN_SYNTAX_FOOTNOTES = (1 << 13),
	HOEDOWN_SYNTAX_HTML_BLOCK = (1 << 14)
};


/*********
 * TYPES *
 *********/

struct document;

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

	virtual void entity(buffer &out, std::span<const std::uint8_t> text) {
		if (!text.empty())
			buffer_put(&out, text.data(), text.size());
	}
	virtual void text(buffer &out, std::span<const std::uint8_t> text) {
		if (!text.empty())
			buffer_put(&out, text.data(), text.size());
	}

	virtual void document_header(buffer &/*out*/) {}
	virtual void document_footer(buffer &/*out*/) {}

protected:
	renderer() = default;
};


/*************
 * FUNCTIONS *
 *************/

/* document_new: allocate a new document processor instance */
document *document_new(
	std::unique_ptr<renderer> renderer,
	extensions extensions,
	size_t max_nesting
);

/* document_render: render regular Markdown using the document processor */
void document_render(document *doc, buffer *ob, const uint8_t *data, size_t size);

/* document_free: deallocate a document processor instance */
void document_free(document *doc);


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

HOEDOWN_DEFINE_FLAG_OPERATORS(extensions)
HOEDOWN_DEFINE_FLAG_OPERATORS(list_flags)
HOEDOWN_DEFINE_FLAG_OPERATORS(table_flags)
HOEDOWN_DEFINE_FLAG_OPERATORS(syntax)
#undef HOEDOWN_DEFINE_FLAG_OPERATORS

} // namespace hoedown
