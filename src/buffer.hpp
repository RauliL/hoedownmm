/* buffer.hpp - growable byte buffers backed by std::vector */

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

#if defined(_MSC_VER)
#define __attribute__(x)
#endif

namespace hoedown {

using buffer = std::vector<std::uint8_t>;

inline buffer *buffer_new(std::size_t capacity)
{
	auto *buf = new buffer;
	if (capacity)
		buf->reserve(capacity);
	return buf;
}

inline void buffer_free(buffer *buf)
{
	delete buf;
}

/* Ensure capacity is at least neosz. Does not change size. */
inline void buffer_grow(buffer *buf, std::size_t neosz)
{
	if (buf->capacity() < neosz)
		buf->reserve(neosz);
}

inline void buffer_put(buffer *buf, const void *data, std::size_t size)
{
	if (size == 0)
		return;
	const auto *bytes = static_cast<const std::uint8_t *>(data);
	buf->insert(buf->end(), bytes, bytes + size);
}

inline void buffer_puts(buffer *buf, const char *str)
{
	if (!str)
		return;
	buffer_put(buf, str, std::char_traits<char>::length(str));
}

inline void buffer_putc(buffer *buf, std::uint8_t c)
{
	buf->push_back(c);
}

inline std::span<const std::uint8_t> buffer_span(const buffer *buf)
{
	if (!buf)
		return {};
	return std::span<const std::uint8_t>(buf->data(), buf->size());
}

/* buffer_putf: read from a file and append to a buffer, until EOF or error */
bool buffer_putf(buffer *buf, FILE *file);

/* buffer_printf: formatted printing to a buffer */
void buffer_printf(buffer *buf, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

/* buffer_put_utf8: put a Unicode character encoded as UTF-8 */
void buffer_put_utf8(buffer *buf, unsigned int codepoint);

/* HOEDOWN_BUFPUTSL: append a string literal without its terminating NUL */
#define HOEDOWN_BUFPUTSL(output, literal) \
	buffer_put(output, literal, sizeof(literal) - 1)

} // namespace hoedown
