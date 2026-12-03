/* document.hpp - generic markdown parser */

#pragma once

#include "buffer.hpp"
#include "autolink.hpp"


/*************
 * CONSTANTS *
 *************/

typedef enum hoedown_extensions {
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
} hoedown_extensions;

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

typedef enum hoedown_list_flags {
	HOEDOWN_LIST_ORDERED = (1 << 0),
	HOEDOWN_LI_BLOCK = (1 << 1)	/* <li> containing block data */
} hoedown_list_flags;

typedef enum hoedown_table_flags {
	HOEDOWN_TABLE_ALIGN_LEFT = 1,
	HOEDOWN_TABLE_ALIGN_RIGHT = 2,
	HOEDOWN_TABLE_ALIGN_CENTER = 3,
	HOEDOWN_TABLE_ALIGNMASK = 3,
	HOEDOWN_TABLE_HEADER = 4
} hoedown_table_flags;

typedef enum hoedown_autolink_type {
	HOEDOWN_AUTOLINK_NONE,		/* used internally when it is not an autolink*/
	HOEDOWN_AUTOLINK_NORMAL,	/* normal http/http/ftp/mailto/etc link */
	HOEDOWN_AUTOLINK_EMAIL		/* e-mail link without explit mailto: */
} hoedown_autolink_type;


/*********
 * TYPES *
 *********/

struct hoedown_document;
typedef struct hoedown_document hoedown_document;

struct hoedown_renderer_data {
	void *opaque;
};
typedef struct hoedown_renderer_data hoedown_renderer_data;

/* hoedown_renderer - functions for rendering parsed data */
struct hoedown_renderer {
	/* state object */
	void *opaque;

	/* block level callbacks - NULL skips the block */
	void (*blockcode)(hoedown_buffer *ob, std::span<const std::uint8_t> text, std::span<const std::uint8_t> lang, const hoedown_renderer_data *data);
	void (*blockquote)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	void (*header)(hoedown_buffer *ob, std::span<const std::uint8_t> content, int level, const hoedown_renderer_data *data);
	void (*hrule)(hoedown_buffer *ob, const hoedown_renderer_data *data);
	void (*list)(hoedown_buffer *ob, std::span<const std::uint8_t> content, hoedown_list_flags flags, const hoedown_renderer_data *data);
	void (*listitem)(hoedown_buffer *ob, std::span<const std::uint8_t> content, hoedown_list_flags flags, const hoedown_renderer_data *data);
	void (*paragraph)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	void (*table)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	void (*table_header)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	void (*table_body)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	void (*table_row)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	void (*table_cell)(hoedown_buffer *ob, std::span<const std::uint8_t> content, hoedown_table_flags flags, const hoedown_renderer_data *data);
	void (*footnotes)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	void (*footnote_def)(hoedown_buffer *ob, std::span<const std::uint8_t> content, unsigned int num, const hoedown_renderer_data *data);
	void (*blockhtml)(hoedown_buffer *ob, std::span<const std::uint8_t> text, const hoedown_renderer_data *data);

	/* span level callbacks - NULL or returning false prints the span verbatim */
	bool (*autolink)(hoedown_buffer *ob, std::span<const std::uint8_t> link, hoedown_autolink_type type, const hoedown_renderer_data *data);
	bool (*codespan)(hoedown_buffer *ob, std::span<const std::uint8_t> text, const hoedown_renderer_data *data);
	bool (*double_emphasis)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*emphasis)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*underline)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*highlight)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*quote)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*image)(hoedown_buffer *ob, std::span<const std::uint8_t> link, std::span<const std::uint8_t> title, std::span<const std::uint8_t> alt, const hoedown_renderer_data *data);
	bool (*linebreak)(hoedown_buffer *ob, const hoedown_renderer_data *data);
	bool (*link)(hoedown_buffer *ob, std::span<const std::uint8_t> content, std::span<const std::uint8_t> link, std::span<const std::uint8_t> title, const hoedown_renderer_data *data);
	bool (*triple_emphasis)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*strikethrough)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*superscript)(hoedown_buffer *ob, std::span<const std::uint8_t> content, const hoedown_renderer_data *data);
	bool (*footnote_ref)(hoedown_buffer *ob, unsigned int num, const hoedown_renderer_data *data);
	bool (*math)(hoedown_buffer *ob, std::span<const std::uint8_t> text, bool displaymode, const hoedown_renderer_data *data);
	bool (*raw_html)(hoedown_buffer *ob, std::span<const std::uint8_t> text, const hoedown_renderer_data *data);

	/* low level callbacks - NULL copies input directly into the output */
	void (*entity)(hoedown_buffer *ob, std::span<const std::uint8_t> text, const hoedown_renderer_data *data);
	void (*normal_text)(hoedown_buffer *ob, std::span<const std::uint8_t> text, const hoedown_renderer_data *data);

	/* miscellaneous callbacks */
	void (*doc_header)(hoedown_buffer *ob, bool inline_render, const hoedown_renderer_data *data);
	void (*doc_footer)(hoedown_buffer *ob, bool inline_render, const hoedown_renderer_data *data);
};
typedef struct hoedown_renderer hoedown_renderer;


/*************
 * FUNCTIONS *
 *************/

/* hoedown_document_new: allocate a new document processor instance */
hoedown_document *hoedown_document_new(
	const hoedown_renderer *renderer,
	hoedown_extensions extensions,
	size_t max_nesting
) __attribute__ ((malloc));

/* hoedown_document_render: render regular Markdown using the document processor */
void hoedown_document_render(hoedown_document *doc, hoedown_buffer *ob, const uint8_t *data, size_t size);

/* hoedown_document_render_inline: render inline Markdown using the document processor */
void hoedown_document_render_inline(hoedown_document *doc, hoedown_buffer *ob, const uint8_t *data, size_t size);

/* hoedown_document_free: deallocate a document processor instance */
void hoedown_document_free(hoedown_document *doc);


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

HOEDOWN_DEFINE_FLAG_OPERATORS(hoedown_extensions)
HOEDOWN_DEFINE_FLAG_OPERATORS(hoedown_list_flags)
HOEDOWN_DEFINE_FLAG_OPERATORS(hoedown_table_flags)
#undef HOEDOWN_DEFINE_FLAG_OPERATORS
