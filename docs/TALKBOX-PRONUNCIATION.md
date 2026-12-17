# Talkbox pronunciation dictionary

Talkbox loads an optional UTF-8 TSV file at:

```text
/.rockbox/talkbox/pronunciation.tsv
```

It is shared by interface speech and continuous text reading. The file is read
once when synthesis starts; restart Rockbox after editing it. A missing file is
not an error. An invalid file is rejected as a whole rather than partly applied.

Each non-comment line contains a pattern, replacement and optional flags:

```text
USB\tu-s-b
read\tred\tword,nocase
“\t\\x015P\tliteral
”\t\\x016P\tliteral
```

The separators shown as `\t` above must be real tab characters. Lines beginning
with `#` are comments. With no `literal` flag, a pattern matches a complete word.
`literal` also permits punctuation and matches inside text. `nocase` performs
ASCII case-insensitive matching. At one position the longest pattern wins; file
order resolves equal lengths. Replacements are not recursively substituted.

The escapes `\\`, `\t`, `\r`, `\n`, `\xHH` and `\uHHHH` are supported in both
columns. `\x01` is particularly useful: it inserts the ECI command introducer
used by DoubleTalk and related engines. The rest of the replacement is passed
to the selected engine unchanged. Always restore a changed parameter in a later
replacement if that is the intended reading style.

Replacement expansion is bounded. The file is limited to 32 KiB, 128 entries,
8 KiB of decoded patterns and 16 KiB of decoded replacements. An individual
synthesis request may expand from 1,023 to at most 2,047 bytes. If one request
would overflow, Talkbox speaks that request without substitutions. Original
text offsets are retained so substitutions and embedded commands do not move
bookmarks.
