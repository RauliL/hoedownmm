/* autolink.hpp - versatile autolinker */

#pragma once

#include <hoedownmm/macros.hpp>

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

HOEDOWN_DEFINE_FLAG_OPERATORS(autolink_flags)

} // namespace hoedown
