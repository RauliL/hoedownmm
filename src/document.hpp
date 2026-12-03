/* document.hpp - generic markdown parser */

#pragma once

#include "buffer.hpp"
#include "autolink.hpp"


namespace hoedown {

/*************
 * CONSTANTS *
 *************/

typedef enum extensions {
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
} extensions;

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

typedef enum list_flags {
	HOEDOWN_LIST_ORDERED = (1 << 0),
	HOEDOWN_LI_BLOCK = (1 << 1)	/* <li> containing block data */
} list_flags;

typedef enum table_flags {
	HOEDOWN_TABLE_ALIGN_LEFT = 1,
	HOEDOWN_TABLE_ALIGN_RIGHT = 2,
	HOEDOWN_TABLE_ALIGN_CENTER = 3,
	HOEDOWN_TABLE_ALIGNMASK = 3,
	HOEDOWN_TABLE_HEADER = 4
} table_flags;

typedef enum autolink_type {
	HOEDOWN_AUTOLINK_NONE,		/* used internally when it is not an autolink*/
	HOEDOWN_AUTOLINK_NORMAL,	/* normal http/http/ftp/mailto/etc link */
	HOEDOWN_AUTOLINK_EMAIL		/* e-mail link without explit mailto: */
} autolink_type;


/*********
 * TYPES *
 *********/

struct document;
typedef struct document document;

struct renderer_data {
	void *opaque;
};
typedef struct renderer_data renderer_data;

/* renderer - functions for rendering parsed data */
struct renderer {
	/* state object */
	void *opaque;

	/* block level callbacks - NULL skips the block */
	void (*blockcode)(buffer *ob, std::span<const std::uint8_t> text, std::span<const std::uint8_t> lang, const renderer_data *data);
	void (*blockquote)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	void (*header)(buffer *ob, std::span<const std::uint8_t> content, int level, const renderer_data *data);
	void (*hrule)(buffer *ob, const renderer_data *data);
	void (*list)(buffer *ob, std::span<const std::uint8_t> content, list_flags flags, const renderer_data *data);
	void (*listitem)(buffer *ob, std::span<const std::uint8_t> content, list_flags flags, const renderer_data *data);
	void (*paragraph)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	void (*table)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	void (*table_header)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	void (*table_body)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	void (*table_row)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	void (*table_cell)(buffer *ob, std::span<const std::uint8_t> content, table_flags flags, const renderer_data *data);
	void (*footnotes)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	void (*footnote_def)(buffer *ob, std::span<const std::uint8_t> content, unsigned int num, const renderer_data *data);
	void (*blockhtml)(buffer *ob, std::span<const std::uint8_t> text, const renderer_data *data);

	/* span level callbacks - NULL or returning false prints the span verbatim */
	bool (*autolink)(buffer *ob, std::span<const std::uint8_t> link, autolink_type type, const renderer_data *data);
	bool (*codespan)(buffer *ob, std::span<const std::uint8_t> text, const renderer_data *data);
	bool (*double_emphasis)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*emphasis)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*underline)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*highlight)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*quote)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*image)(buffer *ob, std::span<const std::uint8_t> link, std::span<const std::uint8_t> title, std::span<const std::uint8_t> alt, const renderer_data *data);
	bool (*linebreak)(buffer *ob, const renderer_data *data);
	bool (*link)(buffer *ob, std::span<const std::uint8_t> content, std::span<const std::uint8_t> link, std::span<const std::uint8_t> title, const renderer_data *data);
	bool (*triple_emphasis)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*strikethrough)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*superscript)(buffer *ob, std::span<const std::uint8_t> content, const renderer_data *data);
	bool (*footnote_ref)(buffer *ob, unsigned int num, const renderer_data *data);
	bool (*math)(buffer *ob, std::span<const std::uint8_t> text, bool displaymode, const renderer_data *data);
	bool (*raw_html)(buffer *ob, std::span<const std::uint8_t> text, const renderer_data *data);

	/* low level callbacks - NULL copies input directly into the output */
	void (*entity)(buffer *ob, std::span<const std::uint8_t> text, const renderer_data *data);
	void (*normal_text)(buffer *ob, std::span<const std::uint8_t> text, const renderer_data *data);

	/* miscellaneous callbacks */
	void (*doc_header)(buffer *ob, bool inline_render, const renderer_data *data);
	void (*doc_footer)(buffer *ob, bool inline_render, const renderer_data *data);
};
typedef struct renderer renderer;


/*************
 * FUNCTIONS *
 *************/

/* document_new: allocate a new document processor instance */
document *document_new(
	const renderer *renderer,
	extensions extensions,
	size_t max_nesting
) __attribute__ ((malloc));

/* document_render: render regular Markdown using the document processor */
void document_render(document *doc, buffer *ob, const uint8_t *data, size_t size);

/* document_render_inline: render inline Markdown using the document processor */
void document_render_inline(document *doc, buffer *ob, const uint8_t *data, size_t size);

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
#undef HOEDOWN_DEFINE_FLAG_OPERATORS

} // namespace hoedown
