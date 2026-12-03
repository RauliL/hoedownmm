#include "buffer.hpp"

#include <cstdio>

namespace hoedown {

bool
buffer_putf(buffer *buf, FILE *file)
{
	std::uint8_t tmp[4096];

	while (!(std::feof(file) || std::ferror(file))) {
		std::size_t n = std::fread(tmp, 1, sizeof(tmp), file);
		if (n)
			buf->insert(buf->end(), tmp, tmp + n);
		if (n < sizeof(tmp))
			break;
	}

	return std::ferror(file);
}

} // namespace hoedown
