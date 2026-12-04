/* buffer.hpp - byte buffer used by the parser and renderers */

#pragma once

#include <cstdint>
#include <vector>

namespace hoedown {

using buffer = std::vector<std::uint8_t>;

} // namespace hoedown
