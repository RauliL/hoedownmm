#include "buffer.hpp"

#include <cstdarg>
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

void
buffer_printf(buffer *buf, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);

	va_list count_ap;
	va_copy(count_ap, ap);
	int n = std::vsnprintf(nullptr, 0, fmt, count_ap);
	va_end(count_ap);

	if (n < 0) {
		va_end(ap);
		return;
	}

	const std::size_t start = buf->size();
	buf->resize(start + static_cast<std::size_t>(n) + 1);
	std::vsnprintf(reinterpret_cast<char *>(buf->data() + start),
		static_cast<std::size_t>(n) + 1, fmt, ap);
	va_end(ap);
	buf->pop_back();
}

} // namespace hoedown
