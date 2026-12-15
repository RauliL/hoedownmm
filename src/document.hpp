/* document.hpp - markdown document, used inside the library and its tools */

#pragma once

#include <hoedownmm/renderer.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace hoedown {

#define REF_TABLE_SIZE 8

/* link_ref: reference to a link */
struct link_ref {
	unsigned int id = 0;

	buffer link;
	buffer title;

	struct link_ref *next = nullptr;
};

/* footnote_ref: reference to a footnote */
struct footnote_ref {
	unsigned int id;

	bool is_used = false;
	unsigned int num = 0;

	buffer contents;
};

/* footnote_item: an item in a footnote_list */
struct footnote_item {
	struct footnote_ref *ref;
	struct footnote_item *next;
};

/* footnote_list: linked list of footnote_item */
struct footnote_list {
	unsigned int count = 0;
	struct footnote_item *head = nullptr;
	struct footnote_item *tail = nullptr;
};

struct buffer_pool {
	std::vector<std::unique_ptr<buffer>> items;
	std::size_t used = 0;
};

class document {
public:
	document(std::unique_ptr<renderer> renderer, extensions extensions, std::size_t max_nesting);
	~document();

	document(const document &) = delete;
	document &operator=(const document &) = delete;
	document(document &&) = delete;
	document &operator=(document &&) = delete;

	void render(buffer &out, const std::uint8_t *data, std::size_t size);

	void render(buffer &out, std::string_view data)
	{
		render(out, reinterpret_cast<const std::uint8_t *>(data.data()), data.size());
	}

	std::unique_ptr<renderer> md;
	syntax syntax_mask{};

	struct link_ref *refs[REF_TABLE_SIZE] = {};
	struct footnote_list footnotes_found;
	struct footnote_list footnotes_used;
	std::uint8_t active_char[256];
	buffer_pool work_bufs[2];
	extensions ext_flags{};
	std::size_t max_nesting = 0;
	bool in_link_body = false;
};

} // namespace hoedown
