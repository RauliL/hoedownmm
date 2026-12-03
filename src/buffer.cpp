#include "buffer.hpp"

#include <cstdarg>
#include <cstdio>

bool
hoedown_buffer_putf(hoedown_buffer *buf, FILE *file)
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
hoedown_buffer_printf(hoedown_buffer *buf, const char *fmt, ...)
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

void
hoedown_buffer_put_utf8(hoedown_buffer *buf, unsigned int c)
{
	unsigned char unichar[4];

	if (c < 0x80) {
		hoedown_buffer_putc(buf, static_cast<std::uint8_t>(c));
	} else if (c < 0x800) {
		unichar[0] = static_cast<unsigned char>(192 + (c / 64));
		unichar[1] = static_cast<unsigned char>(128 + (c % 64));
		hoedown_buffer_put(buf, unichar, 2);
	} else if (c - 0xd800u < 0x800) {
		HOEDOWN_BUFPUTSL(buf, "\xef\xbf\xbd");
	} else if (c < 0x10000) {
		unichar[0] = static_cast<unsigned char>(224 + (c / 4096));
		unichar[1] = static_cast<unsigned char>(128 + (c / 64) % 64);
		unichar[2] = static_cast<unsigned char>(128 + (c % 64));
		hoedown_buffer_put(buf, unichar, 3);
	} else if (c < 0x110000) {
		unichar[0] = static_cast<unsigned char>(240 + (c / 262144));
		unichar[1] = static_cast<unsigned char>(128 + (c / 4096) % 64);
		unichar[2] = static_cast<unsigned char>(128 + (c / 64) % 64);
		unichar[3] = static_cast<unsigned char>(128 + (c % 64));
		hoedown_buffer_put(buf, unichar, 4);
	} else {
		HOEDOWN_BUFPUTSL(buf, "\xef\xbf\xbd");
	}
}
