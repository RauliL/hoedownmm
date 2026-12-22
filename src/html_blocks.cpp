/* html_blocks.cpp - HTML block-level tag names */

#include "utils.hpp"

#include <string_view>

namespace hoedown {

namespace {

constexpr const char *kBlockTags[] = {
	"p",
	"dl",
	"h1",
	"h2",
	"h3",
	"h4",
	"h5",
	"h6",
	"ol",
	"ul",
	"del",
	"div",
	"ins",
	"pre",
	"form",
	"math",
	"style",
	"table",
	"figure",
	"iframe",
	"script",
	"fieldset",
	"noscript",
	"blockquote"
};

} // namespace

const char *
find_block_tag(const char *str, unsigned int len)
{
	const std::string_view name(str, len);

	for (const char *tag : kBlockTags) {
		if (utils::ascii_iequal(name, tag))
			return tag;
	}

	return nullptr;
}

} // namespace hoedown
