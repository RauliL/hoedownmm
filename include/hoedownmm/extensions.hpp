#pragma once

#include <hoedownmm/macros.hpp>

namespace hoedown {

enum class extensions : unsigned {
	/* block-level extensions */
	tables = (1 << 0),
	fenced_code = (1 << 1),
	footnotes = (1 << 2),

	/* span-level extensions */
	autolink = (1 << 3),
	strikethrough = (1 << 4),
	underline = (1 << 5),
	highlight = (1 << 6),
	quote = (1 << 7),
	superscript = (1 << 8),
	math = (1 << 9),

	/* other flags */
	no_intra_emphasis = (1 << 11),
	space_headers = (1 << 12),
	math_explicit = (1 << 13),

	/* negative flags */
	disable_indented_code = (1 << 14)
};

HOEDOWN_DEFINE_FLAG_OPERATORS(extensions)

inline constexpr extensions block =
	extensions::tables | extensions::fenced_code | extensions::footnotes;
inline constexpr extensions span =
	extensions::autolink | extensions::strikethrough | extensions::underline |
	extensions::highlight | extensions::quote | extensions::superscript |
	extensions::math;
inline constexpr extensions other =
	extensions::no_intra_emphasis | extensions::space_headers | extensions::math_explicit;
inline constexpr extensions negative = extensions::disable_indented_code;

}
