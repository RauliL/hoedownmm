/* html_internal.hpp - HTML helpers used inside the library */

#pragma once

#include <cstddef>
#include <cstdint>

namespace hoedown {

enum class html_tag {
	none = 0,
	open,
	close
};

html_tag html_is_tag(const std::uint8_t *data, std::size_t size, const char *tagname);

} // namespace hoedown
