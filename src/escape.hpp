/* escape.hpp - escape utilities */

#pragma once

#include "buffer.hpp"


namespace hoedown {

/*************
 * FUNCTIONS *
 *************/

/* escape_href: escape (part of) a URL inside HTML */
void escape_href(buffer *ob, const uint8_t *data, size_t size);

/* escape_html: escape HTML */
void escape_html(buffer *ob, const uint8_t *data, size_t size, bool secure);

} // namespace hoedown
