/* autolink.hpp - versatile autolinker */

#pragma once

#include "buffer.hpp"


namespace hoedown {

/*************
 * CONSTANTS *
 *************/

enum class autolink_flags : unsigned {
	short_domains = (1 << 0)
};


/*************
 * FUNCTIONS *
 *************/

/* autolink_is_safe: verify that a URL has a safe protocol */
bool autolink_is_safe(const uint8_t *data, size_t size);

/* autolink__www: search for the next www link in data */
size_t autolink__www(size_t *rewind_p, buffer *link,
	uint8_t *data, size_t offset, size_t size, autolink_flags flags);

/* autolink__email: search for the next email in data */
size_t autolink__email(size_t *rewind_p, buffer *link,
	uint8_t *data, size_t offset, size_t size, autolink_flags flags);

/* autolink__url: search for the next URL in data */
size_t autolink__url(size_t *rewind_p, buffer *link,
	uint8_t *data, size_t offset, size_t size, autolink_flags flags);


// int and unsigned overloads are both required. An int parameter is not
// selected for an unsigned operand, and unsigned is not selected for an int literal.
#define HOEDOWN_DEFINE_FLAG_OPERATORS(Enum) \
	constexpr Enum operator|(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
	} \
	constexpr Enum operator&(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
	} \
	constexpr Enum operator~(Enum a) { \
		return static_cast<Enum>(~static_cast<unsigned>(a)); \
	} \
	constexpr Enum &operator|=(Enum &a, Enum b) { return a = a | b; } \
	constexpr Enum &operator&=(Enum &a, Enum b) { return a = a & b; } \
	constexpr Enum &operator|=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
		return a; \
	} \
	constexpr Enum &operator&=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
		return a; \
	} \
	constexpr Enum &operator|=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | b); \
		return a; \
	} \
	constexpr Enum &operator&=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & b); \
		return a; \
	} \
	constexpr bool any(Enum value) { \
		return static_cast<unsigned>(value) != 0; \
	}

HOEDOWN_DEFINE_FLAG_OPERATORS(autolink_flags)
#undef HOEDOWN_DEFINE_FLAG_OPERATORS

} // namespace hoedown
