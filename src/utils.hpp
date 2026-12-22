/* utils.hpp - small helpers used inside the library */

#pragma once

#include <cstddef>
#include <string_view>

namespace hoedown::utils {

inline bool
ascii_iequal(std::string_view a, std::string_view b)
{
	if (a.size() != b.size())
		return false;

	for (std::size_t i = 0; i < a.size(); ++i) {
		unsigned char ca = static_cast<unsigned char>(a[i]);
		unsigned char cb = static_cast<unsigned char>(b[i]);
		if (ca >= 'A' && ca <= 'Z')
			ca = static_cast<unsigned char>(ca + ('a' - 'A'));
		if (cb >= 'A' && cb <= 'Z')
			cb = static_cast<unsigned char>(cb + ('a' - 'A'));
		if (ca != cb)
			return false;
	}

	return true;
}

} // namespace hoedown::utils
