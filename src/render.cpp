#include "document.hpp"
#include <hoedownmm.hpp>

namespace hoedown {

void
render(
	buffer &out,
	std::span<const std::uint8_t> source,
	extensions extensions,
	std::unique_ptr<renderer> renderer,
	std::size_t max_nesting
)
{
	document doc(
		renderer
			? std::move(renderer)
			: std::make_unique<html_renderer>(html_flags::escape, 0),
		extensions,
		max_nesting
	);

	doc.render(out, source.data(), source.size());
}

void
render(
	buffer &out,
	std::string_view source,
	extensions extensions,
	std::unique_ptr<renderer> renderer,
	std::size_t max_nesting
)
{
	render(
		out,
		std::span<const std::uint8_t>(
			reinterpret_cast<const std::uint8_t *>(source.data()),
			source.size()
		),
		extensions,
		std::move(renderer),
		max_nesting
	);
}

}
