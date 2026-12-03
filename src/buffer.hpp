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

using hoedown_buffer = std::vector<std::uint8_t>;

inline hoedown_buffer *hoedown_buffer_new(std::size_t capacity)
{
	auto *buf = new hoedown_buffer;
	if (capacity)
		buf->reserve(capacity);
	return buf;
}

inline void hoedown_buffer_free(hoedown_buffer *buf)
{
	delete buf;
}

/* Ensure capacity is at least neosz. Does not change size. */
inline void hoedown_buffer_grow(hoedown_buffer *buf, std::size_t neosz)
{
	if (buf->capacity() < neosz)
		buf->reserve(neosz);
}

inline void hoedown_buffer_put(hoedown_buffer *buf, const void *data, std::size_t size)
{
	if (size == 0)
		return;
	const auto *bytes = static_cast<const std::uint8_t *>(data);
	buf->insert(buf->end(), bytes, bytes + size);
}

inline void hoedown_buffer_puts(hoedown_buffer *buf, const char *str)
{
	if (!str)
		return;
	hoedown_buffer_put(buf, str, std::char_traits<char>::length(str));
}

inline void hoedown_buffer_putc(hoedown_buffer *buf, std::uint8_t c)
{
	buf->push_back(c);
}

inline std::span<const std::uint8_t> hoedown_buffer_span(const hoedown_buffer *buf)
{
	if (!buf)
		return {};
	return std::span<const std::uint8_t>(buf->data(), buf->size());
}

/* hoedown_buffer_putf: read from a file and append to a buffer, until EOF or error */
bool hoedown_buffer_putf(hoedown_buffer *buf, FILE *file);

/* hoedown_buffer_printf: formatted printing to a buffer */
void hoedown_buffer_printf(hoedown_buffer *buf, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

/* hoedown_buffer_put_utf8: put a Unicode character encoded as UTF-8 */
void hoedown_buffer_put_utf8(hoedown_buffer *buf, unsigned int codepoint);

/* HOEDOWN_BUFPUTSL: append a string literal without its terminating NUL */
#define HOEDOWN_BUFPUTSL(output, literal) \
	hoedown_buffer_put(output, literal, sizeof(literal) - 1)
