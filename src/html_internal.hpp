/* html_internal.hpp - HTML helpers used inside the library */

#pragma once

#include <cstddef>
#include <cstdint>

namespace hoedown {

enum html_tag {
	HOEDOWN_HTML_TAG_NONE = 0,
	HOEDOWN_HTML_TAG_OPEN,
	HOEDOWN_HTML_TAG_CLOSE
};

html_tag html_is_tag(const std::uint8_t *data, std::size_t size, const char *tagname);

} // namespace hoedown
