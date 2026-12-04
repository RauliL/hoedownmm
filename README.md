# hoedownmm

hoedownmm is a C++20 Markdown library and a hard fork of [Hoedown]. Hoedown
was a fork of [Sundown], which came from Natacha Porté's [Upskirt].

The parser and the included HTML renderer follow that lineage. The public API
is C++, in namespace `hoedown`, and the headers live in `include/hoedownmm/`.

## Features

* **Markdown test suite.** The library passes the official Markdown v1.0.0 and
  v1.0.3 tests, plus the extra cases under `test/`.

* **Optional extensions.** Tables, fenced code blocks, footnotes, autolinks,
  strikethrough, underline, highlight, quotes, superscript, and math can be
  enabled individually. A few flags change emphasis, header, and indented-code
  parsing.

* **UTF-8.** Parsing and HTML generation are UTF-8 aware. See [Unicode
  character handling](#unicode-character-handling) for what that includes.

* **HTML is not sanitized.** Raw HTML in a document is passed through.
  `html_flags::escape` escapes it, and `html_flags::skip_html` strips it. For
  untrusted documents, run the output through a HTML sanitizer.

* **Custom renderers.** Rendering is a virtual `hoedown::renderer`. Override
  the nodes you want to emit, and report the constructs you implement from
  `enabled()`. `html_renderer` writes HTML, `make_toc_renderer` writes a table
  of contents, and `html_smartypants` applies SmartyPants to an HTML snippet.

* **Nesting limit.** The parser stops at a caller-chosen block nesting depth,
  which keeps deeply nested input from growing the stack without bound.

The library depends only on the C++ standard library. The test runner fetches
[nlohmann/json](https://github.com/nlohmann/json) when this repository is
configured as the top-level CMake project.

[Hoedown]: https://github.com/hoedown/hoedown
[Sundown]: https://github.com/vmg/sundown
[Upskirt]: http://fossil.instinctive.eu/libupskirt/index

## Build

CMake 3.16 or newer and a C++20 compiler are required.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

That builds the static library `hoedownmm`, the `hoedown` and `smartypants`
tools, and the `runner` test program. `ctest` runs the Markdown suite.

```sh
cmake --install build
```

The install step copies the library and the headers in `include/hoedownmm/`.

## Library

Link `hoedownmm` and include the public headers:

| Header | Contents |
| --- | --- |
| `<hoedownmm/document.hpp>` | Parser, `renderer`, extension and syntax flags |
| `<hoedownmm/html.hpp>` | `html_renderer`, table of contents, SmartyPants |
| `<hoedownmm/buffer.hpp>` | `hoedown::buffer`, an alias for `std::vector<std::uint8_t>` |
| `<hoedownmm/version.hpp>` | `hoedown::version` |

`version.hpp` is generated from `version.hpp.in` when CMake configures the project.

```cpp
#include <hoedownmm/html.hpp>

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>

int main()
{
  using namespace hoedown;

  document *doc = document_new(
    std::make_unique<html_renderer>(html_flags::escape, 0),
    extensions::tables | extensions::fenced_code,
    16
  );

  const std::string markdown = "# Hello\n\nA `code` span.\n";
  buffer output;
  document_render(
    doc,
    &output,
    reinterpret_cast<const std::uint8_t *>(markdown.data()),
    markdown.size()
  );
  document_free(doc);

  std::cout.write(
    reinterpret_cast<const char *>(output.data()),
    static_cast<std::streamsize>(output.size())
  );
}
```

A custom renderer derives from `hoedown::renderer`. `enabled()` returns the
`syntax` bits the parser may recognize. Span methods return `false` to leave
that match as source text. Block methods that stay at the default write
nothing.

## Tools

`hoedown` reads Markdown from a file, or from standard input, and writes HTML
to standard output. `hoedown --help` lists the extension and HTML flags.
`smartypants` applies SmartyPants to HTML.

```sh
./build/hoedown --tables README.md
./build/smartypants page.html
```

## Unicode character handling

The Markdown spec says nothing about Unicode character classes. hoedownmm only
treats ASCII as punctuation and whitespace when it checks word boundaries:

* Punctuation outside U+007F is an ordinary in-word character.
* Whitespace outside U+007F is an ordinary in-word character.

## License

The license is the ISC-style grant in [LICENSE](LICENSE), with copyrights held
by Natacha Porté, Vicent Martí, Xavier Mendez, Devin Torres, and the Hoedown
authors.
