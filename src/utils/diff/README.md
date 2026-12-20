# utils::diff

`combineCommon` merges a list of strings into one result. Tokens that are common to every string are kept. Unmatched letters and digits become `X`.

```cpp
#include "utils/diff/diff.hpp"

const std::string combined = utils::diff::combineCommon({"hello", "hello world"});
// combined == "hello XXXXX"
```

## Tokens

- A **word** is a maximal run of letters or digits (`A-Z`, `a-z`, `0-9`).
- Every other character is a separator: spaces, punctuation, `/`, `\`, `.`, and so on.
- Each separator character is its own token.
- Tokenizing is lossless: joining a string's tokens rebuilds that string.

The diff is word by word. Shared letters inside two different words are not kept.

## Combine rules

- There is no reference string. The first string is only the starting value for pairwise folding.
- A token is kept only when it is common to the strings being combined.
- A differing word is replaced as a whole, using the longest unmatched span.
- A separator is kept when it is common, including extra separators that appear on only one string.
- A differing separator becomes `X`.
- Empty input returns `""`. A single string is returned unchanged.

## Unmatched spans

After the word-level diff, each unmatched span is rendered from its two original substrings:

1. If one substring is empty, copy the other substring, replace every letter or digit with `X`, and leave every separator unchanged.
2. If both substrings are non-empty, the output length is the longer substring. Compare them character by character:
   - keep a separator only when both sides have that same separator at that position
   - write `X` for every other occupied position
   - for leftover characters on the longer side, keep separators and replace letters or digits with `X`

That is why `["hello", "hello world"]` keeps the space: the unmatched tail is `" world"`, the space stays, and `world` becomes `XXXXX`.

## Examples

Same strings and trivial cases:

- `[]` → `""`
- `["hello"]` → `"hello"`
- `["hello", "hello"]` → `"hello"`
- `["Hello", "hello"]` → `"XXXXX"`

Differing words, shared separators kept:

- `["file1.txt", "file2.txt"]` → `"XXXXX.txt"`
- `["file1.txt", "file22.txt"]` → `"XXXXXX.txt"`
- `["hello world", "hello there"]` → `"hello XXXXX"`
- `["src/a.cpp", "src/bb.cpp"]` → `"src/XX.cpp"`
- `["foo_bar", "foo_baz"]` → `"foo_XXX"`
- `["v1.2", "v1.3"]` → `"v1.X"`

Extra words on one side, separators kept:

- `["hello", "hello world"]` → `"hello XXXXX"`
- `["file1", "file1.txt"]` → `"file1.XXX"`
- `["a", "a b c"]` → `"a X X"`
- `["world", "hello world"]` → `"XXXXX world"`

Differing separators become `X`:

- `["hello world", "hello-world"]` → `"helloXworld"`
- `["a-b", "a_b"]` → `"aXb"`
- `["src\\file.cpp", "src/file.cpp"]` → `"srcXfile.cpp"`

Three or more strings:

- `["file1.txt", "file2.txt", "file33.txt"]` → `"XXXXXX.txt"`
- `["src/a.cpp", "src/b.cpp", "lib/a.cpp"]` → `"XXX/X.cpp"`
