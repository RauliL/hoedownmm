#pragma once

#include <hoedownmm/renderer.hpp>

#include <memory>
#include <string_view>

namespace hoedown {

/**
 * Renders Markdown.
 *
 * @param out Buffer where the rendered contents will be stored into.
 * @param extensions Which Markdown extensions to use.
 * @param renderer Which Markdown renderer to use. If omitted, HTML renderer
 *                 will be used.
 * @param max_nesting Maximum nesting level for text blocks.
 */
void render(
	buffer &out,
	std::string_view source,
	extensions extensions = block | span | other,
	std::unique_ptr<renderer> renderer = nullptr,
	std::size_t max_nesting = 16
);

}
